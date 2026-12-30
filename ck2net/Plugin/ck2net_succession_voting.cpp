#include "ck2net_internal.h"

namespace ck2net_internal {

namespace {

constexpr std::size_t kStanceAllocSize = 0xb8;
constexpr std::size_t kStanceFactorOffset = 0x88;
constexpr std::size_t kStanceIconOffset = 0xb0;
constexpr std::size_t kElectorSelectionMaxAmountOffset = 0x90;
constexpr std::uint64_t kStanceCtorId = 17701;  // FUN_140a2da60

void* VotingAllocate(std::size_t size) {
    auto allocate = reinterpret_cast<void*(__cdecl*)(std::size_t)>(
        ContentResolveId(kIdDecisionAlloc));
    return allocate != nullptr ? allocate(size) : nullptr;
}

void VotingFree(void* memory) {
    auto freeFn = reinterpret_cast<void(__cdecl*)(void*)>(ContentResolveId(kIdDecisionFree));
    if (freeFn != nullptr) freeFn(memory);
}

struct VotingBlockSlot {
    int slot;
    const char* name;
    std::size_t offset;
    bool hasMaxAmount;
};

constexpr VotingBlockSlot kVotingBlockSlots[] = {
    {0, "candidate_vote_score", 0x18, false},
    {1, "elector_selection", 0xa8, true},
    {2, "elector_vote_strength", 0x140, false},
};

const VotingBlockSlot* FindVotingBlockSlot(int slot) {
    for (const VotingBlockSlot& info : kVotingBlockSlots) {
        if (info.slot == slot) return &info;
    }
    return nullptr;
}

void VotingRefuse(const char* modId, const char* name, const char* field, const char* what) {
    Log(2, "ck2se: content: mod '%s' kind 'succession_voting' declaration '%s' refused: field "
           "'%s' %s",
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
    if (begin != nullptr)
        *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8) = begin;
}

// A weighted block replacement: destroys the base-trigger children and modifier entries this
// plugin built (each child first, then the entry through its vtable slot 0), then leaves the
// vectors empty for SetScoreBlock to fill. The block object and its vtable are untouched. A
// parsed block's entries vector also carries entries owned by scripted_score_values definitions
// and shared by every block referencing them, and its base trigger children vector carries the
// score value's shared top-level trigger children; the engine's own block destructor never
// destroys entries (0x14082DC40 frees only the pointer array), so pointers that are not
// plugin-owned are dropped, not destroyed.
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
    if (begin != nullptr)
        *reinterpret_cast<void***>(block + kEventModifierEntriesOffset + 8) = begin;
}

bool DeclarationAccepted(const PendingSuccessionVotingBlock& pending) {
    return ContentDeclarationAccepted("succession_voting", pending.modId.c_str(),
                                      pending.name.c_str());
}

bool DeclarationAccepted(const PendingSuccessionVotingStances& pending) {
    return ContentDeclarationAccepted("succession_voting", pending.modId.c_str(),
                                      pending.name.c_str());
}

void* FindVotingObject(const char* name, const ck2net::Ck2NetKindDesc*& outKind,
                       void*& outRegistry) {
    outKind = ContentKindDesc("succession_voting");
    if (outKind == nullptr) {
        Log(2, "succession_voting: the kind descriptor is not in this build - nothing applied");
        return nullptr;
    }
    outRegistry = ContentResolveRegistry(*outKind);
    if (outRegistry == nullptr) {
        Log(2, "succession_voting: the registry rva 0x%x is not in this process - nothing applied",
            outKind->registry.rva);
        return nullptr;
    }
    return ContentFindName(*outKind, outRegistry, name);
}

// Builds one owned 0xb8 stance object: ctor with a consumed std::string temp (the loader does
// the same at 0x140A2E3E0#L96-L119), then the int factor, base trigger and entries through
// SetScoreBlock and finally the icon at +0xb0.
void* BuildStance(const PendingSuccessionVotingStance& stance, const char* definitionName,
                  const char* modId) {
    void* ctor = ContentResolveId(kStanceCtorId);
    void* assign = ContentResolveId(kIdContentStringAssign);
    if (ctor == nullptr || assign == nullptr) {
        Log(2, "succession_voting '%s' (mod '%s'): the stance ctor or string assign did not "
               "resolve - stance not built",
            definitionName, modId);
        return nullptr;
    }
    auto* memory = static_cast<unsigned char*>(VotingAllocate(kStanceAllocSize));
    if (memory == nullptr) {
        Log(2, "succession_voting '%s' (mod '%s'): no memory for a 0xb8 stance - stance not built",
            definitionName, modId);
        return nullptr;
    }
    std::memset(memory, 0, kStanceAllocSize);
    alignas(16) unsigned char text[0x20] = {};
    *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
    auto assignText = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(assign);
    assignText(text, stance.name.c_str(), stance.name.size());
    auto invoke = reinterpret_cast<void*(__cdecl*)(void*, void*)>(ctor);
    void* built = invoke(memory, text);
    if (built == nullptr) {
        VotingFree(memory);
        Log(2, "succession_voting '%s' (mod '%s'): the stance ctor produced nothing - stance not "
               "built",
            definitionName, modId);
        return nullptr;
    }
    const EventTimeModifierSpec* specs = stance.specs.empty() ? nullptr : stance.specs.data();
    if (!SetScoreBlock(memory, definitionName, "elector_stance", modId,
                       static_cast<float>(stance.factor), stance.body, stance.state, specs,
                       static_cast<int>(stance.specs.size()), false)) {
        ClearScoreBlock(memory);
        void** vtable = *reinterpret_cast<void***>(memory);
        if (vtable != nullptr && vtable[0] != nullptr)
            reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(memory, 1);
        return nullptr;
    }
    const std::int32_t icon = stance.icon;
    std::memcpy(memory + kStanceIconOffset, &icon, sizeof(icon));
    return memory;
}

}  // namespace

