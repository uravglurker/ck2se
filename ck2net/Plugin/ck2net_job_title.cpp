#include "ck2net_internal.h"

namespace ck2net_internal {

namespace {

const ck2net::Ck2NetFieldDesc* FindJobTitleField(const char* script) {
    if (script == nullptr) return nullptr;
    for (std::uint32_t index = 0; index < jobtitlekind::kFieldCount; ++index) {
        if (std::strcmp(jobtitlekind::kFields[index].script, script) == 0)
            return &jobtitlekind::kFields[index];
    }
    return nullptr;
}

void ClauseRefuse(const char* modId, const char* kind, const char* name, const char* field,
                  const char* what) {
    Log(2, "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: field '%s' %s",
        modId != nullptr && modId[0] != '\0' ? modId : "?", kind != nullptr ? kind : "?",
        name != nullptr && name[0] != '\0' ? name : "?",
        field != nullptr && field[0] != '\0' ? field : "?", what);
}

bool BodiesPaired(void* body, void* state) {
    return (body == nullptr) == (state == nullptr);
}

bool JobTitleNamePending(const char* name) {
    for (const PendingJobTitleRegistration& pending : g_pendingJobTitles) {
        if (pending.name == name) return true;
    }
    return false;
}

bool JobTitleWired(const char* modId) {
    if (g_clause == nullptr || g_pushBack == nullptr) {
        Log(2, "job title registration (mod '%s'): the clause class or the children push_back did "
               "not resolve in this load - refused",
            modId);
        return false;
    }
    const bool haveCtor = ContentResolveId(jobtitlekind::kCtorId) != nullptr;
    const bool haveInsert = ContentResolveId(jobtitlekind::kInsertId) != nullptr;
    const bool havePush = ContentResolveId(jobtitlekind::kPushId) != nullptr;
    const bool haveDb = ContentResolveRva(jobtitlekind::kRegistryRva) != nullptr;
    if (!haveDb) {
        Log(2, "job title registration (mod '%s'): the title database rva 0x%x is outside this "
               "process's main module - the game's title database is not here, so the definition "
               "is refused",
            modId, jobtitlekind::kRegistryRva);
        return false;
    }
    if (!haveCtor || !haveInsert || !havePush) {
        Log(2, "job title registration (mod '%s'): a destination class did not resolve (ctor %d, "
               "insert %d, push %d, title database %d) - refused",
            modId, haveCtor ? 1 : 0, haveInsert ? 1 : 0, havePush ? 1 : 0, haveDb ? 1 : 0);
        return false;
    }
    return true;
}

void DestroyCompoundChildren(unsigned char* container) {
    auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
    auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
    if (begin != nullptr && end != nullptr && end >= begin) {
        for (auto** child = begin; child < end; ++child) {
            if (*child == nullptr) continue;
            void** vtable = *reinterpret_cast<void***>(*child);
            if (vtable == nullptr || vtable[0] == nullptr) continue;
            auto destroy = reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0]);
            destroy(*child, 1);
        }
    }
    *reinterpret_cast<void**>(container + kBlockChildrenOffset + 8) = begin;
}

bool CheckClauseContainer(const ck2net::Ck2NetKindDesc& kind, const ck2net::Ck2NetFieldDesc& field, void* object,
                          const char* modId, const char* name) {
    if (object == nullptr) {
        ClauseRefuse(modId, kind.kind, name, field.script, "target definition is null");
        return false;
    }
    if (field.offset + 0x60 > kind.size) {
        ClauseRefuse(modId, kind.kind, name, field.script, "clause slot exceeds the object");
        return false;
    }
    auto* container = static_cast<unsigned char*>(object) + field.offset;
    void* classWord = *reinterpret_cast<void**>(container);
    if (classWord == nullptr) {
        char what[96];
        std::snprintf(what, sizeof(what), "the clause block at +0x%zx has no class - bad clause target",
                      static_cast<std::size_t>(field.offset));
        ClauseRefuse(modId, kind.kind, name, field.script, what);
        return false;
    }
    std::uint32_t stamp = 0;
    std::memcpy(&stamp, container + 0x08, sizeof(stamp));
    if (stamp != 0x18eu) {
        char what[128];
        std::snprintf(what, sizeof(what),
                      "the clause block at +0x%zx has class word 0x%x, not 0x18e - bad clause target",
                      static_cast<std::size_t>(field.offset), stamp);
        ClauseRefuse(modId, kind.kind, name, field.script, what);
        return false;
    }
#if defined(CK2NET_TEST_SEAMS)
    const bool skipVtable = g_contentRegistryOverride != nullptr;
#else
    const bool skipVtable = false;
#endif
    if (!skipVtable) {
        const std::uint32_t rva = field.type == ck2net::Ck2NetValueType::ClauseTrigger
                                      ? 0xff2d40u
                                      : 0x103e330u;
        void* expected = ContentResolveRva(rva);
        if (expected != nullptr && classWord != expected) {
            char what[160];
            std::snprintf(what, sizeof(what),
                          "the clause block at +0x%zx has vtable %p, not the engine %s clause class "
                          "%p - bad clause target",
                          static_cast<std::size_t>(field.offset), classWord,
                          field.type == ck2net::Ck2NetValueType::ClauseTrigger ? "trigger" : "effect",
                          expected);
            ClauseRefuse(modId, kind.kind, name, field.script, what);
            return false;
        }
    }
    return true;
}

