#include "ck2net_internal.h"

namespace ck2net_internal {

namespace {

constexpr std::size_t kPointerBlockAllocSize = 0x60;

void BlockRefuse(const char* modId, const char* kind, const char* name, const char* field,
                 const char* what) {
    Log(2, "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: field '%s' %s",
        modId != nullptr && modId[0] != '\0' ? modId : "?",
        kind != nullptr && kind[0] != '\0' ? kind : "?",
        name != nullptr && name[0] != '\0' ? name : "?",
        field != nullptr && field[0] != '\0' ? field : "?", what);
}

void DestroyClauseChildren(unsigned char* container) {
    auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
    auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
    if (begin != nullptr && end != nullptr && end >= begin) {
        for (auto** child = begin; child < end; ++child) {
            if (*child == nullptr) continue;
            void** vtable = *reinterpret_cast<void***>(*child);
            if (vtable == nullptr || vtable[0] == nullptr) continue;
            reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(*child, 1);
        }
    }
    if (begin != nullptr)
        *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8) = begin;
}

const ck2net::Ck2NetFieldDesc* FindDescriptorField(const ck2net::Ck2NetKindDesc& kind,
                                                   const char* field) {
    if (field == nullptr) return nullptr;
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, field) == 0) return &kind.fields[index];
    }
    return nullptr;
}

}  // namespace

void ContentClearScoreBlock(unsigned char* block) {
    auto* trigger = block + kEventModifierTriggerOffset;
    auto** triggerBegin = *reinterpret_cast<void***>(trigger + kBlockChildrenOffset);
    auto** triggerEnd = *reinterpret_cast<void***>(trigger + kBlockChildrenOffset + 8);
    if (triggerBegin != nullptr && triggerEnd != nullptr && triggerEnd >= triggerBegin) {
        for (auto** child = triggerBegin; child < triggerEnd; ++child) {
            if (!TakeOwnedScoreBaseTrigger(*child)) continue;
            void** vtable = *reinterpret_cast<void***>(*child);
            if (vtable != nullptr && vtable[0] != nullptr)
                reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(*child, 1);
        }
    }
    if (triggerBegin != nullptr)
        *reinterpret_cast<void***>(trigger + kBlockChildrenOffset + 8) = triggerBegin;
    auto** begin = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset);
    auto** end = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset + 8);
    if (begin != nullptr && end != nullptr && end >= begin) {
        for (auto** entry = begin; entry < end; ++entry) {
            if (!TakeOwnedScoreEntry(*entry)) continue;
            auto* entryBytes = static_cast<unsigned char*>(*entry);
            DestroyClauseChildren(entryBytes);
            void** vtable = *reinterpret_cast<void***>(*entry);
            if (vtable != nullptr && vtable[0] != nullptr)
                reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(*entry, 1);
        }
    }
    if (begin != nullptr)
        *reinterpret_cast<void***>(block + kEventModifierEntriesOffset + 8) = begin;
}

