// the managed host: hostfxr, the table bind, the handshake.
#include "ck2net_plugin_test_managed_host.h"

namespace ck2net_test {

alignas(16) unsigned char g_effectBlock[0x60];
void* g_effectBlockChildren[4];

void ResetEffectBlock() {
    std::memset(g_effectBlock, 0, sizeof(g_effectBlock));
    std::memset(g_effectBlockChildren, 0, sizeof(g_effectBlockChildren));
    *reinterpret_cast<void***>(g_effectBlock + 0x10) = g_effectBlockChildren;
    *reinterpret_cast<void***>(g_effectBlock + 0x18) = g_effectBlockChildren;
    *reinterpret_cast<void***>(g_effectBlock + 0x20) = g_effectBlockChildren + 4;
    g_parentEffectVector = g_effectBlock + 0x10;
    g_effectParentPushed = 0;
    g_effectArmSawParentPush = -1;
}

int EffectBlockChildren() {
    auto** begin = *reinterpret_cast<void***>(g_effectBlock + 0x10);
    auto** end = *reinterpret_cast<void***>(g_effectBlock + 0x18);
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

int ClauseChildren(void* clause) {
    if (clause == nullptr) return 0;
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(clause) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(clause) + 0x18);
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

int WalkEffectBlock(void* context) {
    auto** begin = *reinterpret_cast<void***>(g_effectBlock + 0x10);
    auto** end = *reinterpret_cast<void***>(g_effectBlock + 0x18);
    int walked = 0;
    for (auto** child = begin; begin != nullptr && child < end; ++child) {
        if (*child == nullptr) continue;
        auto slot =
            reinterpret_cast<void(__cdecl*)(void*, void*)>((*static_cast<void***>(*child))[12]);
        slot(*child, context);
        ++walked;
    }
    return walked;
}

void DestroyEffectChildren() {
    auto** begin = *reinterpret_cast<void***>(g_effectBlock + 0x10);
    auto** end = *reinterpret_cast<void***>(g_effectBlock + 0x18);
    for (auto** child = begin; begin != nullptr && child < end; ++child) {
        if (*child == nullptr) continue;
        auto destroy =
            reinterpret_cast<void* (__cdecl*)(void*, int)>((*static_cast<void***>(*child))[0]);
        destroy(*child, 1);
        *child = nullptr;
    }
}


ClrProbeRecord g_clrProbe[kClrProbeMax];
int g_clrProbeCount = 0;

bool ClrProbeReadU32(const void* address, std::uint32_t& out) {
    MEMORY_BASIC_INFORMATION region{};
    if (VirtualQuery(address, &region, sizeof(region)) == 0) return false;
    if (region.State != MEM_COMMIT || (region.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0)
        return false;
    std::memcpy(&out, address, sizeof(out));
    return true;
}

void ClrProbeCapture(const EXCEPTION_RECORD* record, ClrProbeRecord& out) {
    out.code = record->ExceptionCode;
    out.address = reinterpret_cast<std::uintptr_t>(record->ExceptionAddress);
    out.magic = 0;
    out.unwind_rva = 0;
    out.catchable_count = 0;
    out.names = 0;
    if (record->ExceptionCode != kCppEhCode || record->NumberParameters < 4) return;

    out.magic = record->ExceptionInformation[0];
    const auto image = static_cast<std::uintptr_t>(record->ExceptionInformation[3]);
    const auto info = static_cast<std::uintptr_t>(record->ExceptionInformation[2]);
    if (out.magic != kEhMagic || image == 0 || info == 0) return;

    const auto* base = reinterpret_cast<const std::uint8_t*>(image);
    std::uint32_t catchable = 0;
    if (!ClrProbeReadU32(reinterpret_cast<const void*>(info + 4), out.unwind_rva)) return;
    if (!ClrProbeReadU32(reinterpret_cast<const void*>(info + 12), catchable) || catchable == 0)
        return;
    std::uint32_t count = 0;
    if (!ClrProbeReadU32(base + catchable, count)) return;
    out.catchable_count = static_cast<int>(count);
    for (std::uint32_t index = 0; index < count && out.names < 3; ++index) {
        std::uint32_t entry = 0;
        std::uint32_t type_rva = 0;
        if (!ClrProbeReadU32(base + catchable + 4 + index * 4, entry)) return;
        if (!ClrProbeReadU32(base + entry + 4, type_rva)) return;
        const auto* name = reinterpret_cast<const char*>(base + type_rva + 16);
        std::memcpy(out.name[out.names], name, sizeof(out.name[out.names]) - 1);
        out.name[out.names][sizeof(out.name[out.names]) - 1] = '\0';
        ++out.names;
    }
}

LONG CALLBACK ClrFirstChanceProbe(EXCEPTION_POINTERS* info) {
    if (info != nullptr && info->ExceptionRecord != nullptr &&
        g_clrProbeCount < kClrProbeMax) {
        ClrProbeCapture(info->ExceptionRecord, g_clrProbe[g_clrProbeCount]);
        const ClrProbeRecord& record = g_clrProbe[g_clrProbeCount];
        std::printf("  ...   first chance 0x%08x at %p", record.code,
                    reinterpret_cast<void*>(record.address));
        if (record.code == kCppEhCode) {
            std::printf(", magic 0x%llx, unwind 0x%x, %d catchable",
                        static_cast<unsigned long long>(record.magic), record.unwind_rva,
                        record.catchable_count);
            for (int name = 0; name < record.names; ++name)
                std::printf(", %s", record.name[name]);
        }
        std::printf("\n");
        ++g_clrProbeCount;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

__declspec(noinline) int ProbePlainFault() {
    __try {
        volatile int* nowhere = nullptr;
        *nowhere = 1;
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 1;
    }
}

volatile int g_clrTargetCalls = 0;
volatile int g_clrDetourCalls = 0;
volatile int g_clrAfterFault = 0;
volatile int g_clrEvaluateAnswer = -1;
void* g_clrClause = nullptr;
void* g_clrContext = nullptr;
unsigned char (*g_clrEvaluate)(void*, void*) = nullptr;
char g_clrLoaderFolder[MAX_PATH * 4] = {};
int (*g_clrConfigureList)(const char*, int) = nullptr;
int g_clrLoaderAnswer = -1;
ck2se::HookHandle g_clrHook{};

int g_clrFaultReports = 0;
DWORD g_clrFaultCode = 0;
int g_clrFaultContinued = -1;

void ClrFaultReporter(void* /*context*/, const ck2se::HookFaultDetails& fault,
                      bool chain_continues) noexcept {
    ++g_clrFaultReports;
    g_clrFaultCode = fault.exceptionCode;
    g_clrFaultContinued = chain_continues ? 1 : 0;
}

__declspec(noinline) int ClrProbeTarget(int x) {
    ++g_clrTargetCalls;
    return x + 100;
}

__declspec(noinline) int ClrProbeDetour(int x) {
    ++g_clrDetourCalls;
    if (g_clrLoaderFolder[0] != '\0') {
        char list[MAX_PATH * 4 + 2] = {};
        const std::size_t length = std::strlen(g_clrLoaderFolder);
        std::memcpy(list, g_clrLoaderFolder, length);
        g_clrLoaderAnswer = g_clrConfigureList(list, static_cast<int>(length) + 2);
        g_clrLoaderFolder[0] = '\0';
    }
    g_clrEvaluateAnswer = g_clrEvaluate(g_clrClause, g_clrContext);
    if (g_clrAfterFault != 0) {
        volatile int* nowhere = nullptr;
        *nowhere = 1;
    }
    return ck2se::hook_original<ClrProbeFn>(g_clrHook)(x) + 1;
}

void RunManagedHostTests(HMODULE module, const wchar_t* pluginDirectory, const wchar_t* goodNet,
                         const wchar_t* badNet) {
    ManagedHost host;
    if (!host.Load(module, goodNet, badNet)) return;
    if (!host.DecisionAndEvent()) return;
    host.TargetedDecisions();
    host.EffectPath();
    host.ConsolePath();
    host.Teardown();
}

bool ManagedHost::Load(HMODULE module, const wchar_t* goodNet, const wchar_t* badNet) {
    std::printf("\n[managed host: hostfxr, the table bind, one Configure]\n");

    configureList = reinterpret_cast<int (*)(const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_ConfigureList"));
    setFolderList = reinterpret_cast<void (*)(const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetFolderList"));
    setRegistryProbe = reinterpret_cast<void (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_SetRegistryProbe"));
    resetRegistration = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetRegistration"));
    tickOnce = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_Tick"));
    registrationState = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_RegistrationState"));
    pumpHookInstalled = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_PumpHookInstalled"));
    keyCount = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_KeyCount"));
    keyText = reinterpret_cast<const char* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_KeyText"));
    wouldServe = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_WouldServe"));
    registerTrigger = reinterpret_cast<int (*)(const char*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterTrigger"));
    registerEffect = reinterpret_cast<int (*)(const char*, const char*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEffect"));
    wouldServeEffect = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_WouldServeEffect"));
    textClauseWired = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_TextClauseWired"));
    makeTextClause = reinterpret_cast<void* (*)(const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_MakeTextClause"));
    freeTextClause = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_FreeTextClause"));
    evaluateTextClause = reinterpret_cast<int (*)(void*, void*, int)>(
        GetProcAddress(module, "Ck2NetTest_EvaluateTextClause"));
    textCounter = reinterpret_cast<int (*)(int, int)>(
        GetProcAddress(module, "Ck2NetTest_TextCounter"));
    resetTextCounters = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetTextCounters"));
    makeEngineTextClause = reinterpret_cast<void* (*)(const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_MakeEngineTextClause"));
    adoptUnknownClause = reinterpret_cast<void (*)(int, void*)>(
        GetProcAddress(module, "Ck2NetTest_AdoptUnknownClause"));
    textClauseAdopted = reinterpret_cast<int (*)(void*, int)>(
        GetProcAddress(module, "Ck2NetTest_TextClauseAdopted"));
    effectBodyCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EffectBodyCalls"));
    effectValue = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EffectValue"));
    effectText = reinterpret_cast<const char* (*)()>(
        GetProcAddress(module, "Ck2NetTest_EffectText"));
    effectPointer = reinterpret_cast<void* (*)()>(
        GetProcAddress(module, "Ck2NetTest_EffectPointer"));
    triggerCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_TriggerCalls"));
    triggerValue = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_TriggerValue"));
    triggerText = reinterpret_cast<const char* (*)()>(
        GetProcAddress(module, "Ck2NetTest_TriggerText"));
    triggerPointer = reinterpret_cast<void* (*)()>(
        GetProcAddress(module, "Ck2NetTest_TriggerPointer"));
    stubAge = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_StubAge"));
    stubIsValid = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_StubIsValid"));
    stubRoot = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_StubRoot"));
    setScopeContext = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetScopeLinkContext"));
    detour = reinterpret_cast<void* (*)(void*, char, void*, void*)>(g_creatorDetour);
    effectDetour = reinterpret_cast<void (*)(void*, void*, int)>(g_effectDetour);
    invoke = reinterpret_cast<int (*)(int, void*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_Invoke"));
    decisionCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_DecisionCount"));
    decisionName = reinterpret_cast<const char* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_DecisionName"));
    decisionAt = reinterpret_cast<void* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_DecisionAt"));
    decisionPotential = reinterpret_cast<void* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_DecisionPotential"));
    decisionAllow = reinterpret_cast<void* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_DecisionAllow"));
    decisionEffect = reinterpret_cast<void* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_DecisionEffect"));
    decisionAllowPasses = reinterpret_cast<int (*)(int, void*)>(
        GetProcAddress(module, "Ck2NetTest_DecisionAllowPasses"));
    decisionRunEffect = reinterpret_cast<int (*)(int, void*)>(
        GetProcAddress(module, "Ck2NetTest_DecisionRunEffect"));
    setEffectTooltip = reinterpret_cast<int (*)(const char*, const char*, int, int,
                                                     const char*)>(
        GetProcAddress(module, "Ck2NetTest_SetEffectTooltip"));
    setDecisionConditionTooltip = reinterpret_cast<int (*)(const char*, const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_SetDecisionConditionTooltip"));
    setDecisionConditionTooltipWithExtra =
        reinterpret_cast<int (*)(const char*, const char*, const char*)>(
            GetProcAddress(module, "Ck2NetTest_SetDecisionConditionTooltipWithExtraChild"));
    setEffectTooltipWithExtra = reinterpret_cast<int (*)(const char*, const char*, int,
                                                              const char*)>(
        GetProcAddress(module, "Ck2NetTest_SetEffectTooltipWithExtraChild"));
    setEffectStatements = reinterpret_cast<int (*)(const char*, const char*, int, const void*,
                                                   int)>(
        GetProcAddress(module, "Ck2NetTest_SetEffectStatements"));
    clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    clauseAllocations = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClauseAllocations"));
    clauseFrees = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClauseFrees"));
    decisionShutdown = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_DecisionShutdown"));
    eventWired = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_EventWired"));
    eventCount = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_EventCount"));
    eventName = reinterpret_cast<const char* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventName"));
    eventSource = reinterpret_cast<const char* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventSource"));
    eventId = reinterpret_cast<int (*)(int)>(GetProcAddress(module, "Ck2NetTest_EventId"));
    eventObject = reinterpret_cast<void* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventObject"));
    eventTitleEntry = reinterpret_cast<void* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventTitleEntry"));
    eventDescEntry = reinterpret_cast<void* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventDescEntry"));
    eventOptionCount = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventOptionCount"));
    eventOptionAt = reinterpret_cast<void* (*)(int, int)>(
        GetProcAddress(module, "Ck2NetTest_EventOptionAt"));
    eventOptionEffect = reinterpret_cast<void* (*)(int, int)>(
        GetProcAddress(module, "Ck2NetTest_EventOptionEffect"));
    eventOptionText = reinterpret_cast<const void* (*)(int, int)>(
        GetProcAddress(module, "Ck2NetTest_EventOptionText"));
    eventTriggerBlock = reinterpret_cast<void* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventTriggerBlock"));
    eventOptionTrigger = reinterpret_cast<void* (*)(int, int)>(
        GetProcAddress(module, "Ck2NetTest_EventOptionTrigger"));
    eventHideWindow = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventHideWindow"));
    eventResolves = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventResolves"));
    eventIdBase = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_EventIdBase"));
    eventCounterValue = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EventCounterValue"));
    takeEventBlock = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_TakeEventBlock"));
    eventExhaust = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_EventExhaust"));
    registerEvent = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                  const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEvent"));
    eventNamespace = reinterpret_cast<int (*)(const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_EventNamespace"));
    registerEventAt = reinterpret_cast<int (*)(const char*, const char*, int, const char*,
                                                    const char*, const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEventAt"));
    setEventCopyOver = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetEventCopyOver"));
    plantScriptEvent = reinterpret_cast<int (*)(const char*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_PlantScriptEvent"));
    setEventKind = reinterpret_cast<int (*)(const char*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetEventKind"));
    setEventTriggeredOnly = reinterpret_cast<int (*)(const char*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetEventTriggeredOnly"));
    setEventVisuals = reinterpret_cast<int (*)(const char*, const char*, const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_SetEventVisuals"));
    setDecisionIcon = reinterpret_cast<int (*)(const char*, const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_SetDecisionIcon"));
    setDecisionFields = reinterpret_cast<int (*)(
        const char*, const char*, const char*, const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_SetDecisionFields"));
    setDecisionHighPriority = reinterpret_cast<int (*)(const char*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetDecisionHighPriority"));
    fireEvent = reinterpret_cast<int (*)(const char*, void*)>(
        GetProcAddress(module, "Ck2NetTest_FireEvent"));
    fireEventForPlayer = reinterpret_cast<unsigned char (*)(const char*, int*, int*)>(
        GetProcAddress(module, "Ck2NetTest_FireEventForPlayer"));
    fireEventForCharacter = reinterpret_cast<unsigned char (*)(const char*, int, int*, int*)>(
        GetProcAddress(module, "Ck2NetTest_FireEventForCharacter"));
    fireEventWithController =
        reinterpret_cast<unsigned char (*)(const char*, int, int, int*, int*)>(
            GetProcAddress(module, "Ck2NetTest_FireEventWithController"));
    consoleCommand = reinterpret_cast<unsigned char (*)(const char*, char*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_ConsoleCommand"));
    registerEventAtWithImmediate = reinterpret_cast<int (*)(const char*, const char*, int,
                                                            const char*, const char*, const char*,
                                                            const char*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEventAtWithImmediate"));
    sessionFireContexts = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_SessionFireContexts"));
    fireEventFrom = reinterpret_cast<int (*)(const char*, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_FireEventFrom"));
    fireEventDelayed = reinterpret_cast<int (*)(const char*, void*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_FireEventDelayed"));
    scheduledFireCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ScheduledFireCount"));
    scheduledFireDays = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_ScheduledFireDays"));
    scheduledFireRandom = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_ScheduledFireRandom"));
    scheduledFireDelay = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_ScheduledFireDelay"));
    registerEventWithSlots = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                           const char*, const char*, int, int,
                                                           int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEventWithSlots"));
    registerEventWithTime = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                          const char*, const char*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEventWithTime"));
    registerEventWithImmediate = reinterpret_cast<int (*)(const char*, const char*, const char*, const char*, const char*,
                                 int)>(GetProcAddress(module, "Ck2NetTest_RegisterEventWithImmediate"));
    registerEventNoOptions = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                       const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEventNoOptions"));
    registerEventAtNoOptions = reinterpret_cast<int (*)(const char*, const char*, int,
                                                        const char*, const char*, const char*,
                                                        int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEventAtNoOptions"));
    immediateCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ImmediateCalls"));
    immediateScope = reinterpret_cast<void* (*)()>(
        GetProcAddress(module, "Ck2NetTest_ImmediateScope"));
    registerEventWithTargetRead = reinterpret_cast<int (*)(const char*, const char*,
                                                           const char*, const char*,
                                                           const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEventWithTargetRead"));
    immediateTargetCharacter = reinterpret_cast<void* (*)()>(
        GetProcAddress(module, "Ck2NetTest_ImmediateTargetCharacter"));
    immediateTargetKind = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ImmediateTargetKind"));
    scopeCarryCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ScopeCarryCount"));
    saveEventTarget = reinterpret_cast<unsigned char (*)(void*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SaveEventTarget"));
    registerBuilding = reinterpret_cast<int (*)(const char*, const char*, int,
                                                      const ck2net::content::DeclaredField*, int,
                                                      void*, void*, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterBuilding"));
    applyContent = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    setContentKinds = reinterpret_cast<int (*)(const ck2net::Ck2NetKindDesc* const*, int)>(
            GetProcAddress(module, "Ck2NetTest_SetContentKinds"));
    declareContent = reinterpret_cast<int (*)(const char*, const char*, const char*, int, int,
                                                    const ck2net::content::DeclaredField*, int)>(
        GetProcAddress(module, "Ck2NetTest_DeclareContent"));
    buildingObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_BuildingObject"));
    buildingClauseCount = reinterpret_cast<int (*)(void*, int)>(
        GetProcAddress(module, "Ck2NetTest_BuildingClauseCount"));
    buildingClauseAt = reinterpret_cast<void* (*)(void*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_BuildingClauseAt"));
    buildingClauseClass = reinterpret_cast<void* (*)(void*, int)>(
        GetProcAddress(module, "Ck2NetTest_BuildingClauseClass"));
    buildingShutdown = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_BuildingShutdown"));
    setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                   const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    contextLink = reinterpret_cast<void* (*)(int, void*)>(
        GetProcAddress(module, "Ck2NetTest_ContextLink"));
    setContentRegistry = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRegistry"));
    provinceTechEntry = reinterpret_cast<int (*)(int, const char*)>(
        GetProcAddress(module, "Ck2NetTest_ProvinceTechLevel"));
    scopeLinkEntry = reinterpret_cast<int (*)(void*, const char*, void**, int*)>(
            GetProcAddress(module, "Ck2NetTest_ScopeLink"));
    rebuildEventIndex = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_RebuildEventIndex"));
    eventIndexDirty = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EventIndexDirty"));
    clearEventIndexDirty = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearEventIndexDirty"));
    eventTimeDays = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventTimeDays"));
    eventTimeBlockLive = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventTimeBlockLive"));
    eventTriggeredOnly = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EventTriggeredOnly"));
    registerEventWithModifiers = reinterpret_cast<int (*)(const char*, const char*,
                                                               const char*, const char*,
                                                               const char*, int, int, int, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEventWithModifiers"));
    setMtthTriggerAnswer = reinterpret_cast<void (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_SetMtthTriggerAnswer"));
    mtthTriggerCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_MtthTriggerCalls"));
    setPreTriggerClass = reinterpret_cast<void (*)(void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetPreTriggerClass"));
    eventShutdown = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EventShutdown"));
    registerDecision = reinterpret_cast<int (*)(const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterDecision"));
    registerDecisionExtra = reinterpret_cast<int (*)(const char*, const char*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterDecisionExtra"));
    registerDecisionScoped = reinterpret_cast<int (*)(const char*, const char*, int,
                                                      const char*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterDecisionScoped"));
    scopeIdCalls = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ScopeIdCalls"));
    scopeId = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ScopeId"));
    seedRandom = reinterpret_cast<void (*)(unsigned long long)>(
        GetProcAddress(module, "Ck2NetTest_SeedRandom"));
    randomValue = reinterpret_cast<int (*)(int, int)>(
        GetProcAddress(module, "Ck2NetTest_RandomValue"));
    randomState = reinterpret_cast<unsigned long long (*)()>(
        GetProcAddress(module, "Ck2NetTest_RandomState"));
    Check(configureList != nullptr && setFolderList != nullptr && setRegistryProbe != nullptr &&
              resetRegistration != nullptr && tickOnce != nullptr && registrationState != nullptr &&
              pumpHookInstalled != nullptr &&
              keyCount != nullptr &&
              keyText != nullptr && wouldServe != nullptr && registerTrigger != nullptr &&
              registerEffect != nullptr && wouldServeEffect != nullptr &&
              effectBodyCalls != nullptr && effectValue != nullptr && effectText != nullptr &&
              effectPointer != nullptr &&
              triggerCalls != nullptr && triggerValue != nullptr && triggerText != nullptr &&
              triggerPointer != nullptr &&
              stubAge != nullptr && stubIsValid != nullptr &&
              stubRoot != nullptr && detour != nullptr && effectDetour != nullptr &&
              invoke != nullptr && decisionCount != nullptr && decisionName != nullptr &&
              decisionAt != nullptr && decisionPotential != nullptr && decisionAllow != nullptr &&
              decisionEffect != nullptr && decisionAllowPasses != nullptr &&
              decisionRunEffect != nullptr && clauseLive != nullptr && clauseAllocations != nullptr &&
              clauseFrees != nullptr && decisionShutdown != nullptr,
          "the test seams are exported by the harness build");
    Check(registerDecisionScoped != nullptr, "the scoped decision seam is exported");
    if (configureList == nullptr || setFolderList == nullptr || setRegistryProbe == nullptr ||
        resetRegistration == nullptr || tickOnce == nullptr || registrationState == nullptr ||
        pumpHookInstalled == nullptr ||
        keyCount == nullptr ||
        keyText == nullptr || wouldServe == nullptr || registerTrigger == nullptr ||
        registerEffect == nullptr || wouldServeEffect == nullptr || effectBodyCalls == nullptr ||
        effectValue == nullptr || effectText == nullptr || effectPointer == nullptr ||
        triggerCalls == nullptr ||
        triggerValue == nullptr || triggerText == nullptr || triggerPointer == nullptr ||
        stubAge == nullptr || stubIsValid == nullptr || stubRoot == nullptr ||
        detour == nullptr || effectDetour == nullptr || invoke == nullptr ||
        decisionCount == nullptr || decisionName == nullptr || decisionAt == nullptr ||
        decisionPotential == nullptr || decisionAllow == nullptr || decisionEffect == nullptr ||
        decisionAllowPasses == nullptr || decisionRunEffect == nullptr || clauseLive == nullptr ||
        clauseAllocations == nullptr || clauseFrees == nullptr || decisionShutdown == nullptr) {
        return false;
    }

    Check(registerDecision != nullptr && seedRandom != nullptr && randomValue != nullptr &&
              randomState != nullptr,
          "the decision and Random test seams are exported");
    if (registerDecision == nullptr || seedRandom == nullptr || randomValue == nullptr ||
        randomState == nullptr) {
        return false;
    }

    Check(setEventTriggeredOnly != nullptr && clearEventIndexDirty != nullptr,
          "the is_triggered_only seams are exported by the harness build");

    Check(registerEventWithTime != nullptr && rebuildEventIndex != nullptr &&
              eventIndexDirty != nullptr && eventTimeDays != nullptr &&
              eventTimeBlockLive != nullptr && eventTriggeredOnly != nullptr &&
              registerEventWithModifiers != nullptr && setMtthTriggerAnswer != nullptr &&
              mtthTriggerCalls != nullptr,
          "the MTTH event seams are exported by the harness build");
    if (registerEventWithTime == nullptr || rebuildEventIndex == nullptr ||
        eventIndexDirty == nullptr || eventTimeDays == nullptr ||
        eventTimeBlockLive == nullptr || eventTriggeredOnly == nullptr ||
        registerEventWithModifiers == nullptr || setMtthTriggerAnswer == nullptr ||
        mtthTriggerCalls == nullptr) {
        return false;
    }

    std::printf("\n[handshake: the script registry, the pump tick, one Configure]\n");

    counterBeforeConfigure = g_testEventCounter;

    Check(pumpHookInstalled() == 1, "Load hooked the per-frame pump and stored its trampoline");
    Check(PluginLogged("content registration deferred"),
          "the deferral is logged as deferred");
    Check(!PluginLogged("[2] content registration"),
          "a deferral is not an error: no level-2 line at Load");

    char badUtf8[MAX_PATH * 4];
    WideCharToMultiByte(CP_UTF8, 0, goodNet, -1, goodUtf8, sizeof(goodUtf8), nullptr, nullptr);
    WideCharToMultiByte(CP_UTF8, 0, badNet, -1, badUtf8, sizeof(badUtf8), nullptr, nullptr);
    std::snprintf(this->badUtf8, sizeof(this->badUtf8), "%s", badUtf8);

    std::string list(goodUtf8);
    list.push_back('\0');
    list.append(badUtf8);
    list.push_back('\0');
    list.push_back('\0');
    setFolderList(list.data(), static_cast<int>(list.size()));

    g_pluginLog.clear();
    setRegistryProbe(-1);
    resetRegistration();
    int waitingState = -1;
    for (int tick = 0; tick < 10; ++tick) waitingState = tickOnce();
    Check(waitingState == 0, "a signal that never becomes ready leaves the handshake waiting");
    Check(keyCount() == 0, "no Configure ran while the signal never held");
    Check(!PluginLogged("[2]"), "a session that never reaches the registry logs no error");

    ResetTraitStandIn();
    SeedTraitStandIn("brave", 1);
    auto setContentRva = reinterpret_cast<void (*)(std::uint32_t, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRva"));
    Check(setContentRva != nullptr, "the content rva seam is exported for the trait window");
    if (setContentRva != nullptr) setContentRva(0x1667540u, TraitStandInSlot());
    InstallManagedHostScoreValueStandIns();

    g_pluginLog.clear();
    setRegistryProbe(3);
    resetRegistration();
    Check(tickOnce() == 0 && tickOnce() == 0 && tickOnce() == 0,
          "the first three ticks find the registry not ready and stay waiting");
    Check(keyCount() == 0, "nothing is configured while the signal is not ready");
    Check(tickOnce() == 2, "the first ready tick registers and moves to done");
    Check(PluginLogged("content registration ran on game tick 4"),
          "the one line names the tick it ran on");
    Check(PluginLogged("ms after load"), "the line carries the elapsed time");
    int ranLines = 0;
    for (const std::string& line : g_pluginLog) {
        if (line.find("content registration ran") != std::string::npos) ++ranLines;
    }
    Check(ranLines == 1, "exactly one Configure, logged once");
    Check(tickOnce() == 2, "a later tick does nothing");
    ranLines = 0;
    for (const std::string& line : g_pluginLog) {
        if (line.find("content registration ran") != std::string::npos) ++ranLines;
    }
    Check(ranLines == 1, "still exactly one line after later ticks");

    for (const std::string& line : g_pluginLog)
        if (line.find("event") != std::string::npos) std::printf("  ...   %s\n", line.c_str());
    Check(PluginLogged("event 'good.1' (mod 'boredom') opens a window and needs a description "
                       "key - refused"),
          "a duplicate event that is malformed on its own is refused by its own rule");
    Check(eventWired != nullptr && eventCount != nullptr && eventName != nullptr &&
              eventSource != nullptr && eventId != nullptr && eventObject != nullptr &&
              eventTitleEntry != nullptr && eventDescEntry != nullptr &&
              eventOptionCount != nullptr && eventOptionAt != nullptr &&
              eventOptionEffect != nullptr && eventOptionText != nullptr &&
              eventTriggerBlock != nullptr && eventOptionTrigger != nullptr &&
              eventHideWindow != nullptr &&
              eventResolves != nullptr && eventIdBase != nullptr && eventExhaust != nullptr &&
              registerEvent != nullptr && fireEvent != nullptr && fireEventFrom != nullptr && eventShutdown != nullptr &&
              registerEventWithSlots != nullptr && setPreTriggerClass != nullptr &&
              eventCounterValue != nullptr && takeEventBlock != nullptr &&
              eventNamespace != nullptr && registerEventAt != nullptr &&
              setEventCopyOver != nullptr &&
              fireEventDelayed != nullptr && scheduledFireCount != nullptr &&
              scheduledFireDays != nullptr && scheduledFireRandom != nullptr &&
              scheduledFireDelay != nullptr &&
              registerEventWithTargetRead != nullptr && immediateTargetCharacter != nullptr &&
              immediateTargetKind != nullptr && registerEventNoOptions != nullptr &&
              registerEventAtNoOptions != nullptr &&
              scopeCarryCount != nullptr && saveEventTarget != nullptr &&
              fireEventForPlayer != nullptr && fireEventForCharacter != nullptr &&
              fireEventWithController != nullptr &&
              registerEventAtWithImmediate != nullptr &&
              sessionFireContexts != nullptr,
          "the event seams are exported by the harness build");
    if (eventWired == nullptr || eventCount == nullptr || eventName == nullptr ||
        eventSource == nullptr || eventId == nullptr || eventObject == nullptr ||
        eventTitleEntry == nullptr || eventDescEntry == nullptr || eventOptionCount == nullptr ||
        eventOptionAt == nullptr || eventOptionEffect == nullptr || eventOptionText == nullptr ||
        eventTriggerBlock == nullptr || eventOptionTrigger == nullptr ||
        eventHideWindow == nullptr ||
        eventResolves == nullptr || eventIdBase == nullptr || eventExhaust == nullptr ||
        registerEvent == nullptr || fireEvent == nullptr || fireEventFrom == nullptr || eventShutdown == nullptr ||
        registerEventWithSlots == nullptr || setPreTriggerClass == nullptr ||
        eventCounterValue == nullptr || takeEventBlock == nullptr ||
        eventNamespace == nullptr || registerEventAt == nullptr ||
        setEventCopyOver == nullptr ||
        fireEventDelayed == nullptr || scheduledFireCount == nullptr ||
        scheduledFireDays == nullptr || scheduledFireRandom == nullptr ||
        scheduledFireDelay == nullptr || registerEventWithTargetRead == nullptr ||
        immediateTargetCharacter == nullptr || immediateTargetKind == nullptr ||
        registerEventNoOptions == nullptr || registerEventAtNoOptions == nullptr ||
        scopeCarryCount == nullptr ||
        saveEventTarget == nullptr || fireEventForPlayer == nullptr ||
        fireEventForCharacter == nullptr || fireEventWithController == nullptr ||
        registerEventAtWithImmediate == nullptr || sessionFireContexts == nullptr) {
        return false;
    }
    for (const std::string& line : g_pluginLog) std::printf("  ...   %s\n", line.c_str());
    {
        auto managedHostState = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_ManagedHostState"));
        Check(managedHostState != nullptr && managedHostState() == 1,
              "the managed host is bound (it started on the first pump tick, before the handshake)");
    }
    Check(PluginLogged("content registration ran on game tick 4"),
          "the content registration line is still logged on the ready tick");

    {
        auto* fields = reinterpret_cast<void***>(g_decisionManager + 0x20);
        void** savedBegin = fields[0];
        void** savedEnd = fields[1];
        void** savedCap = fields[2];
        fields[0] = nullptr;
        fields[1] = nullptr;
        fields[2] = nullptr;
        const std::vector<std::string> savedLog = g_pluginLog;
        g_pluginLog.clear();
        Check(registerDecision("boredom", "empty_manager_decision") == 0,
              "a decision registered into an empty manager vector is refused");
        Check(PluginLogged("decision manager's listing vector is empty"),
              "the refusal names the empty listing vector");
        g_pluginLog = savedLog;
        fields[0] = savedBegin;
        fields[1] = savedEnd;
        fields[2] = savedCap;
    }

    for (const std::string& line : g_pluginLog)
        if (line.find("event") != std::string::npos) std::printf("  ...   %s\n", line.c_str());
    Check(PluginLogged("event 'good.1' (mod 'boredom') opens a window and needs a description "
                       "key - refused"),
          "the second good.1 is refused by its own missing description at apply");
    Check(PluginLogged("registered event 'good.1' (mod 'boredom') at good.1: id 1000001"),
          "the first event is named good.1 and filed at base + ordinal 1");
    Check(eventCounterValue() == 1100000,
          "Configure advanced the namespace counter by exactly one namespace block");
    Check(PluginLogged("event id range for namespace 'good' (mod 'boredom'): base 1000000"),
          "the range's base is the namespace counter's value, in the engine's numbering");
    Check(PluginLogged("base 1000000, 100000 ids from the namespace counter, which is now 1100000"),
          "the block line names the step the counter actually took (one namespace block)");
    Check(keyCount() == 19,
          "ten trigger keys and nine effect keys were registered through the table");
    Check(keyText(0) != nullptr && std::strcmp(keyText(0), "boredom_good_is_bored") == 0,
          "the trigger key is <mod id>_<name>: the folder prefixes the registered name");
    Check(keyText(1) != nullptr && std::strcmp(keyText(1), "boredom_good_bore") == 0,
          "the same name rule holds for the effect key");
    Check(keyText(2) != nullptr && std::strcmp(keyText(2), "boredom_good_throws") == 0,
          "the throwing trigger follows the same key rule");
    Check(wouldServe("boredom_good_is_bored") == 1,
          "the trigger detour would serve the configured trigger key");
    Check(wouldServe("boredom_good_bore") == 0,
          "an effect key is not a trigger key: the trigger detour refuses it");
    Check(wouldServeEffect("boredom_good_bore") == 1,
          "the effect detour would serve the configured effect key");
    Check(wouldServeEffect("boredom_good_is_bored") == 0,
          "a trigger key is not an effect key: the effect detour refuses it");
    Check(PluginLogged("configuring mod folder 'boredom'"),
          "the mod id comes from the folder, as the deploy rule requires");
    Check(PluginLogged("registered trigger 'boredom_good_is_bored'"),
          "the trigger registration is logged with its composed key");
    Check(PluginLogged("registered effect 'boredom_good_bore'"),
          "the effect registration is logged with its composed key");
    Check(wouldServe("rejected_bad_half_wired") == 0,
          "the rejected mod's trigger key is not served");
    Check(wouldServeEffect("rejected_bad_leak") == 0,
          "the rejected mod's effect key is not served either");
    Check(PluginLogged("registration(s) dropped"), "the rollback is logged");
    Check(PluginLogged("content record(s) dropped"),
          "the rejected mod's recorded content is dropped too");

    {
        auto hasScoreValue = reinterpret_cast<int (*)(const char*)>(
            GetProcAddress(module, "Ck2NetTest_HasScoreValue"));
        Check(hasScoreValue != nullptr,
              "the score-value probe seam is exported for the rejected mod check");
        Check(PluginLogged("good: configure begin") && PluginLogged("good: configure end"),
              "the good mod logged its Configure begin and end lines");
        {
            auto contentLookup = reinterpret_cast<int (*)(const char*, const char*, int*)>(
                GetProcAddress(module, "Ck2NetTest_ContentLookup"));
            int phaseId = -1;
            int phaseStatus = contentLookup != nullptr
                                  ? contentLookup("trait", "good_phase_trait", &phaseId)
                                  : -1;
            const std::string phaseDetail =
                "the trait declared in Configure applied at the content window with ordinal 2 (status " +
                std::to_string(phaseStatus) + ", id " + std::to_string(phaseId) + ")";
            Check(phaseStatus == 1 && phaseId == 2, phaseDetail.c_str());
            FakeStatement statement{};
            SetStatement(statement, "boredom_good_phase_trait_applied", kEqualsKind, kYesKind,
                         "yes");
            alignas(16) unsigned char meRecord[0x200] = {};
            if (setScopeContext != nullptr) setScopeContext(g_scopeLive);
            void* clause = detour(statement.bytes, 1, nullptr, nullptr);
            int answer = 0;
            if (clause != nullptr) {
                *reinterpret_cast<void**>(statement.bytes + 0x48) =
                    static_cast<void*>(meRecord);
                auto evaluate = reinterpret_cast<unsigned char (*)(void*, void*)>(
                    (*static_cast<void***>(clause))[6]);
                answer = evaluate(clause, statement.bytes);
                auto destroy = reinterpret_cast<void* (*)(void*, int)>(
                    (*static_cast<void***>(clause))[0]);
                destroy(clause, 1);
            }
            if (setScopeContext != nullptr) setScopeContext(nullptr);
            Check(clause != nullptr && answer == 1,
                  "a body registered in Configure sees the trait declared in the same Configure "
                  "after the content window (ordinal 2)");
        }
        Check(PluginLogged("good: phase trait in Configure invalid id -1"),
              "the trait declared in Configure does not resolve while Configure runs");
        Check(PluginLogged("registered event 'good.20' (mod 'boredom') at good.20: id 1000020"),
              "the same-Configure event good.20 was recorded at apply");
        Check(PluginLogged("registered action listener: mod=boredom action=on_birth") &&
                  PluginLogged("action 'on_birth' fires event 'good.20' from its own list"),
              "OnAction and AddActionEvent queued after the event resolved its name at apply");
        auto logIndex = [](const char* needle) -> int {
            for (std::size_t index = 0; index < g_pluginLog.size(); ++index) {
                if (g_pluginLog[index].find(needle) != std::string::npos)
                    return static_cast<int>(index);
            }
            return -1;
        };
        const int endIndex = logIndex("good: configure end");
        Check(endIndex >= 0 &&
                  endIndex < logIndex("registered trigger 'boredom_good_is_bored'") &&
                  endIndex < logIndex("registered effect 'boredom_good_bore'") &&
                  endIndex < logIndex("registered decision 'good_tax'") &&
                  endIndex < logIndex("registered event 'good.1'") &&
                  endIndex < logIndex("registered event 'good.20'") &&
                  endIndex < logIndex("event id range for namespace 'good'") &&
                  endIndex < logIndex("registered action listener: mod=boredom action=on_birth") &&
                  endIndex < logIndex("action 'on_birth' fires event 'good.20'"),
              "every deferred registration and refusal is logged after Configure returns");
        Check(PluginLogged("bad: sees good score yes"),
              "the later bad mod sees the good mod's applied score value during Configure");
        Check(PluginLogged("mod 'bad': decision 'good_tax' is already defined by mod 'good' - refused"),
              "a later mod's duplicate decision is refused at record against the applied map");
        Check(PluginLogged("mod 'bad': event namespace 'good' is already declared by mod 'good' - refused"),
              "a later mod's namespace conflict is refused at record against the applied claim");
        Check(PluginLogged("bad: pending score yes"),
              "the bad mod's own queued mode-5 score value answers HasScoreValue while pending");
        Check(decisionCount() == 1 && !PluginLogged("registered decision 'bad_decision'"),
              "the rejected mod's decision never appears in the decision table");
        Check(eventCount() == 2 && eventName(1) != nullptr &&
                  std::strcmp(eventName(1), "good.20") == 0 &&
                  !PluginLogged("registered event 'bad_namespace.1'"),
              "the rejected mod's event never appears in the event table");
        Check(eventCounterValue() == 1100000 && !PluginLogged("event namespace 'bad_namespace'"),
              "the rejected mod's namespace never took a range");
        int gainedEvents = 0;
        for (const std::string& line : g_pluginLog) {
            if (line.find("action 'on_birth' gained an event") != std::string::npos)
                ++gainedEvents;
        }
        Check(!PluginLogged("registered action listener: mod=rejected") &&
                  !PluginLogged("action 'on_birth' fires event 'bad_namespace.1'") &&
                  gainedEvents == 1,
              "the rejected mod appended no on_action listener and no action event");
        Check(!PluginLogged("override registered: trigger 'is_landed'"),
              "the rejected mod's trigger override was not registered");
        Check(hasScoreValue != nullptr && hasScoreValue("bad_score") == 0,
              "the rejected mod's score value name is absent from the engine map");
        Check(hasScoreValue != nullptr && hasScoreValue("good_score") == 1,
              "the good mod's score value define applied to the engine map");
    }

    {
        auto pendingContentCount = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_PendingContentCount"));
        auto pendingContentName = reinterpret_cast<const char* (*)(int)>(
            GetProcAddress(module, "Ck2NetTest_PendingContentName"));
        auto pendingClauseCount = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_PendingDefinitionClauseCount"));
        auto pendingWeightedCount = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_PendingContentWeightedBlockCount"));
        Check(pendingContentCount != nullptr && pendingContentName != nullptr &&
                  pendingClauseCount != nullptr && pendingWeightedCount != nullptr,
              "the pending content queues are exported");
        if (pendingContentCount != nullptr && pendingContentName != nullptr &&
            pendingClauseCount != nullptr && pendingWeightedCount != nullptr) {
            const int pendingCount = pendingContentCount();
            const char* pendingFirst = pendingContentName(0);
            const char* pendingSecond = pendingContentName(1);
            const char* pendingThird = pendingContentName(2);
            const int clauseCount = pendingClauseCount();
            const int weightedCount = pendingWeightedCount();
            const std::string pendingDetail =
                std::string("the rejected mod's religion_feature declarations, clause and weighted block ") +
                "were dropped; only the good mod's own declarations stay queued - the two custom " +
                "modifier definitions and the phase trait, in Configure order (content " +
                std::to_string(pendingCount) + " '" +
                (pendingFirst != nullptr ? pendingFirst : "<null>") + "', '" +
                (pendingSecond != nullptr ? pendingSecond : "<null>") + "', '" +
                (pendingThird != nullptr ? pendingThird : "<null>") + "', clauses " +
                std::to_string(clauseCount) + ", weighted " + std::to_string(weightedCount) +
                ")";
            Check(pendingCount == 3 && pendingFirst != nullptr && pendingSecond != nullptr &&
                      pendingThird != nullptr &&
                      std::strcmp(pendingFirst, "good_custom_martial") == 0 &&
                      std::strcmp(pendingSecond, "good_custom_bare") == 0 &&
                      std::strcmp(pendingThird, "good_phase_trait") == 0 &&
                      clauseCount == 0 && weightedCount == 0 &&
                      PluginLogged("4 content record(s) dropped"),
                  pendingDetail.c_str());
            Check(PluginLogged("clause install recorded: mod 'bad'") &&
                      PluginLogged("weighted block recorded: mod 'bad'"),
                  "the rejected mod recorded a clause and a weighted block before it threw");
        }
    }

    {
        // A second rejection with a shipped religion feature seeded: the rejected mod's
        // content, clause and weighted block must leave the object untouched when the content
        // window runs.
        auto resetContentApplied = reinterpret_cast<void (*)()>(
            GetProcAddress(module, "Ck2NetTest_ResetContentApplied"));
        auto applyPendingWeighted = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_ApplyPendingContentWeightedBlocks"));
        Check(resetContentApplied != nullptr && applyPendingWeighted != nullptr &&
                  clearPending != nullptr && setContentRegistry != nullptr &&
                  applyContent != nullptr,
              "the content apply seams are exported for the rejected-mod check");
        if (resetContentApplied != nullptr && applyPendingWeighted != nullptr &&
            clearPending != nullptr && setContentRegistry != nullptr &&
            applyContent != nullptr) {
            const std::vector<std::string> savedLog = g_pluginLog;
            clearPending();
            resetContentApplied();
            ResetReligionFeatureStandIn();
            setContentRegistry(ReligionFeatureDbSlot());
            void* group = SeedReligionFeatureGroupStandIn("religion_nature");
            void* child = SeedReligionFeatureChildStandIn(group, "religion_peaceful");

            g_pluginLog.clear();
            char badList[MAX_PATH * 4 + 2] = {};
            const std::size_t badLength = std::strlen(this->badUtf8);
            std::memcpy(badList, this->badUtf8, badLength);
            badList[badLength] = '\0';
            badList[badLength + 1] = '\0';
            const int configured = configureList(badList, static_cast<int>(badLength) + 2);
            Check(configured == 0 && PluginLogged("mod folder rejected"),
                  "the bad folder is rejected again with the content target seeded");
            Check(PluginLogged("clause install recorded: mod 'bad'") &&
                      PluginLogged("weighted block recorded: mod 'bad'") &&
                      PluginLogged("content record(s) dropped"),
                  "the rejected Configure recorded content, clause and weighted block, then dropped them");

            applyContent();
            applyPendingWeighted();
            std::uint32_t flag = 0;
            std::size_t pictureSize = 0;
            if (child != nullptr) {
                std::memcpy(&flag, static_cast<unsigned char*>(child) + 0x1e0, sizeof(flag));
                std::memcpy(&pictureSize, static_cast<unsigned char*>(child) + 0x18 + 0x10,
                            sizeof(pictureSize));
            }
            Check(group != nullptr && child != nullptr &&
                      ReligionFeatureGroupChildCount(group) == 1 &&
                      pictureSize == 0 && flag == 1 &&
                      ClauseChildren(static_cast<unsigned char*>(child) + 0x38) == 0,
                  "the rejected mod's content, clause and weighted block left the shipped "
                  "religion feature untouched");
            setContentRegistry(nullptr);
            ResetReligionFeatureStandIn();
            g_pluginLog = savedLog;
        }
    }

    if (setContentRva != nullptr) setContentRva(0, nullptr);
    auto gameWorkExecutorInstalled = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_GameWorkExecutorInstalled"));
    auto queueGameWork = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_QueueGameWork"));
    auto gameWorkDrained = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_GameWorkDrained"));
    Check(gameWorkExecutorInstalled != nullptr && queueGameWork != nullptr &&
              gameWorkDrained != nullptr,
          "the game-thread dispatch seams are exported after the managed host binds");
    if (gameWorkExecutorInstalled != nullptr && queueGameWork != nullptr &&
        gameWorkDrained != nullptr) {
        Check(gameWorkExecutorInstalled() == 1,
              "the managed host installed its game-thread executor through ABI 72");
        const int drainedBefore = gameWorkDrained();
        Check(queueGameWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(0xBEEF))) == 1,
              "the real queue accepts a token after registration is done");
        Check(tickOnce() == 2, "a tick after registration is done still drains the queue");
        Check(gameWorkDrained() == drainedBefore + 1,
              "the pump tick called the managed executor thunk through the ABI");
    }
    return true;
}

}  // namespace ck2net_test
