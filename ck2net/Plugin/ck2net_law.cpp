#include "ck2net_internal.h"

namespace ck2net_internal {

namespace {

// The MSVC std::string layout the engine objects carry: size at +0x10, capacity at +0x18,
// inline buffer below 16 bytes or a heap pointer otherwise.
std::string ReadObjectName(const void* object, std::size_t offset) {
    std::string text;
    if (object == nullptr) return text;
    const auto* bytes = static_cast<const unsigned char*>(object) + offset;
    std::size_t size = 0;
    std::size_t capacity = 0;
    std::memcpy(&size, bytes + 0x10, sizeof(size));
    std::memcpy(&capacity, bytes + 0x18, sizeof(capacity));
    if (size > 4096) return text;
    if (capacity < 16) {
        if (size > 15) return text;
        text.assign(reinterpret_cast<const char*>(bytes), size);
        return text;
    }
    const char* heap = nullptr;
    std::memcpy(&heap, bytes, sizeof(heap));
    if (heap != nullptr && size > 0) text.assign(heap, size);
    return text;
}

struct LawCacheSlot {
    const char* name;
    std::size_t managerOffset;
};

constexpr LawCacheSlot kLawCacheSlots[] = {
    {"agnatic_succession", 0x2c0},
    {"cognatic_succession", 0x2c8},
    {"true_cognatic_succession", 0x2d0},
    {"enatic_succession", 0x2d8},
    {"enatic_cognatic_succession", 0x2e0},
    {"succ_seniority", 0x2e8},
    {"succ_primogeniture", 0x2f0},
    {"succ_ultimogeniture", 0x2f8},
    {"succ_nomad_succession", 0x300},
    {"imperial_administration", 0x308},
    {"build_hospital", 0x310},
    {"request_sponsored_baptism", 0x318},
};

void PushOnce(void* vector, void* object, const ck2net::Ck2NetKindDesc& kind) {
    if (vector == nullptr || object == nullptr || VectorHas(vector, object)) return;
    PushBackFn push = g_pushBack;
    if (push == nullptr) push = reinterpret_cast<PushBackFn>(ContentResolveId(kind.insert.push));
    if (push != nullptr) {
        void* value = object;
        push(vector, &value);
    }
}

}  // namespace

bool ContentLinkParent(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object,
                       const char* parentName) {
    if (registry == nullptr || object == nullptr) return false;
    if (std::strcmp(kind.kind, "culture") == 0 || std::strcmp(kind.kind, "religion") == 0)
        return ContentLinkParentCulture(kind, registry, object, parentName);
    if (std::strcmp(kind.kind, "law") != 0) return false;
    auto* manager = static_cast<unsigned char*>(registry) - kind.registry.add;
    if (parentName != nullptr && parentName[0] != '\0') {
        auto attach = reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(
            ContentResolveId(kind.parent.createId));
        auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
            ContentResolveId(kIdContentStringAssign));
        if (attach == nullptr || assign == nullptr) return false;
        alignas(16) unsigned char text[0x20] = {};
        *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
        assign(text, parentName, std::strlen(parentName));
        attach(manager, object, text);
        return true;
    }
    void* cell = ContentResolveRva(kLawDefaultGroupCellRva);
    if (cell == nullptr) return false;
    void* defaultGroup = *static_cast<void**>(cell);
    if (defaultGroup == nullptr) return false;
    auto attach = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        ContentResolveId(kIdLawAttachDefaultGroup));
    if (attach == nullptr) return false;
    attach(object, defaultGroup);
    return true;
}

void ContentAfterInsertLawAndGroup(const ck2net::Ck2NetKindDesc& kind, void* registry,
                                   void* object) {
    if (registry == nullptr || object == nullptr) return;
    auto* manager = static_cast<unsigned char*>(registry) - kind.registry.add;
    if (std::strcmp(kind.kind, "law") == 0) {
        const std::string name = ReadObjectName(object, kind.nameOffset);
        for (const LawCacheSlot& slot : kLawCacheSlots) {
            if (name == slot.name) {
                std::memcpy(manager + slot.managerOffset, &object, sizeof(object));
                break;
            }
        }
        if (static_cast<unsigned char*>(object)[0x92c] != 0)
            PushOnce(manager + 0x2a8, object, kind);
        return;
    }
    if (std::strcmp(kind.kind, "law_group") == 0) {
        const std::string name = ReadObjectName(object, kind.nameOffset);
        if (name == "crown_authority")
            std::memcpy(manager + 0x320, &object, sizeof(object));
        if (static_cast<unsigned char*>(object)[0xd0] != 0)
            PushOnce(manager + 0x290, object, kind);
    }
}