unsigned char __cdecl TableSetSuccessionVotingBlock(
    const char* modId, const char* name, int slot, int factor, int hasMaxAmount, int maxAmount,
    void* body, void* state, const EventTimeModifierSpec* specs, int count) {
    if (modId == nullptr || modId[0] == '\0' || name == nullptr || name[0] == '\0') {
        Log(2, "a succession_voting block was set without a mod id or definition name - refused");
        return 0;
    }
    const VotingBlockSlot* info = FindVotingBlockSlot(slot);
    if (info == nullptr) {
        char field[48];
        std::snprintf(field, sizeof(field), "slot-%d", slot);
        VotingRefuse(modId, name, field, "is not a succession_voting weighted-block slot");
        return 0;
    }
    if (count < 0 || (count > 0 && specs == nullptr)) {
        VotingRefuse(modId, name, info->name, "has no modifier entry array");
        return 0;
    }
    if ((body == nullptr) != (state == nullptr)) {
        VotingRefuse(modId, name, info->name, "needs both a body and its state");
        return 0;
    }
    if (hasMaxAmount != 0 && hasMaxAmount != 1) {
        VotingRefuse(modId, name, info->name, "has an invalid max_amount flag");
        return 0;
    }
    if (hasMaxAmount != 0 && !info->hasMaxAmount) {
        VotingRefuse(modId, name, info->name,
                     "carries max_amount, which belongs only to elector_selection");
        return 0;
    }
    for (int index = 0; index < count; ++index) {
        if ((specs[index].body == nullptr) != (specs[index].state == nullptr)) {
            VotingRefuse(modId, name, info->name,
                         "has a modifier entry with a body but no state");
            return 0;
        }
    }
    for (const PendingSuccessionVotingBlock& pending : g_pendingSuccessionVotingBlocks) {
        if (pending.modId == modId && pending.name == name && pending.slot == slot) {
            VotingRefuse(modId, name, info->name, "is already declared by this build");
            return 0;
        }
    }
    PendingSuccessionVotingBlock pending;
    pending.modId = modId;
    pending.name = name;
    pending.slot = slot;
    pending.factor = factor;
    pending.hasMaxAmount = hasMaxAmount;
    pending.maxAmount = maxAmount;
    pending.body = body;
    pending.state = state;
    pending.specs.reserve(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index) pending.specs.push_back(specs[index]);
    g_pendingSuccessionVotingBlocks.push_back(std::move(pending));
    Log(0, "succession_voting '%s' (mod '%s'): %s block recorded for the content window (factor %d%s)",
        name, modId, info->name, factor,
        hasMaxAmount != 0 ? ", max_amount supplied" : "");
    return 1;
}

