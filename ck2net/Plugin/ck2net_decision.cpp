#include "ck2net_internal.h"
#include "ck2net_character_internal.h"
#include "ck2net_decision_tooltips.h"

#include <algorithm>
#include <vector>

namespace ck2net_internal {

// The decision HTTP route's resolved engine bodies (ids in ck2net_ids.h). Null on a load
// where a body did not resolve: the routes fail closed with 503, registration still works.
using DecisionEvalFn = unsigned char(__cdecl*)(void*, void*);
using DecisionTargetListFn = void(__cdecl*)(void*, void*, int);
using DecisionCommandCtorFn = void*(__cdecl*)(void*, void*, void*, unsigned char);
using DecisionMapFindFn = void*(__cdecl*)(void*, void*);
using DecisionSubmitFn = void (*)(void*, void*);
inline DecisionEvalFn g_decisionPotential = nullptr;
inline DecisionEvalFn g_decisionAllow = nullptr;
inline DecisionTargetListFn g_decisionTargetList = nullptr;
inline DecisionCommandCtorFn g_decisionCommandCtor = nullptr;
inline DecisionMapFindFn g_decisionMapFind = nullptr;
inline DecisionSubmitFn g_decisionSubmit = nullptr;
inline bool g_decisionRouteWired = false;

namespace {

// One section: the block word's token id, the pair inside the 0x328-byte manager it files into,
// the name the loader's arm is spelled with, and the ctor flag index that sets the object's own
// section byte (-1 for a section whose flag the ctor does not carry).
struct DecisionSection {
    int token;
    const char* name;
    std::size_t pairOffset;
    int ctorFlag;
};

constexpr DecisionSection kDecisionSections[] = {
    {kDecisionSectionTokenDecisions, "decisions", kDecisionSectionPairDecisions, -1},
    {kDecisionSectionTokenPlot, "plot_decisions", kDecisionSectionPairPlot, -1},
    {kDecisionSectionTokenSociety, "society_decisions", kDecisionSectionPairSociety, -1},
    {kDecisionSectionTokenOffmap, "offmap_decisions", kDecisionSectionPairOffmap, -1},
    {kDecisionSectionTokenDynasty, "dynasty_decisions", kDecisionSectionPairDynasty, 4},
    {kDecisionSectionTokenVassal, "vassal_decisions", kDecisionSectionPairVassal, 5},
    {kDecisionSectionTokenHolyOrder, "holy_order_decisions", kDecisionSectionPairHolyOrder, 6},
    {kDecisionSectionTokenTargetted, "targetted_decisions", kDecisionSectionPairTargeted, 7},
    {kDecisionSectionTokenTitle, "title_decisions", kDecisionSectionPairTitle, 8},
    {kDecisionSectionTokenSettlement, "settlement_decisions", kDecisionSectionPairSettlement, 9},
    {kDecisionSectionTokenTradePost, "trade_post_decisions", kDecisionSectionPairTradePost, 10},
    {kDecisionSectionTokenFort, "fort_decisions", kDecisionSectionPairFort, 11},
    {kDecisionSectionTokenHospital, "hospital_decisions", kDecisionSectionPairHospital, 12},
    {kDecisionSectionTokenTargeted, "targeted_decisions", kDecisionSectionPairTargeted, 7},
};

const DecisionSection* FindSection(int token) {
    for (const DecisionSection& section : kDecisionSections) {
        if (section.token == token) return &section;
    }
    return nullptr;
}

// A script word's token id through the engine's interner, as a 0x20 std::string the call can read.
bool InternWord(const char* word, std::int32_t* outToken) {
    if (word == nullptr || word[0] == '\0' || g_decisionTokenId == nullptr || g_assign == nullptr)
        return false;
    alignas(16) unsigned char text[0x20] = {};
    *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
    g_assign(text, word, std::strlen(word));
    *outToken = static_cast<std::int32_t>(g_decisionTokenId(text));
    return true;
}

// The token table's non-inserting lookup (0x1401849A0, the probe the interner runs first):
// -1 for a word the table does not already hold. The interner itself would allocate a fresh
// token for any typo, so the probe is what tells a scope word the engine knows from one it does not.
bool KnownScopeWord(const char* word) {
    if (word == nullptr || word[0] == '\0' || g_decisionTokenProbe == nullptr ||
        g_decisionTokenMap == nullptr)
        return false;
    int token = -1;
    __try {
        token = g_decisionTokenProbe(g_decisionTokenMap, word);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        token = -1;
    }
    return token >= 0;
}

// One scope-name slot: intern the known word, map it through the parser's own scope -> int map
// (0x140469990), and write it. An unknown word is one line and no write.
void WriteScopeSlot(unsigned char* bytes, const char* decisionName, const char* modId,
                    const char* word, std::size_t offset, const char* label,
                    const char** reported, int* reportedCount) {
    if (word == nullptr || word[0] == '\0') return;
    if (!KnownScopeWord(word)) {
        bool already = false;
        for (int index = 0; index < *reportedCount; ++index) {
            if (std::strcmp(reported[index], word) == 0) already = true;
        }
        if (!already) {
            Log(2, "decision '%s' (mod '%s'): %s '%s' is not a scope name the engine knows - "
                   "the slot is left unchanged",
                decisionName, modId, label, word);
            if (*reportedCount < 4) reported[(*reportedCount)++] = word;
        }
        return;
    }
    std::int32_t token = 0;
    if (!InternWord(word, &token) || g_decisionTargetFilter == nullptr) {
        Log(2, "decision '%s' (mod '%s'): %s '%s' could not be read (the token interner or the "
               "scope map did not resolve) - the slot is left unchanged",
            decisionName, modId, label, word);
        return;
    }
    *reinterpret_cast<std::int32_t*>(bytes + offset) = g_decisionTargetFilter(token);
}

}  // namespace

// Both or nothing: the window reads only the vector, every by-name path only the map (0x14046BE80#L830-L831).
// `spec` is null for the plain entry (section `decisions`, no target slots); the scoped entry
// passes the block's own section word and the five slots the targeted families carry.
unsigned char RegisterDecisionImpl(const char* name, void* potentialBody, void* potentialState,
                                   void* allowBody, void* allowState, void* effectBody,
                                   void* effectState, const DecisionScopeSpec* spec) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";
    NoteContentDeclared(modId, "decisions", name);

    if (!g_decisionWired) {
        Log(2, "decision '%s' (mod '%s') registered, but the decision engine is not wired in "
               "this load - nothing built",
            name != nullptr ? name : "?", modId);
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a decision was registered without a name - refused");
        return 0;
    }
    if (g_currentMod[0] == '\0') {
        Log(2, "decision '%s' registered outside a mod's Configure - refused", name);
        return 0;
    }

    const char* problem = ck2net::KeyTextProblem(name);
    if (problem != nullptr) {
        Log(2, "decision '%s' (mod '%s') is not a usable name: '%s' %s", name, modId, name,
            problem);
        return 0;
    }
    if (FindDecision(name) != nullptr) {
        Log(2, "decision '%s' is already defined (mod '%s') - refused", name, modId);
        return 0;
    }
    try {
        g_decisions.reserve(g_decisions.size() + 1);
    } catch (...) {
        Log(2, "decision '%s' (mod '%s'): no memory for the host table (%zu entries) - refused",
            name, modId, g_decisions.size());
        return 0;
    }
    if ((allowBody != nullptr || effectBody != nullptr) && g_pushBack == nullptr) {
        Log(2, "decision '%s' (mod '%s') asks for an allow or effect slot, but the children "
               "push_back is not resolved - nothing built",
            name, modId);
        return 0;
    }

    // The block's own word decides the section pair and the object's section byte
    // (0x14046BE80#L491-L612). A word the engine's loader does not carry is one line.
    const DecisionSection* section = &kDecisionSections[0];
    if (spec != nullptr) {
        const DecisionSection* found = FindSection(spec->sectionToken);
        if (found == nullptr) {
            Log(2, "decision '%s' (mod '%s'): section token %d is not a decision block the loader "
                   "carries - refused",
                name, modId, spec->sectionToken);
            return 0;
        }
        section = found;
    }

    const bool hasTargetSlot =
        spec != nullptr && (spec->fromPotentialBody != nullptr ||
                            spec->thirdPartyPotentialBody != nullptr ||
                            spec->thirdPartyAllowBody != nullptr ||
                            spec->thirdPartyScoreBody != nullptr ||
                            spec->thirdPartyScoreSpecCount > 0 || spec->acceptanceBody != nullptr ||
                            spec->acceptanceSpecCount > 0);
    // The one refusal: a target slot on the plain `decisions` block. This is the host's policy, not a
    // parse rule - the engine only warns, and only when filter is 0 (self) - but a slot there is a slot
    // nothing reads. Any other section carries a target (a title, a settlement, a third party, a plot),
    // so a target slot there is written where the parser writes it.
    if (hasTargetSlot && section->pairOffset == kDecisionSectionPairDecisions) {
        Log(2, "decision '%s' (mod '%s'): from_potential / third_party_* / ai_acceptance need a "
               "target scope, but its section is '%s' - refused by this host, because nothing in "
               "that view has a target; the engine itself only warns, and only when filter is 0 "
               "(its 'use potential instead' line, 0x140466EC0#L19-L21); set Decision.Section to "
               "a title, settlement or targetted block",
            name, modId, section->name);
        return 0;
    }

    void* manager = DecisionManager();
    if (manager == nullptr) {
        Log(2, "decision '%s' (mod '%s'): the decision manager is unavailable - nothing built",
            name, modId);
        return 0;
    }

// An empty listing vector (a manager the lazy getter made but never filled) means no data load ran.
    auto* managerBytes = static_cast<unsigned char*>(manager);
    auto** familyBegin =
        *reinterpret_cast<void***>(managerBytes + kDecisionManagerVectorOffset);
    auto** familyEnd =
        *reinterpret_cast<void***>(managerBytes + kDecisionManagerVectorOffset + 8);
    if (familyBegin == nullptr || familyEnd == nullptr || familyBegin == familyEnd) {
        Log(2, "decision '%s' (mod '%s'): the decision manager's listing vector is empty - "
               "nothing built",
            name, modId);
        return 0;
    }

// The value object takes a token record {u32 id; char text[512]}; id 0xF marks a word absent from the token table.
    unsigned char token[ck2net::kTokenRecordSize] = {};
    const std::int32_t unknownKind = ck2net::kUnknownWordKind;
    std::memcpy(token, &unknownKind, sizeof(unknownKind));
    std::snprintf(reinterpret_cast<char*>(token) + sizeof(unknownKind),
                  ck2net::kTokenRecordSize - sizeof(unknownKind), "%s", name);

    void* potential =
        MakeDecisionClause(name, CK2NET_CLAUSE_TRIGGER, potentialBody, potentialState, token);
    void* allow = MakeDecisionClause(name, CK2NET_CLAUSE_TRIGGER, allowBody, allowState, token);
    void* effect = MakeDecisionClause(name, CK2NET_CLAUSE_EFFECT, effectBody, effectState, nullptr);

    if ((potentialBody != nullptr && potential == nullptr) ||
        (allowBody != nullptr && allow == nullptr) || (effectBody != nullptr && effect == nullptr)) {
        Log(2, "decision '%s' (mod '%s'): a clause could not be built - nothing registered", name,
            modId);
        DestroyDecisionClause(potential);
        DestroyDecisionClause(allow);
        DestroyDecisionClause(effect);
        return 0;
    }

    // The five target slots. from_potential and third_party_potential are lazily built 0x60
    // CClauses the parser stores as pointers (0x140466370#L219-L233, #L329-L339); third_party_allow
    // is the inline block the ctor built at +0x3c8 (#L340-L342); the two weighted blocks are the
    // ctor's own at +0x728 and +0x7b8 (#L354-L356, case 14000).
    void* fromPotential = nullptr;
    void* thirdPartyPotential = nullptr;
    void* thirdPartyAllow = nullptr;
    if (spec != nullptr) {
        fromPotential = MakeDecisionClause(name, CK2NET_CLAUSE_TRIGGER, spec->fromPotentialBody,
                                           spec->fromPotentialState, token);
        thirdPartyPotential =
            MakeDecisionClause(name, CK2NET_CLAUSE_TRIGGER, spec->thirdPartyPotentialBody,
                               spec->thirdPartyPotentialState, token);
        thirdPartyAllow = MakeDecisionClause(name, CK2NET_CLAUSE_TRIGGER, spec->thirdPartyAllowBody,
                                             spec->thirdPartyAllowState, token);
        if ((spec->fromPotentialBody != nullptr && fromPotential == nullptr) ||
            (spec->thirdPartyPotentialBody != nullptr && thirdPartyPotential == nullptr) ||
            (spec->thirdPartyAllowBody != nullptr && thirdPartyAllow == nullptr)) {
            Log(2, "decision '%s' (mod '%s'): a target clause could not be built - nothing "
                   "registered",
                name, modId);
            DestroyDecisionClause(potential);
            DestroyDecisionClause(allow);
            DestroyDecisionClause(effect);
            DestroyDecisionClause(fromPotential);
            DestroyDecisionClause(thirdPartyPotential);
            DestroyDecisionClause(thirdPartyAllow);
            return 0;
        }
    }

    void* memory = g_decisionAlloc(kDecisionSize);
    if (memory == nullptr) {
        Log(2, "decision '%s' (mod '%s'): no memory for the %zu byte object - nothing "
               "registered",
            name, modId, kDecisionSize);
        DestroyDecisionClause(potential);
        DestroyDecisionClause(allow);
        DestroyDecisionClause(effect);
        DestroyDecisionClause(fromPotential);
        DestroyDecisionClause(thirdPartyPotential);
        DestroyDecisionClause(thirdPartyAllow);
        return 0;
    }

    std::string decisionName(name);
    // The ctor takes one byte per section (0x140464340#L104-L116): param_3..param_15 land at
    // +0x910..+0x91c in order. A section with no flag passes thirteen zeros; plot's byte at
    // +0x91f is the loader's own post-ctor write (0x14046BE80#L834).
    unsigned char ctorFlags[13] = {};
    if (section->ctorFlag >= 0 && section->ctorFlag < 13) {
        ctorFlags[section->ctorFlag] = 1;
    }
    void* object = g_decisionCtor(memory, &decisionName, ctorFlags[0], ctorFlags[1], ctorFlags[2],
                                  ctorFlags[3], ctorFlags[4], ctorFlags[5], ctorFlags[6],
                                  ctorFlags[7], ctorFlags[8], ctorFlags[9], ctorFlags[10],
                                  ctorFlags[11], ctorFlags[12]);
    if (object == nullptr || *static_cast<void**>(object) != g_decisionVtable) {
        Log(2, "decision '%s' (mod '%s'): the ctor did not produce the resolved vtable (got "
               "%p, expected %p) - nothing registered",
            name, modId, object != nullptr ? *static_cast<void**>(object) : nullptr,
            g_decisionVtable);
        g_decisionFree(memory);
        DestroyDecisionClause(potential);
        DestroyDecisionClause(allow);
        DestroyDecisionClause(effect);
        DestroyDecisionClause(fromPotential);
        DestroyDecisionClause(thirdPartyPotential);
        DestroyDecisionClause(thirdPartyAllow);
        return 0;
    }
    auto* bytes = static_cast<unsigned char*>(object);
    if (section->token == kDecisionSectionTokenPlot) bytes[kDecisionPlotFlagOffset] = 1;

    if (potential != nullptr) {
        *reinterpret_cast<void**>(bytes + kDecisionPotentialOffset) = potential;
    }
    if (allow != nullptr) {
        void* child = allow;
        g_pushBack(bytes + kDecisionAllowOffset + kBlockChildrenOffset, &child);
    }
    if (effect != nullptr) {
        void* child = effect;
        g_pushBack(bytes + kDecisionEffectOffset + kBlockChildrenOffset, &child);
    }
    bool targetOwned = true;
    if (fromPotential != nullptr) {
        *reinterpret_cast<void**>(bytes + kDecisionFromPotentialOffset) = fromPotential;
    }
    if (thirdPartyPotential != nullptr) {
        *reinterpret_cast<void**>(bytes + kDecisionThirdPartyPotentialOffset) = thirdPartyPotential;
    }
    if (thirdPartyAllow != nullptr) {
        void* child = thirdPartyAllow;
        g_pushBack(bytes + kDecisionThirdPartyAllowOffset + kBlockChildrenOffset, &child);
        targetOwned = VectorHas(bytes + kDecisionThirdPartyAllowOffset + kBlockChildrenOffset,
                                thirdPartyAllow);
    }

    // The four filter slots: the known word interns, then the parser's own scope -> int map
    // answers (0x140466370#L269, #L285, #L302, #L306). A null or unknown word leaves the ctor's
    // default, one line for the unknown word.
    if (spec != nullptr) {
        struct FilterSlot {
            const char* word;
            std::size_t offset;
            const char* name;
        };
        const FilterSlot filters[] = {
            {spec->filter, kDecisionFilterOffset, "filter"},
            {spec->aiTargetFilter, kDecisionAiTargetFilterOffset, "ai_target_filter"},
            {spec->thirdPartyFilter, kDecisionThirdPartyFilterOffset, "third_party_filter"},
            {spec->aiThirdPartyFilter, kDecisionAiThirdPartyFilterOffset, "ai_third_party_filter"},
        };
        const char* reported[4] = {};
        int reportedCount = 0;
        for (const FilterSlot& filter : filters) {
            WriteScopeSlot(bytes, name, modId, filter.word, filter.offset, filter.name, reported,
                           &reportedCount);
        }
        if (targetOwned) {
            if (spec->thirdPartyFrom >= 0) {
                *reinterpret_cast<std::int32_t*>(bytes + kDecisionThirdPartyFromOffset) =
                    spec->thirdPartyFrom;
            }
            if (spec->showThirdPartyScore >= 0) {
                bytes[kDecisionShowThirdPartyScoreOffset] =
                    static_cast<unsigned char>(spec->showThirdPartyScore);
            }
            if (spec->showThirdPartyPotential >= 0) {
                bytes[kDecisionShowThirdPartyPotentialOffset] =
                    static_cast<unsigned char>(spec->showThirdPartyPotential);
            }
            // The block carries an int at +0x88, not ai_will_do's float (0x14082ED00#L49). A factor
            // of 0 is legal ("never offer" / "never accept"), so the sentinel is -1, not 0.
            const float scoreFactor = static_cast<float>(spec->thirdPartyScoreFactor);
            const float acceptanceFactor = static_cast<float>(spec->acceptanceFactor);
            if (spec->thirdPartyScoreBody != nullptr || spec->thirdPartyScoreSpecCount > 0 ||
                spec->thirdPartyScoreFactor >= 0) {
                targetOwned = SetScoreBlock(
                    bytes + kDecisionThirdPartyScoreOffset, name, "third_party_score", modId,
                    scoreFactor, spec->thirdPartyScoreBody, spec->thirdPartyScoreState,
                    spec->thirdPartyScoreSpecs, spec->thirdPartyScoreSpecCount, false);
            }
            if (targetOwned && (spec->acceptanceBody != nullptr ||
                                spec->acceptanceSpecCount > 0 || spec->acceptanceFactor >= 0)) {
                targetOwned = SetScoreBlock(
                    bytes + kDecisionAiAcceptanceOffset, name, "ai_acceptance", modId,
                    acceptanceFactor, spec->acceptanceBody, spec->acceptanceState,
                    spec->acceptanceSpecs, spec->acceptanceSpecCount, false);
                if (targetOwned) {
                    auto* acceptance = bytes + kDecisionAiAcceptanceOffset;
                    *reinterpret_cast<std::int32_t*>(acceptance +
                                                     kDecisionAcceptanceThresholdOffset) =
                        spec->acceptanceThreshold;
                    if (spec->acceptanceShowMaybe >= 0) {
                        acceptance[kDecisionAcceptanceShowMaybeOffset] =
                            static_cast<unsigned char>(spec->acceptanceShowMaybe);
                    }
                }
            }
        }
    }

    if (!targetOwned) {
        // The base and target clauses are already children/pointers of the object: the destructor
        // owns them now, so nothing here frees them twice.
        Log(2, "decision '%s' (mod '%s'): a target slot was not written - nothing registered",
            name, modId);
        void** vtable = *static_cast<void***>(object);
        reinterpret_cast<void* (__cdecl*)(void*, int)>(vtable[0])(object, 1);
        return 0;
    }

