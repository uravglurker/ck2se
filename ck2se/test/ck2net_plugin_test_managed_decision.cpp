// what the managed side builds: a decision, tooltips, the stack, an event.
#include "ck2net_plugin_test_managed_host.h"

namespace ck2net_test {

namespace {
int g_statementOrder = 0;
int g_statementFirst = -1;
int g_statementLast = -1;

void __cdecl StatementBodyA(void*, void*, void*) {
    ++g_statementOrder;
    g_statementFirst = g_statementOrder;
}

void __cdecl StatementBodyB(void*, void*, void*) {
    ++g_statementOrder;
    g_statementLast = g_statementOrder;
}

void __cdecl StatementBodyOnly(void*, void*, void*) { ++g_statementOrder; }

void* StatementChildAt(void* owner, int index) {
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(owner) + 0x10);
    return begin != nullptr ? begin[index] : nullptr;
}
}  // namespace

bool ManagedHost::DecisionAndEvent() {
    std::printf("\n[decision: one built from C#, both containers, slots, teardown]\n");

    Check(decisionCount() == 1, "one decision was built and registered");
    Check(decisionName(0) != nullptr && std::strcmp(decisionName(0), "good_tax") == 0,
          "the decision carries the name C# gave it");
    void* decision = decisionAt(0);
    Check(decision != nullptr, "the decision object is tracked");
    Check(PluginLogged("registered decision 'good_tax' (mod 'boredom')"),
          "the registration is logged with the object and clauses");
    Check(PluginLogged("mod 'good': decision 'good_tax' is already defined by mod 'good'"),
          "a reused name is refused and logged with the mod id");
    Check(decision != nullptr && static_cast<unsigned char*>(decision)[0x91d] == 1 &&
              static_cast<unsigned char*>(decision)[0x91e] == 1,
          "the managed IsHighPrio true reached decision+0x91d and its +0x91e mirror");
    Check(PluginLogged("decision 'good_tax' (mod 'boredom'): is_high_prio on"),
          "the is_high_prio write is logged on registration");
    Check(g_decisionCtors == 1, "the duplicate name built no second object");

    Check(g_decisionMapCount == 1 && g_decisionMapItems[0] == decision,
          "the decision landed in the manager's by-name map");
    Check(DecisionMapFind("good_tax") == decision,
          "the by-name map resolves the decision by its name");
    Check(DecisionVectorCount() == 2 && DecisionVectorAt(1) == decision,
          "the decision landed in the manager's listing vector after index 0's sentinel");

    FillLiveCharacter();
    unsigned char decisionContext[0x108] = {};
    *reinterpret_cast<void**>(decisionContext) = g_scopeVtable;
    void* decisionCharacter = g_character;
    std::memcpy(decisionContext + 0x48, &decisionCharacter, sizeof(decisionCharacter));

    void* potential = decisionPotential(0);
    Check(potential != nullptr, "the potential slot holds a clause");
    Check(potential != nullptr &&
              *static_cast<void**>(potential) != reinterpret_cast<void*>(g_triggerVtable),
          "the potential clause is Ck2NetClause's object, not the engine's");
    unsigned char potentialResult = 0;
    if (potential != nullptr) {
        auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*static_cast<void***>(potential))[6]);
        g_pluginLog.clear();
        potentialResult = slot(potential, decisionContext);
    }
    Check(potentialResult == 1, "the potential managed body answered through slot 6");
    Check(PluginLogged("Do(\"decision_potential\"): parsed no effect"),
          "the potential body ran with the character handle and its Do refused one line");

    void* allow = decisionAllow(0);
    Check(allow != nullptr, "the allow slot holds a clause");
    Check(allow != nullptr &&
              *static_cast<void**>(allow) != reinterpret_cast<void*>(g_triggerVtable),
          "the allow clause is Ck2NetClause's object");
    Check(DecisionBlockChildren(decision, 0x428) == 1,
          "the embedded allow block owns our clause");
    g_pluginLog.clear();
    Check(decisionAllowPasses(0, decisionContext) == 1,
          "the allow block's slot 6 evaluated its child and answered true");
    Check(g_variableSought == "decision_allow" && g_variableStore ==
              static_cast<unsigned char*>(g_record) + ck2net::kRecordVariableStoreOffset,
          "the allow body ran with the character handle and reached the store at record+0x28");

    void* effect = decisionEffect(0);
    Check(effect != nullptr, "the effect slot holds a clause");
    Check(effect != nullptr &&
              *static_cast<void**>(effect) != reinterpret_cast<void*>(g_effectVtable),
          "the effect clause is Ck2NetClause's object");
    Check(DecisionBlockChildren(decision, 0x4E8) == 1,
          "the embedded effect block owns our clause");
    g_pluginLog.clear();
    const int flagSetsBeforeEffect = g_flagSetCalls;
    Check(decisionRunEffect(0, decisionContext) == 1,
          "the click path (slot 12 of the effect block) ran");
    Check(g_flagSetCalls == flagSetsBeforeEffect + 1,
          "the effect body ran and reached the flag store with the character handle");

    auto* decisionBytes = static_cast<unsigned char*>(decision);
    Check(*reinterpret_cast<float*>(decisionBytes + 0x608 + 0x88) == 1.25f,
          "the C# ai_will_do base factor is at +0x88");
    Check(VectorCountAt(decision, 0x608 + 0x10) == 1,
          "the C# ai_will_do block owns one modifier entry");
    Check(VectorCountAt(decision, 0x608 + 0x28 + 0x10) == 1,
          "the C# ai_will_do base trigger owns its clause");
    {
        auto* trigger = decisionBytes + 0x608 + 0x28;
        auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*reinterpret_cast<void***>(trigger))[6]);
        g_variableSought.clear();
        Check(slot(trigger, decisionContext) == 1 &&
                  g_variableSought == "decision_ai_will_do",
              "the engine's ai_will_do base-trigger slot ran the C# body");
    }
    Check(VectorCountAt(decision, 0x488 + 0x10) == 1,
          "the C# revoke_allowed block owns its clause");
    {
        auto* revoke = decisionBytes + 0x488;
        auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*reinterpret_cast<void***>(revoke))[6]);
        g_variableSought.clear();
        Check(slot(revoke, decisionContext) == 0 &&
                  g_variableSought == "decision_revoke_allowed",
              "the engine's revoke_allowed slot ran the C# body");
    }

    std::printf("\n[decision: ai_will_do and revoke_allowed reach the engine blocks]\n");
    if (registerDecisionExtra == nullptr) {
        Check(false, "the RegisterDecisionExtra seam is exported");
    } else {
        Check(registerDecisionExtra("decmod", "extra_decision", 2, 1) == 1,
              "a decision with ai_will_do and revoke_allowed registered");
        void* extra = decisionAt(decisionCount() - 1);
        Check(extra != nullptr, "the extra decision object is tracked");
        if (extra != nullptr) {
            auto* score = static_cast<unsigned char*>(extra) + 0x608;
            Check(*reinterpret_cast<float*>(score + 0x88) == 2.0f,
                  "the ai_will_do base factor is at +0x88 (2.0)");
            Check(VectorCountAt(extra, 0x608 + 0x10) == 1,
                  "the ai_will_do block owns one 0x68 modifier entry");
            auto** entries = *reinterpret_cast<void***>(score + 0x10);
            Check(entries != nullptr &&
                      *reinterpret_cast<int*>(static_cast<unsigned char*>(entries[0]) + 0x60) ==
                          750,
                  "the entry carries its factor at +0x60 (750 = 0.75x)");
            Check(VectorCountAt(extra, 0x608 + 0x28 + 0x10) == 1,
                  "the ai_will_do base trigger owns our clause");
            unsigned char extraContext[0x108] = {};
            auto triggerSlot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
                (*reinterpret_cast<void***>(score + 0x28))[6]);
            setMtthTriggerAnswer(1);
            Check(triggerSlot(score + 0x28, extraContext) == 1,
                  "the base-trigger slot 6 the engine reads ran the C# body and answered true");
            setMtthTriggerAnswer(0);
            Check(triggerSlot(score + 0x28, extraContext) == 0,
                  "the same body answered false when the switch is off");
            Check(VectorCountAt(extra, 0x488 + 0x10) == 1,
                  "the revoke_allowed block owns our clause");
            auto revokeSlot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
                (*reinterpret_cast<void***>(static_cast<unsigned char*>(extra) + 0x488))[6]);
            setMtthTriggerAnswer(1);
            Check(revokeSlot(static_cast<unsigned char*>(extra) + 0x488, extraContext) == 1,
                  "the revoke_allowed block's slot 6 ran the C# body");
        }
    }

    std::printf("\n[effect tooltip wrappers: custom_tooltip and hidden_tooltip]\n");
    if (setEffectTooltip == nullptr || decisionEffect == nullptr || decisionAt == nullptr ||
        decisionRunEffect == nullptr) {
        Check(false, "the effect tooltip seam is exported");
    } else {
        void* clause = decisionEffect(0);
        Check(clause != nullptr && *static_cast<void**>(clause) != g_effectVtable,
              "the decision's effect clause is Ck2NetClause's object before the wrap");
        Check(setEffectTooltip("boredom", "good_tax", -1, 1, "study_usage") == 1,
              "a custom_tooltip wrapper is built around the registered clause");
        auto** children = *reinterpret_cast<void***>(
            static_cast<unsigned char*>(decisionAt(0)) + 0x4E8 + 0x10);
        void* wrapper = children != nullptr ? children[0] : nullptr;
        Check(wrapper != nullptr && wrapper != clause,
              "the effect block now holds the wrapper, not the clause");
        Check(wrapper != nullptr &&
                  *static_cast<void**>(wrapper) == static_cast<void*>(g_customTooltipVtable),
              "the wrapper is the engine's custom_tooltip class (its own vtable)");
        Check(wrapper != nullptr &&
                  std::strcmp(MsStringText(static_cast<unsigned char*>(wrapper) + 0x60),
                              "study_usage") == 0,
              "the wrapper carries the localisation key at +0x60");
        Check(wrapper != nullptr && VectorCountAt(wrapper, 0x10) == 1,
              "the wrapper owns exactly one child");
        auto** wrapped = wrapper != nullptr
                             ? *reinterpret_cast<void***>(static_cast<unsigned char*>(wrapper) + 0x10)
                             : nullptr;
        Check(wrapped != nullptr && wrapped[0] == clause,
              "the child is the same clause the registration built");
        g_flagSetCalls = 0;
        const int firesBeforeWrapperRuns = g_eventFireCalls;
        Check(decisionRunEffect(0, decisionContext) == 1,
              "the click path of the wrapped block ran");
        Check(g_flagSetCalls == 1, "the wrapped managed body ran exactly once");

        Check(setEffectTooltip("boredom", "good_tax", -1, 2, nullptr) == 1,
              "a hidden_tooltip wrapper is built around the custom one");
        children = *reinterpret_cast<void***>(
            static_cast<unsigned char*>(decisionAt(0)) + 0x4E8 + 0x10);
        void* hidden = children != nullptr ? children[0] : nullptr;
        Check(hidden != nullptr &&
                  *static_cast<void**>(hidden) == static_cast<void*>(g_hiddenTooltipVtable),
              "the block now holds the engine's hidden_tooltip class");
        Check(hidden != nullptr &&
                  *reinterpret_cast<unsigned char*>(static_cast<unsigned char*>(hidden) + 0x60) ==
                      1,
              "the hidden class carries its flag at +0x60");
        auto** inner = hidden != nullptr
                           ? *reinterpret_cast<void***>(static_cast<unsigned char*>(hidden) + 0x10)
                           : nullptr;
        Check(inner != nullptr && inner[0] == wrapper,
              "the hidden wrapper holds the custom wrapper, which holds the clause");
        g_flagSetCalls = 0;
        Check(decisionRunEffect(0, decisionContext) == 1,
              "the nested wrappers' click path ran");
        Check(g_flagSetCalls == 1, "the body still runs once through both wrappers");

        // A decision with no effect is a legal shape: the tooltip line is its whole body.
        void* bare = decisionAt(decisionCount() - 1);
        Check(setEffectTooltip("decmod", "extra_decision", -1, 2, nullptr) == 1,
              "a hidden tooltip on a decision with no effect is built");
        auto** bareChildren =
            *reinterpret_cast<void***>(static_cast<unsigned char*>(bare) + 0x4E8 + 0x10);
        void* bareWrapper = bareChildren != nullptr ? bareChildren[0] : nullptr;
        Check(bareWrapper != nullptr &&
                  *static_cast<void**>(bareWrapper) == static_cast<void*>(g_hiddenTooltipVtable),
              "the empty decision block now holds the engine's hidden_tooltip class");
        Check(decisionEffect(decisionCount() - 1) == bareWrapper,
              "the decision slot names the wrapper the block holds");
        Check(decisionRunEffect(decisionCount() - 1, decisionContext) == 1,
              "the tooltip-only decision's click path runs");

        Check(setEffectTooltip("boredom", "good_tax", -1, 3, nullptr) == 0,
              "an unknown wrapper shape is refused");
        Check(setEffectTooltip("boredom", "no_such_decision", -1, 1, "x") == 0,
              "a wrapper on an unknown definition is refused");
        Check(setEffectTooltip("other_mod", "good_tax", -1, 1, "x") == 0,
              "a wrapper asked for by another mod is refused");

        void* effectBeforeGuard = decisionEffect(0);
        g_pluginLog.clear();
        Check(setEffectTooltipWithExtra != nullptr, "the structural-guard seam is exported");
        if (setEffectTooltipWithExtra != nullptr) {
            Check(setEffectTooltipWithExtra("boredom", "good_tax", 1, "study_usage") == 0,
                  "a block holding more than one clause refuses the wrapper");
            Check(PluginLogged("does not hold exactly the clause registration built"),
                  "the refusal is one line naming the structural guard");
            Check(decisionEffect(0) == effectBeforeGuard,
                  "the definition still points at the clause it had");
            auto** guardChildren = *reinterpret_cast<void***>(
                static_cast<unsigned char*>(decisionAt(0)) + 0x4E8 + 0x10);
            Check(guardChildren != nullptr && guardChildren[0] == effectBeforeGuard,
                  "the block was not swapped: its first child is unchanged");
            Check(VectorCountAt(decisionAt(0), 0x4E8 + 0x10) == 1,
                  "the seam restored the block's single child");
            g_flagSetCalls = 0;
            Check(decisionRunEffect(0, decisionContext) == 1 && g_flagSetCalls == 1,
                  "the unwrapped body still runs through the block");
        }
        g_eventFireCalls = firesBeforeWrapperRuns;
    }

    std::printf("\n[condition tooltip: the allow clause wrapped in the trigger custom_tooltip class]\n");
    const std::vector<std::string> conditionLogBefore = g_pluginLog;
    if (setDecisionConditionTooltip == nullptr || decisionAllow == nullptr ||
        decisionAt == nullptr || decisionAllowPasses == nullptr) {
        Check(false, "the condition tooltip seam is exported");
    } else {
        void* allowClause = decisionAllow(0);
        Check(allowClause != nullptr &&
                  *static_cast<void**>(allowClause) != reinterpret_cast<void*>(g_triggerVtable),
              "the decision's allow clause is Ck2NetClause's object before the wrap");
        g_pluginLog.clear();
        Check(setDecisionConditionTooltip("boredom", "good_tax", "good_tax_allow_line") == 1,
              "a trigger custom_tooltip wrapper is built around the allow clause");
        auto** children = *reinterpret_cast<void***>(
            static_cast<unsigned char*>(decisionAt(0)) + 0x428 + 0x10);
        void* wrapper = children != nullptr ? children[0] : nullptr;
        Check(wrapper != nullptr && wrapper != allowClause,
              "the allow block now holds the wrapper, not the clause");
        Check(wrapper != nullptr &&
                  *static_cast<void**>(wrapper) ==
                      static_cast<void*>(g_triggerCustomTooltipVtable),
              "the wrapper is the engine's trigger custom_tooltip class (its own vtable)");
        Check(wrapper != nullptr &&
                  *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(wrapper) + 0x28) ==
                      0xffffffffu,
              "the wrapper ran the trigger custom_tooltip base ctor with the factory's -1 tag");
        Check(wrapper != nullptr &&
                  std::strcmp(MsStringText(static_cast<unsigned char*>(wrapper) + 0x60),
                              "good_tax_allow_line") == 0,
              "the wrapper carries the localisation key at +0x60");
        Check(wrapper != nullptr && VectorCountAt(wrapper, 0x10) == 1,
              "the wrapper owns exactly one child");
        auto** wrapped = wrapper != nullptr
                             ? *reinterpret_cast<void***>(static_cast<unsigned char*>(wrapper) + 0x10)
                             : nullptr;
        Check(wrapped != nullptr && wrapped[0] == allowClause,
              "the child is the same clause the registration built");
        Check(decisionAllow(0) == wrapper,
              "the decision's allow slot names the wrapper the block holds");
        Check(PluginLogged("wrapped good_tax's allow condition in a trigger custom_tooltip"),
              "the wrap is logged with the decision, the wrapper and the key");
        g_variableSought.clear();
        Check(decisionAllowPasses(0, decisionContext) == 1 &&
                  g_variableSought == "decision_allow",
              "the allow block still evaluates the C# body through the wrapper");

        g_pluginLog.clear();
        Check(setDecisionConditionTooltip("boredom", "good_tax", "") == 0,
              "an empty condition tooltip key is refused");
        Check(PluginLogged("needs a localisation key"),
              "the empty-key refusal is one line naming the key");
        Check(setDecisionConditionTooltip("boredom", "no_such_decision", "x") == 0,
              "a condition tooltip on an unknown decision is refused");
        Check(setDecisionConditionTooltip("other_mod", "good_tax", "x") == 0,
              "a condition tooltip asked for by another mod is refused");
        Check(decisionAllow(0) == wrapper,
              "the refused calls left the decision pointing at the wrapper");

        const int extraIndex = decisionCount() - 1;
        Check(decisionAllow(extraIndex) == nullptr,
              "the extra decision has no allow condition to describe");
        g_pluginLog.clear();
        Check(setDecisionConditionTooltip("decmod", "extra_decision", "x") == 0,
              "a condition tooltip on a decision without an allow condition is refused");
        Check(PluginLogged("has no allow condition to describe"),
              "the no-condition refusal is one line naming why");

        void* beforeGuard = decisionAllow(0);
        g_pluginLog.clear();
        Check(setDecisionConditionTooltipWithExtra != nullptr,
              "the condition tooltip structural-guard seam is exported");
        if (setDecisionConditionTooltipWithExtra != nullptr) {
            Check(setDecisionConditionTooltipWithExtra("boredom", "good_tax",
                                                       "another_line") == 0,
                  "a block holding more than one clause refuses the condition wrapper");
            Check(PluginLogged("does not hold exactly the clause registration built"),
                  "the refusal is one line naming the structural guard");
            Check(decisionAllow(0) == beforeGuard,
                  "the definition still points at the wrapper it had");
            Check(VectorCountAt(decisionAt(0), 0x428 + 0x10) == 1,
                  "the seam restored the block's single child");
            Check(decisionAllowPasses(0, decisionContext) == 1,
                  "the wrapped condition still runs through the block");
        }
    }
    g_pluginLog = conditionLogBefore;

    std::printf("\n[effect statements: nested tooltip wrappers hold their bodies]\n");
    std::vector<std::string> statementLogBefore = g_pluginLog;
    if (setEffectStatements == nullptr || registerDecision == nullptr) {
        Check(false, "the SetEffectStatements seam is exported");
    } else {
        // use_study's source shape: flag body, then custom_tooltip(study_usage) -> hidden_tooltip -> fire.
        Check(registerDecision("decmod", "statement_shape_decision") == 1,
              "a decision with an empty effect block registers");
        const int shapeIndex = decisionCount() - 1;
        TestEffectStatementSpec shapeSpecs[] = {
            {0, 0, reinterpret_cast<void*>(&StatementBodyA), nullptr, nullptr},
            {1, 1, nullptr, nullptr, "study_usage"},
            {2, 1, nullptr, nullptr, nullptr},
            {0, 0, reinterpret_cast<void*>(&StatementBodyB), nullptr, nullptr},
        };
        Check(setEffectStatements("decmod", "statement_shape_decision", -1, shapeSpecs, 4) == 1,
              "a composed effect body builds");
        void* shapeDecision = decisionAt(shapeIndex);
        Check(shapeDecision != nullptr && DecisionBlockChildren(shapeDecision, 0x4E8) == 2,
              "the decision's effect block holds two top-level statements");
        void* flagStatement = shapeDecision != nullptr
                                  ? StatementChildAt(static_cast<unsigned char*>(shapeDecision) +
                                                         0x4E8, 0)
                                  : nullptr;
        void* customWrapper = shapeDecision != nullptr
                                  ? StatementChildAt(static_cast<unsigned char*>(shapeDecision) +
                                                         0x4E8, 1)
                                  : nullptr;
        Check(flagStatement != nullptr &&
                  *static_cast<void**>(flagStatement) != static_cast<void*>(g_effectVtable),
              "the first statement is the managed clause (the flag)");
        Check(customWrapper != nullptr &&
                  *static_cast<void**>(customWrapper) == static_cast<void*>(g_customTooltipVtable),
              "the second statement is the engine's custom_tooltip class");
        Check(customWrapper != nullptr &&
                  std::strcmp(MsStringText(static_cast<unsigned char*>(customWrapper) + 0x60),
                              "study_usage") == 0,
              "the custom_tooltip carries its localisation key at +0x60");
        Check(customWrapper != nullptr && VectorCountAt(customWrapper, 0x10) == 1,
              "the custom_tooltip holds exactly its one hidden child");
        void* hiddenWrapper = customWrapper != nullptr ? StatementChildAt(customWrapper, 0) : nullptr;
        Check(hiddenWrapper != nullptr &&
                  *static_cast<void**>(hiddenWrapper) == static_cast<void*>(g_hiddenTooltipVtable),
              "the custom_tooltip's child is the engine's hidden_tooltip class");
        Check(hiddenWrapper != nullptr && VectorCountAt(hiddenWrapper, 0x10) == 1,
              "the hidden_tooltip holds exactly its one body child");
        void* fireStatement = hiddenWrapper != nullptr ? StatementChildAt(hiddenWrapper, 0) : nullptr;
        Check(fireStatement != nullptr &&
                  *static_cast<void**>(fireStatement) != static_cast<void*>(g_effectVtable),
              "the hidden_tooltip's child is the managed clause (the fire)");
        Check(decisionEffect(shapeIndex) == flagStatement,
              "the decision slot names the first statement registration built");
        g_statementOrder = 0;
        g_statementFirst = -1;
        g_statementLast = -1;
        Check(decisionRunEffect(shapeIndex, decisionContext) == 1 &&
                  g_statementOrder == 2 && g_statementFirst == 1 && g_statementLast == 2,
              "the click path runs the flag then the wrapped fire in source order");

        // The reverse pair: hidden_tooltip outside, custom_tooltip inside.
        Check(registerDecision("decmod", "statement_reverse_decision") == 1,
              "a second decision with an empty effect block registers");
        const int reverseIndex = decisionCount() - 1;
        TestEffectStatementSpec reverseSpecs[] = {
            {2, 1, nullptr, nullptr, nullptr},
            {1, 1, nullptr, nullptr, "reverse_key"},
            {0, 0, reinterpret_cast<void*>(&StatementBodyOnly), nullptr, nullptr},
        };
        Check(setEffectStatements("decmod", "statement_reverse_decision", -1, reverseSpecs, 3) == 1,
              "the hidden(custom(body)) shape builds");
        void* reverseDecision = decisionAt(reverseIndex);
        void* outerHidden = reverseDecision != nullptr
                                ? StatementChildAt(static_cast<unsigned char*>(reverseDecision) +
                                                       0x4E8, 0)
                                : nullptr;
        Check(reverseDecision != nullptr && DecisionBlockChildren(reverseDecision, 0x4E8) == 1 &&
                  outerHidden != nullptr &&
                  *static_cast<void**>(outerHidden) == static_cast<void*>(g_hiddenTooltipVtable) &&
                  VectorCountAt(outerHidden, 0x10) == 1,
              "the reverse decision holds one hidden_tooltip wrapping one child");
        void* innerCustom = outerHidden != nullptr ? StatementChildAt(outerHidden, 0) : nullptr;
        Check(innerCustom != nullptr &&
                  *static_cast<void**>(innerCustom) == static_cast<void*>(g_customTooltipVtable) &&
                  VectorCountAt(innerCustom, 0x10) == 1 &&
                  std::strcmp(MsStringText(static_cast<unsigned char*>(innerCustom) + 0x60),
                              "reverse_key") == 0,
              "the hidden_tooltip wraps one custom_tooltip carrying reverse_key");
        void* reverseBody = innerCustom != nullptr ? StatementChildAt(innerCustom, 0) : nullptr;
        Check(reverseBody != nullptr &&
                  *static_cast<void**>(reverseBody) != static_cast<void*>(g_effectVtable),
              "the custom_tooltip wraps the one managed clause");
        g_statementOrder = 0;
        Check(decisionRunEffect(reverseIndex, decisionContext) == 1 && g_statementOrder == 1,
              "the reverse nested pair's click path runs its body once");

        // A wrapper over two statements is supported: the wrapper holds both children, both run.
        Check(registerDecision("decmod", "statement_two_child_decision") == 1,
              "a third decision with an empty effect block registers");
        const int twoChildIndex = decisionCount() - 1;
        TestEffectStatementSpec twoChildSpecs[] = {
            {1, 2, nullptr, nullptr, "two_key"},
            {0, 0, reinterpret_cast<void*>(&StatementBodyA), nullptr, nullptr},
            {0, 0, reinterpret_cast<void*>(&StatementBodyB), nullptr, nullptr},
        };
        Check(setEffectStatements("decmod", "statement_two_child_decision", -1, twoChildSpecs, 3) ==
                  1,
              "a custom_tooltip over two statements builds");
        void* twoChildDecision = decisionAt(twoChildIndex);
        void* twoWrapper = twoChildDecision != nullptr
                               ? StatementChildAt(static_cast<unsigned char*>(twoChildDecision) +
                                                      0x4E8, 0)
                               : nullptr;
        Check(twoChildDecision != nullptr &&
                  DecisionBlockChildren(twoChildDecision, 0x4E8) == 1 && twoWrapper != nullptr &&
                  VectorCountAt(twoWrapper, 0x10) == 2,
              "the wrapper block holds both statement children, not a flattened list");
        Check(twoWrapper != nullptr &&
                  *static_cast<void**>(StatementChildAt(twoWrapper, 0)) !=
                      static_cast<void*>(g_effectVtable) &&
                  *static_cast<void**>(StatementChildAt(twoWrapper, 1)) !=
                      static_cast<void*>(g_effectVtable),
              "both children of the wrapper are managed clauses");
        g_statementOrder = 0;
        g_statementFirst = -1;
        g_statementLast = -1;
        Check(decisionRunEffect(twoChildIndex, decisionContext) == 1 &&
                  g_statementOrder == 2 && g_statementFirst == 1 && g_statementLast == 2,
              "the two-statement wrapper runs both bodies in order");

        // The structural guard: a composed body is not written over a block that already holds
        // clauses, and the refusal is one line.
        g_pluginLog.clear();
        TestEffectStatementSpec oneSpec[] = {
            {0, 0, reinterpret_cast<void*>(&StatementBodyOnly), nullptr, nullptr},
        };
        Check(setEffectStatements("boredom", "good_tax", -1, oneSpec, 1) == 0,
              "a composed body over a block that already holds a clause is refused");
        int guardLines = 0;
        for (const std::string& line : g_pluginLog) {
            if (line.find("already holds 1 clause") != std::string::npos) ++guardLines;
        }
        Check(guardLines == 1,
              "the multi-clause refusal is one line naming the block's clause count");
    }
    g_pluginLog = statementLogBefore;

    std::printf("\n[evaluation stack: Root/From/Prev reach a managed body]\n");
    if (setScopeContext != nullptr) {
        alignas(16) unsigned char meRecord[0x200] = {};
        alignas(16) unsigned char fromRecord[0x200] = {};
        alignas(16) unsigned char prevRecord[0x200] = {};
        alignas(16) unsigned char fromContext[kScopeContextBytes] = {};
        alignas(16) unsigned char prevContext[kScopeContextBytes] = {};
        *reinterpret_cast<void**>(fromContext + 0x48) = fromRecord;
        *reinterpret_cast<void**>(prevContext + 0x48) = prevRecord;

        *reinterpret_cast<void**>(g_scopeLive + 0xb8) = fromContext;
        *reinterpret_cast<void**>(g_scopeLive + 0xc0) = prevContext;

        const auto evaluateBody = [&](const char* key) -> int {
            FakeStatement statement{};
            SetStatement(statement, key, kEqualsKind, kYesKind, "yes");
            setScopeContext(g_scopeLive);
            void* clause = detour(statement.bytes, 1, nullptr, nullptr);
            if (clause == nullptr) return -1;
            *reinterpret_cast<void**>(statement.bytes + 0x48) = meRecord;
            auto evaluate = reinterpret_cast<unsigned char (*)(void*, void*)>(
                (*static_cast<void***>(clause))[6]);
            const unsigned char answer = evaluate(clause, statement.bytes);
            auto destroy = reinterpret_cast<void* (*)(void*, int)>(
                (*static_cast<void***>(clause))[0]);
            destroy(clause, 1);
            return answer;
        };

        Check(evaluateBody("boredom_good_context_set") == 1,
              "PREV set: the body read Prev, and Prev through the handle From produced");
        *reinterpret_cast<void**>(g_scopeLive + 0xc0) = g_scopeLive; // prev empty, top of stack
        Check(evaluateBody("boredom_good_context_empty") == 1,
              "PREV empty: From resolved and both Prev reads were an empty handle");
        setScopeContext(nullptr);
    } else {
        Check(false, "the SetScopeLinkContext seam is exported");
    }

    std::printf("\n[event: built from C#, resolves by id, fires from a decision]\n");

    Check(eventWired() == 1, "the event engine is wired");
    Check(eventCount() == 2, "two events were built and registered");
    Check(eventName(0) != nullptr && std::strcmp(eventName(0), "good.1") == 0,
          "the event carries the identifier the engine prints, good.1");
    Check(eventName(1) != nullptr && std::strcmp(eventName(1), "good.20") == 0 &&
              eventId(1) == 1000020,
          "the same-Configure event good.20 is filed at base + ordinal 20");
    Check(eventSource(0) != nullptr && std::strcmp(eventSource(0), "boredom") == 0,
          "the event records the mod that defined it");
    Check(eventId(0) == 1000001, "the event is filed at the namespace base + its ordinal");
    Check(NamespaceVectorCount() == 1, "the namespace entry is in the manager's vector at +0x10");
    Check(g_eventNamespaceInserts == 1, "the namespace entry was inserted into the map once");
    Check(takeEventBlock("secondmod") == 1100000,
          "a second mod gets the next namespace block, not the same one");
    Check(eventCounterValue() == 1200000,
          "and the counter moved by exactly one namespace block per block taken");

    {
        int picked = -1;
        Check(NamespaceNameForId(1000000, picked) == "good" && picked == 0,
              "the walk resolves the first block's base to its namespace name");
        Check(NamespaceNameForId(1099999, picked) == "good" && picked == 0,
              "the block's last id still resolves to it, and not to the block above");
        Check(NamespaceNameForId(1100000, picked) == "secondmod" && picked == 1,
              "the next block's base resolves to its own mod: the walk is by range, not by order");
    }

    {
        auto* vector = g_eventManagerStorage + 0x10;
        auto** fields = reinterpret_cast<void***>(vector);
        void** savedBegin = fields[0];
        void** savedEnd = fields[1];
        void** savedCap = fields[2];
        const int savedCounter = eventCounterValue();

        alignas(16) unsigned char parsedEntry[0x28] = {};
        new (parsedEntry) std::string("parsed_ns");
        *reinterpret_cast<std::int32_t*>(parsedEntry + 0x20) = savedCounter;
        g_testEventCounter = savedCounter + 100000;
        void* parsedPointer = parsedEntry;
        void* slots[3] = {parsedPointer, nullptr, nullptr};
        fields[0] = slots;
        fields[1] = slots + 1;
        fields[2] = slots + 3;

        const int counterBeforeLate = eventCounterValue();
        const int lateBase = takeEventBlock("latemod");
        Check(lateBase == counterBeforeLate,
              "a block taken after the parse is based on the counter's value before the call");
        Check(lateBase >= savedCounter + 100000,
              "the late block sits above the whole block the parsed namespace owns");
        Check(eventCounterValue() == counterBeforeLate + 100000,
              "the late block advanced the counter by exactly one namespace block");
        Check(NamespaceVectorCount() == 2, "the late entry was appended to the vector");
        auto** lateEntries = *reinterpret_cast<void***>(vector);
        Check(lateEntries != nullptr && lateEntries[1] != nullptr &&
                  *reinterpret_cast<std::int32_t*>(
                      static_cast<unsigned char*>(lateEntries[1]) + 0x20) == lateBase,
              "the late entry lands after the parsed one, carrying its own base");
        Check(*reinterpret_cast<std::int32_t*>(parsedEntry + 0x20) == savedCounter,
              "the parsed namespace keeps the base the parse gave it: nothing parsed moved");

        int picked = -1;
        Check(NamespaceNameForId(savedCounter, picked) == "parsed_ns" && picked == 0,
              "an id in the parsed range resolves to the parsed namespace, not to ours");
        Check(NamespaceNameForId(lateBase - 1, picked) == "parsed_ns" && picked == 0,
              "the parsed block's last id still resolves to it");
        Check(NamespaceNameForId(lateBase, picked) == "latemod" && picked == 1,
              "and our block's base resolves to the mod: appended above, the walk agrees");

        g_testEventCounter = savedCounter;
        fields[0] = savedBegin;
        fields[1] = savedEnd;
        fields[2] = savedCap;
        reinterpret_cast<std::string*>(parsedEntry)->~basic_string();
    }


    {
        const int counterBeforeGuard = eventCounterValue();
        g_testEventCounter = 1000007;
        Check(takeEventBlock("oddmod") == -1,
              "a counter that is not a namespace base takes no block");
        Check(PluginLogged("which is not a namespace base"),
              "the refusal names the counter's value as the reason");
        Check(eventIdBase("oddmod") == -1, "and no block was recorded for that mod");

        g_testEventCounter = 1200000;
        auto* vector = g_eventManagerStorage + 0x10;
        auto** fields = reinterpret_cast<void***>(vector);
        void** savedBegin = fields[0];
        void** savedEnd = fields[1];
        void** savedCap = fields[2];
        alignas(16) unsigned char parsedEntry[0x28] = {};
        *reinterpret_cast<std::int32_t*>(parsedEntry + 0x20) = 1200000;
        void* parsedPointer = parsedEntry;
        fields[0] = &parsedPointer;
        fields[1] = &parsedPointer + 1;
        fields[2] = &parsedPointer + 1;
        Check(takeEventBlock("belowmod") == -1,
              "a base below a parsed namespace takes no block");
        Check(PluginLogged("would not append above the namespace at 1200000"),
              "the refusal names the entry the block would have sorted under");
        fields[0] = savedBegin;
        fields[1] = savedEnd;
        fields[2] = savedCap;
        g_testEventCounter = counterBeforeGuard;
    }

    Check(counterBeforeConfigure == 1000000,
          "the counter the parse starts from is the image's 1,000,000");
    Check(eventId(0) >= counterBeforeConfigure && eventId(0) < counterBeforeConfigure + 1000,
          "the namespace's event id is inside the 1000 ids its range took");

    void* event = eventObject(0);
    Check(event != nullptr, "the event object is tracked");
    if (event == nullptr) {
        Check(false, "no event was built: the remaining event checks cannot run");
        return false;
    }
    Check(event != nullptr && *static_cast<void**>(event) == g_eventVtableStandIn,
          "the event carries the resolved vtable the ctor produced");
    Check(EventVectorCount() == 2 && EventVectorAt(0) == event &&
              EventVectorAt(1) == eventObject(1),
          "both events are in the manager's owning vector at +0xD8");
    Check(eventResolves(0) == 1,
          "the plugin's resolved engine lookup returns the event for its id");
    Check(StandInEventLookup(g_eventManagerStorage, 1000001) == event,
          "the engine's own lookup (stand-in) resolves id 1,000,001 to this object");
    Check(g_eventRegisters == 2, "vt[6] registered each id pair exactly once");

    auto* eventBytes = static_cast<unsigned char*>(event);
    Check(*reinterpret_cast<std::int32_t*>(eventBytes + 0x10) == 0x3D &&
              *reinterpret_cast<std::int32_t*>(eventBytes + 0x14) == 1000001,
          "the id pair is {type 0x3D, id 1000001} at +0x10");
    Check(*reinterpret_cast<std::int32_t*>(eventBytes + 0x1F8) == 0,
          "the event kind is 0 (character_event)");
    Check((eventBytes[0x2C0] & 0x80) != 0,
          "hide_window is set at +0x2C0 bit7 when the definition asks for it");
    Check((eventBytes[0x2C1] & 0x01) != 0, "is_triggered_only is set at +0x2C1 bit0");
    Check((eventBytes[0x2C2] & 0x04) != 0, "triggered_from_code is set at +0x2C2 bit2");

    Check(*reinterpret_cast<std::uint32_t*>(eventBytes + 0x2B8) == 0xAAAAAAAAu,
          "the ctor's word at +0x2B8 survives registration");
    Check(*reinterpret_cast<std::uint32_t*>(eventBytes + 0x2BC) == 0x02AA6AAAu,
          "the ctor's word at +0x2BC survives registration");

    void* titleEntry = eventTitleEntry(0);
    void* descEntry = eventDescEntry(0);
    Check(titleEntry != nullptr && descEntry != nullptr,
          "the title and description pickers were built");
    Check(titleEntry != nullptr &&
              *reinterpret_cast<std::string*>(static_cast<unsigned char*>(titleEntry) + 0x10) ==
                  "good_tax_event_title",
          "the title picker carries its loc key at +0x10");
    Check(descEntry != nullptr &&
              *reinterpret_cast<std::string*>(static_cast<unsigned char*>(descEntry) + 0x10) ==
                  "good_tax_event_desc",
          "the description picker carries its loc key at +0x10");
    Check(VectorCountAt(event, 0x108) == 1,
          "the desc vector at +0x108 owns its picker");
    Check(VectorCountAt(event, 0x120) == 1,
          "the title vector at +0x120 owns its picker");

    Check(eventOptionCount(0) == 1, "one option was built in declaration order");
    void* option = eventOptionAt(0, 0);
    Check(option != nullptr, "the option object is tracked");
    Check(option != nullptr && *static_cast<void**>(option) == g_eventOptionVtableStandIn,
          "the option carries the resolved option vtable");
    Check(VectorCountAt(event, 0x150) == 1,
          "the event's option vector at +0x150 owns the option");
    Check(VectorCountAt(option, 0x110) == 1,
          "the option's embedded effect block at +0x100 owns our clause");
    Check(eventOptionEffect(0, 0) != nullptr,
          "the option slot holds a Ck2NetClause effect");

    auto* immediate = *reinterpret_cast<unsigned char**>(eventBytes + 0xE0);
    Check(immediate != nullptr, "the C# event carries an immediate container at +0xE0");
    Check(immediate != nullptr && *reinterpret_cast<void**>(immediate) == g_eventOptionVtableStandIn,
          "the immediate container is the engine's 0x1B8 CEventOption class");
    Check(immediate != nullptr && VectorCountAt(immediate + 0x100, 0x10) == 1,
          "the immediate's own effect block at +0x100 owns our clause");
    Check(VectorCountAt(event, 0x150) == 1 &&
              *reinterpret_cast<void**>(eventBytes + 0x150) != immediate,
          "the immediate is not in the option vector: one option there, the container at +0xE0");

    const void* optionText = eventOptionText(0, 0);
    Check(optionText != nullptr &&
              *reinterpret_cast<const std::string*>(
                  static_cast<const unsigned char*>(optionText) + 0x10) == "good_tax_ok",
          "the option text entry carries its loc key through the engine assign path");

    Check(g_eventPreTriggerCtors == 2,
          "each event's pre-trigger block was built once through the resolved ctor");
    void* triggerBlock = eventTriggerBlock(0);
    Check(triggerBlock != nullptr, "the event carries a pre-trigger block at +0xF8");
    Check(triggerBlock != nullptr &&
              *static_cast<void**>(triggerBlock) == g_allowBlockVtable,
          "the block is the base CClause class whose slot 6 ANDs children");
    Check(triggerBlock != nullptr &&
              *reinterpret_cast<void**>(eventBytes + 0xF8) == triggerBlock,
          "the event's +0xF8 points at the block");
    Check(triggerBlock != nullptr && VectorCountAt(triggerBlock, 0x10) == 1,
          "the pre-trigger block owns one child: our trigger clause");
    Check(eventHideWindow(0) == 1,
          "hide_window is set on the object the definition asked to hide");

    if (triggerBlock != nullptr) {
        unsigned char triggerContext[0x108] = {};
        void* triggerCharacter = g_character;
        std::memcpy(triggerContext + 0x48, &triggerCharacter, sizeof(triggerCharacter));
        g_variableSought.clear();
        auto* triggerSlot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*static_cast<void***>(triggerBlock))[6]);
        Check(triggerSlot(triggerBlock, triggerContext) == 1,
              "the pre-trigger block's slot 6 answered true through the managed body");
        Check(g_variableSought == "good_tax_event_trigger",
              "the event trigger body ran and read through the wired GetVariable");
    }

    void* optionTrigger = eventOptionTrigger(0, 0);
    Check(optionTrigger != nullptr, "the option carries a trigger clause");
    unsigned char* optionTriggerBlock = static_cast<unsigned char*>(option) + 0xA0;
    Check(*reinterpret_cast<void**>(optionTriggerBlock) == g_allowBlockVtable,
          "the option's embedded block at +0xA0 is the base CClause class");
    Check(VectorCountAt(optionTriggerBlock, 0x10) == 1,
          "the option's embedded trigger block owns our clause");
    {
        unsigned char optionTriggerContext[0x108] = {};
        void* optionTriggerCharacter = g_character;
        std::memcpy(optionTriggerContext + 0x48, &optionTriggerCharacter,
                    sizeof(optionTriggerCharacter));
        g_variableSought.clear();
        auto* optionTriggerSlot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*reinterpret_cast<void***>(optionTriggerBlock))[6]);
        Check(optionTriggerSlot(optionTriggerBlock, optionTriggerContext) == 1,
              "the option trigger block's slot 6 answered true through the managed body");
        Check(g_variableSought == "good_tax_option_trigger",
              "the option trigger body ran and read through the wired GetVariable");
    }

    {
        auto* optionBytes = static_cast<unsigned char*>(option);
        Check(*reinterpret_cast<float*>(optionBytes + 0x10 + 0x88) == 1.5f,
              "the option's ai_chance base factor is 1.5 at block+0x88");
        Check(VectorCountAt(optionBytes + 0x10, 0x10) == 2,
              "the option's ai_chance block owns two 0x68 modifier entries");
        auto** scoreEntries = *reinterpret_cast<void***>(optionBytes + 0x10 + 0x10);
        Check(scoreEntries != nullptr &&
                  *reinterpret_cast<int*>(static_cast<unsigned char*>(scoreEntries[0]) + 0x60) == 500 &&
                  *reinterpret_cast<int*>(static_cast<unsigned char*>(scoreEntries[1]) + 0x60) == 2500,
              "the two ai_chance entries carry different factors at +0x60 (500 = 0.5x, 2500 = 2.5x)");

        unsigned char scoreContext[0x108] = {};
        void* scoreCharacter = g_character;
        std::memcpy(scoreContext + 0x48, &scoreCharacter, sizeof(scoreCharacter));
        auto* baseTrigger = optionBytes + 0x10 + 0x28;
        Check(VectorCountAt(baseTrigger, 0x10) == 1,
              "the ai_chance base trigger owns our clause");
        g_variableSought.clear();
        auto* baseSlot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*reinterpret_cast<void***>(baseTrigger))[6]);
        Check(baseSlot(baseTrigger, scoreContext) == 1 &&
                  g_variableSought == "good_tax_option_ai_chance",
              "the ai_chance base-trigger slot 6 ran the C# body");

        g_variableSought.clear();
        auto** entryChildren = *reinterpret_cast<void***>(
            static_cast<unsigned char*>(scoreEntries[0]) + 0x10);
        auto* entryTrigger = entryChildren != nullptr
                                 ? static_cast<unsigned char*>(entryChildren[0])
                                 : nullptr;
        Check(entryTrigger != nullptr, "the first ai_chance entry carries its trigger clause");
        if (entryTrigger != nullptr) {
            auto* entrySlot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
                (*reinterpret_cast<void***>(entryTrigger))[6]);
            Check(entrySlot(entryTrigger, scoreContext) == 1 &&
                      g_variableSought == "good_tax_option_ai_chance_modifier",
                  "the first ai_chance entry's slot 6 ran the C# trigger body");
        }
    }

    Check(PluginLogged("no event answers that name"),
          "a name in neither the id table nor the records is one log line");
    Check(g_eventFireCalls == 1, "the missing name fired nothing; the real event fired once");
    Check(g_firedEvent == event, "the engine's fire path received our event object");
    Check(g_firedId == 1000001, "the fire path received the registered id");
    Check(g_firedContext != decisionContext,
          "the fire carried a clone: the body's own context was not handed to the engine");
    Check(g_firedScope == decisionCharacter,
          "the carried clone's +0x48 is the character the call named, so the body's scope is that one");
    Check(PluginLogged("fired event 'good.1' (mod 'boredom', id 1000001)"),
          "the fire is logged with the mod, the name and the id");

    {
        g_scheduledCalls = 0;
        g_scheduledCharacter = nullptr;
        g_scheduledEvent = nullptr;
        g_scheduledContext = nullptr;
        g_scheduledDays = -1;
        const int scheduledBefore = scheduledFireCount();
        g_pluginLog.clear();
        Check(decisionRunEffect(0, decisionContext) == 1,
              "the click path ran again for the two delayed fires");
        Check(g_scheduledCalls == 2, "two delayed fires reached the engine's own queue");
        Check(g_scheduledEvent == event, "the queue received our event object");
        Check(g_scheduledContext != decisionContext,
              "the queue received a clone of the calling context, not the context itself");
        Check(g_scheduledCharacter == decisionCharacter,
              "and the receiver the call named, so the fire is queued in that character's scope");
        Check(scheduledFireCount() == scheduledBefore + 2,
              "the plugin recorded both scheduled fires");
        if (scheduledFireCount() == scheduledBefore + 2) {
            Check(scheduledFireDays(scheduledBefore) == 3 &&
                      scheduledFireRandom(scheduledBefore) == 0 &&
                      scheduledFireDelay(scheduledBefore) == 3,
                  "days = 3 with no window queues a delay of 3");
            Check(scheduledFireDays(scheduledBefore + 1) == 1 &&
                      scheduledFireRandom(scheduledBefore + 1) == 2 &&
                      scheduledFireDelay(scheduledBefore + 1) >= 1 &&
                      scheduledFireDelay(scheduledBefore + 1) <= 2,
                  "days = 1 with random = 2 queues 1 + a draw in 0..1");
        }
        Check(PluginLogged("scheduled event 'good.1' (mod 'boredom', id 1000001) in 3 "
                           "day(s) (days 3, random 0)"),
              "the schedule line names the mod, the id, the delay and both numbers");
    }

    Check(eventCount() == 2, "the duplicate built no third event");

    {
        auto kindOf = [&](void* object) {
            return *reinterpret_cast<int*>(static_cast<unsigned char*>(object) + 0x1F8);
        };
        Check(kindOf(event) == 0, "an event built without a kind stays at the ctor's 0");
        Check(setEventKind("boredom", "good.1", 2) == 1 && kindOf(event) == 2,
              "a declared kind is written at event+0x1F8");
        g_pluginLog.clear();
        Check(setEventKind("boredom", "good.1", 8) == 0 && kindOf(event) == 2,
              "a kind above 7 is refused and leaves the field alone");
        Check(PluginLogged("kind 8 is outside 0..7"), "the refusal names the range");
        Check(setEventKind("boredom", "good_named_nowhere", 2) == 0,
              "a name with no registration is refused");
        Check(PluginLogged("names a kind before it is registered"), "the refusal says why");
        Check(setEventKind("boredom", "good.1", 0) == 1 && kindOf(event) == 0,
              "kind 0 restores the default");

        auto borderOf = [&]() {
            return *reinterpret_cast<std::string*>(static_cast<unsigned char*>(event) + 0x220);
        };
        Check(borderOf().empty(), "an event built without visuals has an empty border string");
        Check(setEventVisuals("boredom", "good.1", "GFX_evt_lovers", "GFX_event_normal_frame_religion") == 1,
              "the picture and the border are set on a registered event");
        Check(borderOf() == "GFX_event_normal_frame_religion",
              "the border is the string at event+0x220");
        Check(VectorCountAt(event, 0x138) == 1,
              "the picture is one entry in the vector at event+0x138");
        Check(setEventVisuals("boredom", "good_named_nowhere", "GFX_evt_lovers", nullptr) == 0 &&
                  PluginLogged("names visuals before it is registered"),
              "a name with no registration is refused");
        Check(setEventVisuals("boredom", "good.1", "GFX_evt_lovers", nullptr) == 1 &&
                  VectorCountAt(event, 0x138) == 2,
              "a second picture appends a second entry the way the parser's list would");
    }

    {
        auto iconOf = [&]() {
            return *reinterpret_cast<std::string*>(static_cast<unsigned char*>(decision) + 0x890);
        };
        Check(iconOf().empty(), "a decision built without an icon has an empty icon string");
        Check(setDecisionIcon("boredom", "good_tax", "GFX_decision_study") == 1 &&
                  iconOf() == "GFX_decision_study",
              "the icon is the string at decision+0x890");
        Check(setDecisionIcon("boredom", "good_tax", nullptr) == 1 && iconOf() == "GFX_decision_study",
              "a null icon leaves the string alone");
        Check(setDecisionIcon("boredom", "good_named_nowhere", "GFX_decision_study") == 0 &&
                  PluginLogged("names an icon before it is registered"),
              "an icon for a name with no registration is refused");
    }

    Check(plantScriptEvent("good", 9, 0) == 1,
          "an event this Api never registered is planted in the engine's id table");
    Check(eventCount() == 2, "the planted event left no record behind: this Api does not own it");
    Check(plantScriptEvent("good", 10, 4) == 1, "a province-kind event is planted beside it");

    unsigned char optionContext[0x108] = {};
    *reinterpret_cast<void**>(optionContext) = g_scopeVtable;
    void* optionCharacter = g_character;
    std::memcpy(optionContext + 0x48, &optionCharacter, sizeof(optionCharacter));
    g_pluginLog.clear();
    g_firedId = -1;
    auto* optionBlock = static_cast<unsigned char*>(option) + 0x100;
    auto optionWalker = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        (*reinterpret_cast<void***>(optionBlock))[12]);
    const int firesBefore = g_eventFireCalls;
    optionWalker(optionBlock, optionContext);
    Check(g_variableSought == "good_tax_option",
          "the option's managed body ran and read through the wired GetVariable");
    Check(g_firedId == 1000009,
          "the body fired an event the engine names, at its namespace base plus the ordinal");
    Check(PluginLogged("fired event 'good.9' (mod 'boredom', id 1000009)"),
          "and the fire is logged with the calling mod and the resolved id");
    Check(g_eventFireCalls == firesBefore + 1,
          "the province-kind name beside it reached no engine fire path");
    Check(PluginLogged("is a province_event: this is the character fire arm"),
          "the refusal names the kind and the arm that cannot fire it");

    Check(g_immediateRuns >= 1,
          "the fire path ran the event's immediate body at +0xE0 through its effect slot");

    {
        g_eventFireCalls = 0;
        g_immediateRuns = 0;
        g_immediateRanBeforeOptions = 0;
        g_optionEffectRunsOnFire = 0;
        g_runOptionEffectsOnFire = 1;
        g_variableSought.clear();
        Check(decisionRunEffect(0, decisionContext) == 1,
              "the decision effect ran again for the immediate order check");
        g_runOptionEffectsOnFire = 0;
        Check(g_immediateRuns == 1, "the fire ran the immediate exactly once");
        Check(g_optionEffectRunsOnFire == 1,
              "and then the one option in the +0x150 vector");
        Check(g_immediateRanBeforeOptions == 1,
              "the immediate slot was read before the option vector, as 0x1406CE130 does");
        Check(g_variableSought == "good_tax_option",
              "the option effect's body ran last, after the immediate's");
    }

    g_pluginLog.clear();
    g_eventFireCalls = 0;
    Check(fireEvent("good.1", nullptr) == 0,
          "FireEvent with an empty character handle is refused");
    Check(PluginLogged("fired outside a body call"), "the refusal says why");
    Check(g_eventFireCalls == 0, "and it did not reach the engine's fire path");

    g_eventRefuseRegister = true;
    const int textDestroyedBefore = g_eventTextDestroys;
    g_pluginLog.clear();
    Check(registerEvent("boredom", "id_refused_event", "id_refused_title", "id_refused_desc",
                        "id_refused_ok") == 0,
          "an engine id refusal builds nothing");
    Check(PluginLogged("the engine's id registration refused"), "the refusal is logged");
    Check(g_eventTextDestroys == textDestroyedBefore + 1,
          "the refused event's option text entry was destroyed, not leaked");
    g_eventRefuseRegister = false;

    g_stompEventDlc = true;
    g_pluginLog.clear();
    const int countBeforeStomp = eventCount();
    Check(registerEvent("boredom", "dlc_stomp_event", "dlc_stomp_title", "dlc_stomp_desc",
                        "dlc_stomp_ok") == 0,
          "an event whose fill clobbers the ctor's DLC word is refused");
    Check(PluginLogged("the fill changed the ctor's DLC words at +0x2B8/+0x2BC"),
          "the refusal names the two DLC words");
    Check(eventCount() == countBeforeStomp, "the clobbered event was not registered");
    g_stompEventDlc = false;

    setPreTriggerClass(nullptr, nullptr);
    g_pluginLog.clear();
    const int countBeforeNoClass = eventCount();
    Check(registerEventWithSlots("boredom", "no_class_event", "no_class_title",
                                 "no_class_desc", "no_class_ok", 1, 0, 0) == 0,
          "an event trigger with no resolved pre-trigger class is refused");
    Check(PluginLogged("asks for a trigger, but the pre-trigger block class did not resolve"),
          "the refusal names the missing pre-trigger class");
    Check(eventCount() == countBeforeNoClass, "the refused event was not registered");
    setPreTriggerClass(reinterpret_cast<void*>(&StandInPreTriggerCtor), g_allowBlockVtable);

    g_optionTriggerWordMode = 1;
    g_pluginLog.clear();
    const int countBeforeWrongClass = eventCount();
    Check(registerEventWithSlots("boredom", "wrong_class_event", "wrong_class_title",
                                 "wrong_class_desc", "wrong_class_ok", 0, 1, 0) == 0,
          "an option trigger whose block word is another class is refused");
    Check(PluginLogged("the option trigger block is") && PluginLogged("nothing registered"),
          "the refusal names the option trigger block");
    Check(eventCount() == countBeforeWrongClass, "the wrong-class option built no event");
    g_optionTriggerWordMode = 2;
    g_pluginLog.clear();
    Check(registerEventWithSlots("boredom", "null_class_event", "null_class_title",
                                 "null_class_desc", "null_class_ok", 0, 1, 0) == 0,
          "an option trigger whose block word is null is refused explicitly");
    Check(PluginLogged("the option trigger block is"),
          "the null-word refusal is the same branch, not a silent pass");
    Check(eventCount() == countBeforeWrongClass, "the null-word option built no event");
    g_optionTriggerWordMode = 0;

    g_pluginLog.clear();
    const int countBeforeTitleless = eventCount();
    Check(registerEvent("boredom", "titleless_event", "", "titleless_desc", "titleless_ok") == 1,
          "an event with no title key registers");
    Check(eventCount() == countBeforeTitleless + 1, "the title-less event reached the table");
    void* titleless = eventObject(countBeforeTitleless);
    Check(eventTitleEntry(countBeforeTitleless) == nullptr && VectorCountAt(titleless, 0x120) == 0,
          "the title-less event built no title picker: event+0x120 stays empty");
    Check(eventDescEntry(countBeforeTitleless) != nullptr && VectorCountAt(titleless, 0x108) == 1,
          "the title-less event still owns its description picker at +0x108");

    // A windowless event may carry no desc: the parser leaves +0x108 empty, the picker lookup
    // returns null and the window builder writes the empty Description string
    // (0x1406C6E60#L28-L29, 0x1406EAA00#L1447-L1456, #L1578-L1586).
    const int countBeforeWindowless = eventCount();
    g_pluginLog.clear();
    Check(registerEventWithSlots("boredom", "windowless_no_desc_event", "", "", "windowless_ok",
                                 0, 0, 1) == 1,
          "a windowless event with no description key registers");
    Check(eventCount() == countBeforeWindowless + 1,
          "the windowless desc-less event reached the table");
    void* windowless = eventObject(countBeforeWindowless);
    Check(eventDescEntry(countBeforeWindowless) == nullptr &&
              VectorCountAt(windowless, 0x108) == 0,
          "the desc-less event built no description picker: event+0x108 stays empty");
    Check(eventHideWindow(countBeforeWindowless) == 1,
          "the desc-less event carries hide_window at +0x2C0");
    Check(PluginLogged("registered event 'windowless_no_desc_event'"),
          "the windowless event was registered, not refused");

    // No option at all: legal exactly when the window never opens. The parser leaves the option
    // vector at +0x150 empty and its loader only warns about a *visible* event with none
    // (0x1406CC5B0#L661-L680, 0x1406C9D50#L53-L66); the fire path runs the immediate and then walks
    // that vector (0x1406CE130#L153-L166), so a hidden event with none fires and returns.
    // puer.1000/.1002/.1055 are that shape; the preserved-ordinal half of the proof is in the
    // Teardown suite, where the puer namespace is declared.
    const int countBeforeNoOption = eventCount();
    g_pluginLog.clear();
    Check(registerEventNoOptions("boredom", "no_option_hidden_event", "", "", 1) == 1,
          "a windowless event with no option registers");
    Check(eventCount() == countBeforeNoOption + 1, "the no-option event reached the table");
    Check(eventOptionCount(countBeforeNoOption) == 0, "the record carries optionCount 0");
    void* noOption = eventObject(countBeforeNoOption);
    Check(noOption != nullptr && VectorCountAt(noOption, 0x150) == 0,
          "and its object's option vector at +0x150 stays empty, as a .txt definition of the same "
          "shape leaves it");
    Check(eventHideWindow(countBeforeNoOption) == 1,
          "and hide_window at +0x2C0 is the bit the fire path reads");
    Check(eventTitleEntry(countBeforeNoOption) == nullptr &&
              eventDescEntry(countBeforeNoOption) == nullptr,
          "no title and no desc built a picker: an option-less event owns no text entry");
    Check(PluginLogged("registered event 'no_option_hidden_event'"),
          "the windowless no-option event was registered, not refused");
    {
        // A fire is a body call in a live context: the character's own scope, as a real caller has.
        setScopeContext(g_scopeLive);
        *reinterpret_cast<void**>(g_scopeLive + 0x48) = g_character;
        const int firesBeforeNoOption = g_eventFireCalls;
        const int immediatesBeforeNoOption = g_immediateRuns;
        g_optionEffectRunsOnFire = 0;
        g_runOptionEffectsOnFire = 1;
        g_pluginLog.clear();
        g_firedId = -1;
        Check(fireEvent("no_option_hidden_event", g_character) == 1,
              "FireEvent fires the no-option event");
        Check(g_eventFireCalls == firesBeforeNoOption + 1,
              "the engine's fire path ran once, with the empty option vector");
        Check(g_firedId == eventId(countBeforeNoOption),
              "and it reached the engine as the id the registration filed");
        Check(g_optionEffectRunsOnFire == 0,
              "the option walk found nothing to run: an option-less event opens no option");
        Check(g_immediateRuns == immediatesBeforeNoOption,
              "and this event has no immediate, so the fire ran no body at event+0xE0");
        Check(PluginLogged("fired event 'no_option_hidden_event'"),
              "the fire is logged with the name the call gave");
        g_runOptionEffectsOnFire = 0;
        setScopeContext(nullptr);
    }

    // A visible event with no option is refused: policy, not the engine's rule. The game loads it
    // and opens a window whose rows come from the same empty vector (0x1406EAA00#L1627-L1674), so
    // the player would have nothing to click - the port would rather refuse.
    g_pluginLog.clear();
    const int beforeVisibleNoOption = eventCount();
    Check(registerEventNoOptions("boredom", "no_option_visible_event", "", "visible_desc", 0) ==
              0,
          "a visible event with no option is refused");
    Check(PluginLogged("opens a window with no options"),
          "the refusal says the window would open with nothing to close it");
    Check(PluginLogged("the game does not"),
          "and says the refusal is this host's, not the engine's");
    Check(eventCount() == beforeVisibleNoOption, "the refused event built no record");
    const int countAfterLegalEvents = eventCount();

    Check(eventExhaust("boredom") == 0, "the mod's block was moved to its last id");
    g_pluginLog.clear();
    Check(registerEvent("boredom", "block_full_event", "block_full_title", "block_full_desc",
                        "block_full_ok") == 0,
          "an exhausted id block refuses the next event");
    Check(PluginLogged("the id block for namespace 'boredom' is exhausted"),
          "the exhaustion line names the mod id and the namespace");

    g_pluginLog.clear();
    Check(registerEvent("boredom", "no_desc_event", "no_desc_title", "", "no_desc_ok") == 0,
          "a visible event without a description key is refused");
    Check(PluginLogged("opens a window and needs a description key"),
          "the refusal names the opening window and the missing description");
    Check(eventCount() == countAfterLegalEvents, "no refused registration built an event");

    g_eventFireCalls = 0;
    g_reentrantFire = fireEvent;
    g_pluginLog.clear();
    Check(decisionRunEffect(0, decisionContext) == 1,
          "the decision effect ran for the re-entrancy test");
    g_reentrantFire = nullptr;
    Check(g_eventFireCalls == 4, "the fire depth guard stopped the nested fire at four");
    Check(PluginLogged("fire depth 4 reached"), "the guard logs the refusal with the mod and name");

    FakeContext context{};
    SetToken(context, ck2net::kUnknownWordKind, "boredom_good_is_bored");
    g_ctorArg0 = nullptr;
    g_ctorArg1 = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1));
    g_ctorArg2 = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x2));
    void* clause = detour(context.bytes, 1, nullptr, nullptr);
    Check(clause != nullptr, "the plugin's detour returns a clause for a configured key");
    if (clause != nullptr) {
        auto* bytes = static_cast<unsigned char*>(clause);
        Check(g_ctorArg0 == static_cast<void*>(context.bytes + 0x30),
              "the ctor's first argument is the key token pointer (ctx+0x30)");
        Check(g_ctorArg1 == nullptr && g_ctorArg2 == nullptr,
              "the other two ctor arguments are null");
        Check(*reinterpret_cast<std::uint32_t*>(bytes + 0x28) == 0xFFFFFFFFu,
              "clause+0x28 keeps the base ctor's -1, not a truncated pointer");
        const std::size_t capacity = *reinterpret_cast<std::size_t*>(bytes + 0x48);
        const char* name = capacity >= 0x10 ? *reinterpret_cast<const char**>(bytes + 0x30)
                                            : reinterpret_cast<const char*>(bytes + 0x30);
        Check(std::strcmp(name, "boredom_good_is_bored") == 0,
              "clause+0x30 holds the key name the creator would have written");
        Check(*reinterpret_cast<std::uint32_t*>(bytes + 0x50) ==
                  static_cast<std::uint32_t>(ck2net::kUnknownWordKind),
              "clause+0x50 holds the key token's id");
        Check(*(reinterpret_cast<void**>(clause)) != reinterpret_cast<void*>(g_triggerVtable),
              "the object carries Ck2NetClause's patched vtable, not the engine's");

        void** vtable = *static_cast<void***>(clause);
        auto destroy = reinterpret_cast<void* (*)(void*, int)>(vtable[0]);
        destroy(clause, 1);
    }

    {
        FillLiveCharacter();
        FakeContext throwing{};
        SetToken(throwing, ck2net::kUnknownWordKind, "boredom_good_throws");
        void* scope = g_character;
        std::memcpy(throwing.bytes + 0x48, &scope, sizeof(scope));

        g_pluginLog.clear();
        void* thrownClause = detour(throwing.bytes, 1, nullptr, nullptr);
        Check(thrownClause != nullptr, "the detour builds the throwing trigger's clause");
        if (thrownClause != nullptr) {
            void** thrownVtable = *static_cast<void***>(thrownClause);
            auto evaluate = reinterpret_cast<unsigned char (*)(void*, void*)>(thrownVtable[6]);
            Check(evaluate(thrownClause, throwing.bytes) == 0,
                  "the throwing trigger still answers false");
            Check(PluginLogged("mod 'good'"), "the failure names the mod id");
            Check(PluginLogged("trigger 'good_good_throws'"),
                  "the failure names the script key");
            Check(PluginLogged("character 4242"), "the failure names the scope id");
            Check(PluginLogged("good_throws fixture: the trigger body throws"),
                  "the failure carries the exception");
            Check(PluginLogged("Ck2NetRuntime.TriggerNone"),
                  "the failure carries the managed stack");
            int failureLines = 0;
            for (const std::string& line : g_pluginLog)
                if (line.find("trigger 'good_good_throws'") != std::string::npos) ++failureLines;
            Check(failureLines == 1, "the failure is one log entry");

            auto destroy = reinterpret_cast<void* (*)(void*, int)>(thrownVtable[0]);
            destroy(thrownClause, 1);
        }
    }

    std::printf("\n[guarded hop: CoreCLR's own records, through the real hook engine]\n");

    FillLiveCharacter();
    {
        FakeContext throwing{};
        SetToken(throwing, ck2net::kUnknownWordKind, "boredom_good_throws");
        void* scope = g_character;
        std::memcpy(throwing.bytes + 0x48, &scope, sizeof(scope));

        void* throwClause = detour(throwing.bytes, 1, nullptr, nullptr);
        Check(throwClause != nullptr,
              "the plugin's detour builds the throwing trigger's clause");
        if (throwClause != nullptr) {
            g_clrClause = throwClause;
            g_clrContext = throwing.bytes;
            g_clrEvaluate = reinterpret_cast<unsigned char (*)(void*, void*)>(
                (*static_cast<void***>(throwClause))[6]);

            void* probe = AddVectoredExceptionHandler(1, &ClrFirstChanceProbe);
            Check(probe != nullptr, "the first-chance probe is installed");
            g_clrProbeCount = 0;
            const int handled = ProbePlainFault();
            Check(handled == 1 && g_clrProbeCount == 1 &&
                      g_clrProbe[0].code == 0xC0000005ul,
                  "the probe is in the chain: it sees a fault outside any hook");

            Check(ck2se::hook_set_fault_reporter(&ClrFaultReporter, nullptr) ==
                      ck2se::HookResult::Ok,
                  "the core's fault reporter is registered for the guarded hop");
            const ck2se::HookResult installed = ck2se::hook_install(
                reinterpret_cast<void*>(&ClrProbeTarget),
                reinterpret_cast<void*>(&ClrProbeDetour), &g_clrHook);
            Check(installed == ck2se::HookResult::Ok,
                  "the real hook engine installs one listener on the stand-in target");

            if (installed == ck2se::HookResult::Ok) {
                char root[MAX_PATH * 4];
                char net[MAX_PATH * 4];
                std::snprintf(root, sizeof(root), "%s\\bogusmod", goodUtf8);
                std::snprintf(net, sizeof(net), "%s\\ck2se\\net", root);
                char level[MAX_PATH * 4];
                std::snprintf(level, sizeof(level), "%s", root);
                CreateDirectoryA(level, nullptr);
                std::snprintf(level, sizeof(level), "%s\\ck2se", root);
                CreateDirectoryA(level, nullptr);
                CreateDirectoryA(net, nullptr);
                char junk[MAX_PATH * 4];
                std::snprintf(junk, sizeof(junk), "%s\\junk.dll", net);
                if (FILE* file = std::fopen(junk, "wb")) {
                    std::fputs("not a PE image", file);
                    std::fclose(file);
                }

                g_clrConfigureList = configureList;
                std::snprintf(g_clrLoaderFolder, sizeof(g_clrLoaderFolder), "%s", net);
                g_clrProbeCount = 0;
                g_clrFaultReports = 0;
                g_clrFaultCode = 0;
                g_clrFaultContinued = -1;
                g_clrLoaderAnswer = -1;
                g_pluginLog.clear();

                ClrProbeTarget(7);

                bool saw_clr_record = false;
                for (int index = 0; index < g_clrProbeCount; ++index) {
                    if (g_clrProbe[index].code == kCppEhCode) saw_clr_record = true;
                }
                Check(saw_clr_record,
                      "the loader raised a 0xE06D7363 record while the hop was armed");
                Check(g_clrProbeCount > 0 && g_clrProbe[0].unwind_rva == 0,
                      "the runtime's record carries no unwind routine");
                Check(g_clrProbeCount > 0 && g_clrProbe[0].names > 0 &&
                          std::strcmp(g_clrProbe[0].name[0], ".PEAVHRMsgException@@") == 0,
                      "the runtime's record names its own exception classes");
                Check(g_clrFaultReports == 0,
                      "the guard reported no fault for the runtime's record");
                Check(g_clrLoaderAnswer == 0,
                      "the hop returned the loader's answer, not a recovery");
                Check(PluginLogged("System.BadImageFormatException"),
                      "the managed catch ran: the host logged the loader's exception");
                Check(PluginLogged("mod folder rejected"),
                      "the mod's folder was rejected and its keys rolled back");
                Check(ClrProbeTarget(7) == 7 + 100 + 1,
                      "the process still runs: the same hop answers after the record");
                g_clrLoaderFolder[0] = '\0';

                g_clrProbeCount = 0;
                g_clrFaultReports = 0;
                g_clrEvaluateAnswer = -1;
                g_clrTargetCalls = 0;
                g_clrDetourCalls = 0;
                g_pluginLog.clear();
                const int answered = ClrProbeTarget(7);
                Check(g_clrProbeCount == 0,
                      "a managed throw caught in managed code raises no SEH record");
                Check(g_clrFaultReports == 0, "the guard reported nothing for it");
                Check(g_clrEvaluateAnswer == 0 &&
                          PluginLogged("good_throws fixture: the trigger body throws"),
                      "the managed catch answered the trigger false");
                Check(g_clrDetourCalls == 1 && g_clrTargetCalls == 1 &&
                          answered == 7 + 100 + 1,
                      "the detour finished its frame and the chain returned its value");

                g_clrFaultReports = 0;
                g_clrFaultCode = 0;
                g_clrFaultContinued = -1;
                g_clrTargetCalls = 0;
                g_clrDetourCalls = 0;
                g_clrAfterFault = 1;
                const int faulted = ClrProbeTarget(7);
                g_clrAfterFault = 0;
                Check(g_clrFaultReports == 1 && g_clrFaultCode == 0xC0000005ul,
                      "a plain fault after the runtime's records is reported once, as an AV");
                Check(g_clrFaultContinued == 1,
                      "the plain fault is contained: no record above it disarmed the hop");
                Check(faulted == 7 + 100,
                      "the faulting listener was skipped and the chain still returned");

                Check(ck2se::hook_uninstall(&g_clrHook) == ck2se::HookResult::Ok,
                      "the guarded-hop listener uninstalls");

                DeleteFileA(junk);
                RemoveDirectoryA(net);
                std::snprintf(level, sizeof(level), "%s\\ck2se", root);
                RemoveDirectoryA(level);
                RemoveDirectoryA(root);
            }
            ck2se::hook_set_fault_reporter(nullptr, nullptr);
            RemoveVectoredExceptionHandler(probe);
            auto destroy = reinterpret_cast<void* (*)(void*, int)>(
                (*static_cast<void***>(throwClause))[0]);
            destroy(throwClause, 1);
        }
    }
    return true;
}