namespace {

constexpr std::size_t kLawDefaultSelectionByteOffset = 0x921;
constexpr std::size_t kLawAcceptanceThresholdOffset = 0x90;
constexpr std::size_t kLawAcceptanceShowMaybeOffset = 0x94;
// The engine handler allocates a 0x60 trigger block (operator_new(0x60), memset, base ctor
// 0x140AB6390 whose writes end at +0x5f, then vtable PTR_FUN_140ff2d40).
constexpr std::size_t kLawPointerBlockAllocSize = 0x60;

struct LawClauseSlotInfo {
    int slot;
    const char* name;
    std::size_t offset;
    bool pointer;
    bool factorFloat;
};

constexpr LawClauseSlotInfo kLawClauseSlots[] = {
    {0, "potential", 0x3b8, true, false},
    {1, "from_potential", 0x3a8, true, false},
    {2, "third_party_potential", 0x3b0, true, false},
    {3, "ai_will_do", 0x608, false, true},
    {4, "default_selection", 0x698, false, false},
    {5, "third_party_score", 0x728, false, false},
    {6, "ai_acceptance", 0x7b8, false, false},
};

const LawClauseSlotInfo* FindLawClauseSlot(int slot) {
    for (const LawClauseSlotInfo& info : kLawClauseSlots) {
        if (info.slot == slot) return &info;
    }
    return nullptr;
}

void LawClauseRefuse(const char* modId, const char* name, const char* field, const char* what) {
    Log(2, "ck2se: content: mod '%s' kind 'law' declaration '%s' refused: field '%s' %s",
        modId != nullptr && modId[0] != '\0' ? modId : "?",
        name != nullptr && name[0] != '\0' ? name : "?",
        field != nullptr && field[0] != '\0' ? field : "?", what);
}

// Destroys the children of an embedded clause block through their own vtable slot 0 with flag 1
// (the engine's walk, 0x140AB6430#L19-L38 / 0x140544AF0#L19-L38), then empties the vector.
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
    if (begin != nullptr) *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8) = begin;
}

// A weighted block replacement: destroys the base-trigger children and modifier entries this
// plugin built (each child first, then the entry through its vtable slot 0), then leaves the
// vectors empty for SetScoreBlock to fill. A scripted_score_value named in the block puts the
// value's shared entry pointers into the entries vector and its top-level trigger children into
// the base trigger children vector; those are only dropped, never destroyed (the engine's block
// destructor 0x14082DC40 does not destroy entries either).
void ClearScoreBlock(unsigned char* block) {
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
    if (begin != nullptr) *reinterpret_cast<void***>(block + kEventModifierEntriesOffset + 8) = begin;
}

