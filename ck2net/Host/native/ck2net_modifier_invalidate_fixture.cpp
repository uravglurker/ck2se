// Ck2NetModifierInvalidateFixture: see the header. The offsets are the plugin's constants.

#include "ck2net_modifier_invalidate_fixture.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace ck2net
{
namespace
{
    constexpr std::size_t kCharacterSize = 0x200;
    constexpr std::size_t kRecordSize = 0xd70;
    constexpr std::size_t kValidityOffset = 0x1e9;
    constexpr unsigned char kValidBit = 2;
    constexpr std::size_t kRecordOffset = 0x28;
    constexpr std::size_t kCompanionOffset = 0x1c8;
    constexpr std::size_t kStaleFlagsOffset = 0xd6d;

    unsigned char g_character[kCharacterSize] = {};
    unsigned char g_record[kRecordSize] = {};
    int g_flushCalls = 0;
    void* g_flushCharacter = nullptr;
    unsigned char g_flushAnswer = 1;
    bool g_flushFault = false;
    unsigned char g_staleAtFlush = 0;
    std::vector<std::string> g_logs;
    int g_errorLogs = 0;

    void ResetCharacter()
    {
        std::memset(g_character, 0, sizeof(g_character));
        std::memset(g_record, 0, sizeof(g_record));
        g_character[kValidityOffset] = kValidBit;
        void* record = g_record;
        std::memcpy(g_character + kRecordOffset, &record, sizeof(record));
        g_flushCalls = 0;
        g_flushCharacter = nullptr;
        g_flushAnswer = 1;
        g_flushFault = false;
        g_staleAtFlush = 0;
        g_logs.clear();
        g_errorLogs = 0;
    }

    void StandInLog(int level, const char* text)
    {
        g_logs.emplace_back(text != nullptr ? text : "");
        if (level >= 2)
            ++g_errorLogs;
    }

    unsigned char __cdecl StandInFlush(void* character)
    {
        ++g_flushCalls;
        g_flushCharacter = character;
        if (g_flushFault)
            RaiseException(0xC0000005u, 0, 0, nullptr);
        void* record = nullptr;
        std::memcpy(&record, static_cast<unsigned char*>(character) + kRecordOffset,
                    sizeof(record));
        if (record != nullptr)
            std::memcpy(&g_staleAtFlush,
                        static_cast<unsigned char*>(record) + kStaleFlagsOffset,
                        sizeof(g_staleAtFlush));
        return g_flushAnswer;
    }

    unsigned char StaleByte()
    {
        unsigned char value = 0;
        std::memcpy(&value, g_record + kStaleFlagsOffset, sizeof(value));
        return value;
    }

    void SetStaleByte(unsigned char value)
    {
        std::memcpy(g_record + kStaleFlagsOffset, &value, sizeof(value));
    }

    unsigned char CompanionByte()
    {
        return g_character[kCompanionOffset];
    }

    int FlushLines()
    {
        int count = 0;
        for (const std::string& line : g_logs)
            if (line.find("InvalidateModifiers") != std::string::npos)
                ++count;
        return count;
    }

    Ck2NetModifierInvalidateEngine FullEngine()
    {
        Ck2NetModifierInvalidateEngine engine = {};
        engine.version = CK2NET_MODIFIER_INVALIDATE_API_VERSION;
        engine.flush = reinterpret_cast<void*>(&StandInFlush);
        engine.log = &StandInLog;
        return engine;
    }
}

int RunModifierInvalidateFixtureCheck(void (*report)(const char* what, int ok))
{
    if (report == nullptr)
        return 1;

    int failures = 0;
    const auto check = [&](const char* what, bool ok) {
        report(what, ok ? 1 : 0);
        if (!ok)
            ++failures;
    };

    ResetCharacter();
    static Ck2NetModifierInvalidateEngine binding;
    binding = FullEngine();
    const Ck2NetModifierInvalidateEngine& full = binding;

    check("a null engine is refused",
          Ck2NetModifierInvalidate_Initialize(nullptr) == CK2NET_MODIFIER_INVALIDATE_REFUSED);
    {
        Ck2NetModifierInvalidateEngine broken = full;
        broken.version = CK2NET_MODIFIER_INVALIDATE_API_VERSION + 1;
        check("an engine with the wrong version is refused",
              Ck2NetModifierInvalidate_Initialize(&broken) == CK2NET_MODIFIER_INVALIDATE_REFUSED);
        check("the wrong version is logged through the offered engine", g_logs.size() > 0);
    }
    {
        Ck2NetModifierInvalidateEngine broken = full;
        broken.flush = nullptr;
        check("an engine without the dirty flush is refused",
              Ck2NetModifierInvalidate_Initialize(&broken) == CK2NET_MODIFIER_INVALIDATE_REFUSED);
        broken = full;
        broken.log = nullptr;
        check("an engine without a log is refused",
              Ck2NetModifierInvalidate_Initialize(&broken) == CK2NET_MODIFIER_INVALIDATE_REFUSED);
    }
    check("before a complete engine a request changes nothing",
          Ck2NetModifier_Invalidate(g_character) == 0 && g_flushCalls == 0 &&
              StaleByte() == 0 && CompanionByte() == 0);

    check("the complete engine binds",
          Ck2NetModifierInvalidate_Initialize(&full) == CK2NET_MODIFIER_INVALIDATE_BOUND);
    check("the same engine offered again binds (a reload)",
          Ck2NetModifierInvalidate_Initialize(&full) == CK2NET_MODIFIER_INVALIDATE_BOUND);

    // The accepted request: the stale bit, the companion byte and the flush.
    ResetCharacter();
    SetStaleByte(0x01);
    check("a live character's request is accepted", Ck2NetModifier_Invalidate(g_character) == 1);
    check("the flush ran once with the character handle",
          g_flushCalls == 1 && g_flushCharacter == g_character);
    check("the stale bit was set and the other bits were kept", StaleByte() == 0x11);
    check("the companion byte is 1", CompanionByte() == 1);
    check("the flush saw the stale bit already set", (g_staleAtFlush & 0x10) != 0);
    check("an accepted request is not an error", g_errorLogs == 0);

    // A second request sets the bit again and flushes again.
    SetStaleByte(0x00);
    g_flushCalls = 0;
    check("a repeated request is accepted again", Ck2NetModifier_Invalidate(g_character) == 1);
    check("the second request flushed again with the bit set",
          g_flushCalls == 1 && StaleByte() == 0x10 && g_staleAtFlush == 0x10);

    // A flush that answers 0 wrote the request but ran no recalculation.
    ResetCharacter();
    g_flushAnswer = 0;
    check("a flush that did not run answers 0", Ck2NetModifier_Invalidate(g_character) == 0);
    check("the refused flush still logged one line and wrote the request",
          FlushLines() == 1 && StaleByte() == 0x10 && CompanionByte() == 1 && g_flushCalls == 1);

    // A flush that faults answers 0 with one line and nothing more.
    ResetCharacter();
    g_flushFault = true;
    check("a faulting flush answers 0", Ck2NetModifier_Invalidate(g_character) == 0);
    check("the fault is one error line naming the exception",
          g_errorLogs == 1 && FlushLines() == 1 && g_logs[0].find("faulted") != std::string::npos);
    check("the fault changed nothing beyond the request",
          g_flushCalls == 1 && StaleByte() == 0x10);

    // A dead handle refuses with one line and changes nothing.
    ResetCharacter();
    g_character[kValidityOffset] = 0;
    check("a dead character refuses", Ck2NetModifier_Invalidate(g_character) == 0);
    check("a dead character changed nothing and flushed nothing",
          g_flushCalls == 0 && StaleByte() == 0 && CompanionByte() == 0);
    check("a dead character logs one refusal line", g_logs.size() == 1);
    check("a second dead call refuses and logs no second line",
          Ck2NetModifier_Invalidate(g_character) == 0 && g_logs.size() == 1);

    // The empty handle refuses the same way.
    ResetCharacter();
    check("the empty handle refuses", Ck2NetModifier_Invalidate(nullptr) == 0);
    check("the empty handle flushed nothing and wrote nothing",
          g_flushCalls == 0 && StaleByte() == 0 && CompanionByte() == 0);

    // A live character with no record has no total to rebuild.
    ResetCharacter();
    {
        void* noRecord = nullptr;
        std::memcpy(g_character + kRecordOffset, &noRecord, sizeof(noRecord));
    }
    check("a record-less character refuses", Ck2NetModifier_Invalidate(g_character) == 0);
    check("the record-less refusal flushed nothing and set no companion byte",
          g_flushCalls == 0 && CompanionByte() == 0 && g_logs.size() == 1);

    // An unreadable record refuses rather than faulting the caller.
    ResetCharacter();
    {
        void* badRecord = reinterpret_cast<void*>(0x10);
        std::memcpy(g_character + kRecordOffset, &badRecord, sizeof(badRecord));
    }
    check("an unreadable record refuses", Ck2NetModifier_Invalidate(g_character) == 0);
    check("the unreadable record flushed nothing", g_flushCalls == 0);

    return failures;
}
}
