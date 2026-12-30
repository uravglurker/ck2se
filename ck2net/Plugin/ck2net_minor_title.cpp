#include "ck2net_internal.h"

namespace ck2net_internal {

// The three defining keys are optional; a body without its state, or the reverse, is a broken call.
bool MinorTitleBodiesPaired(void* body, void* state) {
    return (body == nullptr) == (state == nullptr);
}

// A field row this build's table does not carry cannot be written: the applier would refuse the
// whole kind, so the registration is refused here, one line, with the key named.
const ck2net::Ck2NetFieldDesc* FindMinorTitleField(const char* name) {
    if (name == nullptr) return nullptr;
    for (std::uint32_t index = 0; index < minortitlekind::kFieldCount; ++index) {
        if (std::strcmp(minortitlekind::kFields[index].script, name) == 0)
            return &minortitlekind::kFields[index];
    }
    return nullptr;
}

// The destination classes the applier and the attach below both need: the ctor, the hash insert,
// the vector push and the title database behind the pointer at DAT_141667508.
bool MinorTitleRegisterWired(const char* modId) {
    if (g_clause == nullptr || g_pushBack == nullptr) {
        Log(2, "minor title registration (mod '%s'): the clause class or the children push_back "
               "did not resolve in this load - refused",
            modId);
        return false;
    }
    const bool haveCtor = ContentResolveId(minortitlekind::kCtorId) != nullptr;
    const bool haveInsert = ContentResolveId(minortitlekind::kInsertId) != nullptr;
    const bool havePush = ContentResolveId(minortitlekind::kPushId) != nullptr;
    const bool haveDb = ContentResolveRva(kMinorTitleDbRva) != nullptr;
    if (!haveDb) {
        // The title database rva is inside the game image only; a host that is not the game
        // resolves nothing, and appending into a wild pointer is the fault this line replaces.
        Log(2, "minor title registration (mod '%s'): the title database rva 0x%x is outside "
               "this process's main module - the game's title database is not here, so the "
               "definition is refused",
            modId, kMinorTitleDbRva);
        return false;
    }
    if (!haveCtor || !haveInsert || !havePush) {
        Log(2, "minor title registration (mod '%s'): a destination class did not resolve "
               "(ctor %d, insert %d, push %d, title database %d) - refused",
            modId, haveCtor ? 1 : 0, haveInsert ? 1 : 0, havePush ? 1 : 0, haveDb ? 1 : 0);
        return false;
    }
    return true;
}

bool MinorTitleNamePending(const char* name) {
    for (const PendingMinorTitleRegistration& pending : g_pendingMinorTitles) {
        if (pending.name == name) return true;
    }
    return false;
}

// The name -> object lookup is the engine's own minor-title finder (FUN_140A87680), not the
// generic registry find: the hash at +0x160 is one of four in the title DB and each has its own.
void* FindMinorTitle(void* hash, const char* name) {
    auto find = reinterpret_cast<void* (__cdecl*)(void*, void*)>(
        ContentResolveId(kIdMinorTitleFindName));
    auto assign = reinterpret_cast<void (__cdecl*)(void*, const char*, std::size_t)>(
        ContentResolveId(kIdContentStringAssign));
    if (find == nullptr || assign == nullptr) return nullptr;
    alignas(16) unsigned char text[0x20] = {};
    *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
    assign(text, name, std::strlen(name));
    return find(hash, text);
}

void* MakeMinorTitleClause(const PendingMinorTitleRegistration& pending, int shape, void* body,
                           void* state) {
    if (shape == CK2NET_CLAUSE_EFFECT)
        return MakeDecisionClause(pending.name.c_str(), shape, body, state, nullptr);
    unsigned char token[ck2net::kTokenRecordSize] = {};
    const std::int32_t unknownKind = ck2net::kUnknownWordKind;
    std::memcpy(token, &unknownKind, sizeof(unknownKind));
    std::snprintf(reinterpret_cast<char*>(token) + sizeof(unknownKind),
                  ck2net::kTokenRecordSize - sizeof(unknownKind), "%s", pending.name.c_str());
    return MakeDecisionClause(pending.name.c_str(), shape, body, state, token);
}

// The same attach the building entry makes: the slot is a 0x60 block value whose children sit at
// +0x10, and the parser's arm reaches the slot by the key's token (0x140A7C820 for the two
// allowed_to_* keys, 0x140A439F0 for the two effects).
bool AttachMinorTitleClause(const PendingMinorTitleRegistration& pending, void* object,
                            std::size_t offset, int token, int shape, void* body, void* state,
                            const char* slot) {
    if (body == nullptr) return true;
    auto* container = static_cast<unsigned char*>(object) + offset;
    if (*reinterpret_cast<void**>(container) == nullptr) {
        Log(2, "minor title '%s' (mod '%s'): the %s block at +0x%zx has no class - the body is "
               "not attached",
            pending.name.c_str(), pending.modId.c_str(), slot, offset);
        return false;
    }
    void* clause = MakeMinorTitleClause(pending, shape, body, state);
    if (clause == nullptr) {
        Log(2, "minor title '%s' (mod '%s'): the %s body could not be built as a clause - not "
               "attached",
            pending.name.c_str(), pending.modId.c_str(), slot);
        return false;
    }
    void* child = clause;
    g_pushBack(container + kBlockChildrenOffset, &child);
    if (!VectorHas(container + kBlockChildrenOffset, clause)) {
        DestroyDecisionClause(clause);
        Log(2, "minor title '%s' (mod '%s'): the %s clause was not appended to its block - the "
               "body is not attached",
            pending.name.c_str(), pending.modId.c_str(), slot);
        return false;
    }
    Log(0, "minor title '%s' (mod '%s'): %s body attached at the definition+0x%zx "
           "(key token %d, parser arm %s)",
        pending.name.c_str(), pending.modId.c_str(), slot, offset, token,
        offset == kMinorTitleGainEffectOffset || offset == kMinorTitleLoseEffectOffset
            ? "0x140A439F0"
            : "0x140A7C820");
    return true;
}

void AttachMinorTitleClauses() {
    if (g_pendingMinorTitles.empty()) return;
    auto* slot = static_cast<void**>(ContentResolveRva(kMinorTitleDbRva));
    void* database = slot != nullptr ? *slot : nullptr;
    if (database == nullptr) {
        Log(2, "minor titles: the title database pointer holds nothing - no clause is attached");
        return;
    }
    auto* hash = static_cast<unsigned char*>(database) + kMinorTitleHashOffset;
    for (const PendingMinorTitleRegistration& pending : g_pendingMinorTitles) {
        void* object = FindMinorTitle(hash, pending.name.c_str());
        if (object == nullptr) {
            Log(2, "minor title '%s' (mod '%s'): the definition is not in the registry after the "
                   "append (the applier refused it) - no clause is attached",
                pending.name.c_str(), pending.modId.c_str());
            continue;
        }
        AttachMinorTitleClause(pending, object, kMinorTitleAllowedToHoldOffset, 12735,
                               CK2NET_CLAUSE_TRIGGER, pending.holdBody, pending.holdState,
                               "allowed_to_hold");
        AttachMinorTitleClause(pending, object, kMinorTitleAllowedToGrantOffset, 12736,
                               CK2NET_CLAUSE_TRIGGER, pending.grantBody, pending.grantState,
                               "allowed_to_grant");
        AttachMinorTitleClause(pending, object, kMinorTitleGainEffectOffset, 10893,
                               CK2NET_CLAUSE_EFFECT, pending.gainBody, pending.gainState,
                               "gain_effect");
        AttachMinorTitleClause(pending, object, kMinorTitleLoseEffectOffset, 10889,
                               CK2NET_CLAUSE_EFFECT, pending.loseBody, pending.loseState,
                               "lose_effect");
    }
}

unsigned char __cdecl TableRegisterMinorTitle(const char* kind, const char* modId,
                                              const char* name, int order, int hasOrder,
                                              const ck2net::content::DeclaredField* fields,
                                              int fieldCount, void* holdBody, void* holdState,
                                              void* grantBody, void* grantState, void* gainBody,
                                              void* gainState, void* loseBody, void* loseState) {
    if (kind == nullptr || kind[0] == '\0' || std::strcmp(kind, "minor_title") != 0) {
        Log(2, "a minor-title registration named the kind '%s' - this entry registers minor_title "
               "only, refused",
            kind != nullptr ? kind : "?");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a minor title was registered without a name - refused");
        return 0;
    }
    if (modId == nullptr || modId[0] == '\0') {
        Log(2, "minor title '%s' was registered outside a mod's Configure - refused", name);
        return 0;
    }
    if (fieldCount < 0 || (fieldCount > 0 && fields == nullptr)) {
        Log(2, "minor title '%s' (mod '%s') was registered with no field array - refused", name,
            modId);
        return 0;
    }
    NoteContentDeclared(modId, "minor_titles", name);
    if (!MinorTitleBodiesPaired(holdBody, holdState) ||
        !MinorTitleBodiesPaired(grantBody, grantState) ||
        !MinorTitleBodiesPaired(gainBody, gainState) ||
        !MinorTitleBodiesPaired(loseBody, loseState)) {
        Log(2, "minor title '%s' (mod '%s'): a clause needs a body and its state - refused", name,
            modId);
        return 0;
    }
    if (!MinorTitleRegisterWired(modId)) return 0;
    if (MinorTitleNamePending(name)) {
        Log(2, "minor title '%s' (mod '%s') is already declared by this build - one line, refused",
            name, modId);
        return 0;
    }

    PendingContentDeclaration declaration;
    declaration.kind = "minor_title";
    declaration.modId = modId;
    declaration.name = name;
    declaration.order = order;
    declaration.hasOrder = hasOrder != 0;
    for (int index = 0; index < fieldCount; ++index) {
        const ck2net::content::DeclaredField& wire = fields[index];
        if (wire.field == nullptr || wire.field[0] == '\0') {
            Log(2, "minor title '%s' (mod '%s') refused: a field has no name", name, modId);
            return 0;
        }
        const ck2net::Ck2NetFieldDesc* row = FindMinorTitleField(wire.field);
        if (row == nullptr) {
            Log(2, "minor title '%s' (mod '%s') refused: field '%s' has no row in the minor_title "
                   "content table, so nothing can place it",
                name, modId, wire.field);
            return 0;
        }
        if (row->type == ck2net::Ck2NetValueType::ClauseTrigger ||
            row->type == ck2net::Ck2NetValueType::ClauseEffect) {
            Log(2, "minor title '%s' (mod '%s') refused: field '%s' is a clause slot; set the "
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

    PendingMinorTitleRegistration pending;
    pending.modId = modId;
    pending.name = name;
    pending.holdBody = holdBody;
    pending.holdState = holdState;
    pending.grantBody = grantBody;
    pending.grantState = grantState;
    pending.gainBody = gainBody;
    pending.gainState = gainState;
    pending.loseBody = loseBody;
    pending.loseState = loseState;

    g_pendingContent.push_back(std::move(declaration));
    g_pendingMinorTitles.push_back(std::move(pending));
    NoteContentRecorded(modId, "minor_titles", name);
    Log(0, "minor title '%s' (mod '%s'): recorded for the append window (order %d; "
           "allowed_to_hold %s, allowed_to_grant %s, gain_effect %s, lose_effect %s)",
        name, modId, order, holdBody != nullptr ? "yes" : "no",
        grantBody != nullptr ? "yes" : "no", gainBody != nullptr ? "yes" : "no",
        loseBody != nullptr ? "yes" : "no");
    return 1;
}

}  // namespace ck2net_internal