    const bool allowOwned =
        allow == nullptr || VectorHas(bytes + kDecisionAllowOffset + kBlockChildrenOffset, allow);
    const bool effectOwned =
        effect == nullptr || VectorHas(bytes + kDecisionEffectOffset + kBlockChildrenOffset, effect);
    if (!allowOwned || !effectOwned) {
        Log(2, "decision '%s' (mod '%s'): a clause was not appended to its block - nothing "
               "registered",
            name, modId);
        if (!allowOwned) DestroyDecisionClause(allow);
        if (!effectOwned) DestroyDecisionClause(effect);
        void** vtable = *static_cast<void***>(object);
        reinterpret_cast<void* (__cdecl*)(void*, int)>(vtable[0])(object, 1);
        return 0;
    }

// 0x14017C680 leaves RAX = the inserted node; the map's count at +0 is the insertion check.
    auto* map = managerBytes + section->pairOffset;
    const std::uint32_t mapCountBefore = *reinterpret_cast<const std::uint32_t*>(map);
    void* inserted = g_decisionMapInsert(map, object);
    const std::uint32_t mapCountAfter = *reinterpret_cast<const std::uint32_t*>(map);
    if (inserted == nullptr) {
        Log(2, "decision '%s' (mod '%s'): the by-name map insert refused - nothing registered",
            name, modId);
        void** vtable = *static_cast<void***>(object);
        reinterpret_cast<void* (__cdecl*)(void*, int)>(vtable[0])(object, 1);
        return 0;
    }
    if (mapCountAfter != mapCountBefore + 1) {
        Log(1, "decision '%s' (mod '%s'): the map insert returned a node but the count did not "
               "advance (%u -> %u)",
            name, modId, mapCountBefore, mapCountAfter);
    }

    void* value = object;
    g_decisionVectorPush(managerBytes + section->pairOffset + 0x10, &value);
    if (!VectorHas(managerBytes + section->pairOffset + 0x10, object)) {
        Log(1, "decision '%s' (mod '%s') is in the by-name map but not the '%s' listing vector - "
               "it will not appear in that view",
            name, modId, section->name);
    }

    NoteContentApplied(modId, "decisions", name);
    g_decisions.emplace_back();
    DecisionRecord& record = g_decisions.back();
    std::snprintf(record.name, sizeof(record.name), "%s", name);
    std::snprintf(record.source, sizeof(record.source), "%s", g_currentMod);
    record.object = object;
    record.potential = potential;
    record.allow = allow;
    record.effect = effect;

    if (spec == nullptr) {
        Log(0, "registered decision '%s' (mod '%s'): object %p, potential %p, allow %p, effect %p",
            name, modId, object, potential, allow, effect);
    } else {
        Log(0, "registered targeted decision '%s' (mod '%s'): object %p, section %s (0x%x), "
               "from_potential %p, third_party_potential %p, third_party_allow %p, filter %s",
            name, modId, object, section->name, section->token, fromPotential,
            thirdPartyPotential, thirdPartyAllow,
            spec->filter != nullptr ? spec->filter : "-");
    }
    return 1;
}

unsigned char __cdecl TableRegisterDecision(const char* name, void* potentialBody,
                                            void* potentialState, void* allowBody,
                                            void* allowState, void* effectBody,
                                            void* effectState) {
    return RegisterDecisionImpl(name, potentialBody, potentialState, allowBody, allowState,
                                effectBody, effectState, nullptr);
}

unsigned char __cdecl TableRegisterDecisionScoped(const char* name, void* potentialBody,
                                                  void* potentialState, void* allowBody,
                                                  void* allowState, void* effectBody,
                                                  void* effectState,
                                                  const DecisionScopeSpec* spec) {
    return RegisterDecisionImpl(name, potentialBody, potentialState, allowBody, allowState,
                                effectBody, effectState, spec);
}

// The effect tooltip wrappers: custom_tooltip (0x2E77, vtable 0x14104CFD0) and hidden_tooltip (0x2D16, 0x141040880).

void* BuildTooltipWrapper(int shape, const char* textKey) {
    const void* vtable = shape == kTooltipShapeCustom ? g_customTooltipVtable
                                                      : g_hiddenTooltipVtable;
    if (vtable == nullptr || g_decisionAlloc == nullptr || g_engine.ctorEffect == nullptr ||
        g_assign == nullptr)
        return nullptr;
    if (shape == kTooltipShapeCustom && (textKey == nullptr || textKey[0] == '\0'))
        return nullptr;

    const std::size_t size =
        shape == kTooltipShapeCustom ? kCustomTooltipSize : kHiddenTooltipSize;
    void* memory = g_decisionAlloc(size);
    if (memory == nullptr) return nullptr;
    std::memset(memory, 0, size);

    g_engine.ctorEffect(memory, nullptr, nullptr, nullptr);
    *static_cast<const void**>(memory) = vtable;

    if (shape == kTooltipShapeHidden) {
        *reinterpret_cast<unsigned char*>(static_cast<unsigned char*>(memory) +
                                          kHiddenTooltipFlagOffset) = 1;
        return memory;
    }

    auto* key = static_cast<unsigned char*>(memory) + kCustomTooltipKeyOffset;
    *reinterpret_cast<std::uint64_t*>(key + 0x10) = 0;    // std::string size
    *reinterpret_cast<std::uint64_t*>(key + 0x18) = 0xf;  // SSO capacity, as the arm writes
    key[0] = 0;
    g_assign(key, textKey, std::strlen(textKey));
    return memory;
}

// True only when the block holds exactly the one clause built here: never rewrite a tree built elsewhere.
bool BlockHoldsExactly(void* block, void* child) {
    auto* bytes = static_cast<unsigned char*>(block);
    auto** begin = *reinterpret_cast<void***>(bytes + kBlockChildrenOffset);
    auto** end = *reinterpret_cast<void***>(bytes + kBlockChildrenOffset + 8);
    return begin != nullptr && end == begin + 1 && begin[0] == child;
}

unsigned char __cdecl TableSetEffectTooltip(const char* name, int optionIndex, int shape,
                                            const char* textKey) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";

    if (g_currentMod[0] == '\0') {
        Log(2, "an effect tooltip was set outside a mod's Configure - refused");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "an effect tooltip was set without a definition name - refused");
        return 0;
    }
    if (shape != kTooltipShapeCustom && shape != kTooltipShapeHidden) {
        Log(2, "effect tooltip for '%s' (mod '%s'): shape %d is not custom_tooltip (1) or "
               "hidden_tooltip (2) - refused",
            name, modId, shape);
        return 0;
    }
    if (g_pushBack == nullptr) {
        Log(2, "effect tooltip for '%s' (mod '%s'): the children push_back is not resolved - "
               "refused",
            name, modId);
        return 0;
    }

    void* block = nullptr;
    void* oldChild = nullptr;
    EventRecord* event = nullptr;
    if (optionIndex < 0) {
        DecisionRecord* decision = FindDecision(name);
        if (decision == nullptr) {
            Log(2, "effect tooltip for '%s' (mod '%s'): no decision of that name is registered - "
                   "refused",
                name, modId);
            return 0;
        }
        if (std::strcmp(decision->source, g_currentMod) != 0) {
            Log(2, "effect tooltip for decision '%s' (mod '%s'): the decision belongs to mod "
                   "'%s' - refused",
                name, modId, decision->source);
            return 0;
        }
        block = static_cast<unsigned char*>(decision->object) + kDecisionEffectOffset;
        oldChild = decision->effect;
    } else {
        event = FindEvent(name);
        if (event == nullptr) {
            Log(2, "option tooltip for '%s' (mod '%s'): no event of that name is registered - "
                   "refused",
                name, modId);
            return 0;
        }
        if (std::strcmp(event->source, g_currentMod) != 0) {
            Log(2, "option tooltip for event '%s' (mod '%s'): the event belongs to mod '%s' - "
                   "refused",
                name, modId, event->source);
            return 0;
        }
        if (static_cast<std::size_t>(optionIndex) >= event->optionCount ||
            optionIndex >= static_cast<int>(kMaxEventOptions) ||
            event->options[optionIndex] == nullptr) {
            Log(2, "option tooltip for '%s' (mod '%s'): option %d does not exist - refused", name,
                modId, optionIndex + 1);
            return 0;
        }
        block = static_cast<unsigned char*>(event->options[optionIndex]) + kOptionEffectOffset;
        oldChild = event->optionEffect[optionIndex];
    }

    if (oldChild == nullptr) {
        // A tooltip with no effect is legal: the line is the whole body, so the wrapper is the
        // block's only clause (mod events/study_events.txt L144-L147).
        void* lineOnly = BuildTooltipWrapper(shape, textKey);
        if (lineOnly == nullptr) {
            Log(2, "%s tooltip for '%s' (mod '%s'): the %s class did not resolve (or the "
                   "allocation failed) - it keeps no line",
                optionIndex < 0 ? "decision" : "option", name, modId,
                shape == kTooltipShapeCustom ? "custom_tooltip" : "hidden_tooltip");
            return 0;
        }
        void* lineValue = lineOnly;
        g_pushBack(static_cast<unsigned char*>(block) + kBlockChildrenOffset, &lineValue);
        if (!VectorHas(static_cast<unsigned char*>(block) + kBlockChildrenOffset, lineOnly)) {
// The wrapper owns nothing: leak it rather than free a tree the block may still point into.
            Log(2, "%s tooltip for '%s' (mod '%s'): the wrapper was not appended to the effect "
                   "block - it keeps no line",
                optionIndex < 0 ? "decision" : "option", name, modId);
            return 0;
        }
        if (optionIndex < 0) {
            FindDecision(name)->effect = lineOnly;
        } else {
            event->optionEffect[optionIndex] = lineOnly;
        }
        Log(0, "wrapped %s's line in a %s (mod '%s'): wrapper %p holds no clause, the line is "
               "the whole body",
            name, shape == kTooltipShapeCustom ? "custom_tooltip" : "hidden_tooltip", modId,
            lineOnly);
        return 1;
    }

    if (!BlockHoldsExactly(block, oldChild)) {
        Log(2, "effect tooltip for '%s' (mod '%s'): the effect block does not hold exactly the "
               "clause registration built - refused",
            name, modId);
        return 0;
    }

    void* wrapper = BuildTooltipWrapper(shape, textKey);
    if (wrapper == nullptr) {
        Log(2, "effect tooltip for '%s' (mod '%s'): the %s class did not resolve (or the "
               "allocation failed) - the body is registered unwrapped",
            name, modId,
            shape == kTooltipShapeCustom ? "custom_tooltip" : "hidden_tooltip");
        return 0;
    }

    void* child = oldChild;
    g_pushBack(static_cast<unsigned char*>(wrapper) + kBlockChildrenOffset, &child);
    if (!VectorHas(static_cast<unsigned char*>(wrapper) + kBlockChildrenOffset, oldChild)) {
// The wrapper owns the clause now: leak the wrapper rather than double-free.
        Log(2, "effect tooltip for '%s' (mod '%s'): the clause could not be moved into the "
               "wrapper - the body is registered unwrapped",
            name, modId);
        return 0;
    }
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(block) +
                                              kBlockChildrenOffset);
    begin[0] = wrapper;

    if (optionIndex < 0) {
        FindDecision(name)->effect = wrapper;
    } else if (event != nullptr) {
        event->optionEffect[optionIndex] = wrapper;
    }

    Log(0, "wrapped %s's effect%s in a %s (mod '%s'): wrapper %p holds clause %p", name,
        optionIndex < 0 ? "" : " option", 
        shape == kTooltipShapeCustom ? "custom_tooltip" : "hidden_tooltip", modId, wrapper,
        oldChild);
    return 1;
}

// The trigger-side custom_tooltip class (0x1410B7350, the parser's arm for a custom_tooltip in an
// allow/trigger block): a 0x80-byte compound trigger whose text key is the std::string at +0x60.
// Its slot 0x58 localises the key for the parent's condition line and its slot 6 evaluates its
// children with the compound AND (FUN_140ACC080), so a wrapped condition keeps its answer and
// shows the key's line in the conditions hover.
void* BuildTriggerTooltipWrapper(const char* textKey) {
    if (g_triggerCustomTooltipVtable == nullptr || g_triggerCustomTooltipCtor == nullptr ||
        g_decisionAlloc == nullptr || g_assign == nullptr)
        return nullptr;
    if (textKey == nullptr || textKey[0] == '\0')
        return nullptr;

    void* memory = g_decisionAlloc(kTriggerCustomTooltipSize);
    if (memory == nullptr) return nullptr;
    std::memset(memory, 0, kTriggerCustomTooltipSize);

    g_triggerCustomTooltipCtor(memory, -1);
    *static_cast<const void**>(memory) = g_triggerCustomTooltipVtable;

    auto* key = static_cast<unsigned char*>(memory) + kTriggerCustomTooltipKeyOffset;
    *reinterpret_cast<std::uint64_t*>(key + 0x10) = 0;    // std::string size
    *reinterpret_cast<std::uint64_t*>(key + 0x18) = 0xf;  // SSO capacity, as the arm writes
    key[0] = 0;
    g_assign(key, textKey, std::strlen(textKey));
    return memory;
}

// Wraps a decision's allow clause (the only child of the inline block at +0x428, which the
// info_icon hover describes) in the engine's trigger custom_tooltip class. The block keeps one
// child; the clause still evaluates through the wrapper's compound AND.
unsigned char __cdecl TableSetDecisionConditionTooltip(const char* name, const char* textKey) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";

    if (g_currentMod[0] == '\0') {
        Log(2, "a condition tooltip was set outside a mod's Configure - refused");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a condition tooltip was set without a decision name - refused");
        return 0;
    }
    if (textKey == nullptr || textKey[0] == '\0') {
        Log(2, "condition tooltip for '%s' (mod '%s'): a condition tooltip needs a localisation "
               "key - refused",
            name, modId);
        return 0;
    }
    if (g_pushBack == nullptr) {
        Log(2, "condition tooltip for '%s' (mod '%s'): the children push_back is not resolved - "
               "refused",
            name, modId);
        return 0;
    }

    DecisionRecord* decision = FindDecision(name);
    if (decision == nullptr) {
        Log(2, "condition tooltip for '%s' (mod '%s'): no decision of that name is registered - "
               "refused",
            name, modId);
        return 0;
    }
    if (std::strcmp(decision->source, g_currentMod) != 0) {
        Log(2, "condition tooltip for decision '%s' (mod '%s'): the decision belongs to mod "
               "'%s' - refused",
            name, modId, decision->source);
        return 0;
    }
    if (decision->allow == nullptr) {
        Log(2, "condition tooltip for decision '%s' (mod '%s'): the decision has no allow "
               "condition to describe - refused",
            name, modId);
        return 0;
    }

    auto* block = static_cast<unsigned char*>(decision->object) + kDecisionAllowOffset;
    if (!BlockHoldsExactly(block, decision->allow)) {
        Log(2, "condition tooltip for '%s' (mod '%s'): the allow block does not hold exactly the "
               "clause registration built - refused",
            name, modId);
        return 0;
    }

    void* wrapper = BuildTriggerTooltipWrapper(textKey);
    if (wrapper == nullptr) {
        Log(2, "condition tooltip for '%s' (mod '%s'): the trigger custom_tooltip class did not "
               "resolve (or the allocation failed) - the condition describes no line",
            name, modId);
        return 0;
    }

    void* child = decision->allow;
    g_pushBack(static_cast<unsigned char*>(wrapper) + kBlockChildrenOffset, &child);
    if (!VectorHas(static_cast<unsigned char*>(wrapper) + kBlockChildrenOffset, child)) {
// The wrapper owns the clause now: leak the wrapper rather than double-free.
        Log(2, "condition tooltip for '%s' (mod '%s'): the condition could not be moved into the "
               "wrapper - the condition describes no line",
            name, modId);
        return 0;
    }
    auto** begin = *reinterpret_cast<void***>(block + kBlockChildrenOffset);
    begin[0] = wrapper;
    decision->allow = wrapper;

    Log(0, "wrapped %s's allow condition in a trigger custom_tooltip (mod '%s'): wrapper %p holds "
           "clause %p, key %s",
        name, modId, wrapper, child, textKey);
    return 1;
}

// A composed effect body: the statement tree arrives pre-order with direct child counts.
// Body nodes become Ck2NetClause effect objects; custom/hidden nodes become the engine's own
// wrapper classes, each holding the children its body declared (one child for the source's
// nested tooltip pair, any number for a wrapper over a multi-statement body).
namespace {
constexpr int kMaxStatementDepth = 32;

struct StatementBuildState {
    const EffectStatementSpec* specs;
    int count;
    int index;
};

void* BuildEffectStatement(StatementBuildState& state, const char* name, const char* modId,
                           int depth, const char*& problem) {
    (void)modId;
    if (depth > kMaxStatementDepth) {
        problem = "the statement tree is nested too deep";
        return nullptr;
    }
    if (state.index < 0 || state.index >= state.count || state.specs == nullptr) {
        problem = "the statement list ended before its declared children";
        return nullptr;
    }
    const EffectStatementSpec& spec = state.specs[state.index++];
    if (spec.kind == 0) {
        if (spec.body == nullptr) {
            problem = "a body statement has no body";
            return nullptr;
        }
        if (spec.children != 0) {
            problem = "a body statement declares children";
            return nullptr;
        }
        void* clause = MakeDecisionClause(name, CK2NET_CLAUSE_EFFECT, spec.body, spec.state, nullptr);
        if (clause == nullptr) {
            problem = "a statement clause could not be built";
            return nullptr;
        }
        return clause;
    }
    if (spec.kind != kTooltipShapeCustom && spec.kind != kTooltipShapeHidden) {
        problem = "a statement kind is not body (0), custom_tooltip (1) or hidden_tooltip (2)";
        return nullptr;
    }
    if (spec.children < 0 || spec.children > state.count) {
        problem = "a wrapper declares an invalid child count";
        return nullptr;
    }
    if (spec.kind == kTooltipShapeCustom &&
        (spec.textKey == nullptr || spec.textKey[0] == '\0')) {
        problem = "a custom_tooltip statement needs a localisation key";
        return nullptr;
    }

    std::vector<void*> children;
    children.reserve(static_cast<std::size_t>(spec.children));
    for (int childIndex = 0; childIndex < spec.children; ++childIndex) {
        void* child = BuildEffectStatement(state, name, modId, depth + 1, problem);
        if (child == nullptr) {
            for (void* built : children) DestroyDecisionClause(built);
            return nullptr;
        }
        children.push_back(child);
    }

    void* wrapper = BuildTooltipWrapper(spec.kind, spec.textKey);
    if (wrapper == nullptr) {
        for (void* built : children) DestroyDecisionClause(built);
        problem = spec.kind == kTooltipShapeCustom
                      ? "the custom_tooltip class did not resolve (or the allocation failed)"
                      : "the hidden_tooltip class did not resolve (or the allocation failed)";
        return nullptr;
    }
    for (std::size_t index = 0; index < children.size(); ++index) {
        void* child = children[index];
        g_pushBack(static_cast<unsigned char*>(wrapper) + kBlockChildrenOffset, &child);
        if (!VectorHas(static_cast<unsigned char*>(wrapper) + kBlockChildrenOffset, child)) {
            // The wrapper owns whatever was appended; leak rather than double-free it.
            for (std::size_t rest = index + 1; rest < children.size(); ++rest)
                DestroyDecisionClause(children[rest]);
            problem = "a wrapper child was not appended";
            return nullptr;
        }
    }
    return wrapper;
}
}  // namespace