bool InstallClauseOnObject(const ck2net::Ck2NetKindDesc& kind, void* object, const ck2net::Ck2NetFieldDesc& field,
                           const char* modId, const char* name, int mode, void* body, void* state) {
    if (body == nullptr || state == nullptr) {
        ClauseRefuse(modId, kind.kind, name, field.script, "needs a managed body and its state");
        return false;
    }
    if (mode != 0 && mode != 1) {
        ClauseRefuse(modId, kind.kind, name, field.script, "has an unknown clause install mode");
        return false;
    }
    if (!CheckClauseContainer(kind, field, object, modId, name)) return false;

    const bool trigger = field.type == ck2net::Ck2NetValueType::ClauseTrigger ||
                         field.type == ck2net::Ck2NetValueType::ClauseTriggerPointer;
    auto* container = static_cast<unsigned char*>(object) + field.offset;
    if (mode == 1) {
        DestroyCompoundChildren(container);
    }
    unsigned char token[ck2net::kTokenRecordSize] = {};
    if (trigger) {
        const std::int32_t unknownKind = ck2net::kUnknownWordKind;
        std::memcpy(token, &unknownKind, sizeof(unknownKind));
        std::snprintf(reinterpret_cast<char*>(token) + sizeof(unknownKind),
                      ck2net::kTokenRecordSize - sizeof(unknownKind), "%s", name);
    }
    void* clause = MakeNamedClause(modId, name, trigger ? CK2NET_CLAUSE_TRIGGER : CK2NET_CLAUSE_EFFECT,
                                   body, state, trigger ? token : nullptr);
    if (clause == nullptr) {
        ClauseRefuse(modId, kind.kind, name, field.script,
                     "could not be built as a managed clause - bad clause target");
        return false;
    }
    void* child = clause;
    g_pushBack(container + kBlockChildrenOffset, &child);
    if (!VectorHas(container + kBlockChildrenOffset, clause)) {
        DestroyDecisionClause(clause);
        ClauseRefuse(modId, kind.kind, name, field.script,
                     "was not appended to its embedded clause block - bad clause target");
        return false;
    }
    Log(0, "%s '%s' (mod '%s'): %s %s clause installed in the block at +0x%zx (mode %s)",
        kind.kind, name, modId, field.script, trigger ? "trigger" : "effect",
        static_cast<std::size_t>(field.offset), mode == 0 ? "attach" : "replace");
    return true;
}

}  // namespace

// The loader's post-insert fan-out (0x140A82C30#L391-L413): six cached pointer slots follow
// +0x2c0..+0x2c5 and a voter joins the title DB voter hash at +0xb0 and vector at +0xc0.
void ContentAfterInsert(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object,
                        bool existing) {
    if (registry == nullptr || object == nullptr)
        return;
    if (std::strcmp(kind.kind, "law") == 0 || std::strcmp(kind.kind, "law_group") == 0) {
        ContentAfterInsertLawAndGroup(kind, registry, object);
        return;
    }
    if (std::strcmp(kind.kind, "offmap_power") == 0) {
        ContentAfterInsertOffmapPower(kind, registry, object, existing);
        return;
    }
    // The trait fan-out and job_title's cached-pointer/voter list are loader-after-insert work
    // that is not idempotent, so a modify-existing write does not re-run them.
    if (existing)
        return;
    if (std::strcmp(kind.kind, "culture") == 0) {
        ContentAfterInsertCulture(kind, registry, object);
        return;
    }
    if (std::strcmp(kind.kind, "religion") == 0) {
        ContentAfterInsertReligion(kind, registry, object, false);
        return;
    }
    if (std::strcmp(kind.kind, "trait") == 0) {
        ContentAfterInsertTrait(kind, registry, object);
        return;
    }
    if (std::strcmp(kind.kind, "cb_type") == 0) {
        ContentAfterInsertCbType(kind, registry, object);
        return;
    }
    if (std::strcmp(kind.kind, "objective") == 0) {
        ContentAfterInsertObjective(kind, registry, object);
        return;
    }
    if (std::strcmp(kind.kind, "job_title") != 0)
        return;
    auto* database = static_cast<unsigned char*>(registry) - kind.registry.add;
    auto* title = static_cast<unsigned char*>(object);
    for (std::size_t index = 0; index < 6; ++index) {
        const std::size_t flagOffset = 0x2c0 + index;
        const std::size_t cacheOffset = 0x130 + index * sizeof(void*);
        if (title[flagOffset] != 0) std::memcpy(database + cacheOffset, &object, sizeof(object));
    }
    if (title[0x2be] == 0) return;
    auto insertHash = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        ContentResolveId(jobtitlekind::kInsertId));
    if (insertHash != nullptr) insertHash(database + 0xb0, object);
    PushBackFn push = g_pushBack;
    if (push == nullptr) {
        push = reinterpret_cast<PushBackFn>(ContentResolveId(jobtitlekind::kPushId));
    }
    if (push != nullptr) {
        void* value = object;
        push(database + 0xc0, &value);
    }
}