// One targeted decision per scope: title, settlement (the province/holding view) and third party.
// Each lands in its own section pair beside a decision seeded the way the loader seeds one, and the
// object carries the section byte the ctor writes. Then the slots the five target keys own, the
// filter words through the parser's own map, the id-reading body, and the one refusal.
void ManagedHost::TargetedDecisions() {
    std::printf("\n[targeted decisions: three scopes, the same lists the parse fills]\n");
    if (registerDecisionScoped == nullptr || decisionCount == nullptr || decisionAt == nullptr ||
        decisionPotential == nullptr) {
        Check(false, "the scoped decision seams are exported by the harness build");
        return;
    }

    struct ScopeCase {
        const char* label;
        int section;
        std::size_t pair;
        std::size_t flagOffset;
        int flagIndex;
        const char* filter;
        int filterValue;
    };
    // Two filter words, because the parser's map has an arm for `owned` (17) and none for `court`
    // (the fall-through 1, 0x140469990#L68-L69 and #L116): one constant would not prove the path.
    const ScopeCase cases[] = {
        {"third party", 12530, 0x128, 0x917, 7, "court", 1},
        {"title", 12637, 0x150, 0x918, 8, "owned", 17},
        {"settlement", 12638, 0x178, 0x919, 9, "court", 1},
    };

    FillLiveCharacter();
    for (const ScopeCase& scope : cases) {
        char parsedName[64] = {};
        char registeredName[64] = {};
        std::snprintf(parsedName, sizeof(parsedName), "parsed_%s_decision", scope.label);
        std::snprintf(registeredName, sizeof(registeredName), "net_%s_decision", scope.label);
        for (char* ch = parsedName; *ch != '\0'; ++ch) {
            if (*ch == ' ') *ch = '_';
        }
        for (char* ch = registeredName; *ch != '\0'; ++ch) {
            if (*ch == ' ') *ch = '_';
        }

        void* parsed = SeedParsedDecision(scope.pair, parsedName, scope.flagIndex);
        const int before = DecisionSectionCount(scope.pair);
        const int decisionsBefore = DecisionVectorCount();
        const int answer =
            registerDecisionScoped("decmod", registeredName, scope.section, scope.filter, 1, 2);
        char message[192] = {};
        std::snprintf(message, sizeof(message), "one %s decision registered", scope.label);
        Check(answer == 1, message);
        std::snprintf(message, sizeof(message),
                      "the %s decision joined the section list the parse fills", scope.label);
        Check(DecisionSectionCount(scope.pair) == before + 1, message);
        std::snprintf(message, sizeof(message),
                      "it sits after the parsed %s decision in that one vector", scope.label);
        Check(DecisionSectionAt(scope.pair, 0) == parsed &&
                  DecisionSectionAt(scope.pair, before) == decisionAt(decisionCount() - 1),
              message);
        std::snprintf(message, sizeof(message),
                      "the %s decision did not join the plain decisions list", scope.label);
        Check(DecisionVectorCount() == decisionsBefore, message);
        std::snprintf(message, sizeof(message), "the by-name map resolves the %s decision",
                      scope.label);
        Check(DecisionMapFind(registeredName) == decisionAt(decisionCount() - 1), message);

        auto* bytes = static_cast<unsigned char*>(decisionAt(decisionCount() - 1));
        std::snprintf(message, sizeof(message), "the ctor's own section byte for %s is set",
                      scope.label);
        Check(bytes != nullptr && bytes[scope.flagOffset] == 1, message);
        int otherFlags = 0;
        for (std::size_t index = 0x910; index <= 0x91c; ++index) {
            if (index != scope.flagOffset && bytes[index] != 0) ++otherFlags;
        }
        std::snprintf(message, sizeof(message), "no other section byte is set on the %s decision",
                      scope.label);
        Check(otherFlags == 0, message);
        std::snprintf(message, sizeof(message),
                      "filter '%s' resolved through the parser's own map to %d on the %s decision",
                      scope.filter, scope.filterValue, scope.label);
        Check(bytes != nullptr && *reinterpret_cast<std::int32_t*>(bytes + 0x8b4) ==
                                     scope.filterValue &&
                  *reinterpret_cast<std::int32_t*>(bytes + 0x8b8) == scope.filterValue,
              message);
    }
    Check(g_decisionFilterCalls == 6 && g_decisionFilterToken == 12570,
          "each decision interned its two filter words and reached the scope map (last: court 12570)");

    std::printf("\n[decision fields: filter, ai_target_filter and the interned button_name]\n");
    g_pluginLog.clear();
    Check(setDecisionFields != nullptr, "the decision fields seam is exported");
    if (setDecisionFields != nullptr) {
        Check(registerDecision("decmod", "net_fields_decision") == 1,
              "a plain decision registers for the field setter");
        void* fieldObject = DecisionMapFind("net_fields_decision");
        auto* fieldBytes = static_cast<unsigned char*>(fieldObject);
        Check(fieldBytes != nullptr &&
                  *reinterpret_cast<std::int32_t*>(fieldBytes + 0x8b4) == 0x1b &&
                  *reinterpret_cast<std::int32_t*>(fieldBytes + 0x8b8) == 1 &&
                  *reinterpret_cast<std::int32_t*>(fieldBytes + 0x930) == 0,
              "the ctor defaults stand before the fields are set");

        g_pluginLog.clear();
        Check(setDecisionFields("decmod", "net_fields_decision", "owned", nullptr,
                                "study_button_key") == 1,
              "SetDecisionFields writes filter and button_name with a null ai_target_filter skipped");
        Check(fieldBytes != nullptr &&
                  *reinterpret_cast<std::int32_t*>(fieldBytes + 0x8b4) == 17 &&
                  *reinterpret_cast<std::int32_t*>(fieldBytes + 0x8b8) == 1 &&
                  *reinterpret_cast<std::int32_t*>(fieldBytes + 0x930) == 4321,
              "filter 'owned' maps to 17 at +0x8b4, ai_target_filter is skipped, and "
              "button_name 'study_button_key' is interned to 4321 at +0x930");
        Check(g_pluginLog.empty(), "a known scope word and a button name write no log line");

        g_pluginLog.clear();
        const int probeMissesBefore = g_tokenProbeMisses;
        const int tokenCallsBefore = g_tokenIdCalls;
        Check(setDecisionFields("decmod", "net_fields_decision", "not_a_scope", "owned",
                                nullptr) == 1,
              "an unknown scope name still answers 1");
        Check(fieldBytes != nullptr &&
                  *reinterpret_cast<std::int32_t*>(fieldBytes + 0x8b4) == 17 &&
                  *reinterpret_cast<std::int32_t*>(fieldBytes + 0x8b8) == 17,
              "the unknown filter slot is left alone while the known ai_target_filter is written");
        int unknownLines = 0;
        for (const std::string& line : g_pluginLog) {
            if (line.find("not_a_scope") != std::string::npos &&
                line.find("left unchanged") != std::string::npos)
                ++unknownLines;
        }
        Check(unknownLines == 1 && PluginLogged("not_a_scope") &&
                  PluginLogged("left unchanged"),
              "an unknown scope name is one log line naming the word and the untouched slot");
        Check(g_tokenProbeMisses == probeMissesBefore + 1 &&
                  g_tokenIdCalls == tokenCallsBefore + 1,
              "the unknown word is probed once and never interned; only the known word reaches "
              "the interner");

        g_pluginLog.clear();
        const int buttonBefore = fieldBytes != nullptr
                                     ? *reinterpret_cast<std::int32_t*>(fieldBytes + 0x930)
                                     : -1;
        Check(setDecisionFields("decmod", "net_fields_decision", "", nullptr, nullptr) == 1,
              "all-empty arguments skip");
        Check(fieldBytes != nullptr &&
                  *reinterpret_cast<std::int32_t*>(fieldBytes + 0x930) == buttonBefore &&
                  g_pluginLog.empty(),
              "all-empty arguments write nothing and log nothing");
        Check(setDecisionFields("decmod", "no_such_decision", "owned", nullptr, nullptr) == 0,
              "an unregistered decision name refuses the field setter");
    }

    std::printf("\n[decision fields: is_high_prio at +0x91d]\n");
    Check(setDecisionHighPriority != nullptr, "the decision is_high_prio seam is exported");
    if (setDecisionHighPriority != nullptr) {
        Check(registerDecision("decmod", "net_high_prio_decision") == 1,
              "a plain decision registers for the is_high_prio setter");
        void* highObject = DecisionMapFind("net_high_prio_decision");
        auto* highBytes = static_cast<unsigned char*>(highObject);
        Check(highBytes != nullptr && highBytes[0x91d] == 0 && highBytes[0x91e] == 0,
              "the ctor leaves both is_high_prio bytes zero");

        g_pluginLog.clear();
        Check(setDecisionHighPriority("decmod", "net_high_prio_decision", 1) == 1,
              "SetDecisionHighPriority writes true");
        Check(highBytes != nullptr && highBytes[0x91d] == 1 && highBytes[0x91e] == 1,
              "is_high_prio true lands at +0x91d and its +0x91e mirror");
        Check(PluginLogged("decision 'net_high_prio_decision' (mod 'decmod'): is_high_prio on"),
              "the true write is logged with the decision and mod");

        g_pluginLog.clear();
        Check(setDecisionHighPriority("decmod", "net_high_prio_decision", 0) == 1,
              "SetDecisionHighPriority writes false");
        Check(highBytes != nullptr && highBytes[0x91d] == 0 && highBytes[0x91e] == 0,
              "is_high_prio false clears both bytes");
        Check(PluginLogged("decision 'net_high_prio_decision' (mod 'decmod'): is_high_prio off"),
              "the false write is logged");

        g_pluginLog.clear();
        Check(setDecisionHighPriority("decmod", "no_such_decision", 1) == 0,
              "an unregistered decision name refuses the is_high_prio setter");
        Check(PluginLogged("names is_high_prio before it is registered"),
              "the refusal says why");
    }

    // The five target slots on the third-party decision: the two pointer clauses, the inline
    // allow block, the two weighted blocks and ai_acceptance's own two fields.
    void* targeted = DecisionMapFind("net_third_party_decision");
    Check(targeted != nullptr, "the third-party decision is found by name");
    auto* bytes = static_cast<unsigned char*>(targeted);
    Check(bytes != nullptr && *reinterpret_cast<void**>(bytes + 0x3a8) != nullptr,
          "from_potential holds the C# clause at +0x3a8");
    Check(bytes != nullptr && *reinterpret_cast<void**>(bytes + 0x3b0) != nullptr,
          "third_party_potential holds the C# clause at +0x3b0");
    Check(VectorCountAt(targeted, 0x3c8 + 0x10) == 1,
          "the inline third_party_allow block owns the C# clause");
    Check(VectorCountAt(targeted, 0x728 + 0x10) == 1 &&
              *reinterpret_cast<std::int32_t*>(bytes + 0x728 + 0x88) == 2,
          "third_party_score owns one entry and carries the int factor 2 at +0x88");
    Check(VectorCountAt(targeted, 0x728 + 0x28 + 0x10) == 1,
          "third_party_score's base trigger owns the C# clause");
    Check(VectorCountAt(targeted, 0x7b8 + 0x10) == 1 &&
              *reinterpret_cast<std::int32_t*>(bytes + 0x7b8 + 0x88) == 3,
          "ai_acceptance owns one entry and carries the int factor 3 at +0x88");
    Check(*reinterpret_cast<std::int32_t*>(bytes + 0x7b8 + 0x90) == 50,
          "ai_acceptance writes yes_threshold at block+0x90");
    Check(bytes[0x7b8 + 0x94] == 0, "ai_acceptance writes show_maybe_for_human at block+0x94");
    Check(*reinterpret_cast<std::int32_t*>(bytes + 0x934) == 1,
          "third_party left at the ctor's default: the filter runs from the taker");

    // from_potential runs in a live scope and reads its id: the context the engine builds holds
    // the deciding character at +0x48, and the body reads the record's id there.
    unsigned char context[0x108] = {};
    *reinterpret_cast<void**>(context) = g_scopeVtable;
    void* character = g_character;
    std::memcpy(context + 0x48, &character, sizeof(character));
    auto* clause = *reinterpret_cast<void**>(bytes + 0x3a8);
    auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
        (*static_cast<void***>(clause))[6]);
    Check(slot(clause, context) == 1 && scopeIdCalls != nullptr && scopeIdCalls() == 1 &&
              scopeId != nullptr && scopeId() == 4242,
          "the from_potential body ran once and read the scope's id (4242)");

    std::printf("\n[targeted decisions: a zero score factor is written, not dropped]\n");
    {
        const int decisionsBefore = DecisionVectorCount();
        (void)decisionsBefore;
        Check(registerDecisionScoped("decmod", "net_zero_score_decision", 12530, nullptr, 0, 0) == 1,
              "a third-party decision with third_party_score factor 0 registers");
        void* zero = DecisionMapFind("net_zero_score_decision");
        Check(zero != nullptr, "the zero-factor decision is found by name");
        auto* zeroBytes = static_cast<unsigned char*>(zero);
        Check(zeroBytes != nullptr &&
                  *reinterpret_cast<std::int32_t*>(zeroBytes + 0x728 + 0x88) == 0,
              "factor 0 is written at block+0x88: 'never offer' is not the ctor's 1");
        Check(VectorCountAt(zero, 0x728 + 0x10) == 0 && VectorCountAt(zero, 0x728 + 0x28 + 0x10) == 0,
              "the zero-factor block was written with no entry and no base trigger");
    }

    std::printf("\n[targeted decisions: a target slot with no target scope refuses]\n");
    g_pluginLog.clear();
    Check(registerDecisionScoped("decmod", "net_self_decision", 10914, "court", 1, 2) == 0,
          "a decision whose section is 'decisions' refuses the target slots");
    Check(PluginLogged("need a target scope") && PluginLogged("its section is 'decisions'"),
          "the refusal names the missing target scope and the section it found");
    Check(PluginLogged("use potential instead"),
          "the refusal carries the engine's own answer for that shape");

    std::printf("\n[targeted decisions: an unknown scope word is one line and left alone]\n");
    g_pluginLog.clear();
    Check(registerDecisionScoped("decmod", "net_unknown_scope_decision", 12530, "not_a_scope",
                                 0, 0) == 1,
          "a scoped decision with an unknown filter word still registers");
    void* unknownScopeObject = DecisionMapFind("net_unknown_scope_decision");
    auto* unknownScopeBytes = static_cast<unsigned char*>(unknownScopeObject);
    Check(unknownScopeBytes != nullptr &&
              *reinterpret_cast<std::int32_t*>(unknownScopeBytes + 0x8b4) == 0x1b &&
              *reinterpret_cast<std::int32_t*>(unknownScopeBytes + 0x8b8) == 1,
          "both filter slots stay at the ctor's defaults, not the map's fall-through 1");
    int unknownScopeLines = 0;
    for (const std::string& line : g_pluginLog) {
        if (line.find("not_a_scope") != std::string::npos &&
            line.find("left unchanged") != std::string::npos)
            ++unknownScopeLines;
    }
    Check(unknownScopeLines == 1 && PluginLogged("left unchanged"),
          "one log line names the unknown scope word and the untouched slot");
}

}  // namespace ck2net_test