unsigned char __cdecl TableSetEffectStatements(const char* name, int optionIndex,
                                               const EffectStatementSpec* statements, int count) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";
    if (g_currentMod[0] == '\0') {
        Log(2, "an effect body was set outside a mod's Configure - refused");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "an effect body was set without a definition name - refused");
        return 0;
    }
    if (count < 0 || (count > 0 && statements == nullptr)) {
        Log(2, "effect body for '%s' (mod '%s'): the statement list is missing - refused", name,
            modId);
        return 0;
    }
    if (g_pushBack == nullptr) {
        Log(2, "effect body for '%s' (mod '%s'): the children push_back is not resolved - refused",
            name, modId);
        return 0;
    }

    void* block = nullptr;
    EventRecord* event = nullptr;
    if (optionIndex < 0) {
        DecisionRecord* decision = FindDecision(name);
        if (decision == nullptr) {
            Log(2, "effect body for '%s' (mod '%s'): no decision of that name is registered - "
                   "refused",
                name, modId);
            return 0;
        }
        if (std::strcmp(decision->source, g_currentMod) != 0) {
            Log(2, "effect body for decision '%s' (mod '%s'): the decision belongs to mod '%s' - "
                   "refused",
                name, modId, decision->source);
            return 0;
        }
        block = static_cast<unsigned char*>(decision->object) + kDecisionEffectOffset;
    } else {
        event = FindEvent(name);
        if (event == nullptr) {
            Log(2, "option effect body for '%s' (mod '%s'): no event of that name is registered - "
                   "refused",
                name, modId);
            return 0;
        }
        if (std::strcmp(event->source, g_currentMod) != 0) {
            Log(2, "option effect body for event '%s' (mod '%s'): the event belongs to mod '%s' - "
                   "refused",
                name, modId, event->source);
            return 0;
        }
        if (static_cast<std::size_t>(optionIndex) >= event->optionCount ||
            optionIndex >= static_cast<int>(kMaxEventOptions) ||
            event->options[optionIndex] == nullptr) {
            Log(2, "option effect body for '%s' (mod '%s'): option %d does not exist - refused", name,
                modId, optionIndex + 1);
            return 0;
        }
        block = static_cast<unsigned char*>(event->options[optionIndex]) + kOptionEffectOffset;
    }

    const std::size_t existing = VectorCount(static_cast<unsigned char*>(block) + kBlockChildrenOffset);
    if (existing != 0) {
        Log(2, "effect body for '%s' (mod '%s'): the effect block already holds %zu clause(s) - "
               "refused rather than flattening a composed body",
            name, modId, existing);
        return 0;
    }

    if (count == 0) {
        Log(0, "built %s '%s' effect body (mod '%s'): no statements",
            optionIndex < 0 ? "decision" : "option", name, modId);
        return 1;
    }

    StatementBuildState state{statements, count, 0};
    const char* problem = "the statement tree is malformed";
    std::vector<void*> top;
    top.reserve(static_cast<std::size_t>(count));
    while (state.index < count) {
        void* child = BuildEffectStatement(state, name, modId, 0, problem);
        if (child == nullptr) {
            for (void* built : top) DestroyDecisionClause(built);
            Log(2, "effect body for '%s' (mod '%s'): %s - refused", name, modId, problem);
            return 0;
        }
        top.push_back(child);
    }

    for (std::size_t index = 0; index < top.size(); ++index) {
        void* value = top[index];
        g_pushBack(static_cast<unsigned char*>(block) + kBlockChildrenOffset, &value);
        if (!VectorHas(static_cast<unsigned char*>(block) + kBlockChildrenOffset, top[index])) {
            Log(2, "effect body for '%s' (mod '%s'): a top-level statement was not appended - "
                   "refused",
                name, modId);
            return 0;
        }
    }

    if (!top.empty()) {
        if (optionIndex < 0)
            FindDecision(name)->effect = top[0];
        else if (event != nullptr)
            event->optionEffect[optionIndex] = top[0];
    }
    Log(0, "built %s '%s' effect body (mod '%s'): %zu statement(s), %d node(s)",
        optionIndex < 0 ? "decision" : "option", name, modId, top.size(), count);
    return 1;
}

void __cdecl TableLog(int level, const unsigned char* text, int length) {
    if (text == nullptr || length <= 0) return;
    char message[1024];
    const int copied = length < static_cast<int>(sizeof(message) - 1) ? length
                                                                    : static_cast<int>(sizeof(message) - 1);
    std::memcpy(message, text, static_cast<std::size_t>(copied));
    message[copied] = '\0';
    Log(level, "%s", message);
}
bool BuildDecisionEngine() {
    g_decisionWired = false;
    std::uintptr_t ctor = 0;
    std::uintptr_t vtable = 0;
    std::uintptr_t mapInsert = 0;
    std::uintptr_t vectorPush = 0;
    std::uintptr_t manager = 0;
    std::uintptr_t alloc = 0;
    std::uintptr_t freeFn = 0;
    std::uintptr_t tokenId = 0;
    std::uintptr_t tokenProbe = 0;
    std::uintptr_t tokenMap = 0;
    std::uintptr_t targetFilter = 0;

    const bool haveCtor = ResolveId(kIdDecisionCtor, "the decision ctor", ctor);
    const bool haveVtable = ResolveId(kIdDecisionVtable, "the decision vtable", vtable);
    const bool haveMap = ResolveId(kIdDecisionMapInsert, "the decision map insert", mapInsert);
    const bool haveVector = ResolveId(kIdDecisionVectorPush, "the decision vector push", vectorPush);
    const bool haveManager = ResolveId(kIdDecisionManager, "the decision manager getter", manager);
    const bool haveAlloc = ResolveId(kIdDecisionAlloc, "the engine allocator", alloc);
    const bool haveFree = ResolveId(kIdDecisionFree, "the engine free", freeFn);
    const bool haveToken = ResolveId(kIdTokenId, "the token interner", tokenId);
    const bool haveProbe = ResolveId(kIdTokenProbe, "the token table probe", tokenProbe);
    const bool haveTokenMap = ResolveId(kIdTokenNameMap, "the token name map", tokenMap);
    const bool haveFilter = ResolveId(kIdDecisionTargetFilter, "the target filter map", targetFilter);

    std::uintptr_t mapFind = 0;
    std::uintptr_t potential = 0;
    std::uintptr_t allow = 0;
    std::uintptr_t targetList = 0;
    std::uintptr_t commandCtor = 0;
    std::uintptr_t submitCommand = 0;
    const bool haveMapFind = ResolveId(kIdDecisionMapFind, "the decision map find", mapFind);
    const bool havePotential =
        ResolveId(kIdDecisionPotential, "the decision potential evaluator", potential);
    const bool haveAllow = ResolveId(kIdDecisionAllow, "the decision allow evaluator", allow);
    const bool haveTargetList =
        ResolveId(kIdDecisionTargetList, "the decision target enumerator", targetList);
    const bool haveCommandCtor =
        ResolveId(kIdDecisionCommandCtor, "the decision command ctor", commandCtor);
    const bool haveSubmit =
        ResolveId(kIdEventOptionCommandSubmit, "the session command hand-off", submitCommand);
    g_decisionRouteWired = haveMapFind && havePotential && haveAllow && haveTargetList &&
                           haveCommandCtor && haveSubmit && haveAlloc;
    if (g_decisionRouteWired) {
        g_decisionMapFind = reinterpret_cast<DecisionMapFindFn>(mapFind);
        g_decisionPotential = reinterpret_cast<DecisionEvalFn>(potential);
        g_decisionAllow = reinterpret_cast<DecisionEvalFn>(allow);
        g_decisionTargetList = reinterpret_cast<DecisionTargetListFn>(targetList);
        g_decisionCommandCtor = reinterpret_cast<DecisionCommandCtorFn>(commandCtor);
        g_decisionSubmit = reinterpret_cast<DecisionSubmitFn>(submitCommand);
    } else {
        Log(1, "decision routes are off in this load: a decision route address did not resolve "
               "above - GET /game/decisions and POST /game/decisions/{name} answer 503");
    }

    if (!haveCtor || !haveVtable || !haveMap || !haveVector || !haveManager || !haveAlloc ||
        !haveFree || !haveToken || !haveProbe || !haveTokenMap || !haveFilter) {
        Log(2, "decision registration is disabled in this load: an address a decision rests on "
               "did not resolve above, so nothing is built");
        return false;
    }

    g_decisionCtor = reinterpret_cast<DecisionCtorFn>(ctor);
    g_decisionVtable = reinterpret_cast<void*>(vtable);
    g_decisionMapInsert = reinterpret_cast<DecisionMapInsertFn>(mapInsert);
    g_decisionVectorPush = reinterpret_cast<DecisionVectorPushFn>(vectorPush);
    g_decisionManager = reinterpret_cast<DecisionManagerFn>(manager);
    g_decisionAlloc = reinterpret_cast<DecisionAllocFn>(alloc);
    g_decisionFree = reinterpret_cast<DecisionFreeFn>(freeFn);
    g_decisionTokenId = reinterpret_cast<DecisionTokenIdFn>(tokenId);
    g_decisionTokenProbe = reinterpret_cast<DecisionTokenProbeFn>(tokenProbe);
    g_decisionTokenMap = reinterpret_cast<const void*>(tokenMap);
    g_decisionTargetFilter = reinterpret_cast<DecisionFilterFn>(targetFilter);
    g_decisionWired = true;
    Log(0, "decision engine ready: ctor 0x%llx, vtable 0x%llx, manager getter 0x%llx, "
           "%zu byte object",
        static_cast<unsigned long long>(ctor), static_cast<unsigned long long>(vtable),
        static_cast<unsigned long long>(manager), kDecisionSize);
    return true;
}

// The four row tooltip bodies FUN_140474930 calls plus the localisation lookup and the engine
// string destructor. Every failure leaves the runtime uninstalled: GET /game/decisions?tooltips=1
// still lists decisions with no tooltip fields (fail closed).
void BuildDecisionTooltipsEngine() {
    std::uintptr_t description = 0;
    std::uintptr_t effects = 0;
    std::uintptr_t modifiers = 0;
    std::uintptr_t localize = 0;
    std::uintptr_t destroy = 0;
    const bool haveDescription = ResolveId(kIdDecisionTooltipDescription,
                                           "the decision description tooltip builder", description);
    const bool haveEffects =
        ResolveId(kIdDecisionTooltipEffects, "the decision effect tooltip builder", effects);
    const bool haveModifiers =
        ResolveId(kIdDecisionTooltipModifiers, "the decision modifier list builder", modifiers);
    const bool haveLocalize =
        ResolveId(kIdDecisionLocalize, "the decision tooltip localisation lookup", localize);
    const bool haveDestroy =
        ResolveId(kIdActiveEventStringDestroy, "the engine string destructor", destroy);
    if (!haveDescription || !haveEffects || !haveModifiers || !haveLocalize || !haveDestroy) {
        ck2net::SetDecisionTooltipRuntime(nullptr);
        Log(1, "decision tooltips are off in this load: a builder, the localisation lookup or the "
               "string destructor did not resolve - GET /game/decisions?tooltips=1 omits "
               "tooltips");
        return;
    }
    ck2net::DecisionTooltipRuntime runtime{};
    runtime.version = ck2net::kDecisionTooltipRuntimeVersion;
    runtime.descriptionTooltip =
        reinterpret_cast<void* (*)(void*, void*, void*, void*)>(description);
    runtime.effectsTooltip = reinterpret_cast<void* (*)(void*, void*, void*)>(effects);
    runtime.modifiersTooltip =
        reinterpret_cast<void* (*)(void*, void*, int, int, void*, int, int, int)>(modifiers);
    runtime.localize = reinterpret_cast<void* (*)(void*, const char*)>(localize);
    runtime.destroyEngineString = reinterpret_cast<void (*)(void*)>(destroy);
    ck2net::SetDecisionTooltipRuntime(&runtime);
    Log(0, "decision tooltips ready: description 0x%llx, effects 0x%llx, modifiers 0x%llx, "
           "localize 0x%llx",
        static_cast<unsigned long long>(description), static_cast<unsigned long long>(effects),
        static_cast<unsigned long long>(modifiers), static_cast<unsigned long long>(localize));
}

void* DecisionManager() {
    if (!g_decisionWired || g_decisionManager == nullptr) return nullptr;
    return g_decisionManager(nullptr, nullptr, nullptr, nullptr);
}

DecisionRecord* FindDecision(const char* name) {
    for (DecisionRecord& decision : g_decisions) {
        if (std::strcmp(decision.name, name) == 0) return &decision;
    }
    return nullptr;
}

void DestroyDecisionClause(void* clause) {
    if (clause == nullptr) return;
    void** vtable = *static_cast<void***>(clause);
    auto destroy = reinterpret_cast<void* (__cdecl*)(void*, int)>(vtable[0]);
    destroy(clause, 1);
}

bool VectorHas(void* vector, void* value) {
    auto* fields = static_cast<void***>(vector);
    void** begin = fields[0];
    void** end = fields[1];
    if (begin == nullptr || end == nullptr) return false;
    for (void** entry = begin; entry < end; ++entry) {
        if (*entry == value) return true;
    }
    return false;
}

// A push_back may reallocate: callers that undo an append keep a count, never the old end pointer.
std::size_t VectorCount(void* vector) {
    auto* fields = static_cast<void***>(vector);
    void** begin = fields[0];
    void** end = fields[1];
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<std::size_t>(end - begin);
}

void VectorTruncate(void* vector, std::size_t keep) {
    auto* fields = static_cast<void***>(vector);
    void** begin = fields[0];
    if (begin == nullptr) return;
    fields[1] = begin + keep;
}

void* MakeNamedClause(const char* modId, const char* name, int shape, void* body, void* state,
                      void* token) {
    if (body == nullptr) return nullptr;

    Ck2NetClauseInit init{};
    init.shape = shape;
    init.body = body;
    init.state = state;
    init.releaseState = &ReleaseManagedState;
    init.modId = modId;
    init.key = name;
    init.ctorArgs[0] = shape == CK2NET_CLAUSE_TRIGGER ? token : nullptr;
    init.ctorArgs[1] = nullptr;
    init.ctorArgs[2] = nullptr;
    return g_clause->create(&init, &g_engine);
}

void* MakeDecisionClause(const char* name, int shape, void* body, void* state,
                         void* token) {
    return MakeNamedClause(g_currentMod, name, shape, body, state, token);
}

// Events are built and registered rather than hooked; the pulse buckets are never rebuilt for an explicit fire.
unsigned char __cdecl TableSetDecisionExtra(const char* name, int slotKind, float factor,
                                            void* body, void* state,
                                            const EventTimeModifierSpec* specs, int count) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a decision extra slot was set without a name - refused");
        return 0;
    }
    if (!g_decisionWired) {
        Log(2, "decision '%s' (mod '%s'): the decision engine is not wired - refused", name,
            modId);
        return 0;
    }
    DecisionRecord* record = FindDecision(name);
    if (record == nullptr) {
        Log(2, "decision '%s' (mod '%s') declares an extra slot before it is registered - "
               "refused",
            name, modId);
        return 0;
    }
    auto* bytes = static_cast<unsigned char*>(record->object);

    if (slotKind == 2) {
        if (body == nullptr) return 1;
        if (g_pushBack == nullptr) {
            Log(2, "decision '%s' (mod '%s') declares revoke_allowed, but the children "
                   "push_back is not resolved - refused",
                name, modId);
            return 0;
        }
        void* clause = MakeEventTriggerClause(name, body, state);
        if (clause == nullptr) {
            Log(2, "decision '%s' (mod '%s'): the revoke_allowed trigger could not be built - "
                   "refused",
                name, modId);
            return 0;
        }
        auto* block = bytes + kDecisionRevokeOffset;
        void* value = clause;
        g_pushBack(block + kBlockChildrenOffset, &value);
        if (!VectorHas(block + kBlockChildrenOffset, clause)) {
            DestroyDecisionClause(clause);
            Log(2, "decision '%s' (mod '%s'): the revoke_allowed trigger was not appended - "
                   "refused",
                name, modId);
            return 0;
        }
        Log(0, "decision '%s' (mod '%s'): revoke_allowed trigger appended", name, modId);
        return 1;
    }
    if (slotKind != 1) {
        Log(2, "decision '%s' (mod '%s'): extra slot kind %d is not known - refused", name,
            modId, slotKind);
        return 0;
    }
    if (!SetScoreBlock(bytes + kDecisionAiWillDoOffset, name, "ai_will_do", modId, factor, body,
                       state, specs, count)) {
        return 0;
    }
    Log(0, "decision '%s' (mod '%s'): ai_will_do factor %.3f, %d modifier(s)", name, modId,
        factor, specs != nullptr && count > 0 ? count : 0);
    return 1;
}

// The parser reads the icon's gfx name into the string at +0x890, so a C# name is the same assign.
unsigned char __cdecl TableSetDecisionIcon(const char* name, const char* icon) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a decision icon was set without a name - refused");
        return 0;
    }
    if (icon == nullptr || icon[0] == '\0') return 1;

    DecisionRecord* record = FindDecision(name);
    if (record == nullptr) {
        Log(2, "decision '%s' (mod '%s') names an icon before it is registered - refused", name,
            modId);
        return 0;
    }
    if (g_assign == nullptr) {
        Log(2, "decision '%s' (mod '%s'): the string assign did not resolve in this load - no "
               "icon",
            name, modId);
        return 0;
    }

    g_assign(static_cast<unsigned char*>(record->object) + kDecisionIconOffset, icon,
             std::strlen(icon));
    Log(0, "decision '%s' (mod '%s'): icon %s", name, modId, icon);
    return 1;
}

// The three decision fields a C# definition states as text: filter and ai_target_filter are scope
// words mapped through the parser's own table (0x140466370#L262, #L267), and button_name is an
// interned token id (0x140466370#L357-L371), never raw text. A null or empty argument skips, so one
// call writes whichever fields were declared. An unknown scope word is one line and leaves that
// slot at the ctor's default.
unsigned char __cdecl TableSetDecisionFields(const char* name, const char* filter,
                                             const char* aiTargetFilter,
                                             const char* buttonName) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";
    if (name == nullptr || name[0] == '\0') {
        Log(2, "decision fields were set without a name - refused");
        return 0;
    }
    const bool hasFilter = filter != nullptr && filter[0] != '\0';
    const bool hasAiTarget = aiTargetFilter != nullptr && aiTargetFilter[0] != '\0';
    const bool hasButton = buttonName != nullptr && buttonName[0] != '\0';
    if (!hasFilter && !hasAiTarget && !hasButton) return 1;

    DecisionRecord* record = FindDecision(name);
    if (record == nullptr) {
        Log(2, "decision '%s' (mod '%s') names fields before it is registered - refused", name,
            modId);
        return 0;
    }
    auto* bytes = static_cast<unsigned char*>(record->object);
    const char* reported[4] = {};
    int reportedCount = 0;
    if (hasFilter) {
        WriteScopeSlot(bytes, name, modId, filter, kDecisionFilterOffset, "filter", reported,
                       &reportedCount);
    }
    if (hasAiTarget) {
        WriteScopeSlot(bytes, name, modId, aiTargetFilter, kDecisionAiTargetFilterOffset,
                       "ai_target_filter", reported, &reportedCount);
    }
    if (hasButton) {
        std::int32_t token = 0;
        if (!InternWord(buttonName, &token)) {
            Log(2, "decision '%s' (mod '%s'): button_name '%s' could not be interned - the slot "
                   "is left unchanged",
                name, modId, buttonName);
        } else {
            *reinterpret_cast<std::int32_t*>(bytes + kDecisionButtonNameOffset) = token;
        }
    }
    return 1;
}

// The parser's is_high_prio arm writes the bool at +0x91d and mirrors it into +0x91e
// (0x140466370#L197-L204); the important_button tooltip read and the toggle read +0x91d
// (0x140474930#L173-L174, 0x140475010#L17-L18).
unsigned char __cdecl TableSetDecisionHighPriority(const char* name, int highPriority) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a decision's is_high_prio was set without a name - refused");
        return 0;
    }
    DecisionRecord* record = FindDecision(name);
    if (record == nullptr) {
        Log(2, "decision '%s' (mod '%s') names is_high_prio before it is registered - refused",
            name, modId);
        return 0;
    }
    auto* bytes = static_cast<unsigned char*>(record->object);
    const unsigned char value = highPriority != 0 ? 1 : 0;
    bytes[kDecisionHighPriorityOffset] = value;
    bytes[kDecisionHighPriorityPreviousOffset] = value;
    Log(0, "decision '%s' (mod '%s'): is_high_prio %s", name, modId, value != 0 ? "on" : "off");
    return 1;
}


// ---------------------------------------------------------------------------------------------
// The decision HTTP routes: GET /game/decisions and POST /game/decisions/{name} (ABI 173/174).
// Everything here runs on the game thread; the pump tick has no body context, so evaluation and
// the take command use a fresh 0x108 context built by BuildRouteContext (ck2net_event_fire.cpp).
// ---------------------------------------------------------------------------------------------