void AttachJobTitleClauses() {
    if (g_pendingJobTitles.empty()) return;
    void* registry = ContentResolveRegistry(jobtitlekind::kKind);
    if (registry == nullptr) {
        Log(2, "job titles: the title database pointer holds nothing - no clause is attached");
        return;
    }
    struct Slot {
        const char* field;
        void* PendingJobTitleRegistration::*body;
        void* PendingJobTitleRegistration::*state;
    };
    const Slot slots[6] = {
        {"allow", &PendingJobTitleRegistration::allowBody, &PendingJobTitleRegistration::allowState},
        {"dismiss_trigger", &PendingJobTitleRegistration::dismissBody,
         &PendingJobTitleRegistration::dismissState},
        {"gain_effect", &PendingJobTitleRegistration::gainBody, &PendingJobTitleRegistration::gainState},
        {"lose_effect", &PendingJobTitleRegistration::loseBody, &PendingJobTitleRegistration::loseState},
        {"retire_effect", &PendingJobTitleRegistration::retireBody,
         &PendingJobTitleRegistration::retireState},
        {"death_effect", &PendingJobTitleRegistration::deathBody, &PendingJobTitleRegistration::deathState},
    };
    for (const PendingJobTitleRegistration& pending : g_pendingJobTitles) {
        void* object = ContentFindName(jobtitlekind::kKind, registry, pending.name.c_str());
        if (object == nullptr) {
            Log(2, "job title '%s' (mod '%s'): the definition is not in the registry after the "
                   "append (the applier refused it) - no clause is attached",
                pending.name.c_str(), pending.modId.c_str());
            continue;
        }
        for (const Slot& slot : slots) {
            void* body = pending.*(slot.body);
            void* state = pending.*(slot.state);
            if (body == nullptr) continue;
            const ck2net::Ck2NetFieldDesc* field = FindJobTitleField(slot.field);
            if (field == nullptr) continue;
            InstallClauseOnObject(jobtitlekind::kKind, object, *field, pending.modId.c_str(),
                                  pending.name.c_str(), 0, body, state);
        }
    }
}