bool ContentInstallPointerTrigger(unsigned char* object, const char* modId, const char* kind,
                                 const char* name, const char* field, std::size_t offset,
                                 void* body, void* state, bool replace) {
    if (body == nullptr || state == nullptr) {
        BlockRefuse(modId, kind, name, field, "needs a managed body and its state");
        return false;
    }
    if (g_clause == nullptr || g_pushBack == nullptr) {
        BlockRefuse(modId, kind, name, field,
                    "cannot build a clause (the clause class or push_back did not resolve)");
        return false;
    }
    void* existing = nullptr;
    std::memcpy(&existing, object + offset, sizeof(existing));
    unsigned char* container = static_cast<unsigned char*>(existing);
    bool created = false;
    bool reused = false;
    void* triggerVtable = ContentResolveId(kIdEventPreTriggerVtable);
    if (container == nullptr) {
        auto allocate = g_decisionAlloc;
        auto freeBlock = g_decisionFree;
        auto ctorRaw = ContentResolveId(kIdEventTimeEntryCtor);
        if (allocate == nullptr || ctorRaw == nullptr || triggerVtable == nullptr) {
            BlockRefuse(modId, kind, name, field,
                        "cannot create the 0x60 trigger block (allocator, ctor or vtable did not "
                        "resolve)");
            return false;
        }
        void* memory = allocate(kPointerBlockAllocSize);
        if (memory == nullptr) {
            BlockRefuse(modId, kind, name, field, "has no memory for the 0x60 trigger block");
            return false;
        }
        std::memset(memory, 0, kPointerBlockAllocSize);
        auto ctor = reinterpret_cast<void*(__cdecl*)(void*, int)>(ctorRaw);
        void* built = ctor(memory, -1);
        if (built == nullptr) {
            if (freeBlock != nullptr) freeBlock(memory);
            BlockRefuse(modId, kind, name, field, "the trigger block ctor produced nothing");
            return false;
        }
        *reinterpret_cast<void**>(memory) = triggerVtable;
        container = static_cast<unsigned char*>(memory);
        created = true;
    } else {
        std::uint32_t stamp = 0;
        std::memcpy(&stamp, container + 0x08, sizeof(stamp));
        if (stamp != 0x18eu) {
            BlockRefuse(modId, kind, name, field,
                        "the pointer trigger block has no 0x18e class word - bad clause target");
            return false;
        }
        void* actual = *reinterpret_cast<void**>(container);
        if (triggerVtable != nullptr && actual != triggerVtable) {
            BlockRefuse(modId, kind, name, field,
                        "the pointer trigger block has a foreign vtable - bad clause target");
            return false;
        }
        reused = true;
    }

    unsigned char token[ck2net::kTokenRecordSize] = {};
    const std::int32_t unknownKind = ck2net::kUnknownWordKind;
    std::memcpy(token, &unknownKind, sizeof(unknownKind));
    std::snprintf(reinterpret_cast<char*>(token) + sizeof(unknownKind),
                  ck2net::kTokenRecordSize - sizeof(unknownKind), "%s", name);
    void* clause = MakeNamedClause(modId, name, CK2NET_CLAUSE_TRIGGER, body, state, token);
    if (clause == nullptr) {
        if (created && g_decisionFree != nullptr) g_decisionFree(container);
        BlockRefuse(modId, kind, name, field, "could not be built as a managed clause");
        return false;
    }
    if (reused && replace) DestroyClauseChildren(container);
    void* child = clause;
    g_pushBack(container + kBlockChildrenOffset, &child);
    if (!VectorHas(container + kBlockChildrenOffset, clause)) {
        DestroyDecisionClause(clause);
        if (created && g_decisionFree != nullptr) g_decisionFree(container);
        BlockRefuse(modId, kind, name, field,
                    "was not appended to its trigger block - bad clause target");
        return false;
    }
    if (created) std::memcpy(object + offset, &container, sizeof(container));
    Log(0, "%s '%s' (mod '%s'): %s trigger clause installed in the pointer block at +0x%zx (%s)",
        kind != nullptr ? kind : "?", name, modId, field, offset,
        created ? "block created" : "existing block reused");
    return true;
}