namespace {

constexpr int kDecisionsBufferVersion = 1;
constexpr int kDecisionsTooltipsBufferVersion = 2;
constexpr int kMaxDecisions = 2048;
constexpr int kMaxDecisionTargets = 64;
constexpr std::size_t kDecisionNameOffset = 0x368;
constexpr std::size_t kDecisionCommandSize = 0x1b0;
constexpr std::size_t kWorldGuiManagerOffset = 0x370;
constexpr std::size_t kGuiManagerSessionSlot = 0xe0 / sizeof(void*);

// The character-scoped sections and the kind names GET /game/decisions reports. Title,
// settlement, trade_post, fort and hospital decisions need a title or holding scope, not a
// character: their potential/allow are reported as "error" (2) without calling the engine.
struct DecisionRouteSection {
    std::size_t pairOffset;
    const char* kind;
    bool characterScope;
    bool targeted;
};

constexpr DecisionRouteSection kDecisionRouteSections[] = {
    {kDecisionSectionPairDecisions, "personal", true, false},
    {kDecisionSectionPairPlot, "plot", true, false},
    {kDecisionSectionPairSociety, "society", true, false},
    {kDecisionSectionPairOffmap, "offmap", true, false},
    {kDecisionSectionPairDynasty, "dynasty", true, false},
    {kDecisionSectionPairVassal, "vassal", true, false},
    {kDecisionSectionPairHolyOrder, "holy_order", true, false},
    {kDecisionSectionPairTargeted, "targeted", true, true},
    {kDecisionSectionPairTitle, "title", false, false},
    {kDecisionSectionPairSettlement, "settlement", false, false},
    {kDecisionSectionPairTradePost, "trade_post", false, false},
    {kDecisionSectionPairFort, "fort", false, false},
    {kDecisionSectionPairHospital, "hospital", false, false},
};

struct DecisionRecordWire {
    int nameOffset;       // NUL-terminated UTF-8 script name
    int kindOffset;       // NUL-terminated kind name
    int potential;        // 0 false, 1 true, 2 error
    int allow;            // 0 false, 1 true, 2 error
    int targetCount;      // -1 not targeted; total valid character targets
    int targetsOffset;    // -1 none; byte offset to targetListCount int32 character ids
    int targetListCount;  // ids written (at most kMaxDecisionTargets)
    int reserved;
};
static_assert(sizeof(DecisionRecordWire) == 32, "the decision record is 32 bytes");

// Header version 2 (ReadDecisionsWithTooltips, ABI word 189): the same 32-byte record prefix
// followed by the four row tooltip string offsets, -1 when omitted for that decision.
struct DecisionRecordV2Wire {
    DecisionRecordWire base;
    int descriptionOffset;
    int effectsOffset;
    int conditionsOffset;
    int highPriorityOffset;
};
static_assert(sizeof(DecisionRecordV2Wire) == 48, "the v2 decision record is 48 bytes");

struct DecisionsHeaderWire {
    int version;
    int recordSize;
    int decisionCount;
    int characterId;
    int characterNameOffset;  // -1 absent
    int reserved0;
    int reserved1;
    int reserved2;
};
static_assert(sizeof(DecisionsHeaderWire) == 32, "the decisions header is 32 bytes");

template <typename T>
bool RouteRead(const void* base, std::size_t offset, T& out) noexcept {
    out = T{};
    if (base == nullptr) return false;
    __try {
        std::memcpy(&out, static_cast<const unsigned char*>(base) + offset, sizeof(T));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

std::int32_t RouteSeed(void* world) noexcept {
    static std::atomic<std::uint32_t> counter{0};
    std::uint32_t dateWord = 0;
    if (world != nullptr) {
        RouteRead(world, ck2net::kWorldDateOffset, dateWord);
    }
    const std::uint32_t serial = counter.fetch_add(1, std::memory_order_relaxed) + 1;
    return static_cast<std::int32_t>(dateWord + 0x9e3779b9u * serial);
}

// A read-only MSVC std::string view over a caller's C string (no allocation, no free).
void MakeMsStringView(unsigned char* view, const char* text) noexcept {
    std::memset(view, 0, 0x20);
    const std::size_t length = text != nullptr ? std::strlen(text) : 0;
    if (length < 16) {
        if (length != 0) std::memcpy(view, text, length);
        *reinterpret_cast<std::size_t*>(view + 0x18) = 15;
    } else {
        *reinterpret_cast<const char**>(view) = text;
        *reinterpret_cast<std::size_t*>(view + 0x18) = length;
    }
    *reinterpret_cast<std::size_t*>(view + 0x10) = length;
}

bool ReadDecisionName(void* decision, std::string& out) noexcept {
    char raw[256];
    const int length = ck2net::character_host::ReadReligionName(
        decision, kDecisionNameOffset, raw, static_cast<int>(sizeof(raw)));
    if (length < 0) return false;
    out.assign(raw, static_cast<std::size_t>(length));
    return true;
}

bool ReadCharacterName(void* character, std::string& out) noexcept {
    char raw[256];
    const int length = ck2net::character_host::ReadReligionName(
        character, ck2net::kCharacterNameOffset, raw, static_cast<int>(sizeof(raw)));
    if (length < 0) return false;
    out.assign(raw, static_cast<std::size_t>(length));
    return true;
}

void* LookupCharacterById(int id, void* context) noexcept {
    if (id <= 0 || ck2net::character_host::g_engine.characterById == nullptr) return nullptr;
    alignas(16) unsigned char request[0x108] = {};
    const std::int32_t wanted = id;
    std::memcpy(request, &wanted, sizeof(wanted));
    auto resolve = reinterpret_cast<void* (__cdecl*)(void*, void*, char)>(
        ck2net::character_host::g_engine.characterById);
    void* object = nullptr;
    __try {
        object = resolve(request, context, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    if (object == nullptr || !ScopeLinkCharacterAlive(object)) return nullptr;
    return object;
}

unsigned char EvaluateDecisionValue(void* decision, void* context, DecisionEvalFn fn) noexcept {
    if (fn == nullptr) return 2;
    __try {
        return fn(decision, context) != 0 ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 2;
    }
}

// from_potential (+0x3a8) is an optional lazily built clause pointer; 0x140465B60 is the
// engine's own thunk (mov rcx,[rcx+0x3a8]; jmp [rax+0x30]) with the context in rdx.
unsigned char EvaluateFromPotential(void* decision, void* context) noexcept {
    void* clause = nullptr;
    if (!RouteRead(decision, kDecisionFromPotentialOffset, clause)) return 2;
    if (clause == nullptr) return 1;
    void* vtable = nullptr;
    if (!RouteRead(clause, 0, vtable) || vtable == nullptr) return 2;
    void* slot = nullptr;
    if (!RouteRead(vtable, 6 * sizeof(void*), slot) || slot == nullptr) return 2;
    auto evaluate = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(slot);
    __try {
        return evaluate(clause, context) != 0 ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 2;
    }
}

bool EnumerateDecisionTargets(void* decision, void* actor, std::vector<void*>& out) noexcept {
    out.clear();
    if (g_decisionTargetList == nullptr || actor == nullptr) return false;
    std::int32_t filter = 0;
    if (!RouteRead(decision, kDecisionFilterOffset, filter)) return false;
    void* vector[3] = {nullptr, nullptr, nullptr};
    bool ok = false;
    __try {
        g_decisionTargetList(vector, actor, filter);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    void** begin = static_cast<void**>(vector[0]);
    void** end = static_cast<void**>(vector[1]);
    if (ok && begin != nullptr && end != nullptr && end >= begin) {
        for (void** entry = begin; entry < end; ++entry) {
            void* candidate = nullptr;
            if (RouteRead(entry, 0, candidate) && candidate != nullptr) out.push_back(candidate);
        }
    }
    if (vector[0] != nullptr && vector[2] != nullptr &&
        static_cast<unsigned char*>(vector[2]) >
            static_cast<unsigned char*>(vector[0])) {
        auto release = reinterpret_cast<void(__cdecl*)(void*, void*, std::size_t)>(
            ck2net::character_host::g_engine.vectorFree);
        if (release != nullptr) {
            __try {
                release(vector, vector[0], static_cast<std::size_t>(
                                                static_cast<unsigned char*>(vector[2]) -
                                                static_cast<unsigned char*>(vector[0])));
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
    }
    return ok;
}

// The valid target ids for a targeted decision: the filter's character candidates whose
// potential (+0x3b8) and allow (+0x428) both answer true in the target's scope with the taker
// in FROM (the scope discipline the engine and the C# docs use).
struct TargetEvaluation {
    std::vector<int> ids;  // capped at kMaxDecisionTargets
    int total = 0;
    bool error = false;
};

TargetEvaluation EvaluateDecisionTargets(void* decision, void* actor, void* actorContext,
                                         std::int32_t seed) noexcept {
    TargetEvaluation result;
    std::vector<void*> candidates;
    if (!EnumerateDecisionTargets(decision, actor, candidates)) {
        result.error = true;
        return result;
    }
    for (void* target : candidates) {
        alignas(16) unsigned char targetContext[kScopeContextSize] = {};
        if (!BuildRouteContext(targetContext, target, seed)) {
            result.error = true;
            continue;
        }
        // FROM is the deciding character: me is the target, me.From is the taker.
        *reinterpret_cast<void**>(targetContext + 0xb8) = actorContext;
        const unsigned char potential =
            EvaluateDecisionValue(decision, targetContext, g_decisionPotential);
        unsigned char allow = 0;
        if (potential == 1) {
            allow = EvaluateDecisionValue(decision, targetContext, g_decisionAllow);
        }
        *reinterpret_cast<void**>(targetContext + 0xb8) = targetContext;
        ScopeLinkDestroyContext(targetContext);
        if (potential == 2 || allow == 2) {
            result.error = true;
            continue;
        }
        if (potential == 1 && allow == 1) {
            ++result.total;
            if (static_cast<int>(result.ids.size()) < kMaxDecisionTargets) {
                std::int32_t id = 0;
                if (RouteRead(target, ck2net::kCharacterIdOffset, id) && id > 0) {
                    result.ids.push_back(id);
                } else {
                    --result.total;
                }
            }
        }
    }
    return result;
}

struct ScannedDecision {
    std::string name;
    const DecisionRouteSection* section = nullptr;
    int potential = 2;
    int allow = 2;
    int targetCount = -1;
    std::vector<int> targets;
    bool hasTooltips = false;
    std::string descriptionTooltip;
    std::string effectsTooltip;
    std::string conditionsTooltip;
    std::string highPriorityTooltip;
};

bool AppendBytes(void* buffer, int capacity, int& offset, const void* data, int length) noexcept {
    if (length <= 0) return true;
    if (offset < 0 || capacity < 0 || length > capacity - offset) return false;
    std::memcpy(static_cast<unsigned char*>(buffer) + offset, data,
                static_cast<std::size_t>(length));
    offset += length;
    return true;
}

bool AppendString(void* buffer, int capacity, int& offset, const std::string& text,
                  int& outOffset) noexcept {
    outOffset = offset;
    return AppendBytes(buffer, capacity, offset, text.c_str(),
                       static_cast<int>(text.size() + 1));
}

void* FindDecisionAcrossSections(void* manager, unsigned char* nameView,
                                 const DecisionRouteSection*& outSection) {
    outSection = nullptr;
    if (g_decisionMapFind == nullptr || manager == nullptr) return nullptr;
    auto* base = static_cast<unsigned char*>(manager);
    for (const DecisionRouteSection& section : kDecisionRouteSections) {
        void* found = nullptr;
        __try {
            found = g_decisionMapFind(base + section.pairOffset, nameView);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            found = nullptr;
        }
        if (found == nullptr) continue;
        void* vtable = nullptr;
        if (!RouteRead(found, 0, vtable) || vtable != g_decisionVtable) continue;
        outSection = &section;
        return found;
    }
    return nullptr;
}

bool ReadSession(void* world, void*& outSession) noexcept {
    outSession = nullptr;
    if (world == nullptr) return false;
    void* guiManager = nullptr;
    if (!RouteRead(world, kWorldGuiManagerOffset, guiManager) || guiManager == nullptr)
        return false;
    void* vtable = nullptr;
    if (!RouteRead(guiManager, 0, vtable) || vtable == nullptr) return false;
    void* slot = nullptr;
    if (!RouteRead(vtable, kGuiManagerSessionSlot * sizeof(void*), slot) || slot == nullptr)
        return false;
    auto getSession = reinterpret_cast<void* (__cdecl*)(void*)>(slot);
    void* session = nullptr;
    __try {
        session = getSession(guiManager);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (session == nullptr) return false;
    outSession = session;
    return true;
}

bool SessionGateOpen(void* session) noexcept {
    unsigned char s5d = 0;
    unsigned char s392 = 0;
    unsigned char s3f0 = 0;
    if (!RouteRead(session, 0x5d, s5d) || !RouteRead(session, 0x392, s392) ||
        !RouteRead(session, 0x3f0, s3f0)) {
        return false;
    }
    // FUN_140C3AE70#L10-L22 destroys the command silently when the session gate refuses:
    // session+0x5d == 0 && (session+0x392 == 0 || session+0x3f0 != 0).
    return !(s5d == 0 && (s392 == 0 || s3f0 != 0));
}

void DestroyCommand(void* command) noexcept {
    if (command == nullptr) return;
    __try {
        auto** vtable = *static_cast<void***>(command);
        if (vtable != nullptr && vtable[0] != nullptr) {
            reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(command, 1);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// GET /game/character/{id}'s wire header (ck2net/gen/abi.csv word 175). All offsets are from
// buffer start; -1 marks an absent string/list/item; lists are int32 offsets to NUL-terminated
// UTF-8 strings; counts are capped so a corrupt vector cannot drive an unbounded walk.
constexpr int kCharacterBufferVersion = 1;
constexpr int kMaxCharacterTraits = 2048;
constexpr int kMaxCharacterModifiers = 4096;
constexpr int kMaxCharacterFlags = 4096;

struct CharacterSummaryWire {
    int version;
    int headerSize;
    std::int64_t wealthQ15;
    int id;
    int age;
    int birthday;
    int isFemale;
    int isAlive;
    int isLanded;
    int inCommand;
    int tier;
    int prestigeMilli;
    int pietyMilli;
    int scoreMilli;
    int diplomacy;
    int martial;
    int stewardship;
    int intrigue;
    int learning;
    int nameOffset;
    int cultureOffset;
    int religionOffset;
    int primaryTitleId;
    int primaryTitleRank;
    int primaryTitleNameOffset;
    int liegeId;
    int liegeNameOffset;
    int capitalHoldingId;
    int capitalHoldingRank;
    int capitalHoldingNameOffset;
    int traitCount;
    int traitsOffset;
    int modifierCount;
    int modifiersOffset;
    int flagCount;
    int flagsOffset;
    int reserved0;
    int reserved1;
    int reserved2;
};
static_assert(sizeof(CharacterSummaryWire) == 160, "the character summary header is 160 bytes");

int CalendarFromWord(std::int32_t word) noexcept {
    if (word == 0) return 0;
    static constexpr int kMonthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const std::int64_t day = (static_cast<std::int64_t>(word) - ck2net::kWorldDateEpoch) /
                             ck2net::kWorldDateTicksPerDay;
    if (day < 0) return 0;
    const int year = static_cast<int>(day / 365);
    int dayOfYear = static_cast<int>(day - static_cast<std::int64_t>(year) * 365);
    int month = 0;
    while (month < 12 && dayOfYear >= kMonthDays[month]) {
        dayOfYear -= kMonthDays[month];
        ++month;
    }
    if (month >= 12 || year < 0 || year > 9999) return 0;
    return year * 10000 + (month + 1) * 100 + (dayOfYear + 1);
}

bool ReadRouteCulture(void* character, std::string& out) {
    out.clear();
    void* culture = nullptr;
    if (ck2net::CharacterCultureOf(character, &culture) == 0 || culture == nullptr) return false;
    char raw[128];
    const int length = ck2net::CharacterCultureName(culture, raw, static_cast<int>(sizeof(raw)));
    if (length < 0) return false;
    out.assign(raw, static_cast<std::size_t>(length));
    return true;
}

bool ReadRouteReligion(void* character, std::string& out) {
    out.clear();
    void* religion = nullptr;
    if (ck2net::CharacterReligionOf(character, ck2net::kReligionPublic, nullptr, &religion,
                                    nullptr) == 0 ||
        religion == nullptr)
        return false;
    char raw[128];
    const int length = ck2net::CharacterReligionName(religion, ck2net::kReligionNameReligion, raw,
                                                     static_cast<int>(sizeof(raw)));
    if (length < 0) return false;
    out.assign(raw, static_cast<std::size_t>(length));
    return true;
}

void* PrimaryTitleOf(void* character) {
    if (character == nullptr || ck2net::character_host::g_engine.primaryTitle == nullptr)
        return nullptr;
    auto primary =
        reinterpret_cast<void* (__cdecl*)(void*)>(ck2net::character_host::g_engine.primaryTitle);
    void* title = nullptr;
    __try {
        title = primary(character);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        title = nullptr;
    }
    return title;
}

bool ReadRouteTitle(void* title, int& id, int& rank, std::string& name) {
    id = -1;
    rank = 0;
    name.clear();
    if (title == nullptr) return false;
    id = ck2net::CharacterTitleId(title);
    rank = ck2net::CharacterTitleRank(title);
    char raw[1024];
    const int length = ck2net::CharacterTitleName(title, raw, static_cast<int>(sizeof(raw)));
    if (length > 0) name.assign(raw, static_cast<std::size_t>(length));
    return id >= 0 || !name.empty();
}

bool ResolveRouteLiege(void* character, void* context, int& id, std::string& name) {
    id = -1;
    name.clear();
    void* object = nullptr;
    int kind = 0;
    if (ResolveScopeLinkInContext(context, character, "liege", &object, &kind) != 1 ||
        object == nullptr || kind != ck2net::kKindCharacter || !ScopeLinkCharacterAlive(object))
        return false;
    int found = 0;
    if (!RouteRead(object, ck2net::kCharacterIdOffset, found) || found <= 0) return false;
    id = found;
    ReadCharacterName(object, name);
    return true;
}

bool ResolveRouteCapitalHolding(void* character, void* context, int& id, int& rank,
                                std::string& name) {
    id = -1;
    rank = 0;
    name.clear();
    void* object = nullptr;
    int kind = 0;
    if (ResolveScopeLinkInContext(context, character, "capital_holding", &object, &kind) != 1 ||
        object == nullptr || kind != ck2net::kKindTitle)
        return false;
    return ReadRouteTitle(object, id, rank, name);
}

void CollectRouteTraits(void* character, std::vector<std::string>& out) {
    out.clear();
    const void* registryCell = ck2net::character_host::g_engine.traitRegistry;
    void* registry = nullptr;
    const void* traitBegin = nullptr;
    const void* traitEnd = nullptr;
    if (registryCell == nullptr || !RouteRead(registryCell, 0, registry) || registry == nullptr ||
        !RouteRead(registry, ck2net::kTraitRegistryBeginOffset, traitBegin) ||
        !RouteRead(registry, ck2net::kTraitRegistryEndOffset, traitEnd) || traitBegin == nullptr ||
        traitEnd == nullptr ||
        reinterpret_cast<std::uintptr_t>(traitEnd) < reinterpret_cast<std::uintptr_t>(traitBegin))
        return;
    const std::size_t registryCount =
        (static_cast<std::size_t>(reinterpret_cast<std::uintptr_t>(traitEnd) -
                                  reinterpret_cast<std::uintptr_t>(traitBegin))) /
        sizeof(void*);
    const void* idsBegin = nullptr;
    const void* idsEnd = nullptr;
    if (!RouteRead(character, ck2net::kCharacterTraitBeginOffset, idsBegin) ||
        !RouteRead(character, ck2net::kCharacterTraitEndOffset, idsEnd) || idsBegin == nullptr ||
        idsEnd == nullptr ||
        reinterpret_cast<std::uintptr_t>(idsEnd) < reinterpret_cast<std::uintptr_t>(idsBegin))
        return;
    std::size_t count =
        (static_cast<std::size_t>(reinterpret_cast<std::uintptr_t>(idsEnd) -
                                  reinterpret_cast<std::uintptr_t>(idsBegin))) /
        sizeof(std::uint16_t);
    if (count > static_cast<std::size_t>(kMaxCharacterTraits)) count = kMaxCharacterTraits;
    for (std::size_t index = 0; index < count; ++index) {
        std::uint16_t traitId = 0;
        if (!RouteRead(idsBegin, index * sizeof(std::uint16_t), traitId)) break;
        void* trait = nullptr;
        if (traitId < registryCount) RouteRead(traitBegin, traitId * sizeof(void*), trait);
        char raw[256];
        const int length =
            trait != nullptr ? ck2net::character_host::ReadReligionName(
                                   trait, ck2net::kTraitNameOffset, raw,
                                   static_cast<int>(sizeof(raw)))
                             : -1;
        if (length > 0) {
            out.emplace_back(raw, static_cast<std::size_t>(length));
        } else {
            out.push_back("#" + std::to_string(traitId));
        }
    }
}

void CollectRouteModifiers(void* character, std::vector<std::string>& out) {
    out.clear();
    void* record = nullptr;
    if (!RouteRead(character, ck2net::kCharacterRecordOffset, record) || record == nullptr) return;
    int count = 0;
    const void* list = nullptr;
    if (!RouteRead(record, ck2net::kRecordModifierCountOffset, count) || count <= 0 ||
        count > kMaxCharacterModifiers ||
        !RouteRead(record, ck2net::kRecordModifierListOffset, list) || list == nullptr)
        return;
    for (int index = 0; index < count; ++index) {
        void* entry = nullptr;
        if (!RouteRead(list, static_cast<std::size_t>(index) * sizeof(void*), entry) ||
            entry == nullptr)
            continue;
        void* definition = nullptr;
        if (!RouteRead(entry, ck2net::kModifierEntryDefinitionOffset, definition) ||
            definition == nullptr)
            continue;
        char raw[256];
        const int length = ck2net::character_host::ReadReligionName(
            definition, ck2net::kModifierDefinitionNameOffset, raw,
            static_cast<int>(sizeof(raw)));
        if (length > 0) {
            out.emplace_back(raw, static_cast<std::size_t>(length));
        } else {
            out.push_back("#" + std::to_string(index));
        }
    }
}

void CollectRouteFlags(void* character, int characterId, std::vector<std::string>& out) {
    out.clear();
    void* record = nullptr;
    if (!RouteRead(character, ck2net::kCharacterRecordOffset, record) || record == nullptr) return;
    const void* store = static_cast<const unsigned char*>(record) + ck2net::kRecordFlagStoreOffset;
    const void* idsBegin = nullptr;
    const void* idsEnd = nullptr;
    if (!RouteRead(store, ck2net::kFlagStoreIdBeginOffset, idsBegin) ||
        !RouteRead(store, ck2net::kFlagStoreIdEndOffset, idsEnd) || idsBegin == nullptr ||
        idsEnd == nullptr ||
        reinterpret_cast<std::uintptr_t>(idsEnd) < reinterpret_cast<std::uintptr_t>(idsBegin))
        return;
    const void* namesCell = ck2net::character_host::g_engine.flagNameVectorCell;
    const void* namesBegin = nullptr;
    const void* namesEnd = nullptr;
    if (namesCell == nullptr || !RouteRead(namesCell, 0, namesBegin) ||
        !RouteRead(namesCell, sizeof(void*), namesEnd) || namesBegin == nullptr ||
        namesEnd == nullptr ||
        reinterpret_cast<std::uintptr_t>(namesEnd) <
            reinterpret_cast<std::uintptr_t>(namesBegin))
        return;
    const std::size_t nameCount =
        (static_cast<std::size_t>(reinterpret_cast<std::uintptr_t>(namesEnd) -
                                  reinterpret_cast<std::uintptr_t>(namesBegin))) /
        ck2net::kFlagNameStride;
    std::size_t count =
        (static_cast<std::size_t>(reinterpret_cast<std::uintptr_t>(idsEnd) -
                                  reinterpret_cast<std::uintptr_t>(idsBegin))) /
        sizeof(std::int32_t);
    if (count > static_cast<std::size_t>(kMaxCharacterFlags)) count = kMaxCharacterFlags;
    const std::string suffix = std::to_string(characterId);
    for (std::size_t index = 0; index < count; ++index) {
        std::int32_t flagId = -1;
        if (!RouteRead(idsBegin, index * sizeof(std::int32_t), flagId)) break;
        if (flagId < 0 || static_cast<std::size_t>(flagId) >= nameCount) continue;
        char raw[256];
        const int length = ck2net::character_host::ReadReligionName(
            static_cast<const unsigned char*>(namesBegin) +
                static_cast<std::size_t>(flagId) * ck2net::kFlagNameStride,
            0, raw, static_cast<int>(sizeof(raw)));
        if (length <= 0) continue;
        std::string name(raw, static_cast<std::size_t>(length));
        if (name.size() > suffix.size() &&
            name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0) {
            name.resize(name.size() - suffix.size());
        }
        if (!name.empty()) out.push_back(std::move(name));
    }
}

}  // namespace

namespace {

unsigned char __cdecl ReadDecisionsCore(bool includeTooltips, void* outBuffer, int outCapacity,
                                        int* outWrittenBytes, int* outDecisionCount,
                                        int characterId) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
    if (outDecisionCount != nullptr) *outDecisionCount = 0;

    void* player = nullptr;
    void* world = nullptr;
    const int phase = ck2net::SessionPlayerRead(&player, &world);
    if (phase == 1) return 1;
    if (phase == 2) return 2;
    if (phase != 3) return 3;
    if (!g_decisionRouteWired || !g_decisionWired) {
        Log(2, "decisions: the decision route is not wired in this load - 503");
        return 5;
    }
    void* manager = DecisionManager();
    if (manager == nullptr) {
        Log(2, "decisions: the decision manager is unavailable - 503");
        return 5;
    }
    const bool playerLive = player != nullptr && ScopeLinkCharacterAlive(player);
    if (characterId == 0 && !playerLive) {
        Log(2, "decisions: the active player character is unavailable - 503");
        return 5;
    }

    const std::int32_t seed = RouteSeed(world);
    alignas(16) unsigned char actorContext[kScopeContextSize] = {};
    void* actor = nullptr;
    bool actorContextBuilt = false;
    if (playerLive) {
        if (!BuildRouteContext(actorContext, player, seed)) {
            Log(2, "decisions: the evaluation context could not be built - 503");
            return 5;
        }
        actor = player;
        actorContextBuilt = true;
    }
    if (characterId != 0) {
        void* resolved =
            LookupCharacterById(characterId, actorContextBuilt ? actorContext : nullptr);
        if (resolved == nullptr) {
            if (actorContextBuilt) ScopeLinkDestroyContext(actorContext);
            return 6;
        }
        if (actorContextBuilt) ScopeLinkDestroyContext(actorContext);
        if (!BuildRouteContext(actorContext, resolved, seed)) {
            Log(2, "decisions: the requested character's context could not be built - 503");
            return 5;
        }
        actor = resolved;
        actorContextBuilt = true;
    }
    if (actor == nullptr) {
        if (actorContextBuilt) ScopeLinkDestroyContext(actorContext);
        Log(2, "decisions: no character to evaluate decisions for - 503");
        return 5;
    }
    std::int32_t actorId = 0;
    if (!RouteRead(actor, ck2net::kCharacterIdOffset, actorId) || actorId <= 0) {
        ScopeLinkDestroyContext(actorContext);
        Log(2, "decisions: the character id could not be read - 503");
        return 5;
    }

    std::vector<ScannedDecision> decisions;
    const bool buildTooltips = includeTooltips && ck2net::DecisionTooltipRuntimeReady();
    bool loggedTooltipFault = false;
    auto* managerBytes = static_cast<unsigned char*>(manager);
    for (const DecisionRouteSection& section : kDecisionRouteSections) {
        void** begin = nullptr;
        void** end = nullptr;
        if (!RouteRead(managerBytes, section.pairOffset + 0x10, begin) ||
            !RouteRead(managerBytes, section.pairOffset + 0x18, end)) {
            ScopeLinkDestroyContext(actorContext);
            return 5;
        }
        if (begin == nullptr || end == nullptr || end <= begin) continue;
        // Index 0 of every section vector is the engine's sentinel, not a decision.
        for (void** entry = begin + 1; entry < end; ++entry) {
            void* decision = nullptr;
            if (!RouteRead(entry, 0, decision) || decision == nullptr) continue;
            void* vtable = nullptr;
            if (!RouteRead(decision, 0, vtable) || vtable != g_decisionVtable) continue;
            ScannedDecision scanned;
            scanned.section = &section;
            if (!ReadDecisionName(decision, scanned.name) || scanned.name.empty()) continue;
            if (static_cast<int>(decisions.size()) >= kMaxDecisions) {
                ScopeLinkDestroyContext(actorContext);
                Log(2, "decisions: more than %d decisions - refusing the read", kMaxDecisions);
                return 5;
            }
            if (!section.characterScope) {
                scanned.potential = 2;
                scanned.allow = 2;
                scanned.targetCount = section.targeted ? 0 : -1;
            } else if (section.targeted) {
                const unsigned char fromPotential = EvaluateFromPotential(decision, actorContext);
                scanned.potential = fromPotential;
                if (fromPotential != 1) {
                    scanned.allow = fromPotential == 2 ? 2 : 0;
                    scanned.targetCount = 0;
                } else {
                    TargetEvaluation targets =
                        EvaluateDecisionTargets(decision, actor, actorContext, seed);
                    scanned.targets = std::move(targets.ids);
                    scanned.targetCount = targets.total;
                    scanned.allow = targets.total > 0 ? 1 : (targets.error ? 2 : 0);
                }
            } else {
                scanned.potential =
                    EvaluateDecisionValue(decision, actorContext, g_decisionPotential);
                scanned.allow = EvaluateDecisionValue(decision, actorContext, g_decisionAllow);
            }
            // Non-character sections need a title/holding scope the route does not build, so
            // their tooltips are omitted (fail closed) like their potential/allow.
            if (buildTooltips && section.characterScope) {
                ck2net::DecisionTooltipStrings tooltip;
                bool tooltipFaulted = false;
                if (ck2net::BuildDecisionTooltips(decision, actorContext, tooltip,
                                                  tooltipFaulted)) {
                    scanned.hasTooltips = true;
                    scanned.descriptionTooltip = std::move(tooltip.description);
                    scanned.effectsTooltip = std::move(tooltip.effects);
                    scanned.conditionsTooltip = std::move(tooltip.conditions);
                    scanned.highPriorityTooltip = std::move(tooltip.highPriority);
                } else if (tooltipFaulted && !loggedTooltipFault) {
                    loggedTooltipFault = true;
                    Log(1, "decisions: a tooltip builder faulted for '%s' - its tooltips are "
                           "omitted",
                        scanned.name.c_str());
                }
            }
            decisions.push_back(std::move(scanned));
        }
    }
    ScopeLinkDestroyContext(actorContext);

    std::string characterName;
    const bool hasCharacterName = ReadCharacterName(actor, characterName);

    const int count = static_cast<int>(decisions.size());
    const int recordBytes = includeTooltips ? static_cast<int>(sizeof(DecisionRecordV2Wire))
                                            : static_cast<int>(sizeof(DecisionRecordWire));
    long long required = static_cast<long long>(sizeof(DecisionsHeaderWire)) +
                         static_cast<long long>(count) * recordBytes;
    if (hasCharacterName) required += static_cast<long long>(characterName.size()) + 1;
    for (const ScannedDecision& decision : decisions) {
        required += static_cast<long long>(decision.name.size()) + 1;
        required += static_cast<long long>(std::strlen(decision.section->kind)) + 1;
        required += static_cast<long long>(decision.targets.size()) * sizeof(std::int32_t);
        if (includeTooltips && decision.hasTooltips) {
            required += static_cast<long long>(decision.descriptionTooltip.size()) + 1;
            required += static_cast<long long>(decision.effectsTooltip.size()) + 1;
            required += static_cast<long long>(decision.conditionsTooltip.size()) + 1;
            required += static_cast<long long>(decision.highPriorityTooltip.size()) + 1;
        }
    }
    if (required > 0x7fffffff) {
        Log(2, "decisions: the decision list buffer would exceed 2 GiB - refusing the read");
        return 5;
    }
    const int needed = static_cast<int>(required);
    if (outWrittenBytes != nullptr) *outWrittenBytes = needed;
    if (outDecisionCount != nullptr) *outDecisionCount = count;
    if (outBuffer == nullptr || outCapacity < needed) return 4;

    std::memset(outBuffer, 0, static_cast<std::size_t>(needed));
    int offset = 0;
    DecisionsHeaderWire header{};
    header.version = includeTooltips ? kDecisionsTooltipsBufferVersion : kDecisionsBufferVersion;
    header.recordSize = recordBytes;
    header.decisionCount = count;
    header.characterId = actorId;
    header.characterNameOffset = hasCharacterName ? offset : -1;
    // The header sits at byte 0; strings and target ids follow the reserved record block, so
    // characterNameOffset is written after the records are reserved (below).
    const int recordsAt = static_cast<int>(sizeof(DecisionsHeaderWire));
    offset = recordsAt + count * recordBytes;
    if (offset > outCapacity) return 5;
    if (hasCharacterName) {
        if (!AppendString(outBuffer, outCapacity, offset, characterName,
                          header.characterNameOffset)) {
            return 5;
        }
    }
    std::memcpy(outBuffer, &header, sizeof(header));
    for (int index = 0; index < count; ++index) {
        const ScannedDecision& decision = decisions[static_cast<std::size_t>(index)];
        DecisionRecordV2Wire extended{};
        DecisionRecordWire& record = extended.base;
        extended.descriptionOffset = -1;
        extended.effectsOffset = -1;
        extended.conditionsOffset = -1;
        extended.highPriorityOffset = -1;
        record.potential = decision.potential;
        record.allow = decision.allow;
        record.targetCount = decision.targetCount;
        record.targetsOffset = -1;
        record.targetListCount = 0;
        if (!AppendString(outBuffer, outCapacity, offset, decision.name, record.nameOffset))
            return 5;
        std::string kind(decision.section->kind);
        if (!AppendString(outBuffer, outCapacity, offset, kind, record.kindOffset)) return 5;
        if (!decision.targets.empty()) {
            record.targetsOffset = offset;
            record.targetListCount = static_cast<int>(decision.targets.size());
            if (!AppendBytes(outBuffer, outCapacity, offset, decision.targets.data(),
                             static_cast<int>(decision.targets.size() *
                                              sizeof(std::int32_t)))) {
                return 5;
            }
        }
        if (includeTooltips && decision.hasTooltips) {
            if (!AppendString(outBuffer, outCapacity, offset, decision.descriptionTooltip,
                              extended.descriptionOffset) ||
                !AppendString(outBuffer, outCapacity, offset, decision.effectsTooltip,
                              extended.effectsOffset) ||
                !AppendString(outBuffer, outCapacity, offset, decision.conditionsTooltip,
                              extended.conditionsOffset) ||
                !AppendString(outBuffer, outCapacity, offset, decision.highPriorityTooltip,
                              extended.highPriorityOffset)) {
                return 5;
            }
        }
        std::memcpy(static_cast<unsigned char*>(outBuffer) + recordsAt + index * recordBytes,
                    &extended, includeTooltips
                                    ? static_cast<std::size_t>(sizeof(extended))
                                    : static_cast<std::size_t>(sizeof(record)));
    }
    if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
    return 0;
}

}  // namespace

unsigned char __cdecl ReadDecisions(void* outBuffer, int outCapacity, int* outWrittenBytes,
                                    int* outDecisionCount, int characterId) {
    return ReadDecisionsCore(false, outBuffer, outCapacity, outWrittenBytes, outDecisionCount,
                             characterId);
}

unsigned char __cdecl ReadDecisionsWithTooltips(void* outBuffer, int outCapacity,
                                                 int* outWrittenBytes, int* outDecisionCount,
                                                 int characterId) {
    return ReadDecisionsCore(true, outBuffer, outCapacity, outWrittenBytes, outDecisionCount,
                             characterId);
}

unsigned char __cdecl TakeDecision(const char* nameUtf8, int targetCharacterId,
                                   int* outCharacterId, int* outTargetId) {
    if (outCharacterId != nullptr) *outCharacterId = 0;
    if (outTargetId != nullptr) *outTargetId = 0;

    void* player = nullptr;
    void* world = nullptr;
    const int phase = ck2net::SessionPlayerRead(&player, &world);
    if (phase == 1) return 1;
    if (phase == 2) return 2;
    if (phase != 3) return 3;
    if (!g_decisionRouteWired || !g_decisionWired) {
        Log(2, "decision take '%s': the decision route is not wired in this load - 503",
            nameUtf8 != nullptr ? nameUtf8 : "?");
        return 7;
    }
    if (nameUtf8 == nullptr || nameUtf8[0] == '\0') return 4;
    void* manager = DecisionManager();
    if (manager == nullptr) {
        Log(2, "decision take '%s': the decision manager is unavailable - 503", nameUtf8);
        return 7;
    }
    if (player == nullptr || !ScopeLinkCharacterAlive(player)) {
        Log(2, "decision take '%s': the active player character is unavailable - 503",
            nameUtf8);
        return 7;
    }

    alignas(16) unsigned char nameView[0x20] = {};
    MakeMsStringView(nameView, nameUtf8);
    const DecisionRouteSection* section = nullptr;
    void* decision = FindDecisionAcrossSections(manager, nameView, section);
    if (decision == nullptr || section == nullptr) {
        Log(1, "decision take '%s': no decision answers that name - 404", nameUtf8);
        return 4;
    }

    const std::int32_t seed = RouteSeed(world);
    alignas(16) unsigned char actorContext[kScopeContextSize] = {};
    if (!BuildRouteContext(actorContext, player, seed)) {
        Log(2, "decision take '%s': the evaluation context could not be built - 503", nameUtf8);
        return 7;
    }
    std::int32_t playerId = 0;
    if (!RouteRead(player, ck2net::kCharacterIdOffset, playerId) || playerId <= 0) {
        ScopeLinkDestroyContext(actorContext);
        Log(2, "decision take '%s': the player character id could not be read - 503", nameUtf8);
        return 7;
    }

    void* target = nullptr;
    if (targetCharacterId != 0) {
        target = LookupCharacterById(targetCharacterId, actorContext);
        if (target == nullptr) {
            ScopeLinkDestroyContext(actorContext);
            Log(1, "decision take '%s': no live character with id %d - 404", nameUtf8,
                targetCharacterId);
            return 5;
        }
    }
    std::int32_t targetId = 0;
    if (target != nullptr) RouteRead(target, ck2net::kCharacterIdOffset, targetId);

    alignas(16) unsigned char targetContext[kScopeContextSize] = {};
    void* execContext = actorContext;
    unsigned char allowed = 1;
    if (section->targeted) {
        // The filter (+0x8b4) is the list's candidate menu, not a take gate: only the target clauses decide.
        if (target == nullptr) {
            ScopeLinkDestroyContext(actorContext);
            Log(1, "decision take '%s': a targeted decision needs a target character id - 400",
                nameUtf8);
            return 8;
        }
        const unsigned char fromPotential = EvaluateFromPotential(decision, actorContext);
        if (fromPotential != 1) {
            allowed = fromPotential;
        } else if (!BuildRouteContext(targetContext, target, seed)) {
            ScopeLinkDestroyContext(actorContext);
            Log(2, "decision take '%s': the target evaluation context could not be built - 503",
                nameUtf8);
            return 7;
        } else {
            *reinterpret_cast<void**>(targetContext + 0xb8) = actorContext;
            const unsigned char potential =
                EvaluateDecisionValue(decision, targetContext, g_decisionPotential);
            if (potential != 1) {
                allowed = potential;
            } else {
                allowed = EvaluateDecisionValue(decision, targetContext, g_decisionAllow);
            }
            execContext = targetContext;
        }
    } else {
        if (!section->characterScope) {
            allowed = 2;
        } else {
            const unsigned char potential =
                EvaluateDecisionValue(decision, actorContext, g_decisionPotential);
            if (potential != 1) {
                allowed = potential;
            } else {
                allowed = EvaluateDecisionValue(decision, actorContext, g_decisionAllow);
            }
        }
    }
    if (allowed != 1) {
        if (execContext == targetContext) {
            *reinterpret_cast<void**>(targetContext + 0xb8) = targetContext;
            ScopeLinkDestroyContext(targetContext);
        }
        ScopeLinkDestroyContext(actorContext);
        Log(1, "decision take '%s': %s for character %d%s - 409", nameUtf8,
            allowed == 2 ? "potential/allow could not be evaluated" :
                           "potential/allow is false",
            playerId, target != nullptr ? " and the target" : "");
        return 6;
    }

    void* command = g_decisionAlloc(kDecisionCommandSize);
    if (command == nullptr) {
        if (execContext == targetContext) {
            *reinterpret_cast<void**>(targetContext + 0xb8) = targetContext;
            ScopeLinkDestroyContext(targetContext);
        }
        ScopeLinkDestroyContext(actorContext);
        Log(2, "decision take '%s': no memory for the execute_decision_command - 503", nameUtf8);
        return 7;
    }
    bool submitted = false;
    bool built = false;
    __try {
        void* builtCommand =
            g_decisionCommandCtor(command, nameView, execContext, static_cast<unsigned char>(0));
        built = builtCommand != nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        built = false;
    }
    if (!built) {
        g_decisionFree(command);
        if (execContext == targetContext) {
            *reinterpret_cast<void**>(targetContext + 0xb8) = targetContext;
            ScopeLinkDestroyContext(targetContext);
        }
        ScopeLinkDestroyContext(actorContext);
        Log(2, "decision take '%s': the execute_decision_command could not be built - 503",
            nameUtf8);
        return 7;
    }
    void* session = nullptr;
    if (!ReadSession(world, session) || !SessionGateOpen(session)) {
        DestroyCommand(command);
        if (execContext == targetContext) {
            *reinterpret_cast<void**>(targetContext + 0xb8) = targetContext;
            ScopeLinkDestroyContext(targetContext);
        }
        ScopeLinkDestroyContext(actorContext);
        Log(2, "decision take '%s': the session is unavailable or refused the command - 503",
            nameUtf8);
        return 7;
    }
    __try {
        g_decisionSubmit(session, command);
        submitted = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        submitted = false;
    }
    // A fault inside the hand-off leaves the command to the session (never double-free);
    // only the pre-check refusal above destroys it.
    if (execContext == targetContext) {
        *reinterpret_cast<void**>(targetContext + 0xb8) = targetContext;
        ScopeLinkDestroyContext(targetContext);
    }
    ScopeLinkDestroyContext(actorContext);
    if (!submitted) {
        Log(2, "decision take '%s': the session hand-off faulted - 503", nameUtf8);
        return 7;
    }
    if (outCharacterId != nullptr) *outCharacterId = playerId;
    if (outTargetId != nullptr) *outTargetId = targetId;
    if (targetId != 0) {
        Log(0, "decision take '%s': submitted execute_decision_command for player character "
               "%d, target %d",
            nameUtf8, playerId, targetId);
    } else {
        Log(0, "decision take '%s': submitted execute_decision_command for player character %d",
            nameUtf8, playerId);
    }
    return 0;
}

unsigned char __cdecl ReadCharacter(int characterId, void* outBuffer, int outCapacity,
                                    int* outWrittenBytes) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;

    void* player = nullptr;
    void* world = nullptr;
    const int phase = ck2net::SessionPlayerRead(&player, &world);
    if (phase == 1) return 1;
    if (phase == 2) return 2;
    if (phase != 3) return 3;
    if (ck2net::character_host::g_engine.characterById == nullptr ||
        ck2net::character_host::g_engine.primaryTitle == nullptr ||
        ck2net::character_host::g_engine.inCommand == nullptr ||
        ck2net::character_host::g_engine.traitRegistry == nullptr ||
        ck2net::character_host::g_engine.flagNameVectorCell == nullptr ||
        ck2net::character_host::g_engine.titlePoolCell == nullptr ||
        ck2net::character_host::g_engine.emptyTitleCell == nullptr ||
        (ck2net::character_host::g_engine.currentDate == nullptr &&
         ck2net::character_host::g_engine.isAliveDateCell == nullptr) ||
        !g_scopeLinkWired || g_scopeLink.contextVtable == nullptr) {
        Log(2, "character: the character route is not wired in this load - 503");
        return 5;
    }
    if (characterId <= 0) return 6;

    void* target = LookupCharacterById(characterId, nullptr);
    if (target == nullptr) {
        Log(1, "character: no live character with id %d - 404", characterId);
        return 6;
    }
    std::int32_t resolvedId = 0;
    if (!RouteRead(target, ck2net::kCharacterIdOffset, resolvedId) || resolvedId <= 0) {
        Log(2, "character: the character id could not be read - 503");
        return 5;
    }
    const std::int32_t seed = RouteSeed(world);
    alignas(16) unsigned char targetContext[kScopeContextSize] = {};
    if (!BuildRouteContext(targetContext, target, seed)) {
        Log(2, "character: the evaluation context could not be built - 503");
        return 5;
    }

    CharacterSummaryWire header{};
    header.version = kCharacterBufferVersion;
    header.headerSize = static_cast<int>(sizeof(CharacterSummaryWire));
    header.id = resolvedId;
    header.age = ck2net::CharacterGetAge(target);
    std::int32_t birthWord = 0;
    RouteRead(target, ck2net::kCharacterBirthDateOffset, birthWord);
    header.birthday = CalendarFromWord(birthWord);
    header.isFemale = ck2net::CharacterIsFemale(target) != 0 ? 1 : 0;
    header.isAlive = ck2net::CharacterIsAlive(target) != 0 ? 1 : 0;
    header.isLanded = ck2net::CharacterIsLanded(target) != 0 ? 1 : 0;
    header.inCommand = ck2net::CharacterInCommand(target) != 0 ? 1 : 0;
    header.tier = ck2net::CharacterGetTier(target);
    header.prestigeMilli = ck2net::CharacterGetPrestige(target);
    header.pietyMilli = ck2net::CharacterGetPiety(target);
    header.wealthQ15 = ck2net::CharacterGetWealth(target);
    header.diplomacy = ck2net::CharacterGetDiplomacy(target);
    header.martial = ck2net::CharacterGetMartial(target);
    header.stewardship = ck2net::CharacterGetStewardship(target);
    header.intrigue = ck2net::CharacterGetIntrigue(target);
    header.learning = ck2net::CharacterGetLearning(target);
    {
        void* record = nullptr;
        void* realmWrapper = nullptr;
        std::int32_t score = 0;
        if (RouteRead(target, ck2net::kCharacterRecordOffset, record) && record != nullptr &&
            RouteRead(record, ck2net::kRecordRealmWrapperOffset, realmWrapper) &&
            realmWrapper != nullptr &&
            RouteRead(realmWrapper, ck2net::kRealmScoreOffset, score)) {
            header.scoreMilli = score;
        }
    }

    std::string name;
    const bool hasName = ReadCharacterName(target, name);
    std::string culture;
    ReadRouteCulture(target, culture);
    std::string religion;
    ReadRouteReligion(target, religion);

    int primaryId = -1;
    int primaryRank = 0;
    std::string primaryName;
    if (!ReadRouteTitle(PrimaryTitleOf(target), primaryId, primaryRank, primaryName)) {
        primaryId = -1;
        primaryRank = 0;
        primaryName.clear();
    }
    int liegeId = -1;
    std::string liegeName;
    ResolveRouteLiege(target, targetContext, liegeId, liegeName);
    int capitalId = -1;
    int capitalRank = 0;
    std::string capitalName;
    ResolveRouteCapitalHolding(target, targetContext, capitalId, capitalRank, capitalName);
    ScopeLinkDestroyContext(targetContext);

    std::vector<std::string> traits;
    std::vector<std::string> modifiers;
    std::vector<std::string> flags;
    CollectRouteTraits(target, traits);
    CollectRouteModifiers(target, modifiers);
    CollectRouteFlags(target, resolvedId, flags);

    const bool hasPrimaryName = !primaryName.empty();
    const bool hasLiegeName = !liegeName.empty();
    const bool hasCapitalName = !capitalName.empty();
    header.primaryTitleId = primaryId;
    header.primaryTitleRank = primaryRank;
    header.liegeId = liegeId;
    header.capitalHoldingId = capitalId;
    header.capitalHoldingRank = capitalRank;

    const int traitCount = static_cast<int>(traits.size());
    const int modifierCount = static_cast<int>(modifiers.size());
    const int flagCount = static_cast<int>(flags.size());
    header.traitCount = traitCount;
    header.modifierCount = modifierCount;
    header.flagCount = flagCount;

    long long required = static_cast<long long>(sizeof(CharacterSummaryWire));
    required += static_cast<long long>(traitCount + modifierCount + flagCount) * sizeof(int);
    auto addString = [&required](const std::string& text) {
        required += static_cast<long long>(text.size()) + 1;
    };
    if (hasName) addString(name);
    addString(culture);
    addString(religion);
    if (hasPrimaryName) addString(primaryName);
    if (hasLiegeName) addString(liegeName);
    if (hasCapitalName) addString(capitalName);
    for (const std::string& text : traits) addString(text);
    for (const std::string& text : modifiers) addString(text);
    for (const std::string& text : flags) addString(text);
    if (required > 0x7fffffff) {
        Log(2, "character: the summary buffer would exceed 2 GiB - refusing the read");
        return 5;
    }
    const int needed = static_cast<int>(required);
    if (outWrittenBytes != nullptr) *outWrittenBytes = needed;
    if (outBuffer == nullptr || outCapacity < needed) return 4;

    std::memset(outBuffer, 0, static_cast<std::size_t>(needed));
    unsigned char* base = static_cast<unsigned char*>(outBuffer);
    const int traitArrayAt = static_cast<int>(sizeof(CharacterSummaryWire));
    const int modifierArrayAt = traitArrayAt + traitCount * static_cast<int>(sizeof(int));
    const int flagArrayAt = modifierArrayAt + modifierCount * static_cast<int>(sizeof(int));
    int offset = flagArrayAt + flagCount * static_cast<int>(sizeof(int));
    auto writeString = [&](const std::string& text) -> int {
        const int at = offset;
        std::memcpy(base + at, text.c_str(), text.size() + 1);
        offset += static_cast<int>(text.size()) + 1;
        return at;
    };
    auto writeList = [&](const std::vector<std::string>& list, int arrayAt) {
        for (std::size_t index = 0; index < list.size(); ++index) {
            const int at = writeString(list[index]);
            std::memcpy(base + arrayAt + static_cast<int>(index) * static_cast<int>(sizeof(int)),
                        &at, sizeof(at));
        }
    };

    header.nameOffset = hasName ? writeString(name) : -1;
    header.cultureOffset = writeString(culture);
    header.religionOffset = writeString(religion);
    header.primaryTitleNameOffset = hasPrimaryName ? writeString(primaryName) : -1;
    header.liegeNameOffset = hasLiegeName ? writeString(liegeName) : -1;
    header.capitalHoldingNameOffset = hasCapitalName ? writeString(capitalName) : -1;
    header.traitsOffset = traitCount > 0 ? traitArrayAt : -1;
    header.modifiersOffset = modifierCount > 0 ? modifierArrayAt : -1;
    header.flagsOffset = flagCount > 0 ? flagArrayAt : -1;
    writeList(traits, traitArrayAt);
    writeList(modifiers, modifierArrayAt);
    writeList(flags, flagArrayAt);
    if (header.primaryTitleId < 0 && !hasPrimaryName) {
        header.primaryTitleRank = 0;
    }
    std::memcpy(base, &header, sizeof(header));
    if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
    return 0;
}

namespace {

constexpr int kCharacterOpinionBufferVersion = 1;
constexpr int kMaxCharacterOpinionRows = 1024;
constexpr std::size_t kMaxCharacterOpinionEntries = 1u << 20;

struct CharacterOpinionWire {
    int version;
    int headerSize;
    int id;
    int other;
    int opinion;
    int modifierCount;
    int modifiersOffset;
    int reserved0;
};
static_assert(sizeof(CharacterOpinionWire) == 32, "the opinion header is 32 bytes");

struct CharacterOpinionModifierWire {
    int nameOffset;
    int value;
    int count;
};
static_assert(sizeof(CharacterOpinionModifierWire) == 12,
              "the opinion modifier record is 12 bytes");

struct CharacterOpinionModifier {
    std::string name;
    int value;
    int count;
};

// Walks the character record's opinion-pair map (record+0xad4..+0xadc) for the entry keyed by the
// other character pointer and copies the list object's active rows. An absent entry is an empty
// list; false means a bound or a row field could not be read.
bool CollectOpinionModifiers(void* character, void* other,
                             std::vector<CharacterOpinionModifier>& out) {
    out.clear();
    void* record = nullptr;
    if (!RouteRead(character, ck2net::kCharacterRecordOffset, record)) return false;
    if (record == nullptr) return true;

    const unsigned char* begin = nullptr;
    const unsigned char* end = nullptr;
    if (!RouteRead(record, ck2net::kRecordOpinionMapBeginOffset, begin)) return false;
    if (!RouteRead(record, ck2net::kRecordOpinionMapEndOffset, end)) return false;
    if (begin == nullptr && end == nullptr) return true;
    if (begin == nullptr || end == nullptr) return false;
    const std::uintptr_t firstAddress = reinterpret_cast<std::uintptr_t>(begin);
    const std::uintptr_t lastAddress = reinterpret_cast<std::uintptr_t>(end);
    if (lastAddress < firstAddress) return false;
    const std::uintptr_t span = lastAddress - firstAddress;
    if (span % ck2net::kRecordOpinionEntrySize != 0) return false;
    const std::size_t entryCount = span / ck2net::kRecordOpinionEntrySize;
    if (entryCount > kMaxCharacterOpinionEntries) return false;

    void* list = nullptr;
    for (std::size_t index = 0; index < entryCount; ++index) {
        const std::size_t entry = index * ck2net::kRecordOpinionEntrySize;
        void* key = nullptr;
        if (!RouteRead(begin, entry, key)) return false;
        if (key != other) continue;
        if (!RouteRead(begin, entry + sizeof(void*), list)) return false;
        break;
    }
    if (list == nullptr) return true;

    const unsigned char* rowBegin = nullptr;
    const unsigned char* rowEnd = nullptr;
    if (!RouteRead(list, ck2net::kOpinionRowListBeginOffset, rowBegin)) return false;
    if (!RouteRead(list, ck2net::kOpinionRowListEndOffset, rowEnd)) return false;
    if (rowBegin == nullptr && rowEnd == nullptr) return true;
    if (rowBegin == nullptr || rowEnd == nullptr) return false;
    const std::uintptr_t rowFirst = reinterpret_cast<std::uintptr_t>(rowBegin);
    const std::uintptr_t rowLast = reinterpret_cast<std::uintptr_t>(rowEnd);
    if (rowLast < rowFirst) return false;
    const std::uintptr_t rowSpan = rowLast - rowFirst;
    if (rowSpan % sizeof(void*) != 0) return false;
    const std::size_t rowCount = rowSpan / sizeof(void*);
    if (rowCount > kMaxCharacterOpinionRows) return false;

    for (std::size_t index = 0; index < rowCount; ++index) {
        void* row = nullptr;
        if (!RouteRead(rowBegin, index * sizeof(void*), row)) return false;
        if (row == nullptr) continue;
        std::int16_t count = 0;
        unsigned char removed = 0;
        void* definition = nullptr;
        if (!RouteRead(row, ck2net::kOpinionRowCountOffset, count)) return false;
        if (!RouteRead(row, ck2net::kOpinionRowRemovedOffset, removed)) return false;
        if (!RouteRead(row, ck2net::kOpinionRowTypeOffset, definition)) return false;
        if (count <= 0 || removed != 0 || definition == nullptr) continue;
        std::int32_t value = 0;
        if (!RouteRead(definition, ck2net::kOpinionDefinitionValueOffset, value)) return false;
        char rawName[128];
        const int nameLength = ck2net::character_host::ReadReligionName(
            definition, ck2net::kOpinionDefinitionNameOffset, rawName,
            static_cast<int>(sizeof(rawName)));
        if (nameLength <= 0) continue;
        CharacterOpinionModifier modifier;
        modifier.name.assign(rawName, static_cast<std::size_t>(nameLength));
        modifier.value = static_cast<int>(value);
        modifier.count = static_cast<int>(count);
        out.push_back(modifier);
    }
    return true;
}

}  // namespace

unsigned char __cdecl ReadCharacterOpinion(int characterId, int otherId, void* outBuffer,
                                           int outCapacity, int* outWrittenBytes) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;

    void* player = nullptr;
    void* world = nullptr;
    const int phase = ck2net::SessionPlayerRead(&player, &world);
    if (phase == 1) return 1;
    if (phase == 2) return 2;
    if (phase != 3) return 3;
    const auto& engine = ck2net::character_host::g_engine;
    if (engine.characterById == nullptr || engine.opinion == nullptr) {
        Log(2, "character opinion: the opinion route is not wired in this load - 503");
        return 5;
    }
    if (characterId <= 0) return 6;
    if (otherId <= 0) return 7;

    void* character = LookupCharacterById(characterId, nullptr);
    if (character == nullptr) {
        Log(1, "character opinion: no live character with id %d - 404", characterId);
        return 6;
    }
    void* other = LookupCharacterById(otherId, nullptr);
    if (other == nullptr) {
        Log(1, "character opinion: no live other character with id %d - 404", otherId);
        return 7;
    }
    std::int32_t resolvedId = 0;
    std::int32_t resolvedOther = 0;
    if (!RouteRead(character, ck2net::kCharacterIdOffset, resolvedId) || resolvedId <= 0 ||
        !RouteRead(other, ck2net::kCharacterIdOffset, resolvedOther) || resolvedOther <= 0) {
        Log(2, "character opinion: a character id could not be read - 503");
        return 5;
    }
    const int opinion = ck2net::CharacterOpinionOf(character, other);
    if (opinion == INT_MIN) {
        Log(2, "character opinion: the engine opinion body faulted or was unavailable - 503");
        return 5;
    }
    std::vector<CharacterOpinionModifier> modifiers;
    if (!CollectOpinionModifiers(character, other, modifiers)) {
        Log(2, "character opinion: the opinion-pair map bounds could not be read - 503");
        return 5;
    }

    const int modifierCount = static_cast<int>(modifiers.size());
    long long required = static_cast<long long>(sizeof(CharacterOpinionWire)) +
                         static_cast<long long>(modifierCount) *
                             static_cast<long long>(sizeof(CharacterOpinionModifierWire));
    for (const CharacterOpinionModifier& modifier : modifiers) {
        required += static_cast<long long>(modifier.name.size()) + 1;
    }
    if (required > 0x7fffffff) {
        Log(2, "character opinion: the reply buffer would exceed 2 GiB - refusing the read");
        return 5;
    }
    const int needed = static_cast<int>(required);
    if (outWrittenBytes != nullptr) *outWrittenBytes = needed;
    if (outBuffer == nullptr || outCapacity < needed) return 4;

    std::memset(outBuffer, 0, static_cast<std::size_t>(needed));
    unsigned char* base = static_cast<unsigned char*>(outBuffer);
    CharacterOpinionWire header{};
    header.version = kCharacterOpinionBufferVersion;
    header.headerSize = static_cast<int>(sizeof(CharacterOpinionWire));
    header.id = resolvedId;
    header.other = resolvedOther;
    header.opinion = opinion;
    header.modifierCount = modifierCount;
    header.modifiersOffset =
        modifierCount > 0 ? static_cast<int>(sizeof(CharacterOpinionWire)) : -1;
    int offset = static_cast<int>(sizeof(CharacterOpinionWire) +
                                 modifierCount * sizeof(CharacterOpinionModifierWire));
    for (int index = 0; index < modifierCount; ++index) {
        const CharacterOpinionModifier& modifier =
            modifiers[static_cast<std::size_t>(index)];
        CharacterOpinionModifierWire record{};
        record.nameOffset = offset;
        record.value = modifier.value;
        record.count = modifier.count;
        std::memcpy(base + offset, modifier.name.c_str(), modifier.name.size() + 1);
        offset += static_cast<int>(modifier.name.size()) + 1;
        std::memcpy(base + static_cast<int>(sizeof(CharacterOpinionWire)) +
                        index * static_cast<int>(sizeof(CharacterOpinionModifierWire)),
                    &record, sizeof(record));
    }
    std::memcpy(base, &header, sizeof(header));
    if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
    return 0;
}

namespace {

constexpr int kTitleBufferVersion = 1;
constexpr int kMaxTitleBuildings = 4096;

struct TitleSummaryWire {
    int version;
    int headerSize;
    int id;
    int tier;
    int holderId;
    int provinceId;
    int buildingCount;
    int buildingsOffset;
    int nameOffset;
    int reserved0;
    int reserved1;
    int reserved2;
};
static_assert(sizeof(TitleSummaryWire) == 48, "the title summary header is 48 bytes");

// 0 ok, 1 launcher, 2 mainMenu, 3 phase unknown, 4 engine unavailable/fault, 5 title not found.
struct RouteTitleTarget {
    unsigned char status = 0;
    void* title = nullptr;
};

RouteTitleTarget ResolveRouteTitleTarget(int titleId, int capital) {
    RouteTitleTarget result;
    void* player = nullptr;
    void* world = nullptr;
    const int phase = ck2net::SessionPlayerRead(&player, &world);
    if (phase == 1) {
        result.status = 1;
        return result;
    }
    if (phase == 2) {
        result.status = 2;
        return result;
    }
    if (phase != 3) {
        result.status = 3;
        return result;
    }
    if (!g_titleWired || ck2net::character_host::g_engine.titlePoolCell == nullptr ||
        ck2net::character_host::g_engine.emptyTitleCell == nullptr) {
        Log(2, "title: the title route is not wired in this load - 503");
        result.status = 4;
        return result;
    }
    if (capital != 0) {
        if (!g_scopeLinkWired || g_scopeLink.contextVtable == nullptr) {
            Log(2, "title: the capital holding lookup is not wired in this load - 503");
            result.status = 4;
            return result;
        }
        if (player == nullptr || !ScopeLinkCharacterAlive(player)) {
            Log(2, "title: the active player character is unavailable - 503");
            result.status = 4;
            return result;
        }
        const std::int32_t seed = RouteSeed(world);
        alignas(16) unsigned char context[kScopeContextSize] = {};
        if (!BuildRouteContext(context, player, seed)) {
            Log(2, "title: the evaluation context could not be built - 503");
            result.status = 4;
            return result;
        }
        void* object = nullptr;
        int kind = 0;
        const int resolved = ResolveScopeLinkInContext(context, player, "capital_holding", &object,
                                                       &kind);
        ScopeLinkDestroyContext(context);
        if (resolved != 1 || object == nullptr || kind != ck2net::kKindTitle) {
            Log(1, "title: the active player has no capital holding title - 404");
            result.status = 5;
            return result;
        }
        result.title = object;
        return result;
    }
    void* title = nullptr;
    if (titleId <= 0 || !ck2net::CharacterTitleGetQuiet(titleId, &title) || title == nullptr) {
        Log(1, "title: no live title with id %d - 404", titleId);
        result.status = 5;
        return result;
    }
    result.title = title;
    return result;
}

bool CollectRouteBuildings(void* record, std::vector<std::string>& out) {
    out.clear();
    const void* first = nullptr;
    const void* last = nullptr;
    if (!ck2net::character_host::SafeRead(record, ck2net::kTitleRecordBuildingBeginOffset,
                                          first) ||
        !ck2net::character_host::SafeRead(record, ck2net::kTitleRecordBuildingEndOffset, last)) {
        return false;
    }
    if (first == nullptr && last == nullptr) return true;
    if (first == nullptr || last == nullptr) return false;
    const auto firstAddress = reinterpret_cast<std::uintptr_t>(first);
    const auto lastAddress = reinterpret_cast<std::uintptr_t>(last);
    if (lastAddress < firstAddress) return false;
    const auto span = lastAddress - firstAddress;
    if (span % sizeof(void*) != 0) return false;
    const std::size_t count = span / sizeof(void*);
    if (count > static_cast<std::size_t>(kMaxTitleBuildings)) return false;
    for (std::size_t index = 0; index < count; ++index) {
        void* building = nullptr;
        if (!ck2net::character_host::SafeRead(first, index * sizeof(void*), building))
            return false;
        if (building == nullptr) continue;
        char raw[256];
        const int length = ck2net::character_host::ReadReligionName(
            building, ck2net::kBuildingNameOffset, raw, static_cast<int>(sizeof(raw)));
        if (length < 0) return false;
        if (length == 0) continue;
        out.emplace_back(raw, static_cast<std::size_t>(length));
        if (out.size() > static_cast<std::size_t>(kMaxTitleBuildings)) return false;
    }
    return true;
}

}  // namespace

unsigned char __cdecl ReadTitle(int titleId, int capital, void* outBuffer, int outCapacity,
                                int* outWrittenBytes) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;

    const RouteTitleTarget target = ResolveRouteTitleTarget(titleId, capital);
    if (target.status == 4) return 5;
    if (target.status == 5) return 6;
    if (target.status != 0) return target.status;

    void* title = target.title;
    const int resolvedId = ck2net::CharacterTitleId(title);
    const int tier = ck2net::CharacterTitleRank(title);
    int holderId = -1;
    void* holder = ck2net::CharacterTitleHolder(title);
    if (holder != nullptr) {
        std::int32_t id = 0;
        if (RouteRead(holder, ck2net::kCharacterIdOffset, id) && id > 0) holderId = id;
    }
    const int provinceId = ck2net::CharacterTitleProvince(title);

    std::vector<char> nameRaw(ck2net::kTitleNameMax + 1, '\0');
    const int nameLength = ck2net::CharacterTitleName(
        title, nameRaw.data(), static_cast<int>(nameRaw.size()));
    const bool hasName = nameLength >= 0;
    std::string name;
    if (hasName) name.assign(nameRaw.data(), static_cast<std::size_t>(nameLength));

    void* record = nullptr;
    if (!ck2net::character_host::ResolveTitleRecord(title, &record) || record == nullptr) {
        Log(2, "title: the title record could not be resolved for id %d - 503", resolvedId);
        return 5;
    }
    std::vector<std::string> buildings;
    if (!CollectRouteBuildings(record, buildings)) {
        Log(2, "title: the building list of title %d could not be read - 503", resolvedId);
        return 5;
    }

    const int buildingCount = static_cast<int>(buildings.size());
    long long required = static_cast<long long>(sizeof(TitleSummaryWire)) +
                         static_cast<long long>(buildingCount) * sizeof(int);
    if (hasName) required += static_cast<long long>(name.size()) + 1;
    for (const std::string& building : buildings)
        required += static_cast<long long>(building.size()) + 1;
    if (required > 0x7fffffff) {
        Log(2, "title: the summary buffer would exceed 2 GiB - refusing the read");
        return 5;
    }
    const int needed = static_cast<int>(required);
    if (outWrittenBytes != nullptr) *outWrittenBytes = needed;
    if (outBuffer == nullptr || outCapacity < needed) return 4;

    std::memset(outBuffer, 0, static_cast<std::size_t>(needed));
    unsigned char* base = static_cast<unsigned char*>(outBuffer);
    int offset = static_cast<int>(sizeof(TitleSummaryWire));
    const int buildingsAt = offset;
    offset += buildingCount * static_cast<int>(sizeof(int));
    auto writeString = [&](const std::string& text) -> int {
        const int at = offset;
        std::memcpy(base + at, text.c_str(), text.size() + 1);
        offset += static_cast<int>(text.size()) + 1;
        return at;
    };

    TitleSummaryWire header{};
    header.version = kTitleBufferVersion;
    header.headerSize = static_cast<int>(sizeof(TitleSummaryWire));
    header.id = resolvedId >= 0 ? resolvedId : titleId;
    header.tier = tier;
    header.holderId = holderId;
    header.provinceId = provinceId;
    header.buildingCount = buildingCount;
    header.buildingsOffset = buildingCount > 0 ? buildingsAt : -1;
    header.nameOffset = hasName ? writeString(name) : -1;
    for (int index = 0; index < buildingCount; ++index) {
        const int at = writeString(buildings[static_cast<std::size_t>(index)]);
        std::memcpy(base + buildingsAt + index * static_cast<int>(sizeof(int)), &at, sizeof(at));
    }
    std::memcpy(base, &header, sizeof(header));
    if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
    return 0;
}

unsigned char __cdecl SetTitleBuilding(int titleId, int capital, const char* buildingUtf8,
                                       int add, int* outTitleId, int* outPresent) {
    if (outTitleId != nullptr) *outTitleId = 0;
    if (outPresent != nullptr) *outPresent = 0;
    if (buildingUtf8 == nullptr || buildingUtf8[0] == '\0' || (add != 0 && add != 1)) {
        Log(1, "title building: invalid request - 400");
        return 7;
    }
    const RouteTitleTarget target = ResolveRouteTitleTarget(titleId, capital);
    if (target.status == 4) return 6;
    if (target.status == 5) return 4;
    if (target.status != 0) return target.status;

    void* title = target.title;
    if (ck2net::character_host::g_engine.buildingRegistry == nullptr ||
        ck2net::character_host::g_engine.lawMapFind == nullptr ||
        ck2net::character_host::g_engine.holdingAddBuilding == nullptr ||
        ck2net::character_host::g_engine.holdingRemoveBuilding == nullptr) {
        Log(2, "title building: the building registry or settlement writer did not resolve in "
               "this load - 503");
        return 6;
    }
    const int resolvedId = ck2net::CharacterTitleId(title);
    if (ck2net::character_host::ResolveBuilding(buildingUtf8) == nullptr) {
        Log(1, "title building: '%s' is not a building in this build's registry - 404",
            buildingUtf8);
        return 5;
    }
    const unsigned char written =
        add != 0 ? ck2net::CharacterTitleAddBuilding(title, buildingUtf8)
                 : ck2net::CharacterTitleRemoveBuilding(title, buildingUtf8);
    if (written == 0) {
        Log(2, "title building: %s '%s' on title %d was refused by the engine (holding type "
               "mismatch or a fault) - 503",
            add != 0 ? "add" : "remove", buildingUtf8, resolvedId);
        return 6;
    }
    const bool present = ck2net::CharacterTitleHasBuilding(title, buildingUtf8) != 0;
    if (present != (add != 0)) {
        Log(2, "title building: %s '%s' on title %d did not leave the expected present state - "
               "503",
            add != 0 ? "add" : "remove", buildingUtf8, resolvedId);
        return 6;
    }
    if (outTitleId != nullptr) *outTitleId = resolvedId;
    if (outPresent != nullptr) *outPresent = present ? 1 : 0;
    Log(0, "title building: %s '%s' on title %d -> present %d", add != 0 ? "add" : "remove",
        buildingUtf8, resolvedId, present ? 1 : 0);
    return 0;
}

// GET /game/minor-titles and the character minor-title routes (ck2net/gen/abi.csv word 185).
constexpr int kMinorTitleBufferVersion = 1;
constexpr int kMinorTitleMaxTitles = 4096;
constexpr int kMinorTitleListAll = 0;
constexpr int kMinorTitleListHeld = 1;
constexpr int kMinorTitleSet = 2;

struct MinorTitlesHeaderWire {
    int version;
    int headerSize;
    int recordSize;
    int titleCount;
    int recordsOffset;
    int characterId;
};
static_assert(sizeof(MinorTitlesHeaderWire) == 24, "the minor-title header is 24 bytes");

struct MinorTitleRecordWire {
    int nameOffset;
    int ordinal;
    int allowedToHold;
    int allowedToGrant;
};
static_assert(sizeof(MinorTitleRecordWire) == 16, "the minor-title record is 16 bytes");

struct RouteMinorTitle {
    std::string name;
    int ordinal = 0;
    bool allowedToHold = false;
    bool allowedToGrant = false;
};

bool RouteMinorTitleDatabase(void*& database) noexcept {
    database = nullptr;
    const auto& engine = ck2net::character_host::g_engine;
    if (engine.titleDatabaseCell == nullptr) return false;
    if (!ck2net::character_host::SafeRead(engine.titleDatabaseCell, 0, database)) return false;
    return database != nullptr;
}

bool CollectRouteMinorTitles(std::vector<RouteMinorTitle>& out) {
    out.clear();
    void* database = nullptr;
    if (!RouteMinorTitleDatabase(database)) {
        Log(2, "minor titles: the title database is unavailable in this load - 503");
        return false;
    }
    const auto& registry = ck2net::content::minor_title::kKind.registry;
    void* root = static_cast<unsigned char*>(database) + registry.add;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!ck2net::character_host::SafeRead(root, registry.begin, begin) ||
        !ck2net::character_host::SafeRead(root, registry.end, end)) {
        Log(2, "minor titles: the title database's minor-title vector header could not be read - 503");
        return false;
    }
    if (begin == nullptr && end == nullptr) return true;
    if (begin == nullptr || end == nullptr || end < begin) {
        Log(2, "minor titles: the title database's minor-title vector is inconsistent - 503");
        return false;
    }
    const std::size_t span = static_cast<std::size_t>(
        static_cast<const unsigned char*>(end) - static_cast<const unsigned char*>(begin));
    if (span % sizeof(void*) != 0) {
        Log(2, "minor titles: the minor-title vector span %zu is not a pointer multiple - 503",
            span);
        return false;
    }
    const std::size_t count = span / sizeof(void*);
    if (count > static_cast<std::size_t>(kMinorTitleMaxTitles)) {
        Log(2, "minor titles: the minor-title vector holds %zu entries, over the %d cap - 503",
            count, kMinorTitleMaxTitles);
        return false;
    }
    for (std::size_t index = 0; index < count; ++index) {
        void* definition = nullptr;
        if (!ck2net::character_host::SafeRead(begin, index * sizeof(void*), definition))
            return false;
        if (definition == nullptr) continue;
        char raw[256];
        const int length = ck2net::character_host::ReadReligionName(
            definition, ck2net::content::minor_title::kNameOffset, raw,
            static_cast<int>(sizeof(raw)));
        if (length < 0) {
            Log(2, "minor titles: a definition's name could not be read - 503");
            return false;
        }
        if (length == 0) continue;
        unsigned short ordinal = 0;
        if (!ck2net::character_host::SafeRead(definition, ck2net::content::minor_title::kIdField,
                                              ordinal)) {
            Log(2, "minor titles: a definition's ordinal could not be read - 503");
            return false;
        }
        if (ordinal == 0) continue;
        void* holdClass = nullptr;
        void* grantClass = nullptr;
        if (!ck2net::character_host::SafeRead(definition, kMinorTitleAllowedToHoldOffset,
                                              holdClass) ||
            !ck2net::character_host::SafeRead(definition, kMinorTitleAllowedToGrantOffset,
                                              grantClass)) {
            Log(2, "minor titles: a definition's clause blocks could not be read - 503");
            return false;
        }
        RouteMinorTitle title;
        title.name.assign(raw, static_cast<std::size_t>(length));
        title.ordinal = static_cast<int>(ordinal);
        title.allowedToHold = holdClass != nullptr;
        title.allowedToGrant = grantClass != nullptr;
        out.push_back(std::move(title));
    }
    return true;
}

bool ReadRouteMinorTitleHeld(unsigned char* array, std::size_t ordinal, bool& held) noexcept {
    held = false;
    if (array == nullptr) return false;
    unsigned char byte = 0;
    if (!ck2net::character_host::SafeRead(array, ordinal, byte)) return false;
    held = byte != 0;
    return true;
}

// The SEH frame sits in its own function: MinorTitleRoute holds a std::vector, so MSVC refuses
// __try in it (C2712), and this helper needs no C++ unwinding.
bool CallRouteMinorTitleWriter(void* character, void* definition, void* writer,
                               bool grant) noexcept {
    bool faulted = false;
    __try {
        if (grant) {
            reinterpret_cast<void(__cdecl*)(void*, void*, int, int)>(writer)(character, definition,
                                                                             1, 0);
        } else {
            reinterpret_cast<void(__cdecl*)(void*, void*, int)>(writer)(character, definition, 0);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    return !faulted;
}

unsigned char __cdecl MinorTitleRoute(int operation, int characterId, const char* titleUtf8,
                                      int grant, void* outBuffer, int outCapacity,
                                      int* outWrittenBytes, int* outOrdinal, int* outHeld) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
    if (outOrdinal != nullptr) *outOrdinal = 0;
    if (outHeld != nullptr) *outHeld = 0;

    void* player = nullptr;
    void* world = nullptr;
    const int phase = ck2net::SessionPlayerRead(&player, &world);
    if (phase == 1) return 1;
    if (phase == 2) return 2;
    if (phase != 3) return 3;
    if (operation < kMinorTitleListAll || operation > kMinorTitleSet) return 8;

    if (operation == kMinorTitleSet) {
        if (characterId <= 0 || titleUtf8 == nullptr || titleUtf8[0] == '\0' ||
            (grant != 0 && grant != 1))
            return 8;
        const auto& engine = ck2net::character_host::g_engine;
        if (engine.minorTitleFind == nullptr || engine.minorTitleGrant == nullptr ||
            engine.minorTitleRevoke == nullptr) {
            Log(2, "minor title: the grant/revoke route is not wired in this load - 503");
            return 5;
        }
        void* database = nullptr;
        if (!RouteMinorTitleDatabase(database)) {
            Log(2, "minor title: the title database is unavailable in this load - 503");
            return 5;
        }
        void* character = LookupCharacterById(characterId, nullptr);
        if (character == nullptr) {
            Log(1, "minor title: no live character with id %d - 404", characterId);
            return 6;
        }
        void* definition = ck2net::CharacterTitleDefinition(titleUtf8, 0);
        if (definition == nullptr) {
            Log(1, "minor title: no minor title named '%s' - 404", titleUtf8);
            return 7;
        }
        unsigned short ordinal = 0;
        if (!ck2net::character_host::SafeRead(definition, ck2net::content::minor_title::kIdField,
                                              ordinal)) {
            Log(2, "minor title: the definition's ordinal could not be read - 503");
            return 5;
        }
        void* record = nullptr;
        unsigned char* array = nullptr;
        if (!ck2net::character_host::SafeRead(character, ck2net::kCharacterRecordOffset, record) ||
            record == nullptr ||
            !ck2net::character_host::SafeRead(record, ck2net::kCharacterMinorTitleArrayOffset,
                                              array) ||
            array == nullptr) {
            Log(2, "minor title: the character's minor-title array is unavailable - 503");
            return 5;
        }
        bool held = false;
        if (!ReadRouteMinorTitleHeld(array, ordinal, held)) {
            Log(2, "minor title: the character's minor-title array could not be read - 503");
            return 5;
        }
        const bool wantGrant = grant != 0;
        const bool before = held;
        if (before != wantGrant) {
            void* writer = wantGrant ? engine.minorTitleGrant : engine.minorTitleRevoke;
            if (!CallRouteMinorTitleWriter(character, definition, writer, wantGrant)) {
                Log(2, "minor title: the engine's %s writer faulted - 503",
                    wantGrant ? "grant" : "revoke");
                return 5;
            }
            if (!ReadRouteMinorTitleHeld(array, ordinal, held)) {
                Log(2, "minor title: the character's minor-title array could not be read - 503");
                return 5;
            }
            if (held != wantGrant) {
                Log(2, "minor title: %s '%s' on character %d was refused by the engine - 503",
                    wantGrant ? "grant" : "revoke", titleUtf8, characterId);
                return 5;
            }
        }
        if (outOrdinal != nullptr) *outOrdinal = static_cast<int>(ordinal);
        if (outHeld != nullptr) *outHeld = held ? 1 : 0;
        Log(0, "minor title: %s '%s' (ordinal %u) on character %d -> held %d",
            wantGrant ? "grant" : "revoke", titleUtf8, static_cast<unsigned>(ordinal),
            characterId, held ? 1 : 0);
        return 0;
    }

    if (operation == kMinorTitleListHeld && characterId <= 0) return 8;
    std::vector<RouteMinorTitle> titles;
    if (!CollectRouteMinorTitles(titles)) return 5;

    unsigned char* array = nullptr;
    if (operation == kMinorTitleListHeld) {
        void* character = LookupCharacterById(characterId, nullptr);
        if (character == nullptr) {
            Log(1, "minor titles: no live character with id %d - 404", characterId);
            return 6;
        }
        void* record = nullptr;
        if (!ck2net::character_host::SafeRead(character, ck2net::kCharacterRecordOffset, record) ||
            record == nullptr ||
            !ck2net::character_host::SafeRead(record, ck2net::kCharacterMinorTitleArrayOffset,
                                              array) ||
            array == nullptr) {
            Log(2, "minor titles: the character's minor-title array is unavailable - 503");
            return 5;
        }
        std::vector<RouteMinorTitle> heldTitles;
        heldTitles.reserve(titles.size());
        for (const RouteMinorTitle& title : titles) {
            bool held = false;
            if (!ReadRouteMinorTitleHeld(array, static_cast<std::size_t>(title.ordinal), held)) {
                Log(2, "minor titles: the character's minor-title array could not be read - 503");
                return 5;
            }
            if (held) heldTitles.push_back(title);
        }
        titles.swap(heldTitles);
    }

    const int titleCount = static_cast<int>(titles.size());
    long long required = static_cast<long long>(sizeof(MinorTitlesHeaderWire)) +
                         static_cast<long long>(titleCount) * sizeof(MinorTitleRecordWire);
    for (const RouteMinorTitle& title : titles)
        required += static_cast<long long>(title.name.size()) + 1;
    if (required > 0x7fffffff) {
        Log(2, "minor titles: the list buffer would exceed 2 GiB - refusing the read");
        return 5;
    }
    const int needed = static_cast<int>(required);
    if (outWrittenBytes != nullptr) *outWrittenBytes = needed;
    if (outBuffer == nullptr || outCapacity < needed) return 4;

    std::memset(outBuffer, 0, static_cast<std::size_t>(needed));
    unsigned char* base = static_cast<unsigned char*>(outBuffer);
    int offset = static_cast<int>(sizeof(MinorTitlesHeaderWire));
    MinorTitlesHeaderWire header{};
    header.version = kMinorTitleBufferVersion;
    header.headerSize = static_cast<int>(sizeof(MinorTitlesHeaderWire));
    header.recordSize = static_cast<int>(sizeof(MinorTitleRecordWire));
    header.titleCount = titleCount;
    header.recordsOffset = offset;
    header.characterId = operation == kMinorTitleListHeld ? characterId : 0;
    offset += titleCount * static_cast<int>(sizeof(MinorTitleRecordWire));
    for (int index = 0; index < titleCount; ++index) {
        const RouteMinorTitle& title = titles[static_cast<std::size_t>(index)];
        MinorTitleRecordWire record{};
        record.nameOffset = offset;
        record.ordinal = title.ordinal;
        record.allowedToHold = title.allowedToHold ? 1 : 0;
        record.allowedToGrant = title.allowedToGrant ? 1 : 0;
        std::memcpy(base + offset, title.name.c_str(), title.name.size() + 1);
        offset += static_cast<int>(title.name.size()) + 1;
        const int recordAt = static_cast<int>(sizeof(MinorTitlesHeaderWire)) +
                             index * static_cast<int>(sizeof(MinorTitleRecordWire));
        std::memcpy(base + recordAt, &record, sizeof(record));
    }
    std::memcpy(base, &header, sizeof(header));
    if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
    return 0;
}

// GET /game/rulers's flat wire (ck2net/gen/abi.csv word 178). All offsets are from buffer start;
// -1 marks an absent string/id; records are fixed 64 bytes followed by NUL-terminated UTF-8 strings.
constexpr int kRulersBufferVersion = 1;
constexpr int kMaxRulers = 1000;
constexpr int kMaxRulerCharacters = 1000000;
constexpr std::size_t kRulerQueryMax = 64;

struct RulersHeaderWire {
    int version;
    int headerSize;
    int recordSize;
    int rulerCount;
    int totalMatching;
    int reserved;
};
static_assert(sizeof(RulersHeaderWire) == 24, "the rulers header is 24 bytes");

struct RulerRecordWire {
    int id;
    int age;
    int isFemale;
    int tier;
    int independent;
    int isPatrician;
    int primaryTitleId;
    int primaryTitleTier;
    int primaryTitleNameOffset;
    int realmId;
    int realmNameOffset;
    int nameOffset;
    int governmentNameOffset;
    int governmentGroupOffset;
    int reserved0;
    int reserved1;
};
static_assert(sizeof(RulerRecordWire) == 64, "the ruler record is 64 bytes");

bool IsValidGovernmentQuery(const char* text) noexcept {
    if (text == nullptr) return true;
    const std::size_t length = std::strlen(text);
    if (length == 0) return true;
    if (length > kRulerQueryMax) return false;
    for (std::size_t index = 0; index < length; ++index) {
        const unsigned char c = static_cast<unsigned char>(text[index]);
        const bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool digit = c >= '0' && c <= '9';
        if (!alpha && !digit && c != '_') return false;
    }
    return true;
}

bool EqualsIgnoreCase(const std::string& text, const std::string& other) noexcept {
    if (text.size() != other.size()) return false;
    for (std::size_t index = 0; index < text.size(); ++index) {
        unsigned char a = static_cast<unsigned char>(text[index]);
        unsigned char b = static_cast<unsigned char>(other[index]);
        if (a >= 'A' && a <= 'Z') a = static_cast<unsigned char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<unsigned char>(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

const char* GovernmentGroupName(unsigned char flags) noexcept {
    if ((flags & ck2net::kGovernmentGroupFeudal) != 0) return "feudal";
    if ((flags & ck2net::kGovernmentGroupTheocracy) != 0) return "theocracy";
    if ((flags & ck2net::kGovernmentGroupRepublic) != 0) return "republic";
    if ((flags & ck2net::kGovernmentGroupTribal) != 0) return "tribal";
    if ((flags & ck2net::kGovernmentGroupNomadic) != 0) return "nomadic";
    return "none";
}

bool ReadRouteGovernment(void* character, std::string& name, std::string& group) noexcept {
    name.clear();
    group.clear();
    void* government = nullptr;
    if (!RouteRead(character, ck2net::kCharacterGovernmentOffset, government) ||
        government == nullptr)
        return false;
    char raw[128];
    const int length = ck2net::character_host::ReadReligionName(
        government, ck2net::kGovernmentNameOffset, raw, static_cast<int>(sizeof(raw)));
    if (length <= 0) return false;
    name.assign(raw, static_cast<std::size_t>(length));
    unsigned char flags = 0;
    if (!RouteRead(government, ck2net::kGovernmentGroupFlagsOffset, flags)) return false;
    group = GovernmentGroupName(flags);
    return true;
}

// The top liege of a character's +0x1a8 liege chain: the character itself when its link is self.
void* TopLiegeOf(void* character) noexcept {
    void* current = character;
    for (int hops = 0; hops < 64; ++hops) {
        void* liege = nullptr;
        if (!RouteRead(current, ck2net::kCharacterCourtLinkOffset, liege) || liege == nullptr)
            return nullptr;
        if (liege == current) return current;
        current = liege;
    }
    return nullptr;
}

unsigned char __cdecl ReadRulers(const char* governmentUtf8, int independent, int limit,
                                 void* outBuffer, int outCapacity, int* outWrittenBytes) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
    if (limit < 1 || limit > kMaxRulers ||
        (independent != -1 && independent != 0 && independent != 1) ||
        !IsValidGovernmentQuery(governmentUtf8)) {
        Log(1, "rulers: invalid request - 400");
        return 6;
    }

    void* player = nullptr;
    void* world = nullptr;
    const int phase = ck2net::SessionPlayerRead(&player, &world);
    if (phase == 1) return 1;
    if (phase == 2) return 2;
    if (phase != 3) return 3;
    if (ck2net::character_host::g_engine.primaryTitle == nullptr ||
        ck2net::character_host::g_engine.familyPalace == nullptr ||
        (ck2net::character_host::g_engine.currentDate == nullptr &&
         ck2net::character_host::g_engine.isAliveDateCell == nullptr) ||
        world == nullptr) {
        Log(2, "rulers: the rulers route is not wired in this load - 503");
        return 5;
    }

    const void* begin = nullptr;
    const void* end = nullptr;
    if (!RouteRead(world, ck2net::kWorldCharacterBeginOffset, begin) ||
        !RouteRead(world, ck2net::kWorldCharacterEndOffset, end)) {
        Log(2, "rulers: the world character vector could not be read - 503");
        return 5;
    }
    std::size_t characterCount = 0;
    if (begin != nullptr || end != nullptr) {
        if (begin == nullptr || end == nullptr ||
            reinterpret_cast<std::uintptr_t>(end) < reinterpret_cast<std::uintptr_t>(begin)) {
            Log(2, "rulers: the world character vector is unreadable - 503");
            return 5;
        }
        const std::uintptr_t span = reinterpret_cast<std::uintptr_t>(end) -
                                    reinterpret_cast<std::uintptr_t>(begin);
        if (span % sizeof(void*) != 0) {
            Log(2, "rulers: the world character vector span is misaligned - 503");
            return 5;
        }
        characterCount = span / sizeof(void*);
        if (characterCount > static_cast<std::size_t>(kMaxRulerCharacters)) {
            Log(2, "rulers: the world character vector is implausibly large - 503");
            return 5;
        }
    }

    std::string query;
    if (governmentUtf8 != nullptr && governmentUtf8[0] != '\0') query.assign(governmentUtf8);

    struct RulerCandidate {
        int id = 0;
        void* character = nullptr;
        bool independent = false;
        std::string governmentName;
        std::string governmentGroup;
    };
    std::vector<RulerCandidate> candidates;
    if (characterCount > 0) candidates.reserve(characterCount < 4096 ? characterCount : 4096);
    for (std::size_t index = 0; index < characterCount; ++index) {
        void* character = nullptr;
        if (!RouteRead(begin, index * sizeof(void*), character)) {
            Log(2, "rulers: a world character slot could not be read - 503");
            return 5;
        }
        if (character == nullptr) continue;
        if (ck2net::CharacterIsValid(character) == 0) continue;
        if (ck2net::CharacterIsAlive(character) == 0) continue;
        if (ck2net::CharacterIsLanded(character) == 0) continue;
        RulerCandidate candidate;
        candidate.character = character;
        if (!ReadRouteGovernment(character, candidate.governmentName,
                                 candidate.governmentGroup))
            continue;
        if (!query.empty() && !EqualsIgnoreCase(query, candidate.governmentName) &&
            (candidate.governmentGroup == "none" ||
             !EqualsIgnoreCase(query, candidate.governmentGroup))) {
            continue;
        }
        void* liege = nullptr;
        if (!RouteRead(character, ck2net::kCharacterCourtLinkOffset, liege)) continue;
        candidate.independent = liege == character;
        if (independent == 1 && !candidate.independent) continue;
        if (independent == 0 && candidate.independent) continue;
        std::int32_t id = 0;
        if (!RouteRead(character, ck2net::kCharacterIdOffset, id) || id <= 0) continue;
        candidate.id = static_cast<int>(id);
        candidates.push_back(std::move(candidate));
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const RulerCandidate& a, const RulerCandidate& b) { return a.id < b.id; });
    candidates.erase(std::unique(candidates.begin(), candidates.end(),
                                 [](const RulerCandidate& a, const RulerCandidate& b) {
                                     return a.id == b.id;
                                 }),
                     candidates.end());
    const int totalMatching = static_cast<int>(candidates.size());
    if (static_cast<int>(candidates.size()) > limit)
        candidates.resize(static_cast<std::size_t>(limit));

    struct RulerWireData {
        RulerRecordWire record{};
        std::string name;
        std::string primaryTitleName;
        std::string realmName;
        std::string governmentName;
        std::string governmentGroup;
        bool hasName = false;
        bool hasPrimaryTitleName = false;
        bool hasRealmName = false;
    };
    std::vector<RulerWireData> rulers;
    rulers.reserve(candidates.size());
    for (const RulerCandidate& candidate : candidates) {
        void* character = candidate.character;
        RulerWireData data;
        RulerRecordWire& record = data.record;
        record.id = candidate.id;
        record.age = ck2net::CharacterGetAge(character);
        record.isFemale = ck2net::CharacterIsFemale(character) != 0 ? 1 : 0;
        record.tier = ck2net::CharacterGetTier(character);
        record.independent = candidate.independent ? 1 : 0;
        record.isPatrician = ck2net::CharacterIsPatrician(character) != 0 ? 1 : 0;
        record.primaryTitleId = -1;
        record.primaryTitleTier = 0;
        record.primaryTitleNameOffset = -1;
        record.realmId = -1;
        record.realmNameOffset = -1;
        record.nameOffset = -1;
        record.governmentNameOffset = -1;
        record.governmentGroupOffset = -1;
        data.hasName = ReadCharacterName(character, data.name);
        void* title = PrimaryTitleOf(character);
        int primaryId = -1;
        int primaryRank = 0;
        if (ReadRouteTitle(title, primaryId, primaryRank, data.primaryTitleName)) {
            record.primaryTitleId = primaryId;
            record.primaryTitleTier = primaryRank;
            data.hasPrimaryTitleName = !data.primaryTitleName.empty();
        } else {
            data.primaryTitleName.clear();
        }
        void* top = TopLiegeOf(character);
        if (top != nullptr && ck2net::CharacterIsValid(top) != 0) {
            std::int32_t realmId = 0;
            if (RouteRead(top, ck2net::kCharacterIdOffset, realmId) && realmId > 0) {
                record.realmId = static_cast<int>(realmId);
                data.hasRealmName = ReadCharacterName(top, data.realmName);
            }
        }
        data.governmentName = candidate.governmentName;
        data.governmentGroup = candidate.governmentGroup;
        rulers.push_back(std::move(data));
    }

    long long required = static_cast<long long>(sizeof(RulersHeaderWire)) +
                         static_cast<long long>(rulers.size()) * sizeof(RulerRecordWire);
    auto addString = [&required](const std::string& text, bool present) {
        if (present && !text.empty()) required += static_cast<long long>(text.size()) + 1;
    };
    for (const RulerWireData& data : rulers) {
        addString(data.name, data.hasName);
        addString(data.primaryTitleName, data.hasPrimaryTitleName);
        addString(data.realmName, data.hasRealmName);
        addString(data.governmentName, !data.governmentName.empty());
        addString(data.governmentGroup, !data.governmentGroup.empty());
    }
    if (required > 0x7fffffff) {
        Log(2, "rulers: the ruler buffer would exceed 2 GiB - refusing the read");
        return 5;
    }
    const int needed = static_cast<int>(required);
    if (outWrittenBytes != nullptr) *outWrittenBytes = needed;
    if (outBuffer == nullptr || outCapacity < needed) return 4;

    std::memset(outBuffer, 0, static_cast<std::size_t>(needed));
    unsigned char* base = static_cast<unsigned char*>(outBuffer);
    int offset = static_cast<int>(sizeof(RulersHeaderWire)) +
                 static_cast<int>(rulers.size()) * static_cast<int>(sizeof(RulerRecordWire));
    auto writeString = [&](const std::string& text, bool present) -> int {
        if (!present || text.empty()) return -1;
        const int at = offset;
        std::memcpy(base + at, text.c_str(), text.size() + 1);
        offset += static_cast<int>(text.size()) + 1;
        return at;
    };
    for (std::size_t index = 0; index < rulers.size(); ++index) {
        RulerWireData& data = rulers[index];
        data.record.nameOffset = writeString(data.name, data.hasName);
        data.record.primaryTitleNameOffset =
            writeString(data.primaryTitleName, data.hasPrimaryTitleName);
        data.record.realmNameOffset = writeString(data.realmName, data.hasRealmName);
        data.record.governmentNameOffset =
            writeString(data.governmentName, !data.governmentName.empty());
        data.record.governmentGroupOffset =
            writeString(data.governmentGroup, !data.governmentGroup.empty());
        std::memcpy(base + sizeof(RulersHeaderWire) + index * sizeof(RulerRecordWire),
                    &data.record, sizeof(data.record));
    }
    RulersHeaderWire header{};
    header.version = kRulersBufferVersion;
    header.headerSize = static_cast<int>(sizeof(RulersHeaderWire));
    header.recordSize = static_cast<int>(sizeof(RulerRecordWire));
    header.rulerCount = static_cast<int>(rulers.size());
    header.totalMatching = totalMatching;
    header.reserved = 0;
    std::memcpy(base, &header, sizeof(header));
    if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
    return 0;
}

// POST /game/character/{id}/play (ABI 179): runs the console `play <id>` handler 0x1403D7F00 on
// the game thread with a one-argument vector and a scratch result block, then verifies the
// active player pointer moved to the target. The handler's result text is freed and discarded.
unsigned char __cdecl PlayCharacter(int characterId, int* outCharacterId) {
    if (outCharacterId != nullptr) *outCharacterId = 0;

    void* player = nullptr;
    void* world = nullptr;
    const int phase = ck2net::SessionPlayerRead(&player, &world);
    if (phase == 1) return 1;
    if (phase == 2) return 2;
    if (phase != 3) return 3;
    if (characterId <= 0) return 6;

    void* consolePlay = ck2net::character_host::g_engine.consolePlay;
    if (consolePlay == nullptr || ck2net::character_host::g_engine.characterById == nullptr ||
        world == nullptr) {
        Log(2, "play: the console play handler is not wired in this load - 503");
        return 5;
    }

    void* target = LookupCharacterById(characterId, nullptr);
    if (target == nullptr) {
        char line[96];
        std::snprintf(line, sizeof(line), "play: no live character with id %d - 404",
                      characterId);
        Log(1, line);
        return 4;
    }
    std::int32_t resolvedId = 0;
    if (!RouteRead(target, ck2net::kCharacterIdOffset, resolvedId) || resolvedId <= 0) {
        Log(2, "play: the target character id could not be read - 503");
        return 5;
    }

    // The console command signature: result is a bool plus an MSVC std::string (0x28 bytes);
    // the third argument is a {begin,end} vector of one 0x20-byte std::string holding the id.
    char idText[16];
    std::snprintf(idText, sizeof(idText), "%d", static_cast<int>(resolvedId));
    alignas(8) unsigned char argument[0x20] = {};
    const std::size_t idLength = std::strlen(idText);
    std::memcpy(argument, idText, idLength < 15 ? idLength : 15);
    const std::size_t inlineCapacity = 0xf;
    std::memcpy(argument + 0x10, &idLength, sizeof(idLength));
    std::memcpy(argument + 0x18, &inlineCapacity, sizeof(inlineCapacity));
    void* argumentVector[2] = {argument, argument + sizeof(argument)};
    alignas(8) unsigned char result[0x28] = {};

    using ConsolePlayFn = void* (__cdecl*)(void*, void*, void*);
    auto playCommand = reinterpret_cast<ConsolePlayFn>(consolePlay);
    bool faulted = false;
    __try {
        playCommand(result, nullptr, argumentVector);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
    if (faulted) {
        Log(2, "play: the console play handler faulted - 503");
        return 5;
    }

    std::size_t resultCapacity = 0;
    std::memcpy(&resultCapacity, result + 0x20, sizeof(resultCapacity));
    if (resultCapacity >= 0x10) {
        void* resultBuffer = nullptr;
        std::memcpy(&resultBuffer, result + 8, sizeof(resultBuffer));
        auto freeBuffer = reinterpret_cast<void(__cdecl*)(void*, void*, std::size_t)>(
            ck2net::character_host::g_engine.vectorFree);
        if (resultBuffer != nullptr && freeBuffer != nullptr) {
            __try {
                freeBuffer(result + 8, resultBuffer, resultCapacity + 1);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
    }

    void* activePlayer = nullptr;
    if (!RouteRead(world, ck2net::kWorldPlayerOffset, activePlayer) || activePlayer != target ||
        !ScopeLinkCharacterAlive(activePlayer)) {
        char line[128];
        std::snprintf(line, sizeof(line),
                      "play: the console play handler did not switch the active player to "
                      "character %d - 503",
                      static_cast<int>(resolvedId));
        Log(2, line);
        return 5;
    }
    if (outCharacterId != nullptr) *outCharacterId = static_cast<int>(resolvedId);
    return 0;
}

#if defined(CK2NET_TEST_SEAMS)
namespace {

struct DecisionTargetsProbeState {
    void** candidates = nullptr;
    int count = 0;
};

DecisionTargetsProbeState g_decisionTargetsProbe;

void __cdecl TestDecisionTargetList(void* vector, void* /*actor*/, int /*filter*/) {
    auto** slots = static_cast<void**>(vector);
    slots[0] = g_decisionTargetsProbe.candidates;
    slots[1] = g_decisionTargetsProbe.candidates + g_decisionTargetsProbe.count;
    slots[2] = slots[0];
}

unsigned char __cdecl TestDecisionPotentialEval(void* /*decision*/, void* context) {
    void* target = *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + 0x48);
    const unsigned char mode =
        target != nullptr ? static_cast<unsigned char*>(target)[0x10] : 2;
    if (mode == 0) return 0;
    if (mode == 1) return 1;
    *reinterpret_cast<volatile int*>(16) = 1;
    return 0;
}

unsigned char __cdecl TestDecisionAllowEval(void* /*decision*/, void* context) {
    void* target = *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + 0x48);
    const unsigned char mode =
        target != nullptr ? static_cast<unsigned char*>(target)[0x11] : 2;
    if (mode == 0) return 0;
    if (mode == 1) return 1;
    *reinterpret_cast<volatile int*>(16) = 1;
    return 0;
}

void __cdecl TestDecisionDestroyContextNoop(void*) {}

}  // namespace

int TestEvaluateDecisionTargets(void* decision, void* actor, void* actorContext,
                                void** candidates, int candidateCount, int* outIds,
                                int maxIds, int* outTotal, int* outError) {
    if (decision == nullptr || actor == nullptr || actorContext == nullptr ||
        candidates == nullptr || candidateCount < 0) {
        return 0;
    }
    DecisionEvalFn savedPotential = g_decisionPotential;
    DecisionEvalFn savedAllow = g_decisionAllow;
    DecisionTargetListFn savedTargetList = g_decisionTargetList;
    DecisionTargetsProbeState savedProbe = g_decisionTargetsProbe;
    void (*savedDestroy)(void*) = g_scopeLink.destroyContext;
    g_decisionPotential = &TestDecisionPotentialEval;
    g_decisionAllow = &TestDecisionAllowEval;
    g_decisionTargetList = &TestDecisionTargetList;
    g_decisionTargetsProbe.candidates = candidates;
    g_decisionTargetsProbe.count = candidateCount;
    g_scopeLink.destroyContext = &TestDecisionDestroyContextNoop;
    TargetEvaluation result = EvaluateDecisionTargets(decision, actor, actorContext, 1);
    g_scopeLink.destroyContext = savedDestroy;
    g_decisionPotential = savedPotential;
    g_decisionAllow = savedAllow;
    g_decisionTargetList = savedTargetList;
    g_decisionTargetsProbe = savedProbe;
    if (outTotal != nullptr) *outTotal = result.total;
    if (outError != nullptr) *outError = result.error ? 1 : 0;
    if (outIds != nullptr && maxIds > 0) {
        const int limit = static_cast<int>(result.ids.size()) < maxIds
                              ? static_cast<int>(result.ids.size())
                              : maxIds;
        for (int index = 0; index < limit; ++index) outIds[index] = result.ids[index];
    }
    return 1;
}
#endif

}  // namespace ck2net_internal

#if defined(CK2NET_TEST_SEAMS)
CK2SE_PLUGIN_EXPORT int Ck2NetTest_EvaluateDecisionTargets(void* decision, void* actor,
                                                           void* actorContext, void** candidates,
                                                           int candidateCount, int* outIds,
                                                           int maxIds, int* outTotal,
                                                           int* outError) {
    return ck2net_internal::TestEvaluateDecisionTargets(decision, actor, actorContext, candidates,
                                                        candidateCount, outIds, maxIds, outTotal,
                                                        outError);
}
#endif
