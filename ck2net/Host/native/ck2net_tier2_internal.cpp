#include "ck2net_tier2_internal.h"

namespace ck2nettier2_detail
{
    std::uint64_t HashText(const char* text)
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

    std::uint32_t SlotFor(std::uint64_t modHash, std::uint64_t value, int slots)
    {
        std::uint64_t mixed = modHash ^ (value * 0x9E3779B97F4A7C15ull);
        mixed ^= mixed >> 33;
        return static_cast<std::uint32_t>(mixed % static_cast<std::uint64_t>(slots));
    }

    int MarkSeen(int side, int reason, const char* modId, const char* text)
    {
        const std::uint64_t modHash = HashText(modId != nullptr ? modId : "");
        const std::uint64_t textHash = HashText(text);
        const std::uint64_t seed = textHash ^ (static_cast<std::uint64_t>(side * 131 + reason));
        std::uint32_t slot = SlotFor(modHash, seed, kSeenSlots);
        for (int probe = 0; probe < kSeenSlots; ++probe)
        {
            SeenLine& seen = g_seen[slot];
            if (seen.used == 0)
            {
                seen = SeenLine{modHash, textHash, side, reason, 1};
                return 0;
            }
            if (seen.reason == reason && seen.side == side && seen.modHash == modHash &&
                seen.textHash == textHash)
                return 1;
            slot = (slot + 1) % kSeenSlots;
        }
        return 2;
    }

    int MarkKey(const char* modId, std::uint32_t keyId)
    {
        const std::uint64_t modHash = HashText(modId != nullptr ? modId : "");
        std::uint32_t slot = SlotFor(modHash, keyId, kKeySlots);
        for (int probe = 0; probe < kKeySlots; ++probe)
        {
            SeenKey& seen = g_keys[slot];
            if (seen.used == 0)
            {
                seen = SeenKey{modHash, keyId, 1};
                return 0;
            }
            if (seen.modHash == modHash && seen.keyId == keyId)
                return 1;
            slot = (slot + 1) % kKeySlots;
        }
        return 2;
    }

    const char* SideName(int side) { return side == kSideCheck ? "Check" : "Do"; }

    void Log(int level, const char* text)
    {
        if (g_engine != nullptr && g_engine->log != nullptr && text != nullptr)
            g_engine->log(level, text);
    }

    void TextForLog(const char* text, char* out, std::size_t capacity)
    {
        if (out == nullptr || capacity == 0)
            return;
        std::size_t index = 0;
        while (text != nullptr && text[index] != '\0' && index + 1 < capacity)
        {
            const char character = text[index];
            out[index] = (character == '\n' || character == '\r' || character == '\t')
                             ? ' '
                             : character;
            ++index;
        }
        out[index] = '\0';
    }

    void LogOnce(int level, int side, int reason, const char* modId, const char* text,
                 const char* format, ...)
    {
        switch (MarkSeen(side, reason, modId, text))
        {
        case 1:
            return;
        case 2:
            if (!g_seenFullWarned)
            {
                g_seenFullWarned = true;
                Log(CK2NET_TIER2_LOG_WARNING,
                    "ck2net: tier 2 refusal log is full - later refusals are not logged");
            }
            return;
        default:
            break;
        }
        char line[512];
        va_list arguments;
        va_start(arguments, format);
        const int written = std::vsnprintf(line, sizeof(line), format, arguments);
        va_end(arguments);
        if (written < 0)
            return;
        line[sizeof(line) - 1] = '\0';
        ++g_refusals;
        const std::size_t used = std::strlen(line);
        if (used + 20 < sizeof(line))
            std::snprintf(line + used, sizeof(line) - used, " [refusal #%d]", g_refusals);
        Log(level, line);
    }

