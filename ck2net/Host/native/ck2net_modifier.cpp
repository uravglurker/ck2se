// Ck2NetModifier: see ck2net_modifier.h. A character's modifier list is at record+0x9e4/+0x9f0;
// an entry is 0x20 bytes with the definition at +0x10. Every engine call sits in __try.

#include "ck2net_modifier.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    constexpr std::size_t kCharacterValidityFlagsOffset = 0x1e9;
    constexpr unsigned char kCharacterValidBit = 2;
    constexpr std::size_t kCharacterRecordOffset = 0x28;

    constexpr std::size_t kRecordModifierListOffset = 0x9e4;
    constexpr std::size_t kRecordModifierCountOffset = 0x9f0;

    constexpr std::size_t kModifierEntryDefinitionOffset = 0x10;

    constexpr std::size_t kEffectSlotExecute = 12;

    constexpr int kModifierCountMax = 65536;
    constexpr int kRemoveAllPassesMax = 4096;

    static_assert(sizeof(std::string) == 0x20, "the engine's name lookup takes an MSVC std::string");

    const Ck2NetModifierEngine* g_engine = nullptr;

    void LogTo(const Ck2NetModifierEngine* engine, int level, const char* text) noexcept
    {
        if (engine != nullptr && engine->log != nullptr && text != nullptr)
            engine->log(level, text);
    }

    void Log(int level, const char* text) noexcept { LogTo(g_engine, level, text); }

    void LogLine(int level, const char* format, ...) noexcept
    {
        char text[384];
        va_list arguments;
        va_start(arguments, format);
        const int written = std::vsnprintf(text, sizeof(text), format, arguments);
        va_end(arguments);
        if (written < 0)
            return;
        text[sizeof(text) - 1] = '\0';
        Log(level, text);
    }

    std::uint64_t HashText(const char* text) noexcept
    {
        std::uint64_t hash = 1469598103934665603ull;
        for (const unsigned char* cursor = reinterpret_cast<const unsigned char*>(text);
             cursor != nullptr && *cursor != 0; ++cursor)
        {
            hash ^= *cursor;
            hash *= 1099511628211ull;
        }
        return hash;
    }

    enum Refusal
    {
        kRefusalUnbound = 1,
        kRefusalNoRecordAdd,
        kRefusalNoRecordRemove,
        kRefusalUnknownAdd,
        kRefusalUnknownHas,
        kRefusalUnknownRemove,
        kRefusalAddFault,
        kRefusalRemoveFault,
        kRefusalRemoveAllFault,
    };

    struct SaidLine
    {
        std::uint64_t hash;
        int reason;
    };

    constexpr int kSaidSlots = 16;
    SaidLine g_said[kSaidSlots] = {};
    int g_saidCursor = 0;

    bool ShouldSay(std::uint64_t hash, int reason) noexcept
    {
        for (const SaidLine& line : g_said)
            if (line.hash == hash && line.reason == reason)
                return false;
        g_said[g_saidCursor] = SaidLine{hash, reason};
        g_saidCursor = (g_saidCursor + 1) % kSaidSlots;
        return true;
    }

    void SayOnce(int level, int reason, std::uint64_t hash, const char* format,
                 const char* name = nullptr) noexcept
    {
        if (!ShouldSay(hash, reason))
            return;
        if (name != nullptr)
            LogLine(level, format, name);
        else
            LogLine(level, format);
    }

    template <typename T>
    bool SafeRead(const void* base, std::size_t offset, T& out) noexcept
    {
        out = T{};
        if (base == nullptr)
            return false;
        __try
        {
            std::memcpy(&out, static_cast<const unsigned char*>(base) + offset, sizeof(T));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
        return true;
    }

    bool Alive(const void* character) noexcept
    {
        unsigned char flags = 0;
        if (!SafeRead(character, kCharacterValidityFlagsOffset, flags))
            return false;
        return (flags & kCharacterValidBit) != 0;
    }

    void* Record(const void* character) noexcept
    {
        void* record = nullptr;
        SafeRead(character, kCharacterRecordOffset, record);
        return record;
    }

    bool ReadCount(const void* record, int& count) noexcept
    {
        count = 0;
        if (!SafeRead(record, kRecordModifierCountOffset, count))
            return false;
        return count >= 0 && count <= kModifierCountMax;
    }

    void* CallManager() noexcept
    {
        if (g_engine == nullptr || g_engine->modifierManager == nullptr)
            return nullptr;
        auto getter = reinterpret_cast<void* (__cdecl*)(void*, void*, void*, void*)>(
            g_engine->modifierManager);
        void* manager = nullptr;
        __try
        {
            manager = getter(nullptr, nullptr, nullptr, nullptr);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            manager = nullptr;
        }
        return manager;
    }

    void* CallFind(void* manager, const void* name) noexcept
    {
        if (g_engine == nullptr || g_engine->modifierFind == nullptr || manager == nullptr ||
            name == nullptr)
            return nullptr;
        auto find = reinterpret_cast<void* (__cdecl*)(void*, const void*)>(g_engine->modifierFind);
        void* definition = nullptr;
        __try
        {
            definition = find(manager, name);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            definition = nullptr;
        }
        return definition;
    }

    void* ResolveDefinition(const void* name) noexcept
    {
        if (g_engine == nullptr)
            return nullptr;
        return CallFind(CallManager(), name);
    }

    bool CallAdd(void* character, const void* name, int days, unsigned char hidden,
                 unsigned char inherit) noexcept
    {
        if (g_engine == nullptr || g_engine->addModifier == nullptr)
            return false;
        auto add =
            reinterpret_cast<void (__cdecl*)(void*, const void*, int, unsigned char,
                                             unsigned char, unsigned char)>(
                g_engine->addModifier);
        __try
        {
            // The engine's add takes the block's `inherit` as its fifth argument
            // (0x140566A10#L55 passes the parsed +0x91 byte there).
            add(character, name, days, hidden, inherit, 0);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
        return true;
    }

    bool CallRemove(void* character, void* definition) noexcept
    {
        if (g_engine == nullptr || g_engine->removeModifier == nullptr)
            return false;
        auto remove = reinterpret_cast<void (__cdecl*)(void*, void*)>(g_engine->removeModifier);
        __try
        {
            remove(character, definition);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
        return true;
    }

    bool HoldsDefinition(void* record, void* definition) noexcept
    {
        int count = 0;
        if (!ReadCount(record, count) || count <= 0)
            return false;
        void* const* begin = nullptr;
        if (!SafeRead(record, kRecordModifierListOffset, begin) || begin == nullptr)
            return false;

        bool found = false;
        __try
        {
            for (int index = 0; index < count; ++index)
            {
                void* entry = begin[index];
                if (entry == nullptr)
                    continue;
                void* held = nullptr;
                std::memcpy(&held,
                            static_cast<const unsigned char*>(entry) +
                                kModifierEntryDefinitionOffset,
                            sizeof(held));
                if (held == definition)
                {
                    found = true;
                    break;
                }
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
        return found;
    }
}

namespace
{
    bool SlotsAgree(const Ck2NetModifierEngine* engine) noexcept
    {
        __try
        {
            return engine->addEffectVtable[kEffectSlotExecute] == engine->addEffectExecute &&
                   engine->removeEffectVtable[kEffectSlotExecute] == engine->removeEffectExecute;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }
}

int Ck2NetModifier_Initialize(const Ck2NetModifierEngine* engine)
{
    if (engine == nullptr)
        return CK2NET_MODIFIER_REFUSED;
    if (engine->version != CK2NET_MODIFIER_API_VERSION)
    {
        LogTo(engine, CK2NET_MODIFIER_LOG_ERROR,
              "ck2net: modifier engine has the wrong version, refused");
        return CK2NET_MODIFIER_REFUSED;
    }
    if (engine->modifierManager == nullptr || engine->modifierFind == nullptr ||
        engine->addModifier == nullptr || engine->removeModifier == nullptr ||
        engine->addEffectVtable == nullptr || engine->removeEffectVtable == nullptr ||
        engine->addEffectExecute == nullptr || engine->removeEffectExecute == nullptr ||
        engine->log == nullptr)
    {
        LogTo(engine, CK2NET_MODIFIER_LOG_ERROR,
              "ck2net: modifier engine is incomplete - every modifier entry stays inert "
              "(no guessed path)");
        return CK2NET_MODIFIER_REFUSED;
    }
    if (g_engine != nullptr && g_engine != engine)
    {
        LogTo(engine, CK2NET_MODIFIER_LOG_ERROR,
              "ck2net: a second modifier engine was offered, refused");
        return CK2NET_MODIFIER_REFUSED;
    }
    if (!SlotsAgree(engine))
    {
        LogTo(engine, CK2NET_MODIFIER_LOG_ERROR,
              "ck2net: a modifier class vtable's slot 12 is not the Execute body the engine "
              "offered, refused");
        return CK2NET_MODIFIER_REFUSED;
    }
    g_engine = engine;
    return CK2NET_MODIFIER_BOUND;
}

unsigned char Ck2NetModifier_Has(void* character, const char* name)
{
    if (g_engine == nullptr)
    {
        SayOnce(CK2NET_MODIFIER_LOG_ERROR, kRefusalUnbound, 0,
                "ck2net: the modifier entries are not wired in this load - answering false, "
                "not a guessed modifier");
        return 0;
    }
    if (!Alive(character) || name == nullptr || name[0] == '\0')
        return 0;

    void* record = Record(character);
    if (record == nullptr)
        return 0;

    std::string key(name);
    void* definition = ResolveDefinition(&key);
    if (definition == nullptr)
    {
        SayOnce(CK2NET_MODIFIER_LOG_WARNING, kRefusalUnknownHas, HashText(name),
                "has_character_modifier: '%s' is not a modifier in this build's registry - "
                "answering false (said once per name)",
                name);
        return 0;
    }
    return HoldsDefinition(record, definition) ? 1 : 0;
}

unsigned char Ck2NetModifier_Add(void* character, const char* name, int days,
                                 unsigned char hidden)
{
    return Ck2NetModifier_AddWith(character, name, days, hidden, 0);
}

unsigned char Ck2NetModifier_AddWith(void* character, const char* name, int days,
                                     unsigned char hidden, unsigned char inherit)
{
    if (g_engine == nullptr)
    {
        SayOnce(CK2NET_MODIFIER_LOG_ERROR, kRefusalUnbound, 0,
                "ck2net: the modifier entries are not wired in this load - nothing was added");
        return 0;
    }
    if (!Alive(character) || name == nullptr || name[0] == '\0')
        return 0;
    if (Record(character) == nullptr)
    {
        SayOnce(CK2NET_MODIFIER_LOG_WARNING, kRefusalNoRecordAdd, 0,
                "add_character_modifier: the character has no record, so it cannot hold a "
                "modifier - nothing was added");
        return 0;
    }

    std::string key(name);
    void* definition = ResolveDefinition(&key);
    if (definition == nullptr)
    {
        SayOnce(CK2NET_MODIFIER_LOG_WARNING, kRefusalUnknownAdd, HashText(name),
                "add_character_modifier: '%s' is not a modifier in this build's registry - "
                "nothing was added (said once per name)",
                name);
        return 0;
    }

    const int lifetime = days > 0 ? days : -1;
    if (!CallAdd(character, &key, lifetime, hidden != 0 ? 1 : 0, inherit != 0 ? 1 : 0))
    {
        SayOnce(CK2NET_MODIFIER_LOG_ERROR, kRefusalAddFault, HashText(name),
                "add_character_modifier: the engine's add call faulted for '%s' - nothing was "
                "added",
                name);
        return 0;
    }
    return HoldsDefinition(Record(character), definition) ? 1 : 0;
}

unsigned char Ck2NetModifier_Remove(void* character, const char* name)
{
    if (g_engine == nullptr)
    {
        SayOnce(CK2NET_MODIFIER_LOG_ERROR, kRefusalUnbound, 0,
                "ck2net: the modifier entries are not wired in this load - nothing was removed");
        return 0;
    }
    if (!Alive(character) || name == nullptr || name[0] == '\0')
        return 0;

    void* record = Record(character);
    if (record == nullptr)
    {
        SayOnce(CK2NET_MODIFIER_LOG_WARNING, kRefusalNoRecordRemove, 0,
                "remove_character_modifier: the character has no record, so it holds no "
                "modifier - nothing was removed");
        return 0;
    }

    std::string key(name);
    void* definition = ResolveDefinition(&key);
    if (definition == nullptr)
    {
        SayOnce(CK2NET_MODIFIER_LOG_WARNING, kRefusalUnknownRemove, HashText(name),
                "remove_character_modifier: '%s' is not a modifier in this build's registry - "
                "nothing was removed (said once per name)",
                name);
        return 0;
    }
    if (!CallRemove(character, definition))
    {
        SayOnce(CK2NET_MODIFIER_LOG_ERROR, kRefusalRemoveFault, HashText(name),
                "remove_character_modifier: the engine's remove call faulted for '%s'",
                name);
        return 0;
    }
    return HoldsDefinition(record, definition) ? 0 : 1;
}

unsigned char Ck2NetModifier_RemoveAll(void* character)
{
    if (g_engine == nullptr)
    {
        SayOnce(CK2NET_MODIFIER_LOG_ERROR, kRefusalUnbound, 0,
                "ck2net: the modifier entries are not wired in this load - nothing was removed");
        return 0;
    }
    if (!Alive(character))
        return 0;

    void* record = Record(character);
    if (record == nullptr)
        return 0;

    for (int pass = 0; pass < kRemoveAllPassesMax; ++pass)
    {
        int count = 0;
        if (!ReadCount(record, count))
        {
            SayOnce(CK2NET_MODIFIER_LOG_ERROR, kRefusalRemoveAllFault, 0,
                    "remove_character_modifier(s): the modifier list could not be read - "
                    "stopping where it stands");
            return 0;
        }
        if (count == 0)
            return 1;

        void* const* begin = nullptr;
        if (!SafeRead(record, kRecordModifierListOffset, begin) || begin == nullptr)
            return 0;
        void* entry = nullptr;
        if (!SafeRead(begin, 0, entry) || entry == nullptr)
            return 0;
        void* definition = nullptr;
        if (!SafeRead(entry, kModifierEntryDefinitionOffset, definition))
            return 0;

        if (!CallRemove(character, definition))
        {
            SayOnce(CK2NET_MODIFIER_LOG_ERROR, kRefusalRemoveAllFault, 0,
                    "remove_character_modifier(s): the engine's remove call faulted - stopping "
                    "where it stands");
            return 0;
        }

        int after = 0;
        if (!ReadCount(record, after) || after >= count)
            return 0;
    }
    return 0;
}
