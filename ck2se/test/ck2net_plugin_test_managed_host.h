// The managed host harness: one struct holds the seam pointers and the two values
// the handshake leaves behind, so the areas below can be separate files.
#pragma once

#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

struct ManagedHost {
    bool Load(HMODULE module, const wchar_t* goodNet, const wchar_t* badNet);
    bool DecisionAndEvent();
    void TargetedDecisions();
    void EffectPath();
    void ConsolePath();
    void Teardown();

    // the counter the handshake reads before it configures
    int counterBeforeConfigure = 0;
    // the mod folder the handshake converts once and the guarded hop reuses
    char goodUtf8[MAX_PATH * 4] = {};
    char badUtf8[MAX_PATH * 4] = {};

    int (*configureList)(const char*, int);
    void (*setFolderList)(const char*, int);
    void (*setRegistryProbe)(int);
    void (*resetRegistration)();
    int (*tickOnce)();
    int (*registrationState)();
    int (*pumpHookInstalled)();
    int (*keyCount)();
    const char* (*keyText)(int);
    int (*wouldServe)(const char*);
    int (*registerTrigger)(const char*, const char*, int);
    int (*registerEffect)(const char*, const char*, int, int);
    int (*wouldServeEffect)(const char*);
    int (*textClauseWired)();
    void* (*makeTextClause)(const char*, int);
    void (*freeTextClause)(void*);
    int (*evaluateTextClause)(void*, void*, int);
    int (*textCounter)(int, int);
    void (*resetTextCounters)();
    void* (*makeEngineTextClause)(const char*, int);
    void (*adoptUnknownClause)(int, void*);
    int (*textClauseAdopted)(void*, int);
    int (*effectBodyCalls)();
    int (*effectValue)();
    const char* (*effectText)();
    void* (*effectPointer)();
    int (*triggerCalls)();
    int (*triggerValue)();
    const char* (*triggerText)();
    void* (*triggerPointer)();
    int (*stubAge)();
    int (*stubIsValid)();
    int (*stubRoot)();
    void (*setScopeContext)(void*);
    void* (*detour)(void*, char, void*, void*);
    void (*effectDetour)(void*, void*, int);
    int (*invoke)(int, void*, const char*, int);
    int (*decisionCount)();
    const char* (*decisionName)(int);
    void* (*decisionAt)(int);
    void* (*decisionPotential)(int);
    void* (*decisionAllow)(int);
    void* (*decisionEffect)(int);
    int (*decisionAllowPasses)(int, void*);
    int (*decisionRunEffect)(int, void*);
    int (*setEffectTooltip)(const char*, const char*, int, int,
                                                     const char*);
    int (*setDecisionConditionTooltip)(const char*, const char*, const char*);
    int (*setDecisionConditionTooltipWithExtra)(const char*, const char*, const char*);
    int (*setEffectTooltipWithExtra)(const char*, const char*, int,
                                                              const char*);
    int (*setEffectStatements)(const char*, const char*, int, const void*, int);
    int (*clauseLive)();
    int (*clauseAllocations)();
    int (*clauseFrees)();
    int (*decisionShutdown)();
    int (*eventWired)();
    int (*eventCount)();
    const char* (*eventName)(int);
    const char* (*eventSource)(int);
    int (*eventId)(int);
    void* (*eventObject)(int);
    void* (*eventTitleEntry)(int);
    void* (*eventDescEntry)(int);
    int (*eventOptionCount)(int);
    void* (*eventOptionAt)(int, int);
    void* (*eventOptionEffect)(int, int);
    const void* (*eventOptionText)(int, int);
    void* (*eventTriggerBlock)(int);
    void* (*eventOptionTrigger)(int, int);
    int (*eventHideWindow)(int);
    int (*eventResolves)(int);
    int (*eventIdBase)(const char*);
    int (*eventCounterValue)();
    int (*takeEventBlock)(const char*);
    int (*eventExhaust)(const char*);
    int (*registerEvent)(const char*, const char*, const char*,
                                                  const char*, const char*);
    int (*eventNamespace)(const char*, const char*);
    int (*registerEventAt)(const char*, const char*, int, const char*,
                                                    const char*, const char*, const char*);
    void (*setEventCopyOver)(void*);
    int (*plantScriptEvent)(const char*, int, int);
    int (*setEventKind)(const char*, const char*, int);
    int (*setEventTriggeredOnly)(const char*, const char*, int);
    int (*setEventVisuals)(const char*, const char*, const char*, const char*);
    int (*setDecisionIcon)(const char*, const char*, const char*);
    int (*setDecisionFields)(const char*, const char*, const char*, const char*, const char*);
    int (*setDecisionHighPriority)(const char*, const char*, int);
    int (*fireEvent)(const char*, void*);
    unsigned char (*fireEventForPlayer)(const char*, int*, int*);
    unsigned char (*fireEventForCharacter)(const char*, int, int*, int*);
    unsigned char (*fireEventWithController)(const char*, int, int, int*, int*);
    unsigned char (*consoleCommand)(const char*, char*, int, int*);
    int (*registerEventAtWithImmediate)(const char*, const char*, int, const char*, const char*,
                                        const char*, const char*);
    int (*sessionFireContexts)();
    int (*fireEventFrom)(const char*, void*, void*);
    int (*fireEventDelayed)(const char*, void*, int, int);
    int (*scheduledFireCount)();
    int (*scheduledFireDays)(int);
    int (*scheduledFireRandom)(int);
    int (*scheduledFireDelay)(int);
    int (*registerEventWithSlots)(const char*, const char*, const char*,
                                                           const char*, const char*, int, int,
                                                           int);
    int (*registerEventWithTime)(const char*, const char*, const char*,
                                                          const char*, const char*, int, int);
    int (*registerEventWithImmediate)(const char*, const char*, const char*, const char*, const char*,
                                 int);
    int (*registerEventNoOptions)(const char*, const char*, const char*, const char*, int);
    int (*registerEventAtNoOptions)(const char*, const char*, int, const char*, const char*,
                                    const char*, int);
    int (*immediateCalls)();
    void* (*immediateScope)();
    int (*registerEventWithTargetRead)(const char*, const char*, const char*, const char*,
                                       const char*, const char*);
    void* (*immediateTargetCharacter)();
    int (*immediateTargetKind)();
    int (*scopeCarryCount)();
    unsigned char (*saveEventTarget)(void*, const char*, int);
    int (*registerBuilding)(const char*, const char*, int,
                                                      const ck2net::content::DeclaredField*, int,
                                                      void*, void*, void*, void*);
    int (*applyContent)();
    int (*setContentKinds)(const ck2net::Ck2NetKindDesc* const*, int);
    int (*declareContent)(const char*, const char*, const char*, int, int,
                                                    const ck2net::content::DeclaredField*, int);
    void* (*buildingObject)(const char*);
    int (*buildingClauseCount)(void*, int);
    void* (*buildingClauseAt)(void*, int, int);
    void* (*buildingClauseClass)(void*, int);
    int (*buildingShutdown)();
    int (*setDefinitionClause)(const char*, const char*, const char*, const char*, int, void*,
                               void*);
    int (*applyPendingClauses)();
    void (*clearPending)();
    void* (*contextLink)(int, void*);
    void (*setContentRegistry)(void*);
    int (*scopeLinkEntry)(void*, const char*, void**, int*);
    int (*provinceTechEntry)(int, const char*);
    int (*rebuildEventIndex)();
    int (*eventIndexDirty)();
    int (*clearEventIndexDirty)();
    int (*eventTimeDays)(int);
    int (*eventTimeBlockLive)(int);
    int (*eventTriggeredOnly)(int);
    int (*registerEventWithModifiers)(const char*, const char*,
                                                               const char*, const char*,
                                                               const char*, int, int, int, int);
    void (*setMtthTriggerAnswer)(int);
    int (*mtthTriggerCalls)();
    void (*setPreTriggerClass)(void*, void*);
    int (*eventShutdown)();
    int (*registerDecision)(const char*, const char*);
    int (*registerDecisionExtra)(const char*, const char*, int, int);
    int (*registerDecisionScoped)(const char*, const char*, int, const char*, int, int);
    int (*scopeIdCalls)();
    int (*scopeId)();
    void (*seedRandom)(unsigned long long);
    int (*randomValue)(int, int);
    unsigned long long (*randomState)();
};

}  // namespace ck2net_test