namespace {

bool InstallContentWeightedBlock(unsigned char* object, const char* modId, const char* kind,
                                 const char* name, const char* field, std::size_t offset,
                                 int factor, float factorFloat, bool factorIsFloat, void* body,
                                 void* state, const EventTimeModifierSpec* specs, int count) {
    if (g_eventTimeEntryCtor == nullptr || g_eventTimeEntryVtable == nullptr ||
        g_pushBack == nullptr) {
        BlockRefuse(modId, kind, name, field,
                    "cannot build the weighted block (the modifier entry class did not resolve)");
        return false;
    }
    auto* block = object + offset;
    ContentClearScoreBlock(block);
    const float value = factorIsFloat ? factorFloat : static_cast<float>(factor);
    if (!SetScoreBlock(block, name, field, modId, value, body, state, specs, count,
                       factorIsFloat)) {
        return false;
    }
    if (factorIsFloat) {
        Log(0, "%s '%s' (mod '%s'): %s weighted block installed at +0x%zx (float factor %g, %zu "
               "modifier(s))",
            kind != nullptr ? kind : "?", name, modId, field, offset,
            static_cast<double>(factorFloat), static_cast<std::size_t>(count));
    } else {
        Log(0, "%s '%s' (mod '%s'): %s weighted block installed at +0x%zx (int factor %d, %zu "
               "modifier(s))",
            kind != nullptr ? kind : "?", name, modId, field, offset, factor,
            static_cast<std::size_t>(count));
    }
    return true;
}

unsigned char RecordContentWeightedBlock(const char* kind, const char* modId, const char* name,
                                         const char* field, int factor, float factorFloat,
                                         bool factorIsFloat, void* body, void* state,
                                         const EventTimeModifierSpec* specs, int count) {
    if (kind == nullptr || kind[0] == '\0' || modId == nullptr || modId[0] == '\0' ||
        name == nullptr || name[0] == '\0' || field == nullptr || field[0] == '\0') {
        Log(2, "a weighted-block install is missing its kind, mod, definition or field - refused");
        return 0;
    }
    const ck2net::Ck2NetKindDesc* descriptor = ContentKindDesc(kind);
    if (descriptor == nullptr) {
        BlockRefuse(modId, kind, name, field, "names a kind that is not in this build");
        return 0;
    }
    const ck2net::Ck2NetFieldDesc* row = FindDescriptorField(*descriptor, field);
    if (row == nullptr || row->type != ck2net::Ck2NetValueType::WeightedBlock) {
        BlockRefuse(modId, kind, name, field,
                    "is not a weighted-block field of the kind's descriptor");
        return 0;
    }
    if ((body == nullptr) != (state == nullptr)) {
        BlockRefuse(modId, kind, name, field, "needs both a body and its state");
        return 0;
    }
    if (count < 0 || (count > 0 && specs == nullptr)) {
        BlockRefuse(modId, kind, name, field, "has no modifier entry array");
        return 0;
    }
    for (int index = 0; index < count; ++index) {
        if ((specs[index].body == nullptr) != (specs[index].state == nullptr)) {
            BlockRefuse(modId, kind, name, field,
                        "has a modifier entry with a body but no state");
            return 0;
        }
    }
    for (const PendingContentWeightedBlock& pending : g_pendingContentWeightedBlocks) {
        if (pending.kind == kind && pending.modId == modId && pending.name == name &&
            pending.field == field) {
            BlockRefuse(modId, kind, name, field, "is already declared by this build");
            return 0;
        }
    }
    PendingContentWeightedBlock pending;
    pending.kind = kind;
    pending.modId = modId;
    pending.name = name;
    pending.field = field;
    pending.factor = factor;
    pending.factorFloat = factorFloat;
    pending.factorIsFloat = factorIsFloat;
    pending.body = body;
    pending.state = state;
    pending.specs.reserve(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index) pending.specs.push_back(specs[index]);
    g_pendingContentWeightedBlocks.push_back(std::move(pending));
    Log(0, "weighted block recorded: mod '%s' kind '%s' definition '%s' field '%s'", modId, kind,
        name, field);
    return 1;
}

}  // namespace

bool ContentSetWeightedBlock(unsigned char* object, const char* modId, const char* kind,
                             const char* name, const char* field, std::size_t offset, int factor,
                             void* body, void* state, const EventTimeModifierSpec* specs,
                             int count) {
    return InstallContentWeightedBlock(object, modId, kind, name, field, offset, factor, 1.0f,
                                        false, body, state, specs, count);
}

bool ContentSetWeightedBlockFloat(unsigned char* object, const char* modId, const char* kind,
                                  const char* name, const char* field, std::size_t offset,
                                  float factor, void* body, void* state,
                                  const EventTimeModifierSpec* specs, int count) {
    return InstallContentWeightedBlock(object, modId, kind, name, field, offset, 1, factor, true,
                                        body, state, specs, count);
}

unsigned char __cdecl TableSetContentWeightedBlock(const char* kind, const char* modId,
                                                   const char* name, const char* field, int factor,
                                                   void* body, void* state,
                                                   const EventTimeModifierSpec* specs, int count) {
    return RecordContentWeightedBlock(kind, modId, name, field, factor, 1.0f, false, body, state,
                                       specs, count);
}

unsigned char __cdecl TableSetContentWeightedBlockFloat(const char* kind, const char* modId,
                                                        const char* name, const char* field,
                                                        float factor, void* body, void* state,
                                                        const EventTimeModifierSpec* specs,
                                                        int count) {
    return RecordContentWeightedBlock(kind, modId, name, field, 1, factor, true, body, state,
                                       specs, count);
}