bool InstallPointerTrigger(unsigned char* law, const char* modId, const char* name,
                           const LawClauseSlotInfo& info, void* body, void* state) {
    if (body == nullptr || state == nullptr) {
        LawClauseRefuse(modId, name, info.name, "needs a managed body and its state");
        return false;
    }
    if (g_clause == nullptr || g_pushBack == nullptr) {
        LawClauseRefuse(modId, name, info.name,
                        "cannot build a clause (the clause class or push_back did not resolve)");
        return false;
    }
    void* existing = nullptr;
    std::memcpy(&existing, law + info.offset, sizeof(existing));
    unsigned char* container = static_cast<unsigned char*>(existing);
    bool created = false;
    bool reused = false;
    void* triggerVtable = ContentResolveId(kIdEventPreTriggerVtable);
    if (container == nullptr) {
        auto allocate = g_decisionAlloc;
        auto freeBlock = g_decisionFree;
        auto ctorRaw = ContentResolveId(kIdEventTimeEntryCtor);
        if (allocate == nullptr || ctorRaw == nullptr || triggerVtable == nullptr) {
            LawClauseRefuse(modId, name, info.name,
                            "cannot create the 0x60 trigger block (allocator, ctor or vtable "
                            "did not resolve)");
            return false;
        }
        void* memory = allocate(kLawPointerBlockAllocSize);
        if (memory == nullptr) {
            LawClauseRefuse(modId, name, info.name, "has no memory for the 0x60 trigger block");
            return false;
        }
        std::memset(memory, 0, kLawPointerBlockAllocSize);
        auto ctor = reinterpret_cast<void*(__cdecl*)(void*, int)>(ctorRaw);
        void* built = ctor(memory, -1);
        if (built == nullptr) {
            if (freeBlock != nullptr) freeBlock(memory);
            LawClauseRefuse(modId, name, info.name,
                            "the trigger block ctor produced nothing");
            return false;
        }
        *reinterpret_cast<void**>(memory) = triggerVtable;
        container = static_cast<unsigned char*>(memory);
        created = true;
    } else {
        std::uint32_t stamp = 0;
        std::memcpy(&stamp, container + 0x08, sizeof(stamp));
        if (stamp != 0x18eu) {
            LawClauseRefuse(modId, name, info.name,
                            "the pointer trigger block has no 0x18e class word - bad clause target");
            return false;
        }
        void* actual = *reinterpret_cast<void**>(container);
        if (triggerVtable != nullptr && actual != triggerVtable) {
            LawClauseRefuse(modId, name, info.name,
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
        LawClauseRefuse(modId, name, info.name, "could not be built as a managed clause");
        return false;
    }
    if (reused) DestroyClauseChildren(container);
    void* child = clause;
    g_pushBack(container + kBlockChildrenOffset, &child);
    if (!VectorHas(container + kBlockChildrenOffset, clause)) {
        DestroyDecisionClause(clause);
        if (created && g_decisionFree != nullptr) g_decisionFree(container);
        LawClauseRefuse(modId, name, info.name,
                        "was not appended to its trigger block - bad clause target");
        return false;
    }
    if (created) std::memcpy(law + info.offset, &container, sizeof(container));
    Log(0, "law '%s' (mod '%s'): %s trigger clause installed in the pointer block at +0x%zx (%s)",
        name, modId, info.name, info.offset,
        created ? "block created" : "existing block reused");
    return true;
}

bool ApplyScoreClause(unsigned char* law, const PendingLawClause& pending,
                      const LawClauseSlotInfo& info) {
    if (g_eventTimeEntryCtor == nullptr || g_eventTimeEntryVtable == nullptr ||
        g_pushBack == nullptr) {
        LawClauseRefuse(pending.modId.c_str(), pending.name.c_str(), info.name,
                        "cannot build the weighted block (the modifier entry class did not "
                        "resolve)");
        return false;
    }
    auto* block = law + info.offset;
    ClearScoreBlock(block);
    const EventTimeModifierSpec* specs = pending.specs.empty() ? nullptr : pending.specs.data();
    if (!SetScoreBlock(block, pending.name.c_str(), info.name, pending.modId.c_str(),
                       pending.factor, pending.body, pending.state, specs,
                       static_cast<int>(pending.specs.size()), info.factorFloat)) {
        return false;
    }
    if (info.slot == 4) law[kLawDefaultSelectionByteOffset] = 1;
    if (info.slot == 6) {
        const std::int32_t threshold = pending.yesThreshold;
        std::memcpy(block + kLawAcceptanceThresholdOffset, &threshold, sizeof(threshold));
        if (pending.showMaybe >= 0)
            block[kLawAcceptanceShowMaybeOffset] = pending.showMaybe != 0 ? 1 : 0;
    }
    Log(0, "law '%s' (mod '%s'): %s weighted block installed at +0x%zx (factor %s, %zu "
           "modifier(s)%s)",
        pending.name.c_str(), pending.modId.c_str(), info.name, info.offset,
        info.factorFloat ? "float" : "int", pending.specs.size(),
        info.slot == 4 ? ", default byte +0x921 set" : "");
    return true;
}

}  // namespace

unsigned char __cdecl TableSetLawClause(const char* modId, const char* name, int slot,
                                        float factor, void* body, void* state,
                                        const EventTimeModifierSpec* specs, int count,
                                        int yesThreshold, int showMaybe) {
    if (modId == nullptr || modId[0] == '\0' || name == nullptr || name[0] == '\0') {
        Log(2, "a law clause was set without a mod id or law name - refused");
        return 0;
    }
    const LawClauseSlotInfo* info = FindLawClauseSlot(slot);
    if (info == nullptr) {
        char field[48];
        std::snprintf(field, sizeof(field), "slot-%d", slot);
        LawClauseRefuse(modId, name, field, "is not a law clause slot");
        return 0;
    }
    if (count < 0 || (count > 0 && specs == nullptr)) {
        LawClauseRefuse(modId, name, info->name, "has no modifier entry array");
        return 0;
    }
    if ((body == nullptr) != (state == nullptr)) {
        LawClauseRefuse(modId, name, info->name, "needs both a body and its state");
        return 0;
    }
    if (info->pointer) {
        if (body == nullptr) {
            LawClauseRefuse(modId, name, info->name,
                            "needs a managed body and its state");
            return 0;
        }
        if (count > 0) {
            LawClauseRefuse(modId, name, info->name,
                            "is a trigger clause and takes no modifier entries");
            return 0;
        }
    }
    if (showMaybe < -1 || showMaybe > 1) {
        LawClauseRefuse(modId, name, info->name,
                        "has an invalid show_maybe_for_human value");
        return 0;
    }
    if (slot != 6 && (yesThreshold != 0 || showMaybe != -1)) {
        LawClauseRefuse(modId, name, info->name,
                        "carries acceptance fields that belong only to ai_acceptance");
        return 0;
    }
    for (int index = 0; index < count; ++index) {
        if ((specs[index].body == nullptr) != (specs[index].state == nullptr)) {
            LawClauseRefuse(modId, name, info->name,
                            "has a modifier entry with a body but no state");
            return 0;
        }
    }
    for (const PendingLawClause& pending : g_pendingLawClauses) {
        if (pending.modId == modId && pending.name == name && pending.slot == slot) {
            LawClauseRefuse(modId, name, info->name, "is already declared by this build");
            return 0;
        }
    }
    PendingLawClause pending;
    pending.modId = modId;
    pending.name = name;
    pending.slot = slot;
    pending.factor = factor;
    pending.body = body;
    pending.state = state;
    pending.yesThreshold = yesThreshold;
    pending.showMaybe = showMaybe;
    pending.specs.reserve(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index) pending.specs.push_back(specs[index]);
    g_pendingLawClauses.push_back(std::move(pending));
    Log(0, "law '%s' (mod '%s'): clause '%s' recorded for the append window", name, modId,
        info->name);
    return 1;
}

void ApplyPendingLawClauses() {
    if (g_pendingLawClauses.empty()) return;
    void* registry = ContentResolveRegistry(ck2net::content::law::kKind);
    if (registry == nullptr) {
        Log(2, "law clauses: the law registry is not in this process - nothing applied");
        return;
    }
    for (const PendingLawClause& pending : g_pendingLawClauses) {
        const LawClauseSlotInfo* info = FindLawClauseSlot(pending.slot);
        if (info == nullptr) {
            LawClauseRefuse(pending.modId.c_str(), pending.name.c_str(), "?",
                            "names an unknown law clause slot");
            continue;
        }
        if (!ContentLawDeclarationAccepted(pending.modId.c_str(), pending.name.c_str())) {
            Log(1, "law '%s' (mod '%s'): clause '%s' not applied because its law declaration "
                   "was refused",
                pending.name.c_str(), pending.modId.c_str(), info->name);
            continue;
        }
        void* object = ContentFindName(ck2net::content::law::kKind, registry,
                                       pending.name.c_str());
        if (object == nullptr) {
            LawClauseRefuse(pending.modId.c_str(), pending.name.c_str(), info->name,
                            "target definition is not in the registry");
            continue;
        }
        auto* law = static_cast<unsigned char*>(object);
        const bool applied =
            info->pointer
                ? InstallPointerTrigger(law, pending.modId.c_str(), pending.name.c_str(), *info,
                                        pending.body, pending.state)
                : ApplyScoreClause(law, pending, *info);
        if (applied) g_lawClausesApplied += 1;
    }
}

}  // namespace ck2net_internal