unsigned char __cdecl TableSetSuccessionVotingStances(
    const char* modId, const char* name, const SuccessionVotingStanceSpec* stances, int count) {
    if (modId == nullptr || modId[0] == '\0' || name == nullptr || name[0] == '\0') {
        Log(2, "a succession_voting stance list was set without a mod id or definition name - "
               "refused");
        return 0;
    }
    if (count < 0 || (count > 0 && stances == nullptr)) {
        VotingRefuse(modId, name, "elector_stances", "has no stance array");
        return 0;
    }
    for (int index = 0; index < count; ++index) {
        const SuccessionVotingStanceSpec& stance = stances[index];
        if (stance.name == nullptr || stance.name[0] == '\0') {
            VotingRefuse(modId, name, "elector_stances", "has a stance with no name");
            return 0;
        }
        if (stance.count < 0 || (stance.count > 0 && stance.specs == nullptr)) {
            VotingRefuse(modId, name, "elector_stances", "has a stance with no modifier entries");
            return 0;
        }
        if ((stance.body == nullptr) != (stance.state == nullptr)) {
            VotingRefuse(modId, name, "elector_stances",
                         "has a stance with a base trigger body but no state");
            return 0;
        }
        if (stance.reserved != 0) {
            VotingRefuse(modId, name, "elector_stances", "has a stance with a non-zero reserved word");
            return 0;
        }
        for (int entry = 0; entry < stance.count; ++entry) {
            if ((stance.specs[entry].body == nullptr) != (stance.specs[entry].state == nullptr)) {
                VotingRefuse(modId, name, "elector_stances",
                             "has a stance modifier entry with a body but no state");
                return 0;
            }
        }
    }
    for (const PendingSuccessionVotingStances& pending : g_pendingSuccessionVotingStances) {
        if (pending.modId == modId && pending.name == name) {
            VotingRefuse(modId, name, "elector_stances", "is already declared by this build");
            return 0;
        }
    }
    PendingSuccessionVotingStances pending;
    pending.modId = modId;
    pending.name = name;
    pending.stances.reserve(static_cast<std::size_t>(count));
    for (int index = 0; index < count; ++index) {
        const SuccessionVotingStanceSpec& wire = stances[index];
        PendingSuccessionVotingStance stance;
        stance.name = wire.name;
        stance.factor = wire.factor;
        stance.icon = wire.icon;
        stance.body = wire.body;
        stance.state = wire.state;
        stance.specs.reserve(static_cast<std::size_t>(wire.count));
        for (int entry = 0; entry < wire.count; ++entry)
            stance.specs.push_back(wire.specs[entry]);
        pending.stances.push_back(std::move(stance));
    }
    g_pendingSuccessionVotingStances.push_back(std::move(pending));
    Log(0, "succession_voting '%s' (mod '%s'): elector_stances recorded for the content window "
           "(%d stance(s))",
        name, modId, count);
    return 1;
}

void ApplyPendingSuccessionVotingBlocks() {
    if (g_pendingSuccessionVotingBlocks.empty()) return;
    for (const PendingSuccessionVotingBlock& pending : g_pendingSuccessionVotingBlocks) {
        const VotingBlockSlot* info = FindVotingBlockSlot(pending.slot);
        if (info == nullptr) continue;
        if (!DeclarationAccepted(pending)) {
            Log(1, "succession_voting '%s' (mod '%s'): %s block not applied because its "
                   "declaration was refused",
                pending.name.c_str(), pending.modId.c_str(), info->name);
            continue;
        }
        const ck2net::Ck2NetKindDesc* kind = nullptr;
        void* registry = nullptr;
        void* object = FindVotingObject(pending.name.c_str(), kind, registry);
        if (object == nullptr) {
            VotingRefuse(pending.modId.c_str(), pending.name.c_str(), info->name,
                         "target definition is not in the registry");
            continue;
        }
        auto* block = static_cast<unsigned char*>(object) + info->offset;
        ClearScoreBlock(block);
        const EventTimeModifierSpec* specs =
            pending.specs.empty() ? nullptr : pending.specs.data();
        if (!SetScoreBlock(block, pending.name.c_str(), info->name, pending.modId.c_str(),
                           static_cast<float>(pending.factor), pending.body, pending.state, specs,
                           static_cast<int>(pending.specs.size()), false)) {
            continue;
        }
        if (info->hasMaxAmount && pending.hasMaxAmount != 0) {
            const std::int32_t maxAmount = pending.maxAmount;
            std::memcpy(block + kElectorSelectionMaxAmountOffset, &maxAmount, sizeof(maxAmount));
        }
        g_successionVotingBlocksApplied += 1;
        Log(0, "succession_voting '%s' (mod '%s'): %s block replaced at +0x%zx (int factor %d, "
               "%zu modifier(s)%s)",
            pending.name.c_str(), pending.modId.c_str(), info->name, info->offset,
            pending.factor, pending.specs.size(),
            info->hasMaxAmount && pending.hasMaxAmount != 0 ? ", max_amount written" : "");
    }
}