void ApplyPendingContentWeightedBlocks() {
    for (const PendingContentWeightedBlock& pending : g_pendingContentWeightedBlocks) {
        const ck2net::Ck2NetKindDesc* descriptor = ContentKindDesc(pending.kind.c_str());
        if (descriptor == nullptr) {
            BlockRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                        pending.field.c_str(), "names a kind that is not in this build");
            continue;
        }
        const ck2net::Ck2NetFieldDesc* row = FindDescriptorField(*descriptor, pending.field.c_str());
        if (row == nullptr || row->type != ck2net::Ck2NetValueType::WeightedBlock) {
            BlockRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                        pending.field.c_str(),
                        "is not a weighted-block field of the kind's descriptor");
            continue;
        }
        if (!ContentDeclarationAccepted(pending.kind.c_str(), pending.modId.c_str(),
                                        pending.name.c_str())) {
            Log(1, "%s '%s' (mod '%s'): field '%s' weighted block not applied because its "
                   "declaration was refused",
                pending.kind.c_str(), pending.name.c_str(), pending.modId.c_str(),
                pending.field.c_str());
            continue;
        }
        void* registry = ContentResolveRegistry(*descriptor);
        if (registry == nullptr) {
            BlockRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                        pending.field.c_str(), "cannot resolve the kind's registry in this process");
            continue;
        }
        void* object = ContentFindName(*descriptor, registry, pending.name.c_str());
        if (object == nullptr) {
            BlockRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                        pending.field.c_str(), "target definition is not in the registry");
            continue;
        }
        const EventTimeModifierSpec* specs =
            pending.specs.empty() ? nullptr : pending.specs.data();
        const bool installed =
            pending.factorIsFloat
                ? ContentSetWeightedBlockFloat(
                      static_cast<unsigned char*>(object), pending.modId.c_str(),
                      pending.kind.c_str(), pending.name.c_str(), pending.field.c_str(),
                      row->offset, pending.factorFloat, pending.body, pending.state, specs,
                      static_cast<int>(pending.specs.size()))
                : ContentSetWeightedBlock(
                      static_cast<unsigned char*>(object), pending.modId.c_str(),
                      pending.kind.c_str(), pending.name.c_str(), pending.field.c_str(),
                      row->offset, pending.factor, pending.body, pending.state, specs,
                      static_cast<int>(pending.specs.size()));
        if (installed) {
            g_contentWeightedBlocksApplied += 1;
        }
    }
}

bool ContentInstallEmbeddedTrigger(unsigned char* container, const char* modId, const char* kind,
                                   const char* name, const char* field, void* body, void* state,
                                   bool replace) {
    if (container == nullptr || body == nullptr || state == nullptr) {
        BlockRefuse(modId, kind, name, field, "needs a managed body and its state");
        return false;
    }
    if (g_pushBack == nullptr) {
        BlockRefuse(modId, kind, name, field,
                    "cannot build a clause (the children push_back did not resolve)");
        return false;
    }
    std::uint32_t stamp = 0;
    std::memcpy(&stamp, container + 0x08, sizeof(stamp));
    if (stamp != 0x18eu) {
        BlockRefuse(modId, kind, name, field,
                    "the trigger block has no 0x18e class word - bad clause target");
        return false;
    }
#if defined(CK2NET_TEST_SEAMS)
    const bool skipVtable = g_contentRegistryOverride != nullptr;
#else
    const bool skipVtable = false;
#endif
    void* expected = ContentResolveId(kIdEventPreTriggerVtable);
    void* actual = *reinterpret_cast<void**>(container);
    if (!skipVtable && expected != nullptr && actual != expected) {
        BlockRefuse(modId, kind, name, field,
                    "the trigger block has a foreign vtable - bad clause target");
        return false;
    }
    if (replace) DestroyClauseChildren(container);
    unsigned char token[ck2net::kTokenRecordSize] = {};
    const std::int32_t unknownKind = ck2net::kUnknownWordKind;
    std::memcpy(token, &unknownKind, sizeof(unknownKind));
    std::snprintf(reinterpret_cast<char*>(token) + sizeof(unknownKind),
                  ck2net::kTokenRecordSize - sizeof(unknownKind), "%s", name);
    void* clause = MakeNamedClause(modId, name, CK2NET_CLAUSE_TRIGGER, body, state, token);
    if (clause == nullptr) {
        BlockRefuse(modId, kind, name, field, "could not be built as a managed clause");
        return false;
    }
    void* child = clause;
    g_pushBack(container + kBlockChildrenOffset, &child);
    if (!VectorHas(container + kBlockChildrenOffset, clause)) {
        DestroyDecisionClause(clause);
        BlockRefuse(modId, kind, name, field,
                    "was not appended to its trigger block - bad clause target");
        return false;
    }
    return true;
}