    bool TextLength(const char* text, std::size_t& length)
    {
        length = 0;
        __try
        {
            length = std::strlen(text);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool AllocBlock(std::size_t size, void** out)
    {
        *out = nullptr;
        __try
        {
            *out = g_engine->alloc(size);
            return *out != nullptr;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            *out = nullptr;
            return false;
        }
    }

    void FreeBlock(void* block)
    {
        if (block == nullptr)
            return;
        __try
        {
            g_engine->free(block);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }

    void InitEmptyString(void* field)
    {
        auto* bytes = static_cast<unsigned char*>(field);
        *reinterpret_cast<std::size_t*>(bytes + 0x10) = 0;
        *reinterpret_cast<std::size_t*>(bytes + kStringCapacityOffset) = kSsoCapacity;
        bytes[0] = '\0';
    }

    bool AssignText(void* field, const char* text, std::size_t length)
    {
        __try
        {
            return g_engine->assignString(field, text, length) != nullptr;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    BuildResult BuildTriggerOwner(void* owner, const char* text, std::size_t length)
    {
        __try
        {
            g_engine->ctorTrigger(owner, -1);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return kBuildCtorFault;
        }

        *static_cast<void**>(owner) = static_cast<void*>(g_engine->triggerVtable);
        *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(owner) + kOwnerIdOffset) =
            kRawTriggerId;

        void* string = static_cast<unsigned char*>(owner) + kTextOffset;
        InitEmptyString(string);
        return AssignText(string, text, length) ? kBuildOk : kBuildTextFault;
    }

    BuildResult BuildEffectOwner(void* owner, const char* text, std::size_t length)
    {
        __try
        {
            g_engine->ctorEffect(owner, nullptr, nullptr, nullptr);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return kBuildCtorFault;
        }

        *static_cast<void**>(owner) = static_cast<void*>(g_engine->effectVtable);

        void* string = static_cast<unsigned char*>(owner) + kTextOffset;
        InitEmptyString(string);
        return AssignText(string, text, length) ? kBuildOk : kBuildTextFault;
    }

    void DestroyOwner(void* owner, void** vtable)
    {
        __try
        {
            auto slot = reinterpret_cast<void* (__cdecl*)(void*, int)>(
                vtable[kTriggerSlotDestroy]);
            if (slot != nullptr)
                slot(owner, 1);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }

    bool ParseTrigger(void* owner)
    {
        __try
        {
            auto slot = reinterpret_cast<void (__cdecl*)(void*)>(
                g_engine->triggerVtable[kTriggerSlotParse]);
            slot(owner);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool ParseEffect(void* block)
    {
        __try
        {
            auto slot = reinterpret_cast<void (__cdecl*)(void*)>(
                g_engine->effectVtable[kEffectSlotParse]);
            slot(block);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool EvaluateTrigger(void* owner, void* context, unsigned char& result)
    {
        __try
        {
            auto slot = reinterpret_cast<unsigned char (__cdecl*)(void*, void*)>(
                g_engine->triggerVtable[kTriggerSlotEvaluate]);
            result = slot(owner, context);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            result = 0;
            return false;
        }
    }

    bool ExecuteEffect(void* block, void* context)
    {
        __try
        {
            auto slot = reinterpret_cast<void (__cdecl*)(void*, void*)>(
                g_engine->effectVtable[kEffectSlotExecute]);
            slot(block, context);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool ReadChildren(void* self, Children& children)
    {
        children.begin = nullptr;
        children.end = nullptr;
        __try
        {
            auto* bytes = static_cast<unsigned char*>(self);
            children.begin = *reinterpret_cast<void***>(bytes + kChildVectorOffset);
            children.end = *reinterpret_cast<void***>(bytes + kChildEndOffset);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            children.begin = nullptr;
            children.end = nullptr;
            return false;
        }
    }

    bool ReadChildId(void* child, std::uint32_t& id)
    {
        id = 0;
        __try
        {
            id = *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(child) +
                                                   kOwnerIdOffset);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    // The effect factory stamps 0x363f on a child it could not resolve, so a text with one
    // typo runs none of it.
    bool HasUnknownEffect(void* clause, int depth)
    {
        if (clause == nullptr || depth > kMaxChildDepth)
            return true;

        Children children;
        if (!ReadChildren(clause, children))
            return true;
        if (children.begin == nullptr || children.end <= children.begin)
            return false;

        for (void** child = children.begin; child < children.end; ++child)
        {
            // A null child is a broken tree: refuse rather than run the rest.
            if (*child == nullptr)
                return true;
            std::uint32_t id = 0;
            if (!ReadChildId(*child, id))
                return true;
            if (id == kUnknownEffectId)
                return true;
            if (HasUnknownEffect(*child, depth + 1))
                return true;
        }
        return false;
    }

    bool KeyName(std::uint32_t id, char* out, std::size_t capacity)
    {
        if (out == nullptr || capacity == 0 || g_engine == nullptr ||
            g_engine->keyName == nullptr)
            return false;
        out[0] = '\0';
        int written = -1;
        __try
        {
            written = g_engine->keyName(id, out, capacity);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            written = -1;
        }
        if (written < 0)
        {
            out[0] = '\0';
            return false;
        }
        out[capacity - 1] = '\0';
        return true;
    }

    void ReportKey(const char* modId, std::uint32_t id)
    {
        if (g_engine == nullptr || g_engine->log == nullptr)
            return;
        switch (MarkKey(modId, id))
        {
        case 1:
            return;
        case 2:
            if (!g_keysFullWarned)
            {
                g_keysFullWarned = true;
                Log(CK2NET_TIER2_LOG_WARNING,
                    "ck2net: tier 2 key telemetry is full - later keys are not logged");
            }
            return;
        default:
            break;
        }

        char name[96];
        const bool named = KeyName(id, name, sizeof(name));
        char line[320];
        std::snprintf(line, sizeof(line),
                      "ck2net: tier 2 mod=%s names key %s%s (id %u) - key #%d",
                      modId != nullptr && modId[0] != '\0' ? modId : "?", named ? name : "?",
                      named ? "" : " (unnamed in the engine's name array)",
                      static_cast<unsigned>(id), ++g_keysNamed);
        Log(CK2NET_TIER2_LOG_INFO, line);
    }

    constexpr int kMaxChildrenPerClause = 512;

    void CollectKeys(void* clause, int depth, const char* modId)
    {
        if (clause == nullptr || depth > kMaxChildDepth)
            return;
        Children children;
        if (!ReadChildren(clause, children))
            return;
        if (children.begin == nullptr || children.end <= children.begin)
            return;

        int visited = 0;
        for (void** child = children.begin;
             child < children.end && visited < kMaxChildrenPerClause; ++child, ++visited)
        {
            if (*child == nullptr)
                continue;
            std::uint32_t id = 0;
            if (!ReadChildId(*child, id))
                continue;
            ReportKey(modId, id);
            CollectKeys(*child, depth + 1, modId);
        }
    }

    bool CloneContext(void* destination, const void* source)
    {
        __try
        {
            g_engine->cloneContext(destination, source, 1);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool SetContextCharacter(void* context, void* character)
    {
        __try
        {
            g_engine->setCharacter(context, character);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool ReadContextCharacter(void* context, void*& character)
    {
        character = nullptr;
        __try
        {
            character = *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + 0x48);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    void DestroyContext(void* context)
    {
        if (context == nullptr)
            return;
        __try
        {
            g_engine->destroyContext(context);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
        FreeBlock(context);
    }

    bool SeedContextState(void* context)
    {
        __try
        {
            auto* bytes = static_cast<unsigned char*>(context);
            bytes[kContextLinkResultOffset] = 1;
            bytes[kContextAbortOffset] = 0;
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    void* CreateContext(void* source, void* character, int side, const char* modId,
                        const char* text, const char* subject)
    {
        void* context = nullptr;
        if (!AllocBlock(kContextSize, &context))
        {
            LogOnce(CK2NET_TIER2_LOG_ERROR, side, kFailNoMemory, modId, text,
                    "%s(\"%s\"): no memory for the evaluation context - the empty answer "
                    "stands",
                    SideName(side), subject);
            return nullptr;
        }

        std::memset(context, 0, kContextSize);
        *static_cast<void**>(context) = static_cast<void*>(g_engine->contextVtable);

        if (!CloneContext(context, source))
        {
            LogOnce(CK2NET_TIER2_LOG_ERROR, side, kFailCloneFault, modId, text,
                    "%s(\"%s\"): cloning the caller's context faulted - the empty answer "
                    "stands",
                    SideName(side), subject);
            DestroyContext(context);
            return nullptr;
        }

        if (!SeedContextState(context))
        {
            LogOnce(CK2NET_TIER2_LOG_ERROR, side, kFailSeedFault, modId, text,
                    "%s(\"%s\"): the evaluation context could not be seeded - the empty "
                    "answer stands",
                    SideName(side), subject);
            DestroyContext(context);
            return nullptr;
        }

        void* current = nullptr;
        if (!ReadContextCharacter(context, current))
        {
            LogOnce(CK2NET_TIER2_LOG_ERROR, side, kFailReadContextFault, modId, text,
                    "%s(\"%s\"): reading the cloned context faulted - the empty answer "
                    "stands",
                    SideName(side), subject);
            DestroyContext(context);
            return nullptr;
        }

        if (current != character && !SetContextCharacter(context, character))
        {
            LogOnce(CK2NET_TIER2_LOG_ERROR, side, kFailSetCharacterFault, modId, text,
                    "%s(\"%s\"): moving the context to the character faulted - the empty "
                    "answer stands",
                    SideName(side), subject);
            DestroyContext(context);
            return nullptr;
        }

        return context;
    }

    bool PrepareOwner(std::size_t size, void** out)
    {
        *out = nullptr;
        if (!AllocBlock(size, out))
            return false;
        std::memset(*out, 0, size);
        return true;
    }

    bool BuildNameString(void* field, const char* name, std::size_t length)
    {
        InitEmptyString(field);
        return AssignText(field, name, length);
    }

    void DestroyNameString(void* field)
    {
        if (field == nullptr)
            return;
        __try
        {
            auto* bytes = static_cast<unsigned char*>(field);
            const std::size_t capacity = *reinterpret_cast<std::size_t*>(bytes + 0x18);
            if (capacity > kSsoCapacity)
            {
                void* data = *reinterpret_cast<void**>(bytes);
                FreeBlock(data);
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }

    // A key with a native arm is resolved by the arm, so the named path declines it.
    bool NativeArmName(const char* name, std::size_t length)
    {
        int low = 0;
        int high = ck2net::keys::kArmNameCount - 1;
        while (low <= high)
        {
            const int middle = low + (high - low) / 2;
            const char* candidate = ck2net::keys::kArmNames[middle];
            const std::size_t candidateLength = std::strlen(candidate);
            const std::size_t common = length < candidateLength ? length : candidateLength;
            int order = std::memcmp(name, candidate, common);
            if (order == 0)
                order = length < candidateLength ? -1 : (length > candidateLength ? 1 : 0);
            if (order == 0)
                return true;
            if (order < 0)
                high = middle - 1;
            else
                low = middle + 1;
        }
        return false;
    }

    bool TraitClaimsName(void* keyString)
    {
        if (g_engine->traitRegistryCell == nullptr || g_engine->traitFind == nullptr)
            return false;
        void* record = nullptr;
        __try
        {
            void* registry = *g_engine->traitRegistryCell;
            if (registry == nullptr)
                return false;
            record = g_engine->traitFind(registry, keyString);
            if (record == nullptr)
                return false;
            auto found = reinterpret_cast<unsigned char (__cdecl*)(void*)>(
                (*static_cast<void***>(record))[0xE8 / sizeof(void*)]);
            return found(record) != 0;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool TechnologyClaimsName(const char* name)
    {
        if (g_engine->technologyCount == nullptr || g_engine->technologyAt == nullptr ||
            g_engine->nameEquals == nullptr)
            return false;
        __try
        {
            const unsigned int count = g_engine->technologyCount();
            for (unsigned int index = 0; index < count; ++index)
            {
                void* record = g_engine->technologyAt(index);
                if (record == nullptr)
                    return false;
                if (g_engine->nameEquals(static_cast<unsigned char*>(record) + 0x450, name) != 0)
                    return true;
            }
            return false;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    // Unproven precedence answers false, so the caller parses: the parser is always correct.
    bool PrecedenceReachesScripted(const char* name, std::size_t length, void* keyString,
                                   int side)
    {
        if (NativeArmName(name, length))
            return false;
        if (TraitClaimsName(keyString))
            return false;
        if (side == kSideCheck && TechnologyClaimsName(name))
            return false;
        return true;
    }

    bool NamedPathReady(int side)
    {
        if (g_engine == nullptr || g_engine_version < 2)
            return false;
        if (g_engine->traitRegistryCell == nullptr || g_engine->traitFind == nullptr)
            return false;
        if (side == kSideCheck)
        {
            return g_engine->scriptedTriggerTable != nullptr &&
                   g_engine->scriptedTriggerByName != nullptr &&
                   g_engine->scriptedTriggerVtable != nullptr &&
                   g_engine->technologyCount != nullptr &&
                   g_engine->technologyAt != nullptr && g_engine->nameEquals != nullptr;
        }
        return g_engine->scriptedEffectTable != nullptr &&
               g_engine->scriptedEffectByName != nullptr &&
               g_engine->scriptedEffectVtable != nullptr;
    }

    bool IsBareName(const char* text, std::size_t length)
    {
        if (length == 0 || length > 128)
            return false;
        bool letter = false;
        for (std::size_t index = 0; index < length; ++index)
        {
            const char character = text[index];
            if ((character >= 'a' && character <= 'z') ||
                (character >= 'A' && character <= 'Z'))
            {
                letter = true;
                continue;
            }
            if ((character >= '0' && character <= '9') || character == '_')
                continue;
            return false;
        }
        return letter;
    }

    void* ResolveScriptedTrigger(const char* name, std::size_t length, int& fault)
    {
        fault = 0;
        if (!NamedPathReady(kSideCheck))
            return nullptr;

        alignas(16) unsigned char key[0x20];
        if (!BuildNameString(key, name, length))
        {
            fault = kFailScriptedLookupFault;
            return nullptr;
        }

        if (!PrecedenceReachesScripted(name, length, key, kSideCheck))
        {
            DestroyNameString(key);
            return nullptr;
        }

        void* definition = nullptr;
        __try
        {
            void* table = g_engine->scriptedTriggerTable();
            if (table != nullptr)
                definition = g_engine->scriptedTriggerByName(table, key);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            definition = nullptr;
            fault = kFailScriptedLookupFault;
        }
        DestroyNameString(key);
        if (definition == nullptr || fault != 0)
            return nullptr;

        void* vtable = nullptr;
        __try
        {
            vtable = *static_cast<void**>(definition);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            fault = kFailScriptedLookupFault;
            return nullptr;
        }
        return vtable == static_cast<void*>(g_engine->scriptedTriggerVtable) ? definition
                                                                            : nullptr;
    }

    // The effect lookup consumes the key, so a normal return must not free it again.
    void* ResolveScriptedEffect(const char* name, std::size_t length, int& fault)
    {
        fault = 0;
        if (!NamedPathReady(kSideDo))
            return nullptr;

        alignas(16) unsigned char key[0x20];
        if (!BuildNameString(key, name, length))
        {
            fault = kFailScriptedLookupFault;
            return nullptr;
        }

        if (!PrecedenceReachesScripted(name, length, key, kSideDo))
        {
            DestroyNameString(key);
            return nullptr;
        }

        void* definition = nullptr;
        bool consumed = false;
        __try
        {
            void* table = g_engine->scriptedEffectTable();
            if (table != nullptr)
            {
                definition = g_engine->scriptedEffectByName(table, key);
                consumed = true;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            definition = nullptr;
            fault = kFailScriptedLookupFault;
        }
        if (!consumed)
            DestroyNameString(key);
        if (definition == nullptr || fault != 0)
            return nullptr;

        void* vtable = nullptr;
        __try
        {
            vtable = *static_cast<void**>(definition);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            fault = kFailScriptedLookupFault;
            return nullptr;
        }
        return vtable == static_cast<void*>(g_engine->scriptedEffectVtable) ? definition
                                                                           : nullptr;
    }

    bool EvaluateScriptedTrigger(void* definition, void* context, unsigned char& result)
    {
        result = 0;
        __try
        {
            auto slot = reinterpret_cast<unsigned char (__cdecl*)(void*, void*)>(
                g_engine->scriptedTriggerVtable[kDefinitionSlotEvaluate]);
            if (slot == nullptr)
                return false;
            result = slot(definition, context);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            result = 0;
            return false;
        }
    }

    bool ExecuteScriptedEffect(void* definition, void* context)
    {
        __try
        {
            auto slot = reinterpret_cast<void (__cdecl*)(void*, void*)>(
                g_engine->scriptedEffectVtable[kDefinitionSlotExecute]);
            if (slot == nullptr)
                return false;
            slot(definition, context);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool SlotsAgree(const Ck2NetTier2Engine* engine, int version)
    {
        __try
        {
            const bool triggerText =
                engine->triggerVtable[kTriggerSlotDestroy] != nullptr &&
                engine->triggerVtable[kTriggerSlotEvaluate] != nullptr &&
                engine->triggerVtable[kTriggerSlotParse] ==
                    reinterpret_cast<void*>(engine->parseTrigger);
            const bool effectText =
                engine->effectVtable[kEffectSlotDestroy] != nullptr &&
                engine->effectVtable[kEffectSlotParse] ==
                    reinterpret_cast<void*>(engine->parseEffect) &&
                engine->effectVtable[kEffectSlotExecute] != nullptr;
            if (version < 2)
                return triggerText && effectText;
            const bool triggerStored =
                engine->scriptedTriggerVtable == nullptr ||
                (engine->evaluateStoredTrigger != nullptr &&
                 engine->scriptedTriggerVtable[kDefinitionSlotEvaluate] ==
                     reinterpret_cast<void*>(engine->evaluateStoredTrigger));
            const bool effectStored =
                engine->scriptedEffectVtable == nullptr ||
                (engine->executeStoredEffect != nullptr &&
                 engine->scriptedEffectVtable[kDefinitionSlotExecute] ==
                     reinterpret_cast<void*>(engine->executeStoredEffect));
            return triggerText && effectText && triggerStored && effectStored;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

}  // namespace ck2nettier2_detail
