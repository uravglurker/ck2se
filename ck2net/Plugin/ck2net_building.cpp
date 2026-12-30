#include "ck2net_internal.h"

namespace ck2net_internal {


const ck2net::Ck2NetFieldDesc* FindBuildingField(const char* name) {
    if (name == nullptr) return nullptr;
    for (std::uint32_t index = 0; index < buildingkind::kFieldCount; ++index) {
        if (std::strcmp(buildingkind::kFields[index].script, name) == 0)
            return &buildingkind::kFields[index];
    }
    return nullptr;
}

void ReportUnwrittenBuildingField(const char* modId, const char* name, const char* field) {
    static std::vector<std::string> said;
    for (const std::string& line : said) {
        if (line == field) return;
    }
    said.emplace_back(field);
    Log(0, "building '%s' (mod '%s'): field '%s' is recorded in the bag but the content table "
           "has no row and the modifier block has no slot this build can place - not written to "
           "the engine object",
        name, modId, field);
}

bool BuildingRegisterWired(const char* modId) {
    if (g_clause == nullptr || g_pushBack == nullptr) {
        Log(2, "building registration (mod '%s'): the clause class or the children push_back "
               "did not resolve in this load - refused",
            modId);
        return false;
    }
    const bool haveCtor = ContentResolveId(buildingkind::kCtorId) != nullptr;
    const bool havePrepare = buildingkind::kPrepareId == 0 ||
                             ContentResolveId(buildingkind::kPrepareId) != nullptr;
    const bool haveInsert = ContentResolveId(buildingkind::kInsertId) != nullptr;
    const bool havePush = ContentResolveId(buildingkind::kPushId) != nullptr;
    const bool haveFinalise = ContentResolveId(buildingkind::kFinaliseId) != nullptr;
    const bool haveRegistry = ContentResolveRva(buildingkind::kRegistryRva) != nullptr;
    const bool haveFind = ContentResolveId(buildingkind::kKind.findId) != nullptr;
    if (!haveRegistry) {
        // The registry rva is inside the game image only; a host that is not the game resolves
        // nothing, and appending into a wild pointer is the fault this line replaces.
        Log(2, "building registration (mod '%s'): the registry rva 0x%x is outside this "
               "process's main module - the game's building registry is not here, so the "
               "definition is refused",
            modId, buildingkind::kRegistryRva);
        return false;
    }
    if (!haveCtor || !havePrepare || !haveInsert || !havePush || !haveFinalise ||
        !haveFind) {
        Log(2, "building registration (mod '%s'): a destination class did not resolve "
               "(ctor %d, prepare %d, insert %d, push %d, finaliser %d, registry %d, name "
               "lookup %d) - refused",
            modId, haveCtor ? 1 : 0, havePrepare ? 1 : 0, haveInsert ? 1 : 0,
            havePush ? 1 : 0, haveFinalise ? 1 : 0, haveRegistry ? 1 : 0,
            haveFind ? 1 : 0);
        return false;
    }
    return true;
}

// Only a name this build already has pending is a duplicate. A name the registry answers is the parsed
// definition's object, and the applier writes into it rather than shadowing it.
bool BuildingNamePending(const char* name) {
    for (const PendingBuildingRegistration& pending : g_pendingBuildings) {
        if (pending.name == name) return true;
    }
    return false;
}

void* MakeBuildingClause(const PendingBuildingRegistration& pending, void* body,
                         void* state) {
    unsigned char token[ck2net::kTokenRecordSize] = {};
    const std::int32_t unknownKind = ck2net::kUnknownWordKind;
    std::memcpy(token, &unknownKind, sizeof(unknownKind));
    std::snprintf(reinterpret_cast<char*>(token) + sizeof(unknownKind),
                  ck2net::kTokenRecordSize - sizeof(unknownKind), "%s", pending.name.c_str());
    return MakeDecisionClause(pending.name.c_str(), CK2NET_CLAUSE_TRIGGER, body, state, token);
}

bool AttachOneClause(const PendingBuildingRegistration& pending, void* object,
                     std::size_t offset, int token, void* body, void* state, const char* slot) {
    if (body == nullptr) return true;
    auto* container = static_cast<unsigned char*>(object) + offset;
    if (*reinterpret_cast<void**>(container) == nullptr) {
        Log(2, "building '%s' (mod '%s'): the %s clause at +0x%zx has no class - the body is "
               "not attached",
            pending.name.c_str(), pending.modId.c_str(), slot, offset);
        return false;
    }
    void* clause = MakeBuildingClause(pending, body, state);
    if (clause == nullptr) {
        Log(2, "building '%s' (mod '%s'): the %s body could not be built as a clause - not "
               "attached",
            pending.name.c_str(), pending.modId.c_str(), slot);
        return false;
    }
    void* child = clause;
    g_pushBack(container + kBlockChildrenOffset, &child);
    if (!VectorHas(container + kBlockChildrenOffset, clause)) {
        DestroyDecisionClause(clause);
        Log(2, "building '%s' (mod '%s'): the %s clause was not appended to its container - "
               "the body is not attached",
            pending.name.c_str(), pending.modId.c_str(), slot);
        return false;
    }
    Log(0, "building '%s' (mod '%s'): %s body attached at building+0x%zx "
           "(key token %d, parser arm 0x140189DF0)",
        pending.name.c_str(), pending.modId.c_str(), slot, offset, token);
    return true;
}

void AttachBuildingClauses() {
    if (g_pendingBuildings.empty()) return;
    void* registry = ContentResolveRegistry(buildingkind::kKind);
    for (const PendingBuildingRegistration& pending : g_pendingBuildings) {
        void* object = registry != nullptr
                           ? ContentFindName(buildingkind::kKind, registry, pending.name.c_str())
                           : nullptr;
        if (object == nullptr) {
            Log(2, "building '%s' (mod '%s'): the definition is not in the registry after the "
                   "append (the applier refused it) - no clause is attached",
                pending.name.c_str(), pending.modId.c_str());
            continue;
        }
        AttachOneClause(pending, object, kBuildingPotentialOffset, 10913, pending.potentialBody,
                        pending.potentialState, "potential");
        AttachOneClause(pending, object, kBuildingTriggerOffset, 10359, pending.triggerBody,
                        pending.triggerState, "trigger");
    }
}

unsigned char __cdecl TableRegisterBuilding(const char* kind, const char* modId,
                                            const char* name, int order, int hasOrder,
                                            const ck2net::content::DeclaredField* fields,
                                            int fieldCount, void* potentialBody,
                                            void* potentialState, void* triggerBody,
                                            void* triggerState) {
    if (kind == nullptr || kind[0] == '\0' || std::strcmp(kind, "building") != 0) {
        Log(2, "a building registration named the kind '%s' - this entry registers building "
               "only, refused",
            kind != nullptr ? kind : "?");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a building was registered without a name - refused");
        return 0;
    }
    if (modId == nullptr || modId[0] == '\0') {
        Log(2, "building '%s' was registered outside a mod's Configure - refused", name);
        return 0;
    }
    NoteContentDeclared(modId, "buildings", name);
    if (fieldCount < 0 || (fieldCount > 0 && fields == nullptr)) {
        Log(2, "building '%s' (mod '%s') was registered with no field array - refused", name,
            modId);
        return 0;
    }
    if ((potentialBody == nullptr) != (potentialState == nullptr)) {
        Log(2, "building '%s' (mod '%s'): the potential needs a body and its state - refused",
            name, modId);
        return 0;
    }
    if ((triggerBody == nullptr) != (triggerState == nullptr)) {
        Log(2, "building '%s' (mod '%s'): the trigger needs a body and its state - refused",
            name, modId);
        return 0;
    }
    if (!BuildingRegisterWired(modId)) return 0;
    if (BuildingNamePending(name)) {
        Log(2, "building '%s' (mod '%s') is already declared by this build - one line, refused",
            name, modId);
        return 0;
    }

    PendingContentDeclaration declaration;
    declaration.kind = "building";
    declaration.modId = modId;
    declaration.name = name;
    declaration.order = order;
    declaration.hasOrder = hasOrder != 0;
    for (int index = 0; index < fieldCount; ++index) {
        const ck2net::content::DeclaredField& wire = fields[index];
        if (wire.field == nullptr || wire.field[0] == '\0') {
            Log(2, "building '%s' (mod '%s') refused: a field has no name", name, modId);
            return 0;
        }
        const ck2net::Ck2NetFieldDesc* row = FindBuildingField(wire.field);
        if (row == nullptr) {
            if (const ModifierSlotRow* blockRow = FindKindBlockField("building", wire.field)) {
                AppendBlockValue(declaration, "building", modId, name, *blockRow, wire);
                continue;
            }
            ReportUnwrittenBuildingField(modId, name, wire.field);
            continue;
        }
        if (row->type == ck2net::Ck2NetValueType::ClauseTrigger ||
            row->type == ck2net::Ck2NetValueType::ClauseEffect) {
            Log(2, "building '%s' (mod '%s') refused: field '%s' is a clause slot; set the "
                   "clause body instead of a field",
                name, modId, wire.field);
            return 0;
        }
        PendingContentField field;
        field.field = wire.field;
        field.type = wire.type;
        field.integer = wire.integer;
        if (wire.text != nullptr) field.text = wire.text;
        for (std::uint32_t item = 0; item < wire.itemCount; ++item) {
            if (wire.items != nullptr && wire.items[item] != nullptr)
                field.items.emplace_back(wire.items[item]);
        }
        declaration.fields.push_back(std::move(field));
    }

    PendingBuildingRegistration pending;
    pending.modId = modId;
    pending.name = name;
    pending.potentialBody = potentialBody;
    pending.potentialState = potentialState;
    pending.triggerBody = triggerBody;
    pending.triggerState = triggerState;

    g_pendingContent.push_back(std::move(declaration));
    g_pendingBuildings.push_back(std::move(pending));
    NoteContentRecorded(modId, "buildings", name);
    Log(0, "building '%s' (mod '%s'): recorded for the append window (order %d; potential %s, "
           "trigger %s)",
        name, modId, order, potentialBody != nullptr ? "yes" : "no",
        triggerBody != nullptr ? "yes" : "no");
    return 1;
}

void __cdecl ContentWindowDetour(void* argument) {
    ContentWindowFn original = g_contentWindowOriginal;
    if (original != nullptr)
        original(argument);
    g_contentWindowFired.store(true, std::memory_order_release);
    if (g_contentConfigured.load(std::memory_order_acquire))
        ApplyContent();
}

bool InstallContentWindow() {
    if (g_contentWindowInstalled)
        return true;
    std::uintptr_t address = 0;
    if (!ResolveId(kIdContentAppendWindow, "the content append window", address))
        return false;
    if (g_trampoline == nullptr ||
        !g_trampoline->InstallByID(g_handle, kIdContentAppendWindow,
                                   reinterpret_cast<void*>(&ContentWindowDetour),
                                   &g_contentWindowHook)) {
        Log(2, "the content append window (id %llu) could not be hooked - content "
               "declarations cannot be applied after the load",
            static_cast<unsigned long long>(kIdContentAppendWindow));
        return false;
    }
    g_contentWindowOriginal = ck2se::hook_original<ContentWindowFn>(g_contentWindowHook);
    g_contentWindowInstalled = true;
    Log(0, "detour installed: content append window 0x%llx (id %llu)",
        static_cast<unsigned long long>(address),
        static_cast<unsigned long long>(kIdContentAppendWindow));
    return true;
}

}  // namespace ck2net_internal