unsigned char __cdecl TableRegisterJobTitle(
    const char* kind, const char* modId, const char* name, int order, int hasOrder,
    const ck2net::content::DeclaredField* fields, int fieldCount, void* allowBody, void* allowState,
    void* dismissBody, void* dismissState, void* gainBody, void* gainState, void* loseBody,
    void* loseState, void* retireBody, void* retireState, void* deathBody, void* deathState) {
    if (kind == nullptr || kind[0] == '\0' || std::strcmp(kind, "job_title") != 0) {
        Log(2, "a job-title registration named the kind '%s' - this entry registers job_title only, "
               "refused",
            kind != nullptr ? kind : "?");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a job title was registered without a name - refused");
        return 0;
    }
    if (modId == nullptr || modId[0] == '\0') {
        Log(2, "job title '%s' was registered outside a mod's Configure - refused", name);
        return 0;
    }
    if (fieldCount < 0 || (fieldCount > 0 && fields == nullptr)) {
        Log(2, "job title '%s' (mod '%s') was registered with no field array - refused", name, modId);
        return 0;
    }
    NoteContentDeclared(modId, "job_titles", name);
    if (!BodiesPaired(allowBody, allowState) || !BodiesPaired(dismissBody, dismissState) ||
        !BodiesPaired(gainBody, gainState) || !BodiesPaired(loseBody, loseState) ||
        !BodiesPaired(retireBody, retireState) || !BodiesPaired(deathBody, deathState)) {
        Log(2, "job title '%s' (mod '%s'): a clause needs a body and its state - refused", name,
            modId);
        return 0;
    }
    if (!JobTitleWired(modId)) return 0;
    if (JobTitleNamePending(name)) {
        Log(2, "ck2se: content: mod '%s' kind 'job_title' declaration '%s' refused: name already "
               "declared by this build",
            modId, name);
        return 0;
    }

    PendingContentDeclaration declaration;
    declaration.kind = "job_title";
    declaration.modId = modId;
    declaration.name = name;
    declaration.order = order;
    declaration.hasOrder = hasOrder != 0;
    for (int index = 0; index < fieldCount; ++index) {
        const ck2net::content::DeclaredField& wire = fields[index];
        if (wire.field == nullptr || wire.field[0] == '\0') {
            Log(2, "ck2se: content: mod '%s' kind 'job_title' declaration '%s' refused: a field has "
                   "no name",
                modId, name);
            return 0;
        }
        const ck2net::Ck2NetFieldDesc* row = FindJobTitleField(wire.field);
        if (row == nullptr) {
            char what[128];
            std::snprintf(what, sizeof(what), "is not in the job_title descriptor");
            ClauseRefuse(modId, "job_title", name, wire.field, what);
            return 0;
        }
        if (row->type == ck2net::Ck2NetValueType::ClauseTrigger ||
            row->type == ck2net::Ck2NetValueType::ClauseEffect) {
            ClauseRefuse(modId, "job_title", name, wire.field,
                         "is a clause slot; set the clause body instead of a field");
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

    PendingJobTitleRegistration pending;
    pending.modId = modId;
    pending.name = name;
    pending.allowBody = allowBody;
    pending.allowState = allowState;
    pending.dismissBody = dismissBody;
    pending.dismissState = dismissState;
    pending.gainBody = gainBody;
    pending.gainState = gainState;
    pending.loseBody = loseBody;
    pending.loseState = loseState;
    pending.retireBody = retireBody;
    pending.retireState = retireState;
    pending.deathBody = deathBody;
    pending.deathState = deathState;

    g_pendingContent.push_back(std::move(declaration));
    g_pendingJobTitles.push_back(std::move(pending));
    NoteContentRecorded(modId, "job_titles", name);
    Log(0, "job title '%s' (mod '%s'): recorded for the append window (allow %s, dismiss_trigger "
           "%s, gain_effect %s, lose_effect %s, retire_effect %s, death_effect %s)",
        name, modId, allowBody != nullptr ? "yes" : "no", dismissBody != nullptr ? "yes" : "no",
        gainBody != nullptr ? "yes" : "no", loseBody != nullptr ? "yes" : "no",
        retireBody != nullptr ? "yes" : "no", deathBody != nullptr ? "yes" : "no");
    return 1;
}

unsigned char __cdecl TableSetDefinitionClause(const char* kind, const char* modId,
                                               const char* name, const char* field, int mode,
                                               void* body, void* state) {
    if (kind == nullptr || kind[0] == '\0' || modId == nullptr || modId[0] == '\0' ||
        name == nullptr || name[0] == '\0' || field == nullptr || field[0] == '\0' ||
        body == nullptr || state == nullptr) {
        Log(2, "a clause install is missing its kind, mod, definition, field, body or state - "
               "refused");
        return 0;
    }
    if (mode != 0 && mode != 1) {
        ClauseRefuse(modId, kind, name, field, "has an unknown clause install mode");
        return 0;
    }
    for (const PendingDefinitionClause& pending : g_pendingDefinitionClauses) {
        if (pending.modId == modId && pending.kind == kind && pending.name == name &&
            pending.field == field) {
            ClauseRefuse(modId, kind, name, field, "is already declared by this build");
            return 0;
        }
    }
    PendingDefinitionClause pending;
    pending.kind = kind;
    pending.modId = modId;
    pending.name = name;
    pending.field = field;
    pending.mode = mode;
    pending.body = body;
    pending.state = state;
    g_pendingDefinitionClauses.push_back(std::move(pending));
    Log(0, "clause install recorded: mod '%s' kind '%s' definition '%s' field '%s' mode %s",
        modId, kind, name, field, mode == 0 ? "attach" : "replace");
    return 1;
}

void ApplyPendingDefinitionClauses() {
    for (const PendingDefinitionClause& pending : g_pendingDefinitionClauses) {
        const ck2net::Ck2NetKindDesc* kind = ContentKindDesc(pending.kind.c_str());
        if (kind == nullptr) {
            ClauseRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                         pending.field.c_str(), "names a kind that is not in this build");
            continue;
        }
        const ck2net::Ck2NetFieldDesc* row = nullptr;
        for (std::uint32_t index = 0; index < kind->fieldCount; ++index) {
            if (std::strcmp(kind->fields[index].script, pending.field.c_str()) == 0) {
                row = &kind->fields[index];
                break;
            }
        }
        // council_voting's keyed trigger map: each entry arrives as triggers.<key> and maps to
        // the descriptor's trigger-map row at +0x38 (the key default lives at +0x50).
        const bool councilTrigger =
            std::strcmp(pending.kind.c_str(), "council_voting") == 0 &&
            std::strncmp(pending.field.c_str(), "triggers.", 9) == 0;
        std::string triggerKey;
        if (councilTrigger) {
            triggerKey = pending.field.substr(9);
            const ck2net::Ck2NetFieldDesc* mapRow = nullptr;
            for (std::uint32_t index = 0; index < kind->fieldCount; ++index) {
                if (std::strcmp(kind->fields[index].script, "triggers") == 0) {
                    mapRow = &kind->fields[index];
                    break;
                }
            }
            if (mapRow == nullptr ||
                mapRow->type != ck2net::Ck2NetValueType::TriggerMap || triggerKey.empty()) {
                ClauseRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                             pending.field.c_str(), "is not a valid council_voting trigger-map key");
                continue;
            }
            row = mapRow;
        }
        if (row == nullptr) {
            ClauseRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                         pending.field.c_str(), "is not a field of the kind's descriptor");
            continue;
        }
        const bool pointerTrigger =
            row->type == ck2net::Ck2NetValueType::ClauseTriggerPointer;
        if (!councilTrigger &&
            row->type != ck2net::Ck2NetValueType::ClauseTrigger &&
            row->type != ck2net::Ck2NetValueType::ClauseEffect && !pointerTrigger) {
            ClauseRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                         pending.field.c_str(), "is not an embedded trigger or effect clause slot");
            continue;
        }
        if ((pending.kind == "law" || pending.kind == "government" ||
             pending.kind == "retinue_subunit" || pending.kind == "wonder" ||
             pending.kind == "wonder_upgrade" || pending.kind == "succession_voting" ||
             pending.kind == "trait" || pending.kind == "council_position" ||
             pending.kind == "cb_type" || pending.kind == "objective" ||
             pending.kind == "execution_method" || pending.kind == "artifact" ||
             pending.kind == "bloodline" || pending.kind == "council_voting") &&
            !ContentDeclarationAccepted(pending.kind.c_str(), pending.modId.c_str(),
                                        pending.name.c_str())) {
            Log(1, "%s '%s' (mod '%s'): clause '%s' not applied because its declaration "
                   "was refused",
                pending.kind.c_str(), pending.name.c_str(), pending.modId.c_str(),
                pending.field.c_str());
            continue;
        }
        void* registry = ContentResolveRegistry(*kind);
        if (registry == nullptr) {
            ClauseRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                         pending.field.c_str(),
                         "cannot resolve the kind's registry in this process");
            continue;
        }
        void* object = ContentFindName(*kind, registry, pending.name.c_str());
        if (object == nullptr) {
            if (pending.kind == "holding_type") {
                ClauseRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                             pending.field.c_str(),
                             "names no shipped holding type - a holding type cannot be added "
                             "(the fixed 9-slot array holds only the nine shipped types)");
            } else {
                ClauseRefuse(pending.modId.c_str(), pending.kind.c_str(), pending.name.c_str(),
                             pending.field.c_str(), "target definition is not in the registry");
            }
            continue;
        }
        const bool installed =
            councilTrigger
                ? InstallCouncilVotingTrigger(static_cast<unsigned char*>(object),
                                              pending.modId.c_str(), pending.name.c_str(),
                                              triggerKey.c_str(), pending.body, pending.state,
                                              pending.mode == 1)
                : pointerTrigger
                      ? ContentInstallPointerTrigger(static_cast<unsigned char*>(object),
                                                     pending.modId.c_str(), pending.kind.c_str(),
                                                     pending.name.c_str(), row->script, row->offset,
                                                     pending.body, pending.state,
                                                     pending.mode == 1)
                      : InstallClauseOnObject(*kind, object, *row, pending.modId.c_str(),
                                              pending.name.c_str(), pending.mode, pending.body,
                                              pending.state);
        if (installed) g_definitionClausesApplied += 1;
    }
}

}  // namespace ck2net_internal
