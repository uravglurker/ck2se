#include "ck2net_internal.h"

#include <limits>

using namespace ck2net_internal;


#if defined(CK2NET_TEST_SEAMS)
int g_testProbeReadyAfter = -1;
int g_testProbeCalls = 0;

ck2se::RegistrySignal TestRegistryProbe(void*) {
    ++g_testProbeCalls;
    if (g_testProbeReadyAfter >= 0 && g_testProbeCalls > g_testProbeReadyAfter) {
        ck2se::RegistrySignal ready;
        ready.ready = 1;
        ready.mainCall = 1;
        ready.bucketA = 1;
        ready.bucketB = 2;
        ready.nameMap = 3;
        return ready;
    }
    return ck2se::RegistrySignal{};
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetFolderList(const char* list, int bytes) {
    g_testFolderList = list;
    g_testFolderListBytes = bytes;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetRegistryProbe(int readyAfterTicks) {
    g_testProbeReadyAfter = readyAfterTicks;
    g_testProbeCalls = 0;
    g_registryProbe.store(&TestRegistryProbe);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_ResetRegistration() {
    g_registration.store(static_cast<int>(RegistrationState::Waiting));
    g_pumpTicks.store(0);
    g_testProbeCalls = 0;
    g_registrationStart = GetTickCount64();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_Tick() {
    OnGameTick();
    return g_registration.load();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegistrationState() { return g_registration.load(); }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_PumpHookInstalled() {
    return g_pumpOriginal.load() != nullptr ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ConfigureFolder(const char* utf8Folder, const char* modId) {
    return ConfigureFolder(utf8Folder, modId);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ConfigureList(const char* list, int bytes) {
    if (bytes <= 0) return 0;
    return static_cast<int>(ConfigureList(list, static_cast<std::size_t>(bytes)));
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_KeyCount() { return static_cast<int>(g_keys.Size()); }

CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_KeyText(int index) {
    const ck2net::Key* key = g_keys.At(static_cast<std::size_t>(index));
    return key != nullptr ? key->text : nullptr;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_WouldServe(const char* text) {
    if (text == nullptr) return 0;
    unsigned char context[ck2net::kTokenOffset + ck2net::kTokenRecordSize] = {};
    const std::int32_t kind = ck2net::kUnknownWordKind;
    std::memcpy(context + ck2net::kTokenOffset, &kind, sizeof(kind));
    std::snprintf(reinterpret_cast<char*>(context) + ck2net::kTokenTextOffset,
                  ck2net::kTokenTextMax, "%s", text);
    return ck2net::MatchCreatorContext(g_keys, context).outcome == ck2net::MatchOutcome::Matched
               ? 1
               : 0;
}

int g_testTriggerCalls = 0;
int g_testTriggerValue = 0;
void* g_testTriggerPointer = nullptr;
char g_testTriggerText[ck2net::kTokenTextMax] = {};

unsigned char __cdecl TestTriggerValueBody(void* /*scope*/, void* value, void* state) {
    ++g_testTriggerCalls;
    const int kind = static_cast<int>(reinterpret_cast<std::intptr_t>(state));
    g_testTriggerValue = static_cast<int>(reinterpret_cast<std::intptr_t>(value));
    g_testTriggerPointer = value; // a scope value is a pointer; the int field truncates
    g_testTriggerText[0] = '\0';
    if (kind == CK2NET_VALUE_STRING && value != nullptr) {
        std::snprintf(g_testTriggerText, sizeof(g_testTriggerText), "%s",
                      static_cast<const char*>(value));
    }
    return 1;
}

// Registers through the real table callback, so the native refusals are the shipped ones; answers the callback's own byte.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterTrigger(const char* modId, const char* name,
                                                   int valueKind) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const unsigned char registered =
        TableRegisterTrigger(name, valueKind, reinterpret_cast<void*>(&TestTriggerValueBody),
                             reinterpret_cast<void*>(static_cast<std::intptr_t>(valueKind)));
    g_currentMod[0] = '\0';
    return registered;
}

// What the last registered trigger body was handed, and how often it ran.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_TriggerCalls() { return g_testTriggerCalls; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_TriggerValue() { return g_testTriggerValue; }
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_TriggerPointer() { return g_testTriggerPointer; }
CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_TriggerText() { return g_testTriggerText; }

int g_testEffectCalls = 0;
int g_testEffectValue = 0;
void* g_testEffectPointer = nullptr;
char g_testEffectText[ck2net::kTokenTextMax] = {};

void __cdecl TestEffectBody(void* /*scope*/, void* value, void* state) {
    ++g_testEffectCalls;
    const int kind = static_cast<int>(reinterpret_cast<std::intptr_t>(state));
    g_testEffectValue = static_cast<int>(reinterpret_cast<std::intptr_t>(value));
    g_testEffectPointer = value; // a scope value is a pointer; the int field truncates
    g_testEffectText[0] = '\0';
    if (kind == CK2NET_VALUE_STRING && value != nullptr) {
        std::snprintf(g_testEffectText, sizeof(g_testEffectText), "%s",
                      static_cast<const char*>(value));
    }
}

void __cdecl TestEffectFault(void* /*scope*/, void* /*value*/, void* /*state*/) {
    *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEffect(const char* modId, const char* name,
                                                  int valueKind, int crashing) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const unsigned char registered =
        TableRegisterEffect(name, valueKind,
                            reinterpret_cast<void*>(crashing != 0 ? &TestEffectFault
                                                                  : &TestEffectBody),
                            reinterpret_cast<void*>(static_cast<std::intptr_t>(valueKind)));
    g_currentMod[0] = '\0';
    return registered;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EffectBodyCalls() { return g_testEffectCalls; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_EffectValue() { return g_testEffectValue; }
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EffectPointer() { return g_testEffectPointer; }
CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_EffectText() { return g_testEffectText; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_WouldServeEffect(const char* text) {
    if (text == nullptr) return 0;
    unsigned char context[ck2net::kTokenOffset + ck2net::kTokenRecordSize] = {};
    const std::int32_t kind = ck2net::kUnknownWordKind;
    std::memcpy(context + ck2net::kTokenOffset, &kind, sizeof(kind));
    std::snprintf(reinterpret_cast<char*>(context) + ck2net::kTokenTextOffset,
                  ck2net::kTokenTextMax, "%s", text);
    return ck2net::MatchEffectContext(g_keys, context).outcome ==
                   ck2net::MatchOutcome::Matched
               ? 1
               : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TextClauseWired() { return g_textClauseWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_MakeTextClause(const char* text, int shape) {
    if (!g_textClauseWired || text == nullptr || (shape != 1 && shape != 2)) return nullptr;
    auto* memory = static_cast<unsigned char*>(std::malloc(0x80));
    if (memory == nullptr) return nullptr;
    std::memset(memory, 0, 0x80);
    *reinterpret_cast<void**>(memory) = shape == 1
                                            ? static_cast<void*>(&g_triggerTextVtable[0])
                                            : static_cast<void*>(&g_effectTextVtable[0]);
    *reinterpret_cast<std::int32_t*>(memory + 0x28) =
        shape == 1 ? ck2net::kUnknownTriggerClauseId : ck2net::kUnknownEffectClauseId;
    ::new (static_cast<void*>(memory + 0x60)) std::string(text);
    return memory;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_FreeTextClause(void* clause) {
    if (clause == nullptr) return;
    static_cast<std::string*>(static_cast<void*>(static_cast<unsigned char*>(clause) + 0x60))
        ->~basic_string();
    std::free(clause);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EvaluateTextClause(void* clause, void* context, int shape) {
    if (clause == nullptr) return -1;
    void** vtable = *static_cast<void***>(clause);
    if (shape == 1) {
        auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(vtable[6]);
        return slot(clause, context);
    }
    auto slot = reinterpret_cast<void(__cdecl*)(void*, void*)>(vtable[12]);
    slot(clause, context);
    return 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TextCounter(int effect, int field) {
    const ck2net::HookCounters counters =
        effect != 0 ? ck2net::TextEffectCounters() : ck2net::TextCounters();
    switch (field) {
        case 0: return static_cast<int>(counters.entries);
        case 1: return static_cast<int>(counters.matched);
        case 2: return static_cast<int>(counters.unknownWords);
        default: return -1;
    }
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_ResetTextCounters() { ck2net::ResetTextCounters(); }

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_MakeEngineTextClause(const char* text, int shape) {
    if (!g_textClauseWired || text == nullptr || (shape != 1 && shape != 2)) return nullptr;
    auto* memory = static_cast<unsigned char*>(std::malloc(0x80));
    if (memory == nullptr) return nullptr;
    std::memset(memory, 0, 0x80);
    *reinterpret_cast<void**>(memory) =
        shape == 1 ? g_engineTriggerTextVtable : g_engineEffectTextVtable;
    *reinterpret_cast<std::int32_t*>(memory + 0x28) =
        shape == 1 ? ck2net::kUnknownTriggerClauseId : ck2net::kUnknownEffectClauseId;
    ::new (static_cast<void*>(memory + 0x60)) std::string(text);
    return memory;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_AdoptUnknownClause(int shape, void* clause) {
    if (shape == 1) {
        AdoptUnknownTrigger(nullptr, clause, nullptr);
    } else {
        AdoptUnknownEffect(nullptr, clause, nullptr);
    }
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TextClauseAdopted(void* clause, int shape) {
    if (clause == nullptr) return 0;
    const void* vtable = *static_cast<void** const*>(clause);
    if (shape == 1) return vtable == static_cast<void*>(&g_triggerTextVtable[0]) ? 1 : 0;
    return vtable == static_cast<void*>(&g_effectTextVtable[0]) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_StubAge() { return StubGetAge(nullptr); }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_StubIsValid() { return StubIsValid(nullptr); }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_StubRoot() { return TableRoot(nullptr) == nullptr ? 0 : 1; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_CharacterWired(int slot) {
    if (slot < 0 || slot >= ck2net::kSlotCount) return -1;
    return g_characterWired[slot] ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_Invoke(int slot, void* character, const char* name,
                                          int value) {
    Table table{};
    FillTable(&table, 2);
    switch (slot) {
        case kSlotGetId: return table.GetId(character);
        case kSlotAge: return table.GetAge(character);
        case kSlotPiety: return table.GetPiety(character);
        // The seam answers the raw Q15 as an int: the wiring fixtures hold whole gold well inside int range.
        case kSlotWealth: return static_cast<int>(table.GetWealth(character));
        case kSlotPrestige: return table.GetPrestige(character);
        case kSlotGetVariable: return table.GetVariable(character, name);
        case kSlotIsValid: return table.IsValid(character);
        case kSlotLanded: return table.IsLanded(character);
        case kSlotInCommand: return table.InCommand(character);
        case kSlotSocietyMemberOf: return table.SocietyMemberOf(character, name);
        case kSlotSocietyRank: return table.SocietyRank(character);
        case kSlotSocietyRankIs: return table.SocietyRankIs(character, name, value);
        case kSlotProvinceCulture: {
            void* culture = nullptr;
            table.ProvinceCulture(value, &culture);
            return culture == nullptr ? 0 : 1;
        }
        case kSlotProvinceReligion: {
            int id = -1;
            void* religion = nullptr;
            void* group = nullptr;
            table.ProvinceReligion(value, &id, &religion, &group);
            return religion == nullptr ? 0 : 1;
        }
        case kSlotSetCulture:
            return table.SetCulture(character,
                                    const_cast<void*>(static_cast<const void*>(name)));
        case kSlotSetReligion:
            return table.SetReligion(character,
                                     const_cast<void*>(static_cast<const void*>(name)));
        case kSlotAbdicate: return table.Abdicate(character, static_cast<unsigned char>(value));
        case kSlotBanish: return table.Banish(character);
        case kSlotHasTrait: return table.HasTrait(character, name);
        case kSlotHasTraitId: return table.HasTraitId(character, value);
        case kSlotTraitNamed: {
            int id = -1;
            table.TraitNamed(name, &id, nullptr);
            return id;
        }
        case kSlotReligionId: return table.ReligionId(character);
        case kSlotHasFlag: return table.HasFlag(character, name);
        case kSlotHasVariable: return table.HasVariable(character, name);
        case kSlotAddTrait:
            table.AddTrait(character, name);
            return 0;
        case kSlotSetFlag:
            table.SetFlag(character, name);
            return 0;
        case kSlotClearFlag:
            table.ClearFlag(character, name);
            return 0;
        case kSlotSetWealth:
            table.SetWealth(character, static_cast<double>(value));
            return 0;
        case kSlotOpinion:
            return table.OpinionOf(character,
                                   const_cast<void*>(static_cast<const void*>(name)));
        case kSlotMarried: return table.Married(character);
        case kSlotSameSex:
            return table.SameSex(character,
                                 const_cast<void*>(static_cast<const void*>(name)));
        case kSlotOppositeSex:
            return table.OppositeSex(character,
                                     const_cast<void*>(static_cast<const void*>(name)));
        case kSlotAi: return table.Ai(character);
        case kSlotHasHeresies: return table.HasHeresies(character);
        case kSlotHasDlc: return table.HasDlc(character, name);
        case kSlotIsFriend:
            return table.IsFriend(character,
                                  const_cast<void*>(static_cast<const void*>(name)));
        case kSlotIsRival:
            return table.IsRival(character,
                                 const_cast<void*>(static_cast<const void*>(name)));
        case kSlotIsSibling:
            return table.IsSibling(character,
                                   const_cast<void*>(static_cast<const void*>(name)));
        case kSlotIsLiegeOrAbove:
            return table.IsLiegeOrAbove(character,
                                        const_cast<void*>(static_cast<const void*>(name)));
        case kSlotIsAtLocation: return table.IsAtLocation(character, value);
        case kSlotIsAlive: return table.IsAlive(character);
        case kSlotIsPowerfulVassal: return table.IsPowerfulVassal(character);
        case kSlotLocationProvince: return table.LocationProvince(character);
        case kSlotIsLover:
            return table.IsLover(character,
                                 const_cast<void*>(static_cast<const void*>(name)));
        case kSlotIsFemale: return table.IsFemale(character);
        case kSlotIsPatrician: return table.IsPatrician(character);
        case kSlotIsHeretic: return table.IsHeretic(character);
        case kSlotIsCloseRelative:
            return table.IsCloseRelative(character,
                                         const_cast<void*>(static_cast<const void*>(name)));
        case kSlotIsMotherOf:
            return table.IsMotherOf(character,
                                    const_cast<void*>(static_cast<const void*>(name)));
        case kSlotHasMinorTitle: return table.HasMinorTitle(character, name);
        case kSlotHasJobTitle: return table.HasJobTitle(character, name);
        case kSlotHasPlot: return table.HasPlot(character, name);
        case kSlotNumOfCountTitles: return table.NumOfCountTitles(character);
        case kSlotPrisoner: return table.Prisoner(character);
        case kSlotAddFertility: return table.AddFertility(character, value);
        case kSlotAddMilitaryTechPoints: return table.AddMilitaryTechPoints(character, value);
        case kSlotAddEconomyTechPoints: return table.AddEconomyTechPoints(character, value);
        case kSlotAddCultureTechPoints: return table.AddCultureTechPoints(character, value);
        case kSlotDeath: return table.Death(character, name, nullptr);
        case kSlotGiveNickname: return table.GiveNickname(character, name);
        case kSlotAddProvinceModifier: return table.AddProvinceModifier(value, name, 0);
        case kSlotRemoveProvinceModifier: return table.RemoveProvinceModifier(value, name);
        case kSlotAddVariable:
            table.AddVariable(character, name, value);
            return 0;
        case kSlotSetVariable:
            table.SetVariable(character, name, value);
            return 0;
        default:
            return -1;
    }
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ModifierWired() { return g_modifierWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_InvalidateWired() {
    return g_modifierInvalidateWired ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_InvalidateModifiers(void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.InvalidateModifiers(character);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_HasModifier(void* character, const char* name) {
    Table table{};
    FillTable(&table, 2);
    return table.HasModifier(character, name);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_HasGameRule(void* character, const char* rule,
                                               const char* option) {
    Table table{};
    FillTable(&table, 2);
    return table.HasGameRule(character, rule, option);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_AddModifier(void* character, const char* name, int days,
                                               int hidden) {
    Table table{};
    FillTable(&table, 2);
    return table.AddModifier(character, name, days, hidden != 0 ? 1 : 0);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RemoveModifier(void* character, const char* name) {
    Table table{};
    FillTable(&table, 2);
    return table.RemoveModifier(character, name);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RemoveModifiers(void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.RemoveModifiers(character);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ContainerWired() { return g_containerWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ContainerCount(int container, void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.ContainerCount(character, container);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ContainerStep(int container, void* character, int index,
                                                 void** outElement) {
    Table table{};
    FillTable(&table, 2);
    return table.ContainerStep(character, container, index, outElement);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_Tier2Wired() { return g_tier2Wired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_Check(void* character, const char* text) {
    Table table{};
    FillTable(&table, 2);
    return table.Check(character, text);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_Do(void* character, const char* text) {
    Table table{};
    FillTable(&table, 2);
    table.Do(character, text);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TitleRank(void* title) {
    Table table{};
    FillTable(&table, 2);
    return table.TitleRank(title);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_IsValidScope(void* object, int kind) {
    Table table{};
    FillTable(&table, 2);
    return table.IsValidScope(object, kind);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_WorldWired() { return g_worldWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetCharacterContext(void* context) {
    g_characterContextOverride = context;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_WorldShutdown() { ck2net::Character_Shutdown(); }

CK2SE_PLUGIN_EXPORT void Ck2NetTest_ResetWorldEpoch() {
    if (g_worldCtorInstalled && g_trampoline != nullptr && g_trampoline->Uninstall != nullptr) {
        g_trampoline->Uninstall(g_handle, &g_worldCtorHook);
    }
    g_worldCtorInstalled = false;
    g_worldCtorOriginal = nullptr;
    g_worldCtorHook = ck2se::HookHandle{};
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_WorldSourceCount(int source, const char* caller) {
    Table table{};
    FillTable(&table, 2);
    return table.WorldSourceCount(source, caller);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_WorldSourceStep(int source, int index, int* outId) {
    Table table{};
    FillTable(&table, 2);
    return table.WorldSourceStep(source, index, outId);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_CharacterById(int id, void** outCharacter) {
    Table table{};
    FillTable(&table, 2);
    return table.CharacterById(id, outCharacter);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_ResetTimedFlags() {
    if (g_dailyUpdateHook.detour != nullptr && g_trampoline != nullptr &&
        g_trampoline->Uninstall != nullptr) {
        g_trampoline->Uninstall(g_handle, &g_dailyUpdateHook);
    }
    g_dailyUpdateHook = ck2se::HookHandle{};
    ck2net::ResetTimedFlagsState();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_InstallDailyUpdateHook() {
    return InstallDailyUpdateHook() ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_RunDailyUpdateDetour(void* world) {
    DailyUpdateDetour(world);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TimedFlagsHookInstalled() {
    return ck2net::TimedFlagsHookInstalled() ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetTimedFlagsHookInstalled(int installed) {
    ck2net::TimedFlagsSetHookInstalled(installed != 0);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TimedFlagIndexCount() {
    return ck2net::TimedFlagIndexCount();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TimedFlagIndexEntry(int index, int* outCharacterId,
                                                       int* outFlagId, int* outDeadline) {
    ck2net::TimedFlagIndexEntry entry{};
    if (!ck2net::TimedFlagIndexAt(index, entry)) return 0;
    if (outCharacterId != nullptr) *outCharacterId = entry.characterId;
    if (outFlagId != nullptr) *outFlagId = entry.flagId;
    if (outDeadline != nullptr) *outDeadline = entry.deadline;
    return 1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RunTimedFlagSweep() {
    ck2net::SweepTimedFlags();
    return ck2net::TimedFlagIndexCount();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_FlagDaysLeft(void* character, const char* name,
                                                int* outDays) {
    Table table{};
    FillTable(&table, 2);
    return table.FlagDaysLeft(character, name, outDays);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetTimedFlag(void* character, const char* name, int days) {
    Table table{};
    FillTable(&table, 2);
    table.SetTimedFlag(character, name, days);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ReduceFlagDays(void* character, const char* name, int days,
                                                  int* outDays) {
    Table table{};
    FillTable(&table, 2);
    return table.ReduceFlagDays(character, name, days, outDays);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ExtendFlagDays(void* character, const char* name, int days,
                                                  int* outDays) {
    Table table{};
    FillTable(&table, 2);
    return table.ExtendFlagDays(character, name, days, outDays);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BaseRowCount() { return ck2net::BaseRowCount(); }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BaseWiredCount() { return ck2net::BaseWiredCount(); }

CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_BaseRowName(int index) {
    const ck2net::BaseRow* row = ck2net::BaseRowAt(index);
    return row != nullptr ? row->name : nullptr;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BaseRowWired(int index) {
    return ck2net::BaseRowIsWired(index) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BaseRowEntity(int index) {
    const ck2net::BaseRow* row = ck2net::BaseRowAt(index);
    return row != nullptr ? static_cast<int>(row->entity) : -1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BaseRowWitness(int index) {
    const ck2net::BaseRow* row = ck2net::BaseRowAt(index);
    return row != nullptr ? static_cast<int>(row->getWitness) : -1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BaseMemberCount() { return ck2net::kBaseMemberCount; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ProvinceTechLevel(int provinceId, const char* name) {
    Table table{};
    FillTable(&table, 2);
    return table.ProvinceTechLevel(provinceId, name);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BaseRead(void* object, int entity, int member, int witness,
                                            std::int64_t* outValue) {
    Table table{};
    FillTable(&table, 2);
    return table.BaseRead(object, entity, member, witness, outValue);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BaseWrite(void* object, int entity, int member, int witness,
                                             std::int64_t value) {
    Table table{};
    FillTable(&table, 2);
    return table.BaseWrite(object, entity, member, witness, value);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetTraitRegistry(void* registry) {
    g_traitRegistryOverride = static_cast<void**>(registry);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetMinorTitleDatabase(void* cell) {
#if defined(CK2NET_TEST_SEAMS)
    g_titleDatabaseOverride = static_cast<void**>(cell);
#else
    (void)cell;
#endif
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_GetLearning(void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.GetLearning(character);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_GetMartial(void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.GetMartial(character);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_GetDiplomacy(void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.GetDiplomacy(character);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_GetStewardship(void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.GetStewardship(character);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_GetIntrigue(void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.GetIntrigue(character);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_GetTier(void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.GetTier(character);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_HasLaw(void* character, const char* name) {
    Table table{};
    FillTable(&table, 2);
    return table.HasLaw(character, name);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TraitSet(void* character, int index, int* outId) {
    Table table{};
    FillTable(&table, 2);
    return table.TraitSet(character, index, outId);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_RemoveTrait(void* character, const char* name) {
    Table table{};
    FillTable(&table, 2);
    table.RemoveTrait(character, name);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ReligionWired() { return g_religionWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ReligionOf(void* character, int kind, int* outId,
                                              void** outObject, void** outGroup) {
    Table table{};
    FillTable(&table, 2);
    return table.ReligionOf(character, kind, outId, outObject, outGroup);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ReligionName(void* object, int nameKind, char* buffer,
                                                int capacity) {
    Table table{};
    FillTable(&table, 2);
    return table.ReligionName(object, nameKind, buffer, capacity);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ReligionNamed(const char* name, int nameKind,
                                                 void** outObject) {
    Table table{};
    FillTable(&table, 2);
    return table.ReligionNamed(name, nameKind, outObject);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_CultureWired() { return g_cultureWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_CultureOf(void* character, void** outObject) {
    Table table{};
    FillTable(&table, 2);
    return table.CultureOf(character, outObject);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_CultureName(void* object, char* buffer, int capacity) {
    Table table{};
    FillTable(&table, 2);
    return table.CultureName(object, buffer, capacity);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_CultureNamed(const char* name, void** outObject) {
    Table table{};
    FillTable(&table, 2);
    return table.CultureNamed(name, outObject);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ProvinceCulture(int provinceId, void** outObject) {
    Table table{};
    FillTable(&table, 2);
    return table.ProvinceCulture(provinceId, outObject);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ProvinceReligion(int provinceId, int* outId, void** outObject,
                                                    void** outGroup) {
    Table table{};
    FillTable(&table, 2);
    return table.ProvinceReligion(provinceId, outId, outObject, outGroup);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetCulture(void* character, void* culture) {
    Table table{};
    FillTable(&table, 2);
    return table.SetCulture(character, culture);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetReligion(void* character, void* religion) {
    Table table{};
    FillTable(&table, 2);
    return table.SetReligion(character, religion);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_CharacterPrimaryTitle(void* character) {
    Table table{};
    FillTable(&table, 2);
    return table.CharacterPrimaryTitle(character);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TitleWired() { return g_titleWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_CharacterName(void* character, char* buffer, int capacity) {
    Table table{};
    FillTable(&table, 2);
    return table.CharacterName(character, buffer, capacity);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TitleGet(int id, void** outTitle) {
    Table table{};
    FillTable(&table, 2);
    return table.TitleGet(id, outTitle);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TitleName(void* title, char* buffer, int capacity) {
    Table table{};
    FillTable(&table, 2);
    return table.TitleName(title, buffer, capacity);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TitleId(void* title) {
    Table table{};
    FillTable(&table, 2);
    return table.TitleId(title);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_TitleHolder(void* title) {
    Table table{};
    FillTable(&table, 2);
    return table.TitleHolder(title);
}

// Engine id seams: every CK2AL id the plugin hardcodes, so the harness can check each against ck2al-manifest.csv.

struct TestEngineId {
    const char* name;
    std::uint64_t id;
};
const TestEngineId kTestEngineIds[] = {
    {"clause creator", kIdClauseCreator},
    {"effect factory", kIdEffectFactory},
    {"children push_back", kIdPushBack},
    {"game pump", kIdGamePump},
    {"trigger ctor", kIdTriggerCtor},
    {"trigger vtable", kIdTriggerVtable},
    {"effect ctor", kIdEffectCtor},
    {"effect vtable", kIdEffectVtable},
    {"trigger base dtor", kIdTriggerBaseDtor},
    {"effect base dtor", kIdEffectBaseDtor},
    {"trigger value dtor", kIdTriggerValueDtor},
    {"std::string::assign", kIdStringAssign},
    {"console execute", kIdConsoleExecute},
    {"age witness", kIdWitnessAgeEvaluate},
    {"base fixture age witness", ck2net::kFixtureAgeWitness},
    {"base fixture prestige witness", ck2net::kFixturePrestigeWitness},
    {"wealth trigger witness", kIdWitnessWealthTrigger},
    {"wealth effect witness", kIdWitnessWealthEffect},
    {"piety trigger witness", kIdWitnessPietyTrigger},
    {"prestige trigger witness", kIdWitnessPrestigeTrigger},
    {"landed trigger witness", kIdWitnessLandedTrigger},
    {"has_trait trigger witness", kIdWitnessHasTraitTrigger},
    {"add_trait effect witness", kIdWitnessAddTraitEffect},
    {"id lookup witness", kIdWitnessIdLookup},
    {"num_of_titles witness", kIdWitnessNumOfTitles},
    {"any_vassal witness", kIdWitnessAnyVassal},
    {"any_child witness", kIdWitnessAnyChild},
    {"any_courtier witness", kIdWitnessAnyCourtier},
    {"any_sibling witness", kIdWitnessAnySibling},
    {"any_dynasty_member witness", kIdWitnessAnyDynastyMember},
    {"any_realm_character witness", kIdWitnessAnyRealmCharacter},
    {"any_courtier_or_vassal witness", kIdWitnessAnyCourtierOrVassal},
    {"learning trigger witness", kIdWitnessLearningTrigger},
    {"martial trigger witness", kIdWitnessMartialTrigger},
    {"diplomacy trigger witness", kIdWitnessDiplomacyTrigger},
    {"stewardship trigger witness", kIdWitnessStewardshipTrigger},
    {"intrigue trigger witness", kIdWitnessIntrigueTrigger},
    {"tier trigger witness", kIdWitnessTierTrigger},
    {"has_law trigger witness", kIdWitnessHasLawTrigger},
    {"law map find", kIdLawMapFind},
    {"married trigger witness", kIdWitnessMarriedTrigger},
    {"same_sex trigger witness", kIdWitnessSameSexTrigger},
    {"is_opposite_sex trigger witness", kIdWitnessOppositeSexTrigger},
    {"ai body", kIdAiEvaluate},
    {"primary title", kIdCharacterPrimaryTitle},
    {"named resolver", kIdCharacterResolveNamed},
    {"trait insert", kIdTraitInsert},
    {"trait erase", kIdTraitErase},
    {"add wealth", kIdCharacterAddWealth},
    {"opinion", kIdCharacterOpinion},
    {"opinion add", kIdOpinionAdd},
    {"add months", kIdAddMonths},
    {"add friend", kIdRelationAddFriend},
    {"add rival", kIdRelationAddRival},
    {"add lover", kIdRelationAddLover},
    {"is_friend pair test", kIdRelationIsFriend},
    {"is_rival pair test", kIdRelationIsRival},
    {"location body", kIdCharacterLocation},
    {"current date", kIdCurrentDate},
    {"is_powerful_vassal body", kIdPowerfulVassal},
    {"family-palace nav body", kIdFamilyPalace},
    {"relation-kind body", kIdRelationKind},
    {"betroth writer", kIdBetroth},
    {"divorce pre-step", kIdDivorce},
    {"character plot", kIdCharacterPlot},
    {"reveal plot", kIdRevealPlot},
    {"nickname writer", kIdNicknameSet},
    {"province modifier add", kIdProvinceModifierAdd},
    {"province modifier remove", kIdProvinceModifierRemove},
    {"variable store resolver", kIdVariableStoreResolver},
    {"variable store find", kIdVariableFind},
    {"variable store set", kIdVariableSet},
    {"flag probe wrapper", kIdFlagProbe},
    {"flag probe witness", kIdFlagProbeBody},
    {"flag intern", kIdFlagIntern},
    {"flag set", kIdFlagSet},
    {"flag clear", kIdFlagClear},
    {"religion registry", kIdReligionRegistry},
    {"religion find", kIdReligionFind},
    {"religion group find", kIdReligionGroupFind},
    {"religion-of-kind accessor", kIdReligionOfCharacter},
    {"religion trigger witness", kIdWitnessReligionTrigger},
    {"religion_group trigger witness", kIdWitnessReligionGroupTrigger},
    {"religion ordinal reader", kIdReligionOrdinalReader},
    {"religion loader", kIdReligionLoader},
    {"culture registry", kIdCultureRegistry},
    {"culture find", kIdCultureFind},
    {"culture trigger witness", kIdWitnessCultureTrigger},
    {"culture ctor witness", kIdWitnessCultureCtor},
    {"province culture getter", kIdProvinceCulture},
    {"province religion getter", kIdProvinceReligion},
    {"character set culture", kIdCharacterSetCulture},
    {"character set religion", kIdCharacterSetReligion},
    {"realm culture refresh", kIdRealmCulture},
    {"abdicate effect body", kIdWitnessAbdicateEffect},
    {"banish effect body", kIdWitnessBanishEffect},
    {"empty title cell", kIdEmptyTitleCell},
    {"title pool cell", kIdTitlePoolCell},
    {"world pointer cell", kIdWorldPointerCell},
    {"session idler cell", kIdGameSessionIdler},
    {"context field 58 cell", kIdContextField58Cell},
    {"context field 20 cell", kIdContextField20Cell},
    {"context field a0 cell", kIdContextFieldA0Cell},
    {"null character cell", kIdNullCharacterCell},
    {"context field 28 cell", kIdContextField28Cell},
    {"title record class", kIdTitleRecordVtable},
    {"title CTitle class", kIdTitleCtitleVtable},
    {"decision ctor", kIdDecisionCtor},
    {"decision vtable", kIdDecisionVtable},
    {"decision map insert", kIdDecisionMapInsert},
    {"decision vector push", kIdDecisionVectorPush},
    {"decision manager getter", kIdDecisionManager},
    {"decision target filter map", kIdDecisionTargetFilter},
    {"decision description tooltip builder", kIdDecisionTooltipDescription},
    {"decision effect tooltip builder", kIdDecisionTooltipEffects},
    {"decision modifier list builder", kIdDecisionTooltipModifiers},
    {"decision tooltip localisation lookup", kIdDecisionLocalize},
    {"engine allocator", kIdDecisionAlloc},
    {"engine free", kIdDecisionFree},
    {"token table probe", kIdTokenProbe},
    {"token name map", kIdTokenNameMap},
    {"event manager getter", kIdEventManager},
    {"event ctor", kIdEventCtor},
    {"event vtable", kIdEventVtable},
    {"event id lookup", kIdEventLookup},
    {"event fire path", kIdEventFire},
    {"delayed event queue", kIdEventSchedule},
    {"event namespace find", kIdEventNamespaceFind},
    {"event namespace insert", kIdEventNamespaceInsert},
    {"event option ctor", kIdEventOptionCtor},
    {"event option vtable", kIdEventOptionVtable},
    {"option text ctor", kIdEventTextCtor},
    {"option text vtable", kIdEventTextVtable},
    {"title/description picker ctor", kIdEventPickerCtor},
    {"title/description picker vtable", kIdEventPickerVtable},
    {"scope resolver", kIdScopeResolver},
    {"scope context clone", kIdScopeCloneContext},
    {"scope context destructor", kIdScopeDestroyContext},
    {"scope character setter", kIdScopeSetCharacter},
    {"scope context vtable", kIdScopeContextVtable},
    {"event target save arm", kIdEventTargetSave},
    {"tier 2 trigger text vtable", kIdTier2TriggerVtable},
    {"tier 2 effect text vtable", kIdTier2EffectVtable},
    {"clause base ctor", kIdTier2TriggerCtor},
    {"trigger parse entry", kIdTier2ParseTrigger},
    {"effect parse entry", kIdTier2ParseEffect},
    {"tier 2 name array", kIdTier2NameArray},
    {"tier 2 max token id", kIdTier2NameMax},
    {"scripted trigger table", kIdScriptedTriggerTable},
    {"scripted trigger find", kIdScriptedTriggerFind},
    {"scripted trigger vtable", kIdScriptedTriggerVtable},
    {"scripted trigger evaluate", kIdScriptedTriggerEvaluate},
    {"scripted effect table", kIdScriptedEffectTable},
    {"scripted effect find", kIdScriptedEffectFind},
    {"scripted effect vtable", kIdScriptedEffectVtable},
    {"scripted effect execute", kIdScriptedEffectExecute},
    {"scripted tech count", kIdScriptedTechCount},
    {"scripted tech record", kIdScriptedTechRecord},
    {"scripted name equals", kIdScriptedNameEquals},
    {"scripted trait find", kIdScriptedTraitFind},
    {"scripted trait registry", kIdScriptedTraitRegistry},
    {"content string list grow", kIdContentGrowStringList},
    {"content append window", kIdContentAppendWindow},
    {"minor title finder", kIdMinorTitleFindName},
    {"minor title ctor", ck2net::content::minor_title::kCtorId},
    {"minor title insert", ck2net::content::minor_title::kInsertId},
    {"minor title grant", kIdMinorTitleGrant},
    {"minor title revoke", kIdMinorTitleRevoke},
    {"opinion modifier ctor", ck2net::content::opinion_modifier::kCtorId},
    {"opinion modifier insert", ck2net::content::opinion_modifier::kInsertId},
    {"content name hash find", kIdContentFindNameHash},
    {"event modifier ctor", ck2net::content::event_modifier::kCtorId},
    {"event modifier insert", ck2net::content::event_modifier::kInsertId},
};
constexpr int kTestEngineIdCount = sizeof(kTestEngineIds) / sizeof(kTestEngineIds[0]);

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EngineIdCount() { return kTestEngineIdCount; }

CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_EngineIdName(int index) {
    if (index < 0 || index >= kTestEngineIdCount) return nullptr;
    return kTestEngineIds[index].name;
}

CK2SE_PLUGIN_EXPORT unsigned long long Ck2NetTest_EngineId(int index) {
    if (index < 0 || index >= kTestEngineIdCount) return 0;
    return static_cast<unsigned long long>(kTestEngineIds[index].id);
}


CK2SE_PLUGIN_EXPORT int Ck2NetTest_DecisionWired() { return g_decisionWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_DecisionCount() {
    return static_cast<int>(g_decisions.size());
}

CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_DecisionName(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_decisions.size()) return nullptr;
    return g_decisions[index].name;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_DecisionAt(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_decisions.size()) return nullptr;
    return g_decisions[index].object;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_DecisionPotential(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_decisions.size()) return nullptr;
    return g_decisions[index].potential;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_DecisionAllow(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_decisions.size()) return nullptr;
    return g_decisions[index].allow;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_DecisionEffect(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_decisions.size()) return nullptr;
    return g_decisions[index].effect;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_DecisionAllowPasses(int index, void* context) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_decisions.size()) return 0;
    auto* block = static_cast<unsigned char*>(g_decisions[index].object) + kDecisionAllowOffset;
    auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
        (*reinterpret_cast<void***>(block))[6]);
    return slot != nullptr && slot(block, context) != 0 ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_DecisionRunEffect(int index, void* context) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_decisions.size()) return 0;
    auto* block = static_cast<unsigned char*>(g_decisions[index].object) + kDecisionEffectOffset;
    auto slot = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        (*reinterpret_cast<void***>(block))[12]);
    if (slot == nullptr) return 0;
    slot(block, context);
    return 1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ClauseLive() { return g_clauseApi.liveCount(); }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ClauseAllocations() { return g_clauseApi.allocationCount(); }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ClauseFrees() { return g_clauseApi.freeCount(); }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_DecisionShutdown() {
    const std::size_t count = g_decisions.size();
    for (std::size_t index = 0; index < count; ++index) {
        void* object = g_decisions[index].object;
        if (object == nullptr) continue;
        void** vtable = *static_cast<void***>(object);
        reinterpret_cast<void* (__cdecl*)(void*, int)>(vtable[0])(object, 1);
    }
    g_decisions.clear();
    return Ck2NetClause_Shutdown() == CK2NET_CLAUSE_BOUND ? static_cast<int>(count) : -1;
}


CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventWired() { return g_eventWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetEventCounter(int* counter) {
    g_eventCounterOverride = counter;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventCounterValue() {
    return g_eventCounter != nullptr ? *g_eventCounter : -1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_TakeEventBlock(const char* modId) {
    if (modId == nullptr) return -1;
    if (!EnsureEventBlock(modId)) return -1;
    const EventBlock* block = FindEventBlock(modId);
    return block != nullptr ? block->base : -1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventCount() { return static_cast<int>(g_events.size()); }

CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_EventName(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    return g_events[index].name;
}

CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_EventSource(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    return g_events[index].source;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventId(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return -1;
    return g_events[index].id;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EventObject(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    return g_events[index].object;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EventTitleEntry(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    return g_events[index].title;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EventDescEntry(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    return g_events[index].desc;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventOptionCount(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return -1;
    return static_cast<int>(g_events[index].optionCount);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EventOptionAt(int index, int option) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    if (option < 0 || static_cast<std::size_t>(option) >= g_events[index].optionCount)
        return nullptr;
    return g_events[index].options[option];
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EventOptionEffect(int index, int option) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    if (option < 0 || static_cast<std::size_t>(option) >= g_events[index].optionCount)
        return nullptr;
    return g_events[index].optionEffect[option];
}

CK2SE_PLUGIN_EXPORT const void* Ck2NetTest_EventOptionText(int index, int option) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    if (option < 0 || static_cast<std::size_t>(option) >= g_events[index].optionCount)
        return nullptr;
    return g_events[index].optionText[option];
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EventTriggerBlock(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    return g_events[index].trigger;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EventOptionTrigger(int index, int option) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return nullptr;
    if (option < 0 || static_cast<std::size_t>(option) >= g_events[index].optionCount)
        return nullptr;
    return g_events[index].optionTrigger[option];
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventHideWindow(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return -1;
    auto* bytes = static_cast<unsigned char*>(g_events[index].object);
    return (bytes[kEventHideWindowOffset] & 0x80) != 0 ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventResolves(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return 0;
    void* manager = EventManager();
    if (manager == nullptr || g_eventLookup == nullptr) return 0;
    return g_eventLookup(manager, g_events[index].id) == g_events[index].object ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventIdBase(const char* modId) {
    if (modId == nullptr) return -1;
    const EventBlock* block = FindEventBlock(modId);
    return block != nullptr ? block->base : -1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventExhaust(const char* modId) {
    if (modId == nullptr) return -1;
    EventBlock* block = FindEventBlock(modId);
    if (block == nullptr) {
        CopyText(g_currentMod, sizeof(g_currentMod), modId);
        const bool taken = EnsureEventBlock(modId);
        g_currentMod[0] = '\0';
        if (!taken) return -1;
        block = FindEventBlock(modId);
    }
    if (block == nullptr) return -1;
    block->next = block->base + kIdBlockSize;
    return 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEvent(const char* modId, const char* name,
                                                 const char* title, const char* desc,
                                                 const char* text) {
    if (modId == nullptr || name == nullptr || title == nullptr || desc == nullptr ||
        text == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_events.size());
    EventOptionSpec option{text, nullptr, nullptr, nullptr, nullptr};
    TableRegisterEvent(name, title, desc, nullptr, nullptr, 0, &option, 1);
    g_currentMod[0] = '\0';
    return static_cast<int>(g_events.size()) - before;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEventWithSlots(
    const char* modId, const char* name, const char* title, const char* desc, const char* text,
    int withEventTrigger, int withOptionTrigger, int hideWindow) {
    if (modId == nullptr || name == nullptr || title == nullptr || desc == nullptr ||
        text == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_events.size());
    void* body = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1));
    void* state = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x2));
    EventOptionSpec option{text, nullptr, nullptr, withOptionTrigger ? body : nullptr,
                           withOptionTrigger ? state : nullptr};
    TableRegisterEvent(name, title, desc, withEventTrigger ? body : nullptr,
                       withEventTrigger ? state : nullptr, hideWindow, &option, 1);
    g_currentMod[0] = '\0';
    return static_cast<int>(g_events.size()) - before;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventNamespace(const char* modId, const char* name) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int base = TableRegisterEventNamespace(name);
    g_currentMod[0] = '\0';
    return base;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEventAt(const char* modId, const char* namespaceName,
                                                   int ordinal, const char* name,
                                                   const char* title, const char* desc,
                                                   const char* text) {
    if (modId == nullptr || namespaceName == nullptr || name == nullptr || title == nullptr ||
        desc == nullptr || text == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    EventOptionSpec option{text, nullptr, nullptr, nullptr, nullptr};
    const unsigned char ok =
        TableRegisterEventAt(name, namespaceName, ordinal, title, desc, nullptr, nullptr, 0,
                             &option, 1);
    g_currentMod[0] = '\0';
    return ok != 0 ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetEventCopyOver(void* copyOver) {
    g_eventCopyOver = reinterpret_cast<EventCopyOverFn>(copyOver);
}

// An event the engine's id table holds and this Api has no record of. A game run settles that a
// .txt event, which the loader places the same way, answers the same.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_PlantScriptEvent(const char* namespaceName, int ordinal,
                                                    int kind) {
    if (namespaceName == nullptr || ordinal < 0) return 0;
    const IdNamespace* range = FindIdNamespace(namespaceName);
    if (range == nullptr) return 0;
    const std::int32_t id = range->base + ordinal;
    void* manager = EventManager();
    if (manager == nullptr || g_eventLookup == nullptr) return 0;
    if (g_eventLookup(manager, id) != nullptr) return 0;

    char name[ck2net::kKeyTextMax + 1] = {};
    std::snprintf(name, sizeof(name), "%s.%d", namespaceName, ordinal);
    if (!RegisterEventBuild(name, "script", id, name, name, nullptr, nullptr, 0, nullptr, 0,
                            name, false))
        return 0;

    void* object = g_events.back().object;
    g_events.pop_back();
    *reinterpret_cast<std::int32_t*>(static_cast<unsigned char*>(object) + kEventKindOffset) =
        kind;
    void* value = object;
    g_pushBack(static_cast<unsigned char*>(manager) + kEventManagerVectorOffset, &value);
    return VectorHas(static_cast<unsigned char*>(manager) + kEventManagerVectorOffset, object)
               ? 1
               : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetEventKind(const char* modId, const char* name,
                                                 int kind) {
    if (modId == nullptr || name == nullptr) return 0;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int answer = TableSetEventKind(name, kind) ? 1 : 0;
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetEventTriggeredOnly(const char* modId, const char* name,
                                                        int triggeredOnly) {
    if (modId == nullptr || name == nullptr) return 0;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int answer = TableSetEventTriggeredOnly(name, triggeredOnly) ? 1 : 0;
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetEventVisuals(const char* modId, const char* name,
                                                   const char* picture, const char* border) {
    if (modId == nullptr || name == nullptr) return 0;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int answer = TableSetEventVisuals(name, picture, border) ? 1 : 0;
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetDecisionIcon(const char* modId, const char* name,
                                                     const char* icon) {
    if (modId == nullptr || name == nullptr) return 0;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int answer = TableSetDecisionIcon(name, icon) ? 1 : 0;
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetDecisionFields(const char* modId, const char* name,
                                                       const char* filter,
                                                       const char* aiTargetFilter,
                                                       const char* buttonName) {
    if (modId == nullptr || name == nullptr) return 0;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int answer =
        TableSetDecisionFields(name, filter, aiTargetFilter, buttonName) ? 1 : 0;
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetDecisionHighPriority(const char* modId, const char* name,
                                                           int highPriority) {
    if (modId == nullptr || name == nullptr) return 0;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int answer = TableSetDecisionHighPriority(name, highPriority) ? 1 : 0;
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEventWithTime(
    const char* modId, const char* name, const char* title, const char* desc, const char* text,
    int timeKind, int timeDays) {
    if (modId == nullptr || name == nullptr || title == nullptr || desc == nullptr ||
        text == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_events.size());
    EventOptionSpec option{text, nullptr, nullptr, nullptr, nullptr};
    TableRegisterEvent(name, title, desc, nullptr, nullptr, 0, &option, 1);
    int accepted = static_cast<int>(g_events.size()) - before;
    if (accepted == 1) accepted = TableSetEventTime(name, timeKind, timeDays) ? 1 : 0;
    g_currentMod[0] = '\0';
    return accepted;
}

int g_testImmediateCalls = 0;
void* g_testImmediateScope = nullptr;
unsigned char __cdecl TestEventImmediateBody(void* scope, void* value, void* state) {
    ++g_testImmediateCalls;
    g_testImmediateScope = scope;
    (void)value;
    (void)state;
    return 1;
}

// A fired body reads one saved event target through the scope it was handed, so a test can prove
// a name saved before the fire is readable inside the event it fired. The harness's
// caller-side context override stands in for a context only outside a clause, so inside one it is
// set aside: the read uses the fired event's own context, as the engine's body does.
void* g_testImmediateTargetCharacter = nullptr;
int g_testImmediateTargetKind = 0;
unsigned char __cdecl TestEventTargetReadBody(void* scope, void* value, void* state) {
    ++g_testImmediateCalls;
    g_testImmediateScope = scope;
    (void)value;
    void* override = g_scopeLinkContextOverride;
    g_scopeLinkContextOverride = nullptr;
    g_testImmediateTargetCharacter =
        TableResolveEventTarget(scope, static_cast<const char*>(state), &g_testImmediateTargetKind);
    g_scopeLinkContextOverride = override;
    return 1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEventWithImmediate(
    const char* modId, const char* name, const char* title, const char* desc, const char* text,
    int withBody) {
    if (modId == nullptr || name == nullptr || title == nullptr || desc == nullptr ||
        text == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_events.size());
    EventOptionSpec option{text, nullptr, nullptr, nullptr, nullptr};
    TableRegisterEvent(name, title, desc, nullptr, nullptr, 0, &option, 1);
    int accepted = static_cast<int>(g_events.size()) - before;
    if (accepted == 1) {
        void* body = withBody != 0 ? reinterpret_cast<void*>(&TestEventImmediateBody) : nullptr;
        void* state = reinterpret_cast<void*>(&g_testImmediateCalls);
        accepted = TableSetEventImmediate(name, body, state) ? 1 : 0;
        if (accepted == 1 && withBody == 2)
            accepted = TableSetEventImmediate(name, body, state) ? 1 : 0;
    }
    g_currentMod[0] = '\0';
    return accepted;
}

// A windowless event with no options, and optionally the immediate such an event carries: the
// shape puer.1000/.1002/.1055 declare. The engine's loader only warns about a *visible* event with
// an empty option vector (0x1406CC5B0#L661-L680) and the fire path runs the immediate either way
// (0x1406CE130#L153-L166), so optionCount 0 must reach the table and the record must carry it.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEventAtWithImmediate(
    const char* modId, const char* namespaceName, int ordinal, const char* name, const char* title,
    const char* desc, const char* text) {
    if (modId == nullptr || namespaceName == nullptr || name == nullptr || title == nullptr ||
        desc == nullptr || text == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_events.size());
    EventOptionSpec option{text, nullptr, nullptr, nullptr, nullptr};
    TableRegisterEventAt(name, namespaceName, ordinal, title, desc, nullptr, nullptr, 0, &option,
                         1);
    int accepted = static_cast<int>(g_events.size()) - before;
    if (accepted == 1) {
        void* body = reinterpret_cast<void*>(&TestEventImmediateBody);
        void* state = reinterpret_cast<void*>(&g_testImmediateCalls);
        accepted = TableSetEventImmediate(name, body, state) ? 1 : 0;
    }
    g_currentMod[0] = '\0';
    return accepted;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEventNoOptions(const char* modId, const char* name,
                                                          const char* title, const char* desc,
                                                          int hideWindow) {
    if (modId == nullptr || name == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_events.size());
    TableRegisterEvent(name, title, desc, nullptr, nullptr, hideWindow, nullptr, 0);
    int accepted = static_cast<int>(g_events.size()) - before;
    g_currentMod[0] = '\0';
    return accepted;
}

// The preserved-id shape of the same request: a hidden event at its own ordinal with no option.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEventAtNoOptions(
    const char* modId, const char* namespaceName, int ordinal, const char* name, const char* title,
    const char* desc, int hideWindow) {
    if (modId == nullptr || namespaceName == nullptr || name == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const unsigned char ok = TableRegisterEventAt(name, namespaceName, ordinal, title, desc,
                                                  nullptr, nullptr, hideWindow, nullptr, 0);
    g_currentMod[0] = '\0';
    return ok != 0 ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEventWithTargetRead(
    const char* modId, const char* name, const char* title, const char* desc, const char* text,
    const char* targetName) {
    if (modId == nullptr || name == nullptr || title == nullptr || desc == nullptr ||
        text == nullptr || targetName == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_events.size());
    EventOptionSpec option{text, nullptr, nullptr, nullptr, nullptr};
    TableRegisterEvent(name, title, desc, nullptr, nullptr, 0, &option, 1);
    int accepted = static_cast<int>(g_events.size()) - before;
    if (accepted == 1) {
        accepted = TableSetEventImmediate(name, reinterpret_cast<void*>(&TestEventTargetReadBody),
                                          const_cast<char*>(targetName))
                       ? 1
                       : 0;
    }
    g_currentMod[0] = '\0';
    return accepted;
}

int g_testMtthTriggerCalls = 0;
int g_testMtthTriggerAnswer = 1;
unsigned char __cdecl TestMtthTriggerBody(void*, void*, void*) {
    ++g_testMtthTriggerCalls;
    return g_testMtthTriggerAnswer ? 1 : 0;
}

// The target-slot body: the clause hands the resolved character, so the id is read from the record
// the engine produced for that scope - the proof that the clause runs in a live scope.
int g_testScopeIdCalls = 0;
int g_testScopeId = 0;
unsigned char __cdecl TestScopeIdBody(void* character, void*, void*) {
    ++g_testScopeIdCalls;
    g_testScopeId = 0;
    if (character == nullptr) return 0;
    g_testScopeId = static_cast<int>(
        *reinterpret_cast<const std::uint32_t*>(static_cast<const unsigned char*>(character) +
                                                ck2net::kCharacterIdOffset));
    return g_testScopeId != 0 ? 1 : 0;
}

// One targeted decision through the scoped entry: the section word, an optional filter word, the
// five target slots (all with the id-reading body) and the third-party score's int factor. A factor
// of 0 with `withTargets` 0 is the "never offer" case: no body and no entries, so the only write the
// call can make is the zero at block+0x88.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterDecisionScoped(const char* modId, const char* name,
                                                          int sectionToken, const char* filter,
                                                          int withTargets, int thirdPartyFactor) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_decisions.size());
    DecisionScopeSpec spec{};
    spec.sectionToken = sectionToken;
    spec.thirdPartyFrom = -1;
    spec.showThirdPartyScore = -1;
    spec.showThirdPartyPotential = -1;
    spec.thirdPartyScoreFactor = thirdPartyFactor;
    spec.acceptanceFactor = withTargets != 0 ? 3 : -1;
    spec.acceptanceThreshold = 50;
    spec.acceptanceShowMaybe = 0;
    spec.filter = filter;
    spec.aiTargetFilter = filter;
    static EventTimeModifierSpec scoreSpecs[1] = {};
    scoreSpecs[0].factor = 250;
    if (withTargets != 0) {
        spec.thirdPartyScoreSpecs = scoreSpecs;
        spec.thirdPartyScoreSpecCount = 1;
        spec.acceptanceSpecs = scoreSpecs;
        spec.acceptanceSpecCount = 1;
        spec.fromPotentialBody = reinterpret_cast<void*>(&TestScopeIdBody);
        spec.thirdPartyPotentialBody = reinterpret_cast<void*>(&TestScopeIdBody);
        spec.thirdPartyAllowBody = reinterpret_cast<void*>(&TestScopeIdBody);
        spec.thirdPartyScoreBody = reinterpret_cast<void*>(&TestScopeIdBody);
        spec.acceptanceBody = reinterpret_cast<void*>(&TestScopeIdBody);
    }
    TableRegisterDecisionScoped(name, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &spec);
    g_currentMod[0] = '\0';
    return static_cast<int>(g_decisions.size()) - before;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeIdCalls() { return g_testScopeIdCalls; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeId() { return g_testScopeId; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEventWithModifiers(
    const char* modId, const char* name, const char* title, const char* desc, const char* text,
    int timeDays, int factorA, int withTriggerA, int factorB) {
    if (modId == nullptr || name == nullptr || title == nullptr || desc == nullptr ||
        text == nullptr)
        return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_events.size());
    EventOptionSpec option{text, nullptr, nullptr, nullptr, nullptr};
    TableRegisterEvent(name, title, desc, nullptr, nullptr, 0, &option, 1);
    int accepted = static_cast<int>(g_events.size()) - before;
    if (accepted == 1) accepted = TableSetEventTime(name, 1, timeDays) ? 1 : 0;
    if (accepted == 1) {
        EventTimeModifierSpec specs[2] = {};
        specs[0].factor = factorA;
        if (withTriggerA != 0) {
            specs[0].body = reinterpret_cast<void*>(&TestMtthTriggerBody);
            specs[0].state = nullptr;
        }
        specs[1].factor = factorB;
        accepted = TableSetEventTimeModifiers(name, specs, 2) ? 1 : 0;
    }
    g_currentMod[0] = '\0';
    return accepted;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetMtthTriggerAnswer(int value) {
    g_testMtthTriggerAnswer = value;
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_MtthTriggerCalls() { return g_testMtthTriggerCalls; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ImmediateCalls() { return g_testImmediateCalls; }
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ImmediateScope() { return g_testImmediateScope; }
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ImmediateTargetCharacter() {
    return g_testImmediateTargetCharacter;
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ImmediateTargetKind() { return g_testImmediateTargetKind; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeCarryCount() { return g_testScopeCarries; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RebuildEventIndex() {
    g_eventIndexDirty = true;
    return RebuildEventIndex() ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventIndexDirty() { return g_eventIndexDirty ? 1 : 0; }

// A harness that wants to prove one write's own dirt starts from a known 0; answers the value it dropped.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ClearEventIndexDirty() {
    const int before = g_eventIndexDirty ? 1 : 0;
    g_eventIndexDirty = false;
    return before;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventTimeDays(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return -1;
    return *reinterpret_cast<std::int32_t*>(
        static_cast<unsigned char*>(g_events[index].object) + kEventMtthDaysOffset);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventTimeBlockLive(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return -1;
    return (static_cast<unsigned char*>(g_events[index].object)[kEventTimeBlockOffset] & 0x01) != 0
               ? 1
               : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventTriggeredOnly(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_events.size()) return -1;
    return (static_cast<unsigned char*>(g_events[index].object)[kEventTriggeredOnlyOffset] & 0x01) !=
                   0
               ? 1
               : 0;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetPreTriggerClass(void* ctor, void* vtable) {
    g_eventPreTriggerCtor = reinterpret_cast<EventPreTriggerCtorFn>(ctor);
    g_eventPreTriggerVtable = vtable;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_FireEvent(const char* name, void* character) {
    return TableFireEvent(name, character);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_FireEventForPlayer(const char* name,
                                                                int* outEventId,
                                                                int* outCharacterId) {
    return FireEventForPlayer(name, outEventId, outCharacterId);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_FireEventForCharacter(const char* name,
                                                                   int characterId,
                                                                   int* outEventId,
                                                                   int* outCharacterId) {
    return FireEventForCharacter(name, characterId, outEventId, outCharacterId);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_FireEventWithController(
    const char* name, int characterId, int controller, int* outEventId, int* outCharacterId) {
    return FireEventWithController(name, characterId, controller, outEventId, outCharacterId);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SessionFireContexts() {
#if defined(CK2NET_TEST_SEAMS)
    return g_testSessionFireContexts;
#else
    return 0;
#endif
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_FireEventFrom(const char* name, void* character, void* from) {
    return TableFireEventFrom(name, character, from);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_FireEventDelayed(const char* name, void* character, int days,
                                                    int random) {
    return TableFireEventDelayed(name, character, days, random);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScheduledFireCount() { return g_testScheduledFireCount; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScheduledFireDays(int index) {
    if (index < 0 || index >= g_testScheduledFireCount) return -1;
    return g_testScheduledFires[index].days;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScheduledFireRandom(int index) {
    if (index < 0 || index >= g_testScheduledFireCount) return -1;
    return g_testScheduledFires[index].random;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScheduledFireDelay(int index) {
    if (index < 0 || index >= g_testScheduledFireCount) return -1;
    return g_testScheduledFires[index].delay;
}


CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterBuilding(
    const char* modId, const char* name, int order,
    const ck2net::content::DeclaredField* fields, int fieldCount, void* potentialBody,
    void* potentialState, void* triggerBody, void* triggerState) {
    if (modId == nullptr || name == nullptr) return -1;
    Table table{};
    FillTable(&table, 2);
    return table.RegisterBuilding("building", modId, name, order, 1, fields, fieldCount,
                                  potentialBody, potentialState, triggerBody, triggerState);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ApplyContent() {
    ApplyContent();
    return static_cast<int>(g_pendingBuildings.size());
}

// A harness that runs the real applier must hand the applied-once latch back, or a later
// Configure would skip its own window.
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ResetContentApplied() {
    g_contentApplied.store(false, std::memory_order_release);
    g_contentAppendRan.store(false, std::memory_order_release);
    g_contentAppendStates.clear();
    g_definitionClausesApplied = 0;
    ContentClearExecutionMethodNames();
    ContentClearDeferredFields();
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_ReadContent(const char* kindUtf8, void* outBuffer,
                                                         int outCapacity, int* outWrittenBytes) {
    return ReadContent(kindUtf8, outBuffer, outCapacity, outWrittenBytes);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_ReadGameRules(const char* nameUtf8, void* outBuffer,
                                                           int outCapacity,
                                                           int* outWrittenBytes) {
    return ReadGameRules(nameUtf8, outBuffer, outCapacity, outWrittenBytes);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_ReadDlc(const char* nameUtf8, void* outBuffer,
                                                     int outCapacity, int* outWrittenBytes) {
    return ReadDlc(nameUtf8, outBuffer, outCapacity, outWrittenBytes);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_ConsoleCommand(const char* commandUtf8,
                                                            char* outputUtf8, int outputCapacity,
                                                            int* outOutputBytes) {
    return ConsoleCommand(commandUtf8, outputUtf8, outputCapacity, outOutputBytes);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_MinorTitleRoute(
    int operation, int characterId, const char* titleUtf8, int grant, void* outBuffer,
    int outCapacity, int* outWrittenBytes, int* outOrdinal, int* outHeld) {
    return MinorTitleRoute(operation, characterId, titleUtf8, grant, outBuffer, outCapacity,
                           outWrittenBytes, outOrdinal, outHeld);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_ReadCharacterOpinion(
    int characterId, int otherId, void* outBuffer, int outCapacity, int* outWrittenBytes) {
    return ReadCharacterOpinion(characterId, otherId, outBuffer, outCapacity, outWrittenBytes);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetDlcList(void* header) {
#if defined(CK2NET_TEST_SEAMS)
    g_dlcListOverride = header;
    g_dlcListUnavailable = false;
#else
    (void)header;
#endif
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetDlcListUnavailable(int unavailable) {
#if defined(CK2NET_TEST_SEAMS)
    g_dlcListUnavailable = unavailable != 0;
    if (g_dlcListUnavailable) g_dlcListOverride = nullptr;
#else
    (void)unavailable;
#endif
}

// The engine's give path (0x1401E9FF0's two stores) over the definition the title DB answers:
// the harness's proof that the byte HasMinorTitle reads is the byte a grant writes.
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_GrantMinorTitle(void* character, const char* name) {
    void* definition = ck2net::CharacterTitleDefinition(name, 0);
    auto grant = reinterpret_cast<void(__cdecl*)(void*, void*, int, int)>(
        ContentResolveId(kIdMinorTitleGrant));
    if (definition == nullptr || grant == nullptr || character == nullptr) return 0;
    grant(character, definition, 1, 0);
    return 1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterMinorTitle(
    const char* modId, const char* name, int order,
    const ck2net::content::DeclaredField* fields, int fieldCount, void* holdBody, void* holdState,
    void* grantBody, void* grantState, void* gainBody, void* gainState, void* loseBody,
    void* loseState) {
    if (modId == nullptr || name == nullptr) return -1;
    Table table{};
    FillTable(&table, 2);
    return table.RegisterMinorTitle("minor_title", modId, name, order, 1, fields, fieldCount,
                                    holdBody, holdState, grantBody, grantState, gainBody,
                                    gainState, loseBody, loseState);
}

// The attach the append window runs after the applier, reachable on its own so a harness can
// prove the four bodies land in the four blocks without a game.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_AttachMinorTitleClauses() {
    AttachMinorTitleClauses();
    return static_cast<int>(g_pendingMinorTitles.size());
}

// The defined_text builder: the provider vector and the two class words are game image state, so
// a harness hands stand-ins for all three and reads the 0x58/0x120 layout back.
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetDefinedTextSeam(void* registry, void* providerClass,
                                                       void* entryClass) {
#if defined(CK2NET_TEST_SEAMS)
    g_definedTextRegistryOverride = registry;
    g_definedTextProviderVtableOverride = providerClass;
    g_definedTextEntryVtableOverride = entryClass;
#else
    (void)registry;
    (void)providerClass;
    (void)entryClass;
#endif
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterDefinedText(
    const char* modId, const char* name, const DefinedTextEntrySpec* entries, int entryCount,
    const char* fallbackKey, int random) {
    if (modId == nullptr || name == nullptr) return -1;
    Table table{};
    FillTable(&table, 2);
    return table.RegisterDefinedText("defined_text", modId, name, entries, entryCount, fallbackKey,
                                     static_cast<unsigned char>(random != 0));
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterDefinedTextV2(
    const char* modId, const char* name, const DefinedTextEntrySpecV2* entries, int entryCount,
    const char* fallbackText, void* fallbackBody, void* fallbackState, int random) {
    if (modId == nullptr || name == nullptr) return -1;
    Table table{};
    FillTable(&table, 2);
    return table.RegisterDefinedTextV2("defined_text", modId, name, entries, entryCount,
                                       fallbackText, fallbackBody, fallbackState,
                                       static_cast<unsigned char>(random != 0));
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EvaluateDefinedText(void* provider, void* out,
                                                         void* context) {
    return DefinedTextEvaluateDetour(provider, out, context);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BuildDefinedTexts() {
    BuildDefinedTexts();
    return static_cast<int>(g_pendingDefinedTexts.size());
}

// The trigger clauses a harness built, torn down the way the minor-title seam tears its blocks
// down, so the run's clause balance closes.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyDefinedTextClauses(void* provider) {
    if (provider == nullptr) return -1;
    auto* bytes = static_cast<unsigned char*>(provider);
    auto** begin = *reinterpret_cast<void***>(bytes + kDefinedTextEntryVectorOffset);
    auto** end = *reinterpret_cast<void***>(bytes + kDefinedTextEntryVectorOffset + 8);
    int destroyed = 0;
    for (auto** cursor = begin; begin != nullptr && cursor != nullptr && cursor < end; ++cursor) {
        auto* entry = static_cast<unsigned char*>(*cursor);
        auto* children = entry + kDefinedTextTriggerOffset + kBlockChildrenOffset;
        auto** childBegin = *reinterpret_cast<void***>(children);
        auto** childEnd = *reinterpret_cast<void***>(children + 8);
        for (auto** child = childBegin; childBegin != nullptr && child != nullptr && child < childEnd;
             ++child) {
            DestroyDecisionClause(*child);
            ++destroyed;
        }
        VectorTruncate(children, 0);
    }
    return destroyed;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_PendingContentCount() {
    return static_cast<int>(g_pendingContent.size());
}

CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_PendingContentName(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= g_pendingContent.size()) return nullptr;
    return g_pendingContent[static_cast<std::size_t>(index)].name.c_str();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_PendingDefinitionClauseCount() {
    return static_cast<int>(g_pendingDefinitionClauses.size());
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_PendingContentWeightedBlockCount() {
    return static_cast<int>(g_pendingContentWeightedBlocks.size());
}

// Drops what a harness recorded, so a later Configure starts from the same empty window.
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ClearPendingContent() {
    g_pendingContent.clear();
    ContentClearDeferredFields();
    g_pendingMinorTitles.clear();
    g_pendingJobTitles.clear();
    g_pendingDefinitionClauses.clear();
    g_definitionClausesApplied = 0;
    g_pendingLawClauses.clear();
    g_lawClausesApplied = 0;
    g_pendingSuccessionVotingBlocks.clear();
    g_pendingSuccessionVotingStances.clear();
    g_successionVotingBlocksApplied = 0;
    g_successionVotingStancesApplied = 0;
    g_pendingContentWeightedBlocks.clear();
    g_contentWeightedBlocksApplied = 0;
    g_pendingDefinedTexts.clear();
    DefinedTextClearCallbacks();
    // The building entries are what the clause attach walks; leaving them would re-attach a
    // body on the next apply, and the window is one apply per load in the game.
    g_pendingBuildings.clear();
    g_contentLedger.clear();
    g_contentAppendStates.clear();
    SpriteClearPending();
}

// Job-title registration and the two clause seams: the six embedded blocks at their field offsets
// and the explicit attach/replace install over any descriptor field.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterJobTitle(
    const char* modId, const char* name, int order,
    const ck2net::content::DeclaredField* fields, int fieldCount, void* allowBody, void* allowState,
    void* dismissBody, void* dismissState, void* gainBody, void* gainState, void* loseBody,
    void* loseState, void* retireBody, void* retireState, void* deathBody, void* deathState) {
    if (modId == nullptr || name == nullptr) return -1;
    Table table{};
    FillTable(&table, 2);
    return table.RegisterJobTitle("job_title", modId, name, order, 1, fields, fieldCount, allowBody,
                                  allowState, dismissBody, dismissState, gainBody, gainState,
                                  loseBody, loseState, retireBody, retireState, deathBody,
                                  deathState);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_AttachJobTitleClauses() {
    AttachJobTitleClauses();
    return static_cast<int>(g_pendingJobTitles.size());
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyJobTitleClauses(void* object) {
    if (object == nullptr) return -1;
    const std::size_t offsets[6] = {0xb8, 0x118, 0x178, 0x1d8, 0x238, 0x2e8};
    int destroyed = 0;
    for (std::size_t offset : offsets) {
        auto* container = static_cast<unsigned char*>(object) + offset;
        auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
        auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
        if (begin == nullptr || end == nullptr || end < begin) continue;
        for (auto** child = begin; child < end; ++child) {
            DestroyDecisionClause(*child);
            ++destroyed;
        }
        VectorTruncate(container + kBlockChildrenOffset, 0);
    }
    return destroyed;
}

// Tears down the managed children of one embedded clause block at `offset` (the trait potential
// at +0xf38, for instance): the same loop as the job-title destroy over one slot.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyClauseSlot(void* object, int offset) {
    if (object == nullptr || offset < 0) return -1;
    auto* container = static_cast<unsigned char*>(object) + offset;
    auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
    auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    int destroyed = 0;
    for (auto** child = begin; child < end; ++child) {
        DestroyDecisionClause(*child);
        ++destroyed;
    }
    VectorTruncate(container + kBlockChildrenOffset, 0);
    return destroyed;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetDefinitionClause(const char* kind, const char* modId,
                                                       const char* name, const char* field,
                                                       int mode, void* body, void* state) {
    Table table{};
    FillTable(&table, 2);
    return table.SetDefinitionClause(kind, modId, name, field, mode, body, state);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ApplyPendingDefinitionClauses() {
    ApplyPendingDefinitionClauses();
    return g_definitionClausesApplied;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetLawClause(const char* modId, const char* name, int slot,
                                                 float factor, void* body, void* state,
                                                 const EventTimeModifierSpec* specs, int count,
                                                 int yesThreshold, int showMaybe) {
    Table table{};
    FillTable(&table, 2);
    return table.SetLawClause(modId, name, slot, factor, body, state, specs, count, yesThreshold,
                              showMaybe);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ApplyPendingLawClauses() {
    ApplyPendingLawClauses();
    return g_lawClausesApplied;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetSuccessionVotingBlock(
    const char* modId, const char* name, int slot, int factor, int hasMaxAmount, int maxAmount,
    void* body, void* state, const EventTimeModifierSpec* specs, int count) {
    Table table{};
    FillTable(&table, 2);
    return table.SetSuccessionVotingBlock(modId, name, slot, factor, hasMaxAmount, maxAmount,
                                          body, state, specs, count);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetSuccessionVotingStances(
    const char* modId, const char* name, const SuccessionVotingStanceSpec* stances, int count) {
    Table table{};
    FillTable(&table, 2);
    return table.SetSuccessionVotingStances(modId, name, stances, count);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ApplyPendingSuccessionVotingBlocks() {
    ApplyPendingSuccessionVotingBlocks();
    return g_successionVotingBlocksApplied;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ApplyPendingSuccessionVotingStances() {
    ApplyPendingSuccessionVotingStances();
    return g_successionVotingStancesApplied;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetContentWeightedBlock(
    const char* kind, const char* modId, const char* name, const char* field, int factor,
    void* body, void* state, const EventTimeModifierSpec* specs, int count) {
    Table table{};
    FillTable(&table, 2);
    return table.SetContentWeightedBlock(kind, modId, name, field, factor, body, state, specs,
                                         count);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetContentWeightedBlockFloat(
    const char* kind, const char* modId, const char* name, const char* field, float factor,
    void* body, void* state, const EventTimeModifierSpec* specs, int count) {
    Table table{};
    FillTable(&table, 2);
    return table.SetContentWeightedBlockFloat(kind, modId, name, field, factor, body, state,
                                              specs, count);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ApplyPendingContentWeightedBlocks() {
    ApplyPendingContentWeightedBlocks();
    return g_contentWeightedBlocksApplied;
}

// Tears down every managed child a succession_voting definition carries across its three
// weighted blocks, stance objects and candidate_trigger, so the clause live count closes.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroySuccessionVotingClauses(void* object) {
    if (object == nullptr) return -1;
    int destroyed = 0;
    auto clearChildren = [&destroyed](unsigned char* container) {
        auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
        auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
        if (begin == nullptr || end == nullptr || end < begin) return;
        for (auto** child = begin; child < end; ++child) {
            if (*child == nullptr) continue;
            DestroyDecisionClause(*child);
            ++destroyed;
        }
        VectorTruncate(container + kBlockChildrenOffset, 0);
    };
    auto clearBlockClauses = [&clearChildren](unsigned char* block) {
        clearChildren(block + kEventModifierTriggerOffset);
        auto** begin = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset);
        auto** end = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset + 8);
        for (auto** entry = begin; begin != nullptr && end != nullptr && entry < end; ++entry) {
            if (*entry != nullptr)
                clearChildren(*reinterpret_cast<unsigned char**>(entry));
        }
    };
    auto* bytes = static_cast<unsigned char*>(object);
    for (std::size_t offset : {std::size_t{0x18}, std::size_t{0xa8}, std::size_t{0x140}})
        clearBlockClauses(bytes + offset);
    clearChildren(bytes + 0x1e8);
    auto** stanceBegin = *reinterpret_cast<void***>(bytes + 0x1d0);
    auto** stanceEnd = *reinterpret_cast<void***>(bytes + 0x1d8);
    for (auto** stance = stanceBegin; stanceBegin != nullptr && stanceEnd != nullptr &&
                                      stance < stanceEnd; ++stance) {
        if (*stance != nullptr) clearBlockClauses(static_cast<unsigned char*>(*stance));
    }
    return destroyed;
}

// Tears down every managed child a law carries across its inline blocks, pointer trigger blocks
// and weighted blocks, so the clause live count returns to the balance the test started with.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyLawClauses(void* object) {
    if (object == nullptr) return -1;
    auto* bytes = static_cast<unsigned char*>(object);
    int destroyed = 0;
    auto clearChildren = [&destroyed](unsigned char* container) {
        auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
        auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
        if (begin == nullptr || end == nullptr || end < begin) return;
        for (auto** child = begin; child < end; ++child) {
            if (*child == nullptr) continue;
            DestroyDecisionClause(*child);
            ++destroyed;
        }
        VectorTruncate(container + kBlockChildrenOffset, 0);
    };
    for (std::size_t offset : {std::size_t{0x428}, std::size_t{0x488}, std::size_t{0x3c8},
                               std::size_t{0x4e8}, std::size_t{0x548}, std::size_t{0x5a8}})
        clearChildren(bytes + offset);
    for (std::size_t offset : {std::size_t{0x3a8}, std::size_t{0x3b0}, std::size_t{0x3b8}}) {
        void* pointer = nullptr;
        std::memcpy(&pointer, bytes + offset, sizeof(pointer));
        if (pointer != nullptr)
            clearChildren(static_cast<unsigned char*>(pointer));
    }
    for (std::size_t offset : {std::size_t{0x608}, std::size_t{0x698}, std::size_t{0x728},
                               std::size_t{0x7b8}}) {
        auto* block = bytes + offset;
        clearChildren(block + kEventModifierTriggerOffset);
        auto** entries = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset);
        auto** entriesEnd = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset + 8);
        if (entries != nullptr && entriesEnd != nullptr && entriesEnd >= entries) {
            for (auto** entry = entries; entry < entriesEnd; ++entry) {
                if (*entry == nullptr) continue;
                auto* entryBytes = static_cast<unsigned char*>(*entry);
                clearChildren(entryBytes);
                void** vtable = *reinterpret_cast<void***>(*entry);
                if (vtable != nullptr && vtable[0] != nullptr)
                    reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(*entry, 1);
            }
            VectorTruncate(block + kEventModifierEntriesOffset, 0);
        }
    }
    return destroyed;
}

// The four blocks a registered title attached into, torn down the way the building seam tears
// its object down, so the run's clause balance closes.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyMinorTitleClauses(void* object) {
    if (object == nullptr) return -1;
    const std::size_t offsets[4] = {kMinorTitleAllowedToHoldOffset, kMinorTitleAllowedToGrantOffset,
                                    kMinorTitleGainEffectOffset, kMinorTitleLoseEffectOffset};
    int destroyed = 0;
    for (std::size_t offset : offsets) {
        auto* container = static_cast<unsigned char*>(object) + offset;
        auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
        auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
        if (begin == nullptr || end == nullptr || end < begin) continue;
        for (auto** child = begin; child < end; ++child) {
            DestroyDecisionClause(*child);
            ++destroyed;
        }
        VectorTruncate(container + kBlockChildrenOffset, 0);
    }
    return destroyed;
}

// The finder's own address, resolved through CK2AL, so a test can name what the id must be.
CK2SE_PLUGIN_EXPORT unsigned long long Ck2NetTest_MinorTitleFindAddress() {
    return static_cast<unsigned long long>(
        reinterpret_cast<std::uintptr_t>(ContentResolveId(kIdMinorTitleFindName)));
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_DeclareContent(
    const char* kind, const char* modId, const char* name, int order, int hasOrder,
    const ck2net::content::DeclaredField* fields, int fieldCount) {
    if (kind == nullptr) return -1;
    Table table{};
    FillTable(&table, 2);
    return table.DeclareContent(kind, modId, name, order, hasOrder, fields, fieldCount);
}

// size < 0 hands a null options pointer; inConfigure 0 simulates a call outside Configure;
// modRoot is the configured mod's root captured at record time.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DeclareSprite(
    const char* modId, const char* name, const char* source, const char* modRoot, int size,
    int version, int flags, int loopCount, int transformKind, int transformA, int transformB,
    int reserved, int inConfigure) {
    if (inConfigure != 0) {
        std::snprintf(g_currentMod, sizeof(g_currentMod), "%s", modId != nullptr ? modId : "");
        std::snprintf(g_currentModRoot, sizeof(g_currentModRoot), "%s",
                      modRoot != nullptr ? modRoot : "");
    } else {
        g_currentMod[0] = '\0';
        g_currentModRoot[0] = '\0';
    }
    ck2net::SpriteOptions options{};
    options.size = size;
    options.version = version;
    options.flags = flags;
    options.loopCount = loopCount;
    options.transformKind = transformKind;
    options.transformA = transformA;
    options.transformB = transformB;
    options.reserved = reserved;
    const ck2net::SpriteOptions* pointer = size < 0 ? nullptr : &options;
    const int result = TableDeclareSprite(modId, name, source, pointer);
    g_currentMod[0] = '\0';
    g_currentModRoot[0] = '\0';
    return result;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_HasSprite(const char* name) {
    return TableHasSprite(name) != 0 ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpritePendingCount() {
    return static_cast<int>(SpritePendingMark());
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteWorkerCount() {
    return static_cast<int>(SpriteWorkerCount());
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ContentMarkSprites() {
    return static_cast<int>(ContentPendingMarkNow().sprites);
}

// Rolls every pending queue back to the current mark with only the sprite count trimmed, so
// the sprite hook in ContentPendingRollback is exercised without touching the other queues.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteRollbackTo(int keep) {
    ContentPendingMark mark = ContentPendingMarkNow();
    mark.sprites = keep < 0 ? 0 : static_cast<std::size_t>(keep);
    return static_cast<int>(ContentPendingRollback(mark));
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ModRootFromNetFolder(const char* netFolder, char* out,
                                                        int capacity) {
    if (out == nullptr || capacity <= 0) return 0;
    out[0] = '\0';
    return ModRootFromNetFolder(netFolder, out, static_cast<std::size_t>(capacity)) ? 1 : 0;
}

// Returns 1 resolved, 0 refused; problem receives the refusal reason.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteResolvePath(const char* modRoot, const char* source,
                                                     char* outUtf8, int outCapacity,
                                                     char* problemUtf8, int problemCapacity) {
    if (outUtf8 != nullptr && outCapacity > 0) outUtf8[0] = '\0';
    if (problemUtf8 != nullptr && problemCapacity > 0) problemUtf8[0] = '\0';
    if (outUtf8 == nullptr || outCapacity <= 0) return 0;
    wchar_t wide[kSpritePathWideMax];
    std::string problem;
    if (!ResolveSpritePath(modRoot, source, wide, kSpritePathWideMax, &problem)) {
        if (problemUtf8 != nullptr && problemCapacity > 0)
            std::snprintf(problemUtf8, static_cast<std::size_t>(problemCapacity), "%s",
                          problem.c_str());
        return 0;
    }
    if (WideCharToMultiByte(CP_UTF8, 0, wide, -1, outUtf8, outCapacity, nullptr, nullptr) <= 0) {
        if (problemUtf8 != nullptr && problemCapacity > 0)
            std::snprintf(problemUtf8, static_cast<std::size_t>(problemCapacity),
                          "the resolved path is too long");
        return 0;
    }
    return 1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteReadyCount() {
    return static_cast<int>(SpriteReadyCount());
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteReadyName(int index, char* out, int capacity) {
    if (capacity <= 0) return 0;
    return SpriteReadyName(index, out, static_cast<std::size_t>(capacity)) ? 1 : 0;
}

// out[0..8]: width, height, frameWidth, frameHeight, frameCount, totalPlays, looping,
// playOnShow, delayCount.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteReadyInfo(const char* name, int* out) {
    return SpriteReadyInfo(name, out) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteReadyPixel(const char* name, int x, int y, int* rgba) {
    if (rgba == nullptr) return 0;
    unsigned char pixel[4] = {};
    if (!SpriteReadyPixel(name, x, y, pixel)) return 0;
    for (int index = 0; index < 4; ++index) rgba[index] = pixel[index];
    return 1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteWorkerIdle() {
    return SpriteWorkerIdle() ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteWorkerRunning() {
    return SpriteWorkerRunning() ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteShutdown() {
    SpriteShutdown();
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteSetGameDir(const char* utf8) {
    SpriteTestSetGameDir(utf8);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteUploadReset(int potOption, int maxWidth, int maxHeight) {
    SpriteTestUploadReset(potOption, maxWidth, maxHeight);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteUploadScene(int graphics, int device, int handler,
                                                      int cooperative) {
    SpriteTestUploadScene(graphics, device, handler, cooperative);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteUploadFault(int mask) {
    SpriteTestUploadFault(mask);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteUploadMapHit(int hit) {
    SpriteTestUploadMapHit(hit);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteUploadMetrics(int* out) {
    SpriteTestUploadMetrics(out);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteUploadPixel(int x, int y, int* bgra) {
    if (bgra == nullptr) return 0;
    unsigned char pixel[4] = {};
    if (!SpriteTestUploadPixel(x, y, pixel)) return 0;
    for (int index = 0; index < 4; ++index) bgra[index] = pixel[index];
    return 1;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteTextureSlot(const char* name, int* out) {
    return SpriteTestTextureSlot(name, out) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteTextureSlotKey(const char* name, char* out, int capacity) {
    if (capacity <= 0) return 0;
    return SpriteTestTextureSlotKey(name, out, static_cast<std::size_t>(capacity)) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteReleaseTextureSlot(const char* name) {
    return SpriteTestReleaseTextureSlot(name) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteRegistryFault(int mask) {
    SpriteTestRegistryFault(mask);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteRegistryMetrics(int* out) {
    SpriteTestRegistryMetrics(out);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteTypeInfo(const char* name, int* out) {
    return SpriteTestTypeInfo(name, out) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteTypeName(const char* name, char* out, int capacity) {
    if (capacity <= 0) return 0;
    return SpriteTestTypeName(name, out, static_cast<std::size_t>(capacity)) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteTypeKey(const char* name, char* out, int capacity) {
    if (capacity <= 0) return 0;
    return SpriteTestTypeKey(name, out, static_cast<std::size_t>(capacity)) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteTypeDelayBits(const char* name, int index, int* out) {
    return SpriteTestTypeDelayBits(name, index, out) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_SpriteTypePointer(const char* name) {
    return SpriteTestTypePointer(name);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteTypeMappedCount(const char* name) {
    return SpriteTestTypeMappedCount(name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_SpriteRegistrySeedType(const char* name) {
    return SpriteTestRegistrySeedType(name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_SpriteRegistrySeedAnimatedType(const char* name,
                                                                     int playOnShow,
                                                                     int looping) {
    return SpriteTestRegistrySeedAnimatedType(name, playOnShow, looping);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ReadSpriteOptions(const char* name, int* outPlayOnShow,
                                                     int* outLoopCount) {
    return static_cast<int>(TableReadSpriteOptions(name, outPlayOnShow, outLoopCount));
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteRegistrySimulateModeSwitch(const char* name) {
    return SpriteTestRegistrySimulateModeSwitch(name) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_SpriteRegistryCreateInstance(const char* name, int flags) {
    return SpriteTestRegistryCreateInstance(name, flags);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteRegistryDestroyType(const char* name) {
    return SpriteTestRegistryDestroyType(name) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteInstanceInfo(void* instance, int* out) {
    SpriteTestInstanceInfo(instance, out);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteGfxHelper(const char* baseName, int* out) {
    return SpriteTestGfxHelper(baseName, out);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SpriteAnimStep(const int* delayBits, int frameCount,
                                                   int totalPlays, int playOnShow,
                                                   const int* stateIn, float delta,
                                                   int* stateOut) {
    SpriteTestAnimStep(delayBits, frameCount, totalPlays, playOnShow, stateIn, delta, stateOut);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteAnimTick(void* instance, float delta) {
    return SpriteTestAnimTick(instance, delta);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteDefinitionCount() {
    return SpriteTestDefinitionCount();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteIsDefinition(void* definition) {
    return SpriteTestIsDefinition(definition);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteReadyTrimDelays(const char* name) {
    return SpriteTestReadyTrimDelays(name) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ReadContentFields(const char* kind, const char* name,
                                                     void* outBuffer, int outCapacity,
                                                     int* outWrittenBytes) {
    Table table{};
    FillTable(&table, 2);
    return table.ReadContentFields(kind, name, outBuffer, outCapacity, outWrittenBytes);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ContentLookup(const char* kind, const char* name, int* outId) {
    return static_cast<int>(ContentLookup(kind, name, outId));
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetContentKinds(const ck2net::Ck2NetKindDesc* const* kinds,
                                                   int count) {
#if defined(CK2NET_TEST_SEAMS)
    if (kinds == nullptr || count <= 0) {
        g_contentKindsOverride = nullptr;
        g_contentKindCountOverride = 0;
        return 0;
    }
    g_contentKindsOverride = kinds;
    g_contentKindCountOverride = static_cast<std::uint32_t>(count);
    return count;
#else
    (void)kinds;
    (void)count;
    return 0;
#endif
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetContentRegistry(void* registry) {
#if defined(CK2NET_TEST_SEAMS)
    g_contentRegistryOverride = registry;
#else
    (void)registry;
#endif
}

// One image rva the harness cannot resolve can be pointed at a stand-in: game_rule names the
// option class word (0x141067290) this way, and the registry override still covers every other
// rva. rva 0 clears it.
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetContentRva(std::uint32_t rva, void* value) {
#if defined(CK2NET_TEST_SEAMS)
    g_contentRvaOverrideRva = value != nullptr ? rva : 0;
    g_contentRvaOverrideValue = value;
#else
    (void)rva;
    (void)value;
#endif
}

// The rule the DB answers by name: the name interns (0x140C37D50) and the records are searched by
// the id at +0x10 (0x140730270), so this is the engine's own lookup, not a map the test keeps.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_GameRuleObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRva(ck2net::content::game_rule::kRegistryRva);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::game_rule::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_BuildingObject(const char* name) {    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(buildingkind::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(buildingkind::kKind, registry, name);
}

// The trait the trait DB's own finder answers by name, over the registry root the harness
// points at. The finder is the id-18444 address and the registry is resolved from the kind.
// The job_action the registry's own name finder answers. The registry root is indirect
// (DAT_141665DD8 holds the 0x28 hash+vector object) and the object name is at +0x10.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_JobActionObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::job_action::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::job_action::kKind, registry, name);
}

// The council_position the shared manager's name finder answers. The registry root is indirect
// (DAT_141665E38 holds the 0x50 shared manager; positions hash/vector at manager+0).
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_CouncilPositionObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::council_position::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::council_position::kKind, registry, name);
}

// Tears down every managed child a council_position carries across its two pointer trigger
// blocks and two weighted blocks, so the clause live count closes.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyCouncilPositionClauses(void* object) {
    if (object == nullptr) return -1;
    auto* bytes = static_cast<unsigned char*>(object);
    int destroyed = 0;
    auto clearChildren = [&destroyed](unsigned char* container) {
        auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
        auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
        if (begin == nullptr || end == nullptr || end < begin) return;
        for (auto** child = begin; child < end; ++child) {
            if (*child == nullptr) continue;
            DestroyDecisionClause(*child);
            ++destroyed;
        }
        VectorTruncate(container + kBlockChildrenOffset, 0);
    };
    for (std::size_t offset : {std::size_t{0x58}, std::size_t{0x180}}) {
        void* pointer = nullptr;
        std::memcpy(&pointer, bytes + offset, sizeof(pointer));
        if (pointer != nullptr) clearChildren(static_cast<unsigned char*>(pointer));
    }
    for (std::size_t offset : {std::size_t{0x60}, std::size_t{0xf0}}) {
        auto* block = bytes + offset;
        clearChildren(block + kEventModifierTriggerOffset);
        auto** entries = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset);
        auto** entriesEnd = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset + 8);
        for (auto** entry = entries; entries != nullptr && entriesEnd != nullptr &&
                                     entry < entriesEnd; ++entry) {
            if (*entry != nullptr)
                clearChildren(static_cast<unsigned char*>(*entry));
        }
    }
    return destroyed;
}

// The mercenary the manager's name finder answers.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_MercenaryObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::mercenary::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::mercenary::kKind, registry, name);
}

// The retinue_subunit the vector's linear-scan finder answers.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_RetinueSubunitObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::retinue_subunit::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::retinue_subunit::kKind, registry, name);
}

// Tears down the managed child the retinue_subunit's potential clause (object+0x468) carries so
// the clause live count closes.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyRetinueSubunitClauses(void* object) {
    if (object == nullptr) return 0;
    auto* container = static_cast<unsigned char*>(object) + 0x468;
    auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
    auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
    int destroyed = 0;
    if (begin != nullptr && end != nullptr && end >= begin) {
        for (auto** child = begin; child < end; ++child) {
            if (*child == nullptr) continue;
            DestroyDecisionClause(*child);
            ++destroyed;
        }
    }
    VectorTruncate(container + kBlockChildrenOffset, 0);
    return destroyed;
}

// The holding_type object one of the nine fixed slots holds (the name interns to a token then
// FUN_1409FA640 maps it to slot 0..8; 9/null is no shipped slot).
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_HoldingTypeObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::holding_type::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::holding_type::kKind, registry, name);
}

// Tears down the managed child the holding_type trigger clause (object+0x10) carries so the
// clause live count closes.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyHoldingTypeClauses(void* object) {
    if (object == nullptr) return 0;
    auto* container = static_cast<unsigned char*>(object) + 0x10;
    auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
    auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
    int destroyed = 0;
    if (begin != nullptr && end != nullptr && end >= begin) {
        for (auto** child = begin; child < end; ++child) {
            if (*child == nullptr) continue;
            DestroyDecisionClause(*child);
            ++destroyed;
        }
    }
    VectorTruncate(container + kBlockChildrenOffset, 0);
    return destroyed;
}

// The wonder the plugin-side linear name scan answers.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_WonderObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::wonder::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::wonder::kKind, registry, name);
}

// The wonder_upgrade the plugin-side linear name scan answers.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_WonderUpgradeObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::wonder_upgrade::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::wonder_upgrade::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_TradeRouteObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::trade_route::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::trade_route::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_OffmapPowerObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::offmap_power::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::offmap_power::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_OffmapPolicyObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::offmap_policy::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::offmap_policy::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_OffmapStatusObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::offmap_status::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::offmap_status::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ArtifactObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::artifact::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::artifact::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_BloodlineObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::bloodline::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::bloodline::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ObjectiveObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::objective::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::objective::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ReligionFeatureGroupObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::religion_feature_group::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::religion_feature_group::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ReligionFeatureObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::religion_feature::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::religion_feature::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_CouncilVotingObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::council_voting::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::council_voting::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ExecutionMethodObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::execution_method::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::execution_method::kKind, registry, name);
}

// Tears down the managed children of the wonder's two embedded clauses (+0x58, +0x128).
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyWonderClauses(void* object) {
    if (object == nullptr) return 0;
    int destroyed = 0;
    for (std::size_t offset : {std::size_t{0x58}, std::size_t{0x128}}) {
        auto* container = static_cast<unsigned char*>(object) + offset;
        auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
        auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
        if (begin != nullptr && end != nullptr && end >= begin) {
            for (auto** child = begin; child < end; ++child) {
                if (*child == nullptr) continue;
                DestroyDecisionClause(*child);
                ++destroyed;
            }
        }
        VectorTruncate(container + kBlockChildrenOffset, 0);
    }
    return destroyed;
}

// Tears down the managed children of the wonder_upgrade's three embedded clauses (+0x50,
// +0xB0, +0x110) and its weighted block (+0x170) so the clause live count closes.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyWonderUpgradeClauses(void* object) {
    if (object == nullptr) return 0;
    int destroyed = 0;
    auto clearChildren = [&destroyed](unsigned char* container, std::size_t childrenOffset) {
        auto** begin = *reinterpret_cast<void***>(container + childrenOffset);
        auto** end = *reinterpret_cast<void***>(container + childrenOffset + 8);
        if (begin != nullptr && end != nullptr && end >= begin) {
            for (auto** child = begin; child < end; ++child) {
                if (*child == nullptr) continue;
                DestroyDecisionClause(*child);
                ++destroyed;
            }
        }
        VectorTruncate(container + childrenOffset, 0);
    };
    for (std::size_t offset : {std::size_t{0x50}, std::size_t{0xb0}, std::size_t{0x110}})
        clearChildren(static_cast<unsigned char*>(object) + offset, kBlockChildrenOffset);
    auto* block = static_cast<unsigned char*>(object) + 0x170;
    clearChildren(block + kEventModifierTriggerOffset, kBlockChildrenOffset);
    auto** begin = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset);
    auto** end = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset + 8);
    for (auto** entry = begin; entry != nullptr && end != nullptr && entry < end; ++entry) {
        if (*entry == nullptr) continue;
        clearChildren(static_cast<unsigned char*>(*entry), kBlockChildrenOffset);
    }
    VectorTruncate(block + kEventModifierEntriesOffset, 0);
    return destroyed;
}

// The government the manager's name finder answers.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_GovernmentObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::government::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::government::kKind, registry, name);
}

// The cb_type the manager's name finder answers.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_CbTypeObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::cb_type::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::cb_type::kKind, registry, name);
}

// Tears down every managed child a cb_type carries across its five embedded trigger clauses,
// eighteen effect blocks and five weighted blocks (base trigger and entry children), so the
// clause live count closes.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_DestroyCbTypeClauses(void* object) {
    if (object == nullptr) return -1;
    auto* bytes = static_cast<unsigned char*>(object);
    int destroyed = 0;
    auto clearChildren = [&destroyed](unsigned char* container) {
        auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
        auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
        if (begin == nullptr || end == nullptr || end < begin) return;
        for (auto** child = begin; child < end; ++child) {
            if (*child == nullptr) continue;
            DestroyDecisionClause(*child);
            ++destroyed;
        }
        VectorTruncate(container + kBlockChildrenOffset, 0);
    };
    for (std::size_t index = 0; index < 5; ++index)
        clearChildren(bytes + 0x80 + index * 0x60);
    for (std::size_t index = 0; index < 18; ++index)
        clearChildren(bytes + 0x260 + index * 0x60);
    const std::size_t blockOffsets[5] = {0x920, 0x9b0, 0xa40, 0xad0, 0xc40};
    for (std::size_t offset : blockOffsets) {
        auto* block = bytes + offset;
        clearChildren(block + kEventModifierTriggerOffset);
        auto** entries = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset);
        auto** entriesEnd = *reinterpret_cast<void***>(block + kEventModifierEntriesOffset + 8);
        for (auto** entry = entries; entries != nullptr && entriesEnd != nullptr &&
                                     entry < entriesEnd; ++entry) {
            if (*entry != nullptr)
                clearChildren(static_cast<unsigned char*>(*entry));
        }
    }
    return destroyed;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_TraitObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::trait::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::trait::kKind, registry, name);
}

// The culture/culture_group registry answers by name through its own two finders: the culture
// hash finder (0x140461F80) and the culture_group linear scan (0x14045C690).
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_CultureObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::culture::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::culture::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_CultureGroupObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::culture_group::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::culture_group::kKind, registry, name);
}

// The religion/religion_group registry answers by name through its own two finders: the
// religion name hash (0x1409A6760, returns the clone) and the group linear scan (0x140992720).
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ReligionObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::religion::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::religion::kKind, registry, name);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ReligionGroupObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* registry = ContentResolveRegistry(ck2net::content::religion_group::kKind);
    if (registry == nullptr) return nullptr;
    return ContentFindName(ck2net::content::religion_group::kKind, registry, name);
}

// The object the event-modifier manager's hash answers by name. The root is indirect (the
// global at 0x17726D8 holds the 0xc78 manager) and the registry sits at +0.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_EventModifierObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* slot = ContentResolveRva(eventmodifier::kRegistryRva);
    if (slot == nullptr) return nullptr;
    void* manager = *static_cast<void**>(slot);
    if (manager == nullptr) return nullptr;
    void* registry =
        static_cast<unsigned char*>(manager) + eventmodifier::kKind.registry.add;
    return ContentFindName(eventmodifier::kKind, registry, name);
}

// The object the opinion manager's hash answers by name. The root is indirect (DAT_141667390
// holds the manager) and the registry sits at manager+0x240, so the seam applies both.
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_OpinionModifierObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* slot = ContentResolveRva(opinionmodifier::kRegistryRva);
    if (slot == nullptr) return nullptr;
    void* manager = *static_cast<void**>(slot);
    if (manager == nullptr) return nullptr;
    void* registry =
        static_cast<unsigned char*>(manager) + opinionmodifier::kKind.registry.add;
    return ContentFindName(opinionmodifier::kKind, registry, name);
}

// The object the same opinion manager's religion-modifier hash answers by name: the registry
// sits at manager+0x268 (the second hash+vector in the 0x290 manager).
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ReligionModifierObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* slot = ContentResolveRva(ck2net::content::religion_modifier::kRegistryRva);
    if (slot == nullptr) return nullptr;
    void* manager = *static_cast<void**>(slot);
    if (manager == nullptr) return nullptr;
    void* registry =
        static_cast<unsigned char*>(manager) +
        ck2net::content::religion_modifier::kKind.registry.add;
    return ContentFindName(ck2net::content::religion_modifier::kKind, registry, name);
}

// The nickname the DB answers by name: the registry root is the singleton behind rva 0x1667350,
// dereferenced, and its hash is 0x28 bytes in (registry.count) - the plugin's own finder does the
// rest (0x1401AC900).
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_NicknameObject(const char* name) {
    if (name == nullptr) return nullptr;
    void* slot = ContentResolveRva(nicknamekind::kRegistryRva);
    if (slot == nullptr) return nullptr;
    void* db = *static_cast<void**>(slot);
    if (db == nullptr) return nullptr;
    return ContentFindName(nicknamekind::kKind, db, name);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BuildingClauseCount(void* object, int slot) {
    if (object == nullptr) return -1;
    const std::size_t offset = slot == 1 ? kBuildingPotentialOffset : kBuildingTriggerOffset;
    auto* container = static_cast<unsigned char*>(object) + offset;
    auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
    auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
    if (begin == nullptr || end == nullptr || end < begin) return -1;
    return static_cast<int>(end - begin);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_BuildingClauseAt(void* object, int slot, int index) {
    if (object == nullptr || index < 0) return nullptr;
    const std::size_t offset = slot == 1 ? kBuildingPotentialOffset : kBuildingTriggerOffset;
    auto* container = static_cast<unsigned char*>(object) + offset;
    auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
    auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
    if (begin == nullptr || end <= begin + index) return nullptr;
    return begin[index];
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_BuildingClauseClass(void* object, int slot) {
    if (object == nullptr) return nullptr;
    const std::size_t offset = slot == 1 ? kBuildingPotentialOffset : kBuildingTriggerOffset;
    return *reinterpret_cast<void**>(static_cast<unsigned char*>(object) + offset);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ContextLink(int which, void* scope) {
    Table table{};
    FillTable(&table, 2);
    switch (which) {
        case 0: return table.Root(scope);
        case 1: return table.From(scope);
        case 2: return table.Prev(scope);
        default: return nullptr;
    }
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeProvince(void* scope) {
    Table table{};
    FillTable(&table, 2);
    return table.ScopeProvince(scope);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ScopeFromfromTitle(void* scope) {
    Table table{};
    FillTable(&table, 2);
    return table.ScopeFromfromTitle(scope);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_BuildingShutdown() {
    int destroyed = 0;
    void* registry = ContentResolveRegistry(buildingkind::kKind);
    for (const PendingBuildingRegistration& pending : g_pendingBuildings) {
        void* object = registry != nullptr
                           ? ContentFindName(buildingkind::kKind, registry, pending.name.c_str())
                           : nullptr;
        if (object == nullptr) continue;
        for (int slot = 1; slot >= 0; --slot) {
            const std::size_t offset =
                slot == 1 ? kBuildingPotentialOffset : kBuildingTriggerOffset;
            auto* container = static_cast<unsigned char*>(object) + offset;
            auto** begin = *reinterpret_cast<void***>(container + kBlockChildrenOffset);
            auto** end = *reinterpret_cast<void***>(container + kBlockChildrenOffset + 8);
            if (begin == nullptr || end == nullptr || end < begin) continue;
            for (auto** child = begin; child < end; ++child) {
                DestroyDecisionClause(*child);
                ++destroyed;
            }
            VectorTruncate(container + kBlockChildrenOffset, 0);
        }
    }
    g_pendingBuildings.clear();
    return destroyed;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventShutdown() {
    const std::size_t count = g_events.size();
    void* manager = EventManager();
    for (std::size_t index = 0; index < count; ++index) {
        EventRecord& record = g_events[index];
        if (manager != nullptr && record.object != nullptr) {
            auto* fields = reinterpret_cast<void***>(
                static_cast<unsigned char*>(manager) + kEventManagerVectorOffset);
            auto** begin = fields[0];
            auto** end = fields[1];
            if (begin != nullptr && end != nullptr) {
                auto** write = begin;
                for (auto** entry = begin; entry < end; ++entry) {
                    if (*entry != record.object) *write++ = *entry;
                }
                fields[1] = write;
            }
        }
        for (std::size_t option = 0; option < record.optionCount; ++option) {
            DestroyEventEntry(record.optionText[option]);
        }
        DestroyEventEntry(record.title);
        DestroyEventEntry(record.desc);
        DestroyEventObject(record.object);
    }
    g_events.clear();
    return static_cast<int>(count);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterDecision(const char* modId, const char* name) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_decisions.size());
    TableRegisterDecision(name, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    g_currentMod[0] = '\0';
    return static_cast<int>(g_decisions.size()) - before;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetEffectTooltip(const char* modId, const char* name,
                                                    int optionIndex, int shape,
                                                    const char* textKey) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int answer = TableSetEffectTooltip(name, optionIndex, shape, textKey);
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_TitleHasBuilding(void* title, const char* name) {
    return ck2net::CharacterTitleHasBuilding(title, name);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_TitleAddBuilding(void* title, const char* name) {
    return ck2net::CharacterTitleAddBuilding(title, name);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_TitleRemoveBuilding(void* title, const char* name) {
    return ck2net::CharacterTitleRemoveBuilding(title, name);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetEffectStatements(const char* modId, const char* name,
                                                       int optionIndex, const void* statements,
                                                       int count) {
    if (modId == nullptr || name == nullptr) return -1;
    if (statements == nullptr && count > 0) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int answer = TableSetEffectStatements(
        name, optionIndex, static_cast<const EffectStatementSpec*>(statements), count);
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetDecisionConditionTooltip(const char* modId,
                                                                const char* name,
                                                                const char* textKey) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int answer = TableSetDecisionConditionTooltip(name, textKey);
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetDecisionConditionTooltipWithExtraChild(
    const char* modId, const char* name, const char* textKey) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    int answer = -1;
    DecisionRecord* decision = FindDecision(name);
    if (decision != nullptr && decision->allow != nullptr && g_pushBack != nullptr) {
        auto* block = static_cast<unsigned char*>(decision->object) + kDecisionAllowOffset;
        void* duplicate = decision->allow;
        g_pushBack(block + kBlockChildrenOffset, &duplicate);
        answer = TableSetDecisionConditionTooltip(name, textKey);
        auto** begin = *reinterpret_cast<void***>(block + kBlockChildrenOffset);
        *reinterpret_cast<void***>(block + kBlockChildrenOffset + 8) = begin + 1;
    }
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_SetEffectTooltipWithExtraChild(const char* modId,
                                                                  const char* name, int shape,
                                                                  const char* textKey) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    int answer = -1;
    DecisionRecord* decision = FindDecision(name);
    if (decision != nullptr && decision->effect != nullptr && g_pushBack != nullptr) {
        auto* block = static_cast<unsigned char*>(decision->object) + kDecisionEffectOffset;
        void* duplicate = decision->effect;
        g_pushBack(block + kBlockChildrenOffset, &duplicate);
        answer = TableSetEffectTooltip(name, -1, shape, textKey);
        auto** begin = *reinterpret_cast<void***>(block + kBlockChildrenOffset);
        *reinterpret_cast<void***>(block + kBlockChildrenOffset + 8) = begin + 1;
    }
    g_currentMod[0] = '\0';
    return answer;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterDecisionExtra(const char* modId, const char* name,
                                                         int factor, int withTrigger) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const int before = static_cast<int>(g_decisions.size());
    TableRegisterDecision(name, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    int accepted = static_cast<int>(g_decisions.size()) - before;
    if (accepted == 1) {
        EventTimeModifierSpec spec{};
        spec.factor = 750;
        spec.body = reinterpret_cast<void*>(&TestMtthTriggerBody);
        accepted = TableSetDecisionExtra(
                       name, 1, static_cast<float>(factor),
                       withTrigger != 0 ? reinterpret_cast<void*>(&TestMtthTriggerBody) : nullptr,
                       nullptr, &spec, 1)
                       ? 1
                       : 0;
    }
    if (accepted == 1) {
        accepted = TableSetDecisionExtra(name, 2, 0,
                                         reinterpret_cast<void*>(&TestMtthTriggerBody), nullptr,
                                         nullptr, 0)
                       ? 1
                       : 0;
    }
    g_currentMod[0] = '\0';
    return accepted;
}


CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetScopeLinkContext(void* context) {
    g_scopeLinkContextOverride = context;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLinkWired() { return g_scopeLinkWired ? 1 : 0; }

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_PushCharacterScope(void* character, const char* modId) {
    return TablePushCharacterScope(character, modId);
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_PopCharacterScope(void* token) {
    TablePopCharacterScope(token);
}

CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_CurrentAttributionMod() {
    const Ck2NetClauseAttribution* attribution = Ck2NetClause_Current();
    return attribution != nullptr ? attribution->modId : nullptr;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_CharacterScopeDestroys() {
    return CharacterScopeDestroyCount();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLink(void* scope, const char* key, void** outObject,
                                             int* outKind) {
    return TableScopeLink(scope, key, outObject, outKind);
}

CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_SaveEventTarget(void* object, const char* name,
                                                            int kind) {
    return TableSaveEventTarget(object, name, kind);
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ResolveEventTarget(void* character, const char* name,
                                                       int* outKind) {
    return TableResolveEventTarget(character, name, outKind);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_EventTargetWired() {
    return (g_scopeLinkWired ? 1 : 0) | (g_eventTargetSave != nullptr ? 2 : 0);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLinkNavIds() { return ck2net::kScopeLinkNavIds; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLinkRowCount() { return ck2net::kScopeLinkRowCount; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLinkSettledCount() {
    return ck2net::kScopeLinkSettledCount;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLinkInferredCount() {
    return ck2net::kScopeLinkInferredCount;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLinkBasis(int index) {
    if (index < 0 || index >= ck2net::kScopeLinkRowCount) return -1;
    return ck2net::kScopeLinkRows[index].basis;
}

CK2SE_PLUGIN_EXPORT const char* Ck2NetTest_ScopeLinkKey(int index) {
    if (index < 0 || index >= ck2net::kScopeLinkRowCount) return nullptr;
    return ck2net::kScopeLinkRows[index].key;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLinkId(int index) {
    if (index < 0 || index >= ck2net::kScopeLinkRowCount) return -1;
    return ck2net::kScopeLinkRows[index].id;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLinkKind(int index) {
    if (index < 0 || index >= ck2net::kScopeLinkRowCount) return -1;
    return ck2net::kScopeLinkRows[index].kind;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScopeLinkSlot(int index) {
    if (index < 0 || index >= ck2net::kScopeLinkRowCount) return -1;
    return ck2net::kScopeLinkRows[index].slot;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SeedRandom(unsigned long long seed) {
    SeedRandom(static_cast<std::uint64_t>(seed));
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RandomValue(int min, int max) {
    return TableRandom(nullptr, min, max);
}

CK2SE_PLUGIN_EXPORT unsigned long long Ck2NetTest_RandomState() {
    return static_cast<unsigned long long>(g_randomState);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_AddActionEvent(const char* action, const char* event) {
    return TableAddActionEvent(action, event) ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_PushActionEvent(void* vector, void* event) {
    return PushActionEvent(vector, event);
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_PushActionEventWithoutEngine(void* vector, void* event) {
    PushBackFn saved = g_pushBack;
    g_pushBack = nullptr;
    const int added = PushActionEvent(vector, event);
    g_pushBack = saved;
    return added;
}

// Override seams: the harness registers replacement/wrapper bodies, adopts an engine clause
// and reads what the bodies saw. The original slot is a stand-in owned by the harness.
int g_testOverrideBodyCalls = 0;
int g_testOverrideAnswer = 1;
int g_testWrapCalls = 0;
int g_testWrapSawOriginal = -1;
int g_testEffectOverrideCalls = 0;
int g_testEffectWrapCalls = 0;
void* g_testOverrideScope = nullptr;
void* g_testNestedClause = nullptr;
int g_testNestedSawInner = -1;
int g_testNestedSawOuter = -1;
int g_testNestedCalls = 0;

unsigned char __cdecl TestOverrideReplaceTriggerBody(void* scope, void*, void*) {
    ++g_testOverrideBodyCalls;
    g_testOverrideScope = scope;
    return g_testOverrideAnswer != 0 ? 1 : 0;
}

unsigned char __cdecl TestOverrideWrapTriggerBody(void* scope, void*, void*) {
    ++g_testOverrideBodyCalls;
    ++g_testWrapCalls;
    g_testOverrideScope = scope;
    g_testWrapSawOriginal = TableCallOriginalTrigger() != 0 ? 1 : 0;
    return g_testOverrideAnswer != 0 ? 1 : 0;
}

unsigned char __cdecl TestOverrideWrapNestedTriggerBody(void* scope, void*, void*) {
    ++g_testOverrideBodyCalls;
    ++g_testWrapCalls;
    ++g_testNestedCalls;
    g_testOverrideScope = scope;
    if (g_testNestedClause != nullptr) {
        auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*static_cast<void***>(g_testNestedClause))[6]);
        if (slot != nullptr)
            g_testNestedSawInner = slot(g_testNestedClause, nullptr) != 0 ? 1 : 0;
    }
    g_testNestedSawOuter = TableCallOriginalTrigger() != 0 ? 1 : 0;
    return g_testOverrideAnswer != 0 ? 1 : 0;
}

void __cdecl TestOverrideReplaceEffectBody(void*, void*, void*) {
    ++g_testEffectOverrideCalls;
}

void __cdecl TestOverrideWrapEffectBody(void*, void*, void*) {
    ++g_testEffectOverrideCalls;
    ++g_testEffectWrapCalls;
    TableCallOriginalEffect();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterTriggerOverride(const char* modId, const char* key,
                                                           int wrap) {
    if (modId == nullptr || key == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    void* body = reinterpret_cast<void*>(&TestOverrideReplaceTriggerBody);
    if (wrap == 2)
        body = reinterpret_cast<void*>(&TestOverrideWrapNestedTriggerBody);
    else if (wrap != 0)
        body = reinterpret_cast<void*>(&TestOverrideWrapTriggerBody);
    const unsigned char registered =
        TableRegisterTriggerOverride(key, wrap != 0 ? 1 : 0, body, nullptr);
    g_currentMod[0] = '\0';
    return registered;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterEffectOverride(const char* modId, const char* key,
                                                           int wrap) {
    if (modId == nullptr || key == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    const unsigned char registered = TableRegisterEffectOverride(
        key, wrap, wrap != 0 ? reinterpret_cast<void*>(&TestOverrideWrapEffectBody)
                             : reinterpret_cast<void*>(&TestOverrideReplaceEffectBody),
        nullptr);
    g_currentMod[0] = '\0';
    return registered;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetOverrideAnswer(int answer) {
    g_testOverrideAnswer = answer;
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_OverrideBodyCalls() { return g_testOverrideBodyCalls; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_OverrideWrapCalls() { return g_testWrapCalls; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_OverrideWrapSawOriginal() { return g_testWrapSawOriginal; }
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_OverrideScope() { return g_testOverrideScope; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_EffectOverrideCalls() { return g_testEffectOverrideCalls; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_EffectOverrideWrapCalls() { return g_testEffectWrapCalls; }

CK2SE_PLUGIN_EXPORT void Ck2NetTest_AdoptEngineClause(int shape, void* clause,
                                                       const char* word) {
    if (clause == nullptr || word == nullptr) return;
    unsigned char context[ck2net::kTokenOffset + ck2net::kTokenRecordSize] = {};
    const std::int32_t kind = ck2net::kUnknownWordKind;
    std::memcpy(context + ck2net::kTokenOffset, &kind, sizeof(kind));
    std::snprintf(reinterpret_cast<char*>(context) + ck2net::kTokenTextOffset,
                  ck2net::kTokenTextMax, "%s", word);
    if (shape == 1) {
        AdoptUnknownTrigger(nullptr, clause, context);
    } else {
        AdoptUnknownEffect(nullptr, clause, context);
    }
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_CallOriginalTrigger() {
    return TableCallOriginalTrigger() != 0 ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_CallOriginalEffect() { TableCallOriginalEffect(); }

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetNestedClause(void* clause) {
    g_testNestedClause = clause;
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_NestedSawInner() { return g_testNestedSawInner; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_NestedSawOuter() { return g_testNestedSawOuter; }
CK2SE_PLUGIN_EXPORT int Ck2NetTest_NestedCalls() { return g_testNestedCalls; }

// Scripted score-value seams: the harness registers modes through the real table callback and
// supplies the engine name map and modifier objects as stand-ins.
int g_testScoreValueBodyCalls = 0;
double g_testScoreValueAnswer = 1.0;
double g_testScoreValueLastInput = -1.0;
void* g_testScoreValueLastScope = nullptr;

double __cdecl TestScoreValueBody(void* scope, double input, void*) {
    ++g_testScoreValueBodyCalls;
    g_testScoreValueLastScope = scope;
    g_testScoreValueLastInput = input;
    return g_testScoreValueAnswer;
}

double __cdecl TestScoreValueEchoBody(void* scope, double input, void*) {
    ++g_testScoreValueBodyCalls;
    g_testScoreValueLastScope = scope;
    g_testScoreValueLastInput = input;
    return input;
}

double __cdecl TestScoreValueNaNNBody(void* scope, double input, void*) {
    ++g_testScoreValueBodyCalls;
    g_testScoreValueLastScope = scope;
    g_testScoreValueLastInput = input;
    return std::numeric_limits<double>::quiet_NaN();
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_RegisterScoreValue(const char* modId, const char* name,
                                                      int mode, int bodyKind) {
    if (modId == nullptr || name == nullptr) return -1;
    CopyText(g_currentMod, sizeof(g_currentMod), modId);
    void* body = &TestScoreValueBody;
    if (bodyKind == 1) body = reinterpret_cast<void*>(&TestScoreValueNaNNBody);
    else if (bodyKind == 2) body = reinterpret_cast<void*>(&TestScoreValueEchoBody);
    const unsigned char registered = TableRegisterScoreValue(name, mode, body, nullptr);
    g_currentMod[0] = '\0';
    return registered;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_HasScoreValue(const char* name) {
    return name != nullptr && TableHasScoreValue(name) != 0 ? 1 : 0;
}

CK2SE_PLUGIN_EXPORT unsigned long long Ck2NetTest_ScoreValueMark() {
    return static_cast<unsigned long long>(ScoreValueMark());
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_ScoreValueRollback(unsigned long long mark) {
    ScoreValueRollback(static_cast<std::size_t>(mark));
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetScoreValueAnswer(double answer) {
    g_testScoreValueAnswer = answer;
}

CK2SE_PLUGIN_EXPORT void Ck2NetTest_ResetScoreValueBody() {
    g_testScoreValueBodyCalls = 0;
    g_testScoreValueLastInput = -1.0;
    g_testScoreValueLastScope = nullptr;
}

CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScoreValueBodyCalls() { return g_testScoreValueBodyCalls; }

CK2SE_PLUGIN_EXPORT double Ck2NetTest_ScoreValueLastInput() {
    return g_testScoreValueLastInput;
}

CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ScoreValueLastScope() { return g_testScoreValueLastScope; }

CK2SE_PLUGIN_EXPORT int Ck2NetTest_QueueGameWork(void* item) {
    return TableQueueGameThreadWork(item);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetGameWorkExecutor(void* executor) {
    TableSetGameThreadExecutor(executor);
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_GameWorkExecutorInstalled() {
    return g_gameThreadExecutor.load(std::memory_order_acquire) != nullptr ? 1 : 0;
}
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_GameWorkExecutor() {
    return reinterpret_cast<void*>(g_gameThreadExecutor.load(std::memory_order_acquire));
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_GameWorkDrained() {
    return static_cast<int>(g_gameThreadWorkDrained.load(std::memory_order_relaxed));
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_GameWorkRefused() {
    return static_cast<int>(g_gameThreadWorkRefused.load(std::memory_order_relaxed));
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_GameWorkDeferredBySave() {
    return static_cast<int>(g_gameThreadWorkDeferredSave.load(std::memory_order_relaxed));
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_GameWorkQueueDepth() {
    AcquireSRWLockExclusive(&g_gameThreadWorkLock);
    const int count = g_gameThreadWorkCount;
    ReleaseSRWLockExclusive(&g_gameThreadWorkLock);
    return count;
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetSaveSerialising(int serialising) {
    g_saveSerialising.store(serialising != 0, std::memory_order_release);
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_SaveSerialising() {
    return g_saveSerialising.load(std::memory_order_acquire) ? 1 : 0;
}
CK2SE_PLUGIN_EXPORT unsigned long long Ck2NetTest_SaveGuardClearedCount() {
    return g_saveGuardClearedCount.load(std::memory_order_relaxed);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SaveEvent(int event) {
    Ck2seSaveEvent record{};
    record.event = static_cast<std::uint32_t>(event);
    SaveEventObserver(&record);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SaveEventFull(int event, const char* streamPath, int flags,
                                                   int result, int ironman) {
    Ck2seSaveEvent record{};
    record.event = static_cast<std::uint32_t>(event);
    record.flags = static_cast<std::uint32_t>(flags);
    record.result = result;
    record.ironman = static_cast<std::uint32_t>(ironman);
    record.stream_path = streamPath;
    char saveName[512] = {};
    if (streamPath != nullptr && streamPath[0] != '\0') {
        const char* leaf = streamPath;
        for (const char* at = streamPath; *at != '\0'; ++at) {
            if (*at == '/' || *at == '\\') leaf = at + 1;
        }
        std::snprintf(saveName, sizeof(saveName), "%s", leaf);
        record.save_name = saveName;
    }
    SaveEventObserver(&record);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetSaveObserver(void* observer) {
    TableSetSaveEventObserver(observer);
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_SaveObserverInstalled() {
    return g_saveEventObserver.load(std::memory_order_acquire) != nullptr ? 1 : 0;
}
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_SaveObserver() {
    return reinterpret_cast<void*>(g_saveEventObserver.load(std::memory_order_acquire));
}
namespace {
char g_testActiveUserDirectory[1024] = {};
std::uint32_t TestActiveUserDirectory(char* buffer, std::uint32_t capacity) {
    const std::size_t length = std::strlen(g_testActiveUserDirectory);
    if (buffer == nullptr || capacity <= length) return 0;
    std::memcpy(buffer, g_testActiveUserDirectory, length);
    buffer[length] = '\0';
    return static_cast<std::uint32_t>(length);
}
}  // namespace
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetActiveUserDirectory(const char* utf8) {
    if (utf8 == nullptr || utf8[0] == '\0') {
        g_testActiveUserDirectory[0] = '\0';
        ck2net::SetActiveUserDirectorySource(nullptr);
        return;
    }
    std::snprintf(g_testActiveUserDirectory, sizeof(g_testActiveUserDirectory), "%s", utf8);
    ck2net::SetActiveUserDirectorySource(&TestActiveUserDirectory);
}
CK2SE_PLUGIN_EXPORT void* Ck2NetTest_ActiveUserDirectorySource() {
    return reinterpret_cast<void*>(ck2net::ActiveUserDirectorySource());
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_RestoreActiveUserDirectorySource(void* source) {
    ck2net::SetActiveUserDirectorySource(
        reinterpret_cast<ck2net::ActiveUserDirectoryFn>(source));
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_WriteGameTime(const int* request, int* reply) {
    return ck2net::GameTimeWrite(request, reply);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_GameTimeTick(int saveGuardHeld) {
    ck2net::GameTimeTick(saveGuardHeld != 0);
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ArmedPauseOn() {
    return ck2net::GameTimeArmedPauseOn();
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ClearArmedPauseOn() {
    ck2net::GameTimeClearPauseOn();
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetSaveDirectory(const char* utf8SaveFolder) {
    ck2net::SetSaveDirectory(utf8SaveFolder);
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_GetSaveDirectory(char* buffer, int capacity) {
    return ck2net::GetSaveDirectory(buffer, capacity);
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ReadActiveSaveDirectory(char* buffer, int capacity) {
    return ck2net::ReadActiveSaveDirectory(buffer, capacity);
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_LoadSave(const char* relativePathUtf8,
                                                      int* outPhase) {
    return ck2net::LoadSave(relativePathUtf8, outPhase);
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_LoadSaveWithPlayer(const char* relativePathUtf8,
                                                                int playerType, int playerId,
                                                                int* outPhase) {
    return ck2net::LoadSaveWithPlayer(relativePathUtf8, playerType, playerId, outPhase);
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ManagedHostState() {
    return ManagedHostStatus();
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_NoteLauncherUiObject(void* uiObject) {
    ck2net::NoteLauncherUiObject(uiObject);
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_LauncherPlay() {
    return ck2net::LauncherPlay();
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ResetLauncherPlay() {
    ck2net::ResetLauncherPlayState();
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_QuitGame(int op) {
    return ck2net::QuitGame(op);
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_ReturnToMenu() {
    return ck2net::ReturnToMenu();
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ResetSessionControl() {
    ck2net::ResetSessionControlState();
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_CaptureScreenshot(int op, int jobId, int mode,
                                                                const char* pathUtf8, int* out) {
    return ck2net::CaptureScreenshot(op, jobId, mode, pathUtf8, out);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ScreenshotReset() { ck2net::ScreenshotTestReset(); }
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ScreenshotSetUserDir(const char* utf8) {
    ck2net::ScreenshotTestSetUserDir(utf8);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ScreenshotSetGameDir(const char* utf8) {
    ck2net::ScreenshotTestSetGameDir(utf8);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ScreenshotSetFrame(int width, int height,
                                                       const void* bgra) {
    ck2net::ScreenshotTestSetFrame(width, height,
                                   static_cast<const unsigned char*>(bgra));
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ScreenshotSetCaptureFailure(int status) {
    ck2net::ScreenshotTestSetCaptureFailure(status);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ScreenshotPresentState(int rendererValid,
                                                            int deviceCooperative) {
    ck2net::ScreenshotTestPresent(rendererValid, deviceCooperative);
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ScreenshotSetFailEncode(int enable) {
    ck2net::ScreenshotTestSetFailNextEncode(enable);
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScreenshotPhase() {
    return ck2net::ScreenshotTestPhase();
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ScreenshotResolvePath(const char* pathUtf8,
                                                         wchar_t* out, int capacity) {
    ck2net::ScreenshotPath resolved{};
    const int status = ck2net::ResolveScreenshotPath(pathUtf8, &resolved);
    if (status == 0 && out != nullptr && capacity > 0) {
        wcsncpy_s(out, static_cast<std::size_t>(capacity), resolved.target, _TRUNCATE);
    }
    return status;
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_ReadActiveEvents(void* buffer, int capacity,
                                                               int* written, int* count) {
    return ck2net::ReadActiveEvents(buffer, capacity, written, count);
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_ReadActiveEventsWithTooltips(void* buffer,
                                                                           int capacity,
                                                                           int* written,
                                                                           int* count) {
    return ck2net::ReadActiveEventsWithTooltips(buffer, capacity, written, count);
}
CK2SE_PLUGIN_EXPORT unsigned char Ck2NetTest_SelectActiveEventOption(const char* tokenUtf8,
                                                                      int displayOptionIndex) {
    return ck2net::SelectActiveEventOption(tokenUtf8, displayOptionIndex);
}
CK2SE_PLUGIN_EXPORT int Ck2NetTest_ActiveEventWaitState() {
    return ck2net::ActiveEventWaitState();
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ResetActiveEventState() {
    ck2net::ResetActiveEventState();
}
CK2SE_PLUGIN_EXPORT void Ck2NetTest_ScreenshotLayout(int mode, int sourceWidth,
                                                     int sourceHeight, int* out) {
    if (out == nullptr) return;
    ck2net::ScreenshotLayout layout{};
    ck2net::ScreenshotComputeLayout(mode, sourceWidth, sourceHeight, &layout);
    out[0] = layout.outWidth;
    out[1] = layout.outHeight;
    out[2] = layout.destWidth;
    out[3] = layout.destHeight;
    out[4] = layout.offsetX;
    out[5] = layout.offsetY;
}
#endif