void ApplyPendingSuccessionVotingStances() {
    if (g_pendingSuccessionVotingStances.empty()) return;
    for (const PendingSuccessionVotingStances& pending : g_pendingSuccessionVotingStances) {
        if (!DeclarationAccepted(pending)) {
            Log(1, "succession_voting '%s' (mod '%s'): elector_stances not applied because its "
                   "declaration was refused",
                pending.name.c_str(), pending.modId.c_str());
            continue;
        }
        const ck2net::Ck2NetKindDesc* kind = nullptr;
        void* registry = nullptr;
        void* object = FindVotingObject(pending.name.c_str(), kind, registry);
        if (object == nullptr) {
            VotingRefuse(pending.modId.c_str(), pending.name.c_str(), "elector_stances",
                         "target definition is not in the registry");
            continue;
        }
        std::vector<void*> stances;
        stances.reserve(pending.stances.size());
        bool complete = true;
        for (const PendingSuccessionVotingStance& stance : pending.stances) {
            void* object_ = BuildStance(stance, pending.name.c_str(), pending.modId.c_str());
            if (object_ == nullptr) {
                complete = false;
                break;
            }
            stances.push_back(object_);
        }
        auto* vector = static_cast<unsigned char*>(object) + 0x1d0;
        if (!complete) {
            for (void* stance : stances) {
                auto* bytes = static_cast<unsigned char*>(stance);
                ClearScoreBlock(bytes);
                void** vtable = *reinterpret_cast<void***>(bytes);
                if (vtable != nullptr && vtable[0] != nullptr)
                    reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(bytes, 1);
            }
            Log(2, "succession_voting '%s' (mod '%s'): elector_stances replacement failed - the "
                   "existing stances are left untouched",
                pending.name.c_str(), pending.modId.c_str());
            continue;
        }
        // Destroy the existing owned stance objects, then rebuild the vector.
        auto** begin = *reinterpret_cast<void***>(vector);
        auto** end = *reinterpret_cast<void***>(vector + 8);
        if (begin != nullptr && end != nullptr && end >= begin) {
            for (auto** entry = begin; entry < end; ++entry) {
                if (*entry == nullptr) continue;
                auto* bytes = static_cast<unsigned char*>(*entry);
                ClearScoreBlock(bytes);
                void** vtable = *reinterpret_cast<void***>(bytes);
                if (vtable != nullptr && vtable[0] != nullptr)
                    reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(bytes, 1);
            }
        }
        if (begin != nullptr) *reinterpret_cast<void***>(vector + 8) = begin;
        bool pushed = true;
        for (void* stance : stances) {
            void* value = stance;
            if (g_pushBack == nullptr) {
                pushed = false;
                break;
            }
            g_pushBack(vector, &value);
            if (!VectorHas(vector, stance)) {
                pushed = false;
                break;
            }
        }
        if (!pushed) {
            for (void* stance : stances) {
                if (VectorHas(vector, stance)) continue;
                auto* bytes = static_cast<unsigned char*>(stance);
                ClearScoreBlock(bytes);
                void** vtable = *reinterpret_cast<void***>(bytes);
                if (vtable != nullptr && vtable[0] != nullptr)
                    reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(bytes, 1);
            }
            Log(2, "succession_voting '%s' (mod '%s'): the stance vector did not accept every "
                   "stance - partial list installed",
                pending.name.c_str(), pending.modId.c_str());
            continue;
        }
        g_successionVotingStancesApplied += 1;
        Log(0, "succession_voting '%s' (mod '%s'): elector_stances replaced with %zu stance(s)",
            pending.name.c_str(), pending.modId.c_str(), stances.size());
    }
}

}  // namespace ck2net_internal