// council_voting trigger map (0x1404078E0#L65-L119): the block key is interned
// (FUN_140C37D50) and stored with an inline 0x60 trigger in one 0x70 wrapper (vtable
// 0x1410292C8, key token at +0x08, trigger at +0x10 vtable 0x140FF2D40). The key default
// (token 0x2D9F) lives at object+0x50; every other key joins the pointer vector at +0x38.
bool InstallCouncilVotingTrigger(unsigned char* object, const char* modId, const char* name,
                                 const char* key, void* body, void* state, bool replace) {
    if (object == nullptr || key == nullptr || key[0] == '\0') {
        BlockRefuse(modId, "council_voting", name, "triggers", "has no trigger key");
        return false;
    }
    if (body == nullptr || state == nullptr) {
        BlockRefuse(modId, "council_voting", name, "triggers", "needs a managed body and its state");
        return false;
    }
    if (g_clause == nullptr || g_pushBack == nullptr) {
        BlockRefuse(modId, "council_voting", name, "triggers",
                    "cannot build a trigger clause (the clause class or push_back did not resolve)");
        return false;
    }
    auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(ContentResolveId(kIdTokenId));
    auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
        ContentResolveId(kIdContentStringAssign));
    auto allocate = reinterpret_cast<void*(__cdecl*)(std::size_t)>(
        ContentResolveId(kIdContentOperatorNew));
    auto push = reinterpret_cast<void(__cdecl*)(void*, void*)>(ContentResolveId(kIdPushBack));
    if (intern == nullptr || assign == nullptr || allocate == nullptr || push == nullptr) {
        BlockRefuse(modId, "council_voting", name, "triggers",
                    "the trigger-map adapter (interner, allocator or push) is not resolved");
        return false;
    }
    alignas(16) unsigned char keyText[0x20] = {};
    *reinterpret_cast<std::size_t*>(keyText + 0x18) = 15;
    assign(keyText, key, std::strlen(key));
    const std::uint32_t token = intern(keyText);
    const bool isDefault = token == 0x2d9fu || std::strcmp(key, "default") == 0;

    unsigned char* wrapper = nullptr;
    if (isDefault) {
        std::memcpy(&wrapper, object + 0x50, sizeof(wrapper));
    } else {
        unsigned char* begin = nullptr;
        unsigned char* end = nullptr;
        std::memcpy(&begin, object + 0x38, sizeof(begin));
        std::memcpy(&end, object + 0x40, sizeof(end));
        for (unsigned char* cursor = begin; cursor != nullptr && cursor + 8 <= end; cursor += 8) {
            unsigned char* candidate = nullptr;
            std::memcpy(&candidate, cursor, sizeof(candidate));
            if (candidate == nullptr) continue;
            std::uint32_t existing = 0;
            std::memcpy(&existing, candidate + 0x08, sizeof(existing));
            if (existing == token) {
                wrapper = candidate;
                break;
            }
        }
    }
    if (wrapper == nullptr) {
        wrapper = static_cast<unsigned char*>(allocate(0x70));
        if (wrapper == nullptr) {
            BlockRefuse(modId, "council_voting", name, "triggers",
                        "has no memory for the 0x70 trigger wrapper");
            return false;
        }
        std::memset(wrapper, 0, 0x70);
        void* vtable = ContentResolveRva(0x10292c8u);
        if (vtable != nullptr) std::memcpy(wrapper, &vtable, sizeof(vtable));
        std::memcpy(wrapper + 0x08, &token, sizeof(token));
        auto triggerCtor = reinterpret_cast<void*(__cdecl*)(void*, int)>(
            ContentResolveId(kIdTier2TriggerCtor));
        if (triggerCtor != nullptr) triggerCtor(wrapper + 0x10, -1);
        void* triggerVtable = ContentResolveId(kIdEventPreTriggerVtable);
        if (triggerVtable != nullptr)
            std::memcpy(wrapper + 0x10, &triggerVtable, sizeof(triggerVtable));
        if (isDefault) {
            void* stored = wrapper;
            std::memcpy(object + 0x50, &stored, sizeof(stored));
        } else {
            void* element = wrapper;
            push(object + 0x38, &element);
        }
    }
    if (!ContentInstallEmbeddedTrigger(wrapper + 0x10, modId, "council_voting", name, "triggers",
                                       body, state, replace)) {
        return false;
    }
    Log(0, "council_voting '%s' (mod '%s'): trigger '%s' installed (%s)", name, modId, key,
        isDefault ? "default at +0x50" : "vector at +0x38");
    return true;
}

}  // namespace ck2net_internal
