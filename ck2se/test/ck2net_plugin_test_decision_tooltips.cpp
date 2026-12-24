// GET /game/decisions?tooltips=1 core (ck2net_decision_tooltips): the four row hover surfaces
// built from stand-in engine bodies, context scratch save/restore, string release, modifier and
// condition assembly, CP1252 decoding/trim and the fail-closed fault paths. No game, no module.
#include "ck2net_plugin_test_fixture.h"
#include "ck2net_decision_tooltips.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace ck2net_test {

namespace {

constexpr std::size_t kDecisionAllowBlockOffset = 0x428;
constexpr std::size_t kDecisionConditionsGateOffset = 0x3c0;
constexpr std::size_t kDecisionHighPriorityOffset = 0x91d;
constexpr std::size_t kClauseDescribeSlot = 0x60 / sizeof(void*);
constexpr std::size_t kScratchC8Offset = 0xc8;
constexpr std::size_t kScratchCcOffset = 0xcc;
constexpr std::size_t kScratchD0Offset = 0xd0;
constexpr std::size_t kScratchD5Offset = 0xd5;

struct DtState {
    int descriptionCalls = 0;
    int effectsCalls = 0;
    int modifiersCalls = 0;
    int localizeCalls = 0;
    int clauseCalls = 0;
    int destroyCalls = 0;
    int extraSizeSeen = -1;
    unsigned long long extraCapacitySeen = 0;
    bool extraEmptyFirstByte = false;
    int modifierMode = -1;
    int modifierArgA = -1;
    void* modifierSeparator = nullptr;
    int modifierArgB = -1;
    int modifierIncludeHidden = -1;
    int modifierLast = -1;
    int clauseArgContext = 0;
    int clauseArgZero1 = -1;
    int clauseArgZero2 = -1;
    void* extraClauseSeen = nullptr;
    std::vector<std::string> localizedKeys;
    std::string descriptionText = "  Study in your castle\n";
    std::string effectsText = "Set flag do_not_disturb\n";
    std::string modifiersText = "";
    std::string allowClauseText = "allow condition line";
    std::string extraClauseText = "extra condition line\n";
    std::string conditionsLabel = "Conditions";
    std::string modifiersLabel = "Modifiers:";
    std::string priorityOnLabel = "Mark decision as important";
    std::string priorityOffLabel = "Mark decision as not important";
    bool faultDescription = false;
    bool faultEffects = false;
    bool faultModifiers = false;
    bool faultClause = false;
    bool faultDestroy = false;
    bool corruptDescriptionHeader = false;
    void* allowBlock = nullptr;
    void* extraClause = nullptr;
};

DtState g_dt;
std::uintptr_t g_dtClauseVtable[13];
alignas(16) unsigned char g_dtDecision[0x940];
alignas(16) unsigned char g_dtExtraClause[0x60];
alignas(16) unsigned char g_dtContext[0x108];

void DtWriteEngineString(void* out, const std::string& value) {
    unsigned char* target = static_cast<unsigned char*>(out);
    std::memset(target, 0, 0x20);
    std::uint64_t size = value.size();
    if (value.size() < 0x10) {
        if (!value.empty()) std::memcpy(target, value.data(), value.size());
        const std::uint64_t capacity = 0x0f;
        std::memcpy(target + 0x10, &size, 8);
        std::memcpy(target + 0x18, &capacity, 8);
        return;
    }
    char* data = static_cast<char*>(std::malloc(value.size() + 1));
    if (data != nullptr) {
        std::memcpy(data, value.data(), value.size());
        data[value.size()] = '\0';
    }
    std::memcpy(target, &data, 8);
    std::memcpy(target + 0x10, &size, 8);
    std::memcpy(target + 0x18, &size, 8);
}

void DtDestroyEngineString(void* string) {
    ++g_dt.destroyCalls;
    if (g_dt.faultDestroy) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return;
    }
    unsigned char* target = static_cast<unsigned char*>(string);
    std::uint64_t capacity = 0;
    std::memcpy(&capacity, target + 0x18, 8);
    if (capacity > 0x0f) {
        void* data = nullptr;
        std::memcpy(&data, target, 8);
        std::free(data);
    }
    std::memset(target, 0, 0x20);
}

void DtTouchScratch(void* context) {
    if (context == nullptr) return;
    unsigned char* bytes = static_cast<unsigned char*>(context);
    const int value = 0x11223344;
    std::memcpy(bytes + kScratchC8Offset, &value, 4);
    std::memcpy(bytes + kScratchCcOffset, &value, 4);
    std::memcpy(bytes + kScratchD0Offset, &value, 4);
    bytes[kScratchD5Offset] = 0x5a;
}

void* __cdecl DtDescription(void* decision, void* out, void* context, void* extra) {
    (void)decision;
    ++g_dt.descriptionCalls;
    if (extra != nullptr) {
        unsigned char* extraBytes = static_cast<unsigned char*>(extra);
        std::uint64_t size = 0;
        std::uint64_t capacity = 0;
        std::memcpy(&size, extraBytes + 0x10, 8);
        std::memcpy(&capacity, extraBytes + 0x18, 8);
        g_dt.extraSizeSeen = static_cast<int>(size);
        g_dt.extraCapacitySeen = capacity;
        g_dt.extraEmptyFirstByte = extraBytes[0] == 0;
    }
    DtTouchScratch(context);
    if (g_dt.faultDescription) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return out;
    }
    if (g_dt.corruptDescriptionHeader) {
        std::memset(out, 0, 0x20);
        const std::uint64_t huge = 0x7fffffff;
        std::memcpy(static_cast<unsigned char*>(out) + 0x10, &huge, 8);
        std::memcpy(static_cast<unsigned char*>(out) + 0x18, &huge, 8);
        return out;
    }
    DtWriteEngineString(out, g_dt.descriptionText);
    return out;
}

void* __cdecl DtEffects(void* decision, void* out, void* context) {
    (void)decision;
    ++g_dt.effectsCalls;
    DtTouchScratch(context);
    if (g_dt.faultEffects) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return out;
    }
    DtWriteEngineString(out, g_dt.effectsText);
    return out;
}

void* __cdecl DtModifiers(void* decision, void* out, int mode, int argA, void* separator, int argB,
                          int includeHidden, int last) {
    (void)decision;
    ++g_dt.modifiersCalls;
    g_dt.modifierMode = mode;
    g_dt.modifierArgA = argA;
    g_dt.modifierSeparator = separator;
    g_dt.modifierArgB = argB;
    g_dt.modifierIncludeHidden = includeHidden;
    g_dt.modifierLast = last;
    if (g_dt.faultModifiers) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return out;
    }
    DtWriteEngineString(out, g_dt.modifiersText);
    return out;
}

void* __cdecl DtLocalize(void* out, const char* key) {
    ++g_dt.localizeCalls;
    const std::string name = key != nullptr ? key : "";
    g_dt.localizedKeys.push_back(name);
    if (name == "CONDITIONS") DtWriteEngineString(out, g_dt.conditionsLabel);
    else if (name == "MODIFIERS") DtWriteEngineString(out, g_dt.modifiersLabel);
    else if (name == "HIGH_PRIO_ON") DtWriteEngineString(out, g_dt.priorityOnLabel);
    else if (name == "HIGH_PRIO_OFF") DtWriteEngineString(out, g_dt.priorityOffLabel);
    else DtWriteEngineString(out, name);
    return out;
}

void* __cdecl DtClauseDescribe(void* clause, void* out, void* context, int zero1, int zero2) {
    ++g_dt.clauseCalls;
    g_dt.clauseArgContext = context != nullptr ? 1 : 0;
    g_dt.clauseArgZero1 = zero1;
    g_dt.clauseArgZero2 = zero2;
    if (clause == g_dt.extraClause) {
        g_dt.extraClauseSeen = clause;
        DtWriteEngineString(out, g_dt.extraClauseText);
        return out;
    }
    DtTouchScratch(context);
    if (g_dt.faultClause) {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(16)) = 1;
        return out;
    }
    DtWriteEngineString(out, g_dt.allowClauseText);
    return out;
}

void DtReset() {
    g_dt = DtState{};
    std::memset(g_dtDecision, 0, sizeof(g_dtDecision));
    std::memset(g_dtExtraClause, 0, sizeof(g_dtExtraClause));
    std::memset(g_dtContext, 0, sizeof(g_dtContext));
    for (std::uintptr_t& slot : g_dtClauseVtable) slot = 0;
    g_dtClauseVtable[kClauseDescribeSlot] =
        reinterpret_cast<std::uintptr_t>(&DtClauseDescribe);
    *reinterpret_cast<void**>(g_dtDecision + kDecisionAllowBlockOffset) = g_dtClauseVtable;
    *reinterpret_cast<void**>(g_dtExtraClause) = g_dtClauseVtable;
    g_dt.allowBlock = g_dtDecision + kDecisionAllowBlockOffset;
    g_dt.extraClause = g_dtExtraClause;
    const int scratchC8 = 0x01020304;
    const int scratchCc = 0x05060708;
    const int scratchD0 = 0x090a0b0c;
    std::memcpy(g_dtContext + kScratchC8Offset, &scratchC8, 4);
    std::memcpy(g_dtContext + kScratchCcOffset, &scratchCc, 4);
    std::memcpy(g_dtContext + kScratchD0Offset, &scratchD0, 4);
    g_dtContext[kScratchD5Offset] = 0x33;
}

ck2net::DecisionTooltipRuntime DtRuntime() {
    ck2net::DecisionTooltipRuntime runtime{};
    runtime.version = ck2net::kDecisionTooltipRuntimeVersion;
    runtime.descriptionTooltip = &DtDescription;
    runtime.effectsTooltip = &DtEffects;
    runtime.modifiersTooltip = &DtModifiers;
    runtime.localize = &DtLocalize;
    runtime.destroyEngineString = &DtDestroyEngineString;
    return runtime;
}

bool ScratchRestored() {
    int c8 = 0, cc = 0, d0 = 0;
    std::memcpy(&c8, g_dtContext + kScratchC8Offset, 4);
    std::memcpy(&cc, g_dtContext + kScratchCcOffset, 4);
    std::memcpy(&d0, g_dtContext + kScratchD0Offset, 4);
    return c8 == 0x01020304 && cc == 0x05060708 && d0 == 0x090a0b0c &&
           g_dtContext[kScratchD5Offset] == 0x33;
}

void TestBuildHappyPath() {
    std::printf("\n[decision tooltips: four row hover strings from the headless builders]\n");
    DtReset();
    ck2net::DecisionTooltipRuntime runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    Check(ck2net::DecisionTooltipRuntimeReady(),
          "a complete runtime reports ready");

    ck2net::DecisionTooltipStrings strings;
    bool faulted = true;
    const bool ok = ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted);
    Check(ok && strings.valid && !faulted, "the four surfaces build");
    Check(strings.description == "Study in your castle",
          "description is the builder output trimmed (leading/trailing whitespace removed)");
    Check(strings.effects == "Set flag do_not_disturb",
          "effects with no modifiers is the effect lines only, trimmed");
    Check(strings.conditions == "\xC2\xA7YConditions\xC2\xA7W:\nallow condition line",
          "conditions carries the A7 Y / A7 W colour prefix and the allow clause text");
    Check(strings.highPriority == "Mark decision as important",
          "highPriority is the localised HIGH_PRIO_ON label when +0x91d is 0");
    Check(g_dt.descriptionCalls == 1 && g_dt.effectsCalls == 1 && g_dt.modifiersCalls == 1,
          "each headless builder is called once");
    Check(g_dt.extraSizeSeen == 0 && g_dt.extraCapacitySeen == 0x0f &&
              g_dt.extraEmptyFirstByte,
          "the description builder receives an empty SSO extra string at +0x10/+0x18");
    Check(g_dt.modifierMode == 2 && g_dt.modifierArgA == 0 &&
              g_dt.modifierSeparator == nullptr && g_dt.modifierArgB == 0 &&
              g_dt.modifierIncludeHidden == 1 && g_dt.modifierLast == 0xbf,
          "the modifier builder gets the engine's (2, 0, null, 0, 1, 0xbf) arguments");
    Check(g_dt.clauseArgContext == 1 && g_dt.clauseArgZero1 == 0 && g_dt.clauseArgZero2 == 0,
          "the allow clause describe gets (clause, out, context, 0, 0)");
    Check(g_dt.extraClauseSeen == nullptr && g_dt.clauseCalls == 1,
          "no optional +0x3c0 clause pointer means no second clause call");
    Check(ScratchRestored(), "the context scratch +0xc8/+0xcc/+0xd0/+0xd5 is restored");
    Check(g_dt.localizedKeys.size() == 2 && g_dt.localizedKeys[0] == "CONDITIONS" &&
              g_dt.localizedKeys[1] == "HIGH_PRIO_ON",
          "CONDITIONS and HIGH_PRIO_ON are localised; MODIFIERS is not when the list is empty");
    Check(g_dt.destroyCalls == 6,
          "every engine string (description, effects, modifiers, condition clause, label, "
          "priority) is released once");

    // Non-empty modifier list: the select_button hover appends "\n\nModifiers:\n<list>".
    DtReset();
    g_dt.effectsText = "Set flag do_not_disturb";
    g_dt.modifiersText = "Monthly prestige: +1.00";
    strings = ck2net::DecisionTooltipStrings{};
    faulted = true;
    Check(ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              strings.valid && !faulted,
          "the modifier path builds");
    Check(strings.effects ==
              "Set flag do_not_disturb\n\nModifiers:\nMonthly prestige: +1.00",
          "non-empty modifiers append two newlines + localised MODIFIERS + newline + list");
    Check(g_dt.localizedKeys.size() == 3 && g_dt.localizedKeys[0] == "MODIFIERS",
          "MODIFIERS is localised only when the modifier list is non-empty");
    Check(ScratchRestored(), "the context scratch is restored on the modifier path");
}

void TestGateExtraClauseAndPriority() {
    std::printf("\n[decision tooltips: optional +0x3c0 clause and high-priority toggle]\n");
    DtReset();
    ck2net::DecisionTooltipRuntime runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    *reinterpret_cast<void**>(g_dtDecision + kDecisionConditionsGateOffset) = g_dtExtraClause;
    g_dtDecision[kDecisionHighPriorityOffset] = 1;
    ck2net::DecisionTooltipStrings strings;
    bool faulted = true;
    Check(ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              strings.valid && !faulted,
          "the extra condition clause and the on/off label build");
    Check(strings.conditions ==
              "\xC2\xA7YConditions\xC2\xA7W:\nallow condition lineextra condition line",
          "the +0x3c0 clause text is appended directly after the allow clause text");
    Check(g_dt.extraClauseSeen == g_dtExtraClause && g_dt.clauseCalls == 2,
          "the optional pointer is called through its own vtable slot 0x60");
    Check(strings.highPriority == "Mark decision as not important",
          "highPriority is the localised HIGH_PRIO_OFF label when +0x91d is 1");
    Check(g_dt.localizedKeys.back() == "HIGH_PRIO_OFF",
          "the HIGH_PRIO_OFF key is looked up for a decision that is already important");
}

void TestCp1252AndTrim() {
    std::printf("\n[decision tooltips: CP1252 decode, trim and empty surfaces]\n");
    DtReset();
    ck2net::DecisionTooltipRuntime runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    g_dt.descriptionText = "\t\nCaf\xe9 \xa7Yhouse\xa7!\r\n  ";
    g_dt.effectsText = "";
    g_dt.modifiersText = "";
    g_dt.allowClauseText = "\n\n";
    ck2net::DecisionTooltipStrings strings;
    bool faulted = true;
    Check(ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              strings.valid && !faulted,
          "CP1252 and empty surfaces build");
    Check(strings.description == "Caf\xC3\xA9 \xC2\xA7Yhouse\xC2\xA7!",
          "Windows-1252 bytes decode to UTF-8 and surrounding whitespace is trimmed");
    Check(strings.effects == "",
          "an empty effect string with an empty modifier list stays empty");
    Check(strings.conditions == "\xC2\xA7YConditions\xC2\xA7W:",
          "an empty allow clause trims the trailing newline after the conditions prefix");
}

void TestFailClosed() {
    std::printf("\n[decision tooltips: fail closed on unresolved, corrupt or faulting paths]\n");
    DtReset();
    ck2net::DecisionTooltipStrings strings;
    bool faulted = false;
    ck2net::SetDecisionTooltipRuntime(nullptr);
    Check(!ck2net::DecisionTooltipRuntimeReady(), "no installed runtime reports not ready");
    Check(!ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              !strings.valid && !faulted,
          "no runtime omits tooltips without calling anything");
    Check(g_dt.descriptionCalls == 0 && g_dt.effectsCalls == 0 && g_dt.clauseCalls == 0,
          "no builder runs when the runtime is uninstalled");

    ck2net::DecisionTooltipRuntime runtime = DtRuntime();
    runtime.modifiersTooltip = nullptr;
    ck2net::SetDecisionTooltipRuntime(&runtime);
    Check(!ck2net::DecisionTooltipRuntimeReady(), "a missing builder reports not ready");
    faulted = true;
    Check(!ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              !strings.valid && !faulted,
          "a missing builder omits tooltips without a fault");
    Check(g_dt.descriptionCalls == 0, "a missing builder stops before the first engine call");

    runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    faulted = false;
    Check(!ck2net::BuildDecisionTooltips(nullptr, g_dtContext, strings, faulted) &&
              !strings.valid && !faulted,
          "a null decision omits tooltips without a fault");
    Check(!ck2net::BuildDecisionTooltips(g_dtDecision, nullptr, strings, faulted) &&
              !strings.valid && !faulted,
          "a null context omits tooltips without a fault");

    // A fault inside the description builder: tooltips omitted, scratch still restored.
    DtReset();
    runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    g_dt.faultDescription = true;
    faulted = false;
    Check(!ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              !strings.valid && faulted,
          "a description builder fault omits tooltips and marks faulted");
    Check(ScratchRestored(), "scratch is restored after a description builder fault");
    Check(g_dt.effectsCalls == 0, "a description fault stops before the effect builder");

    DtReset();
    runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    g_dt.faultEffects = true;
    faulted = false;
    Check(!ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              faulted && ScratchRestored(),
          "an effect builder fault omits tooltips, marks faulted and restores scratch");

    DtReset();
    runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    g_dt.faultModifiers = true;
    faulted = false;
    Check(!ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              faulted && ScratchRestored(),
          "a modifier builder fault omits tooltips, marks faulted and restores scratch");

    DtReset();
    runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    g_dt.faultClause = true;
    faulted = false;
    Check(!ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              faulted && ScratchRestored(),
          "an allow clause describe fault omits tooltips, marks faulted and restores scratch");

    DtReset();
    runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    g_dt.faultDestroy = true;
    faulted = false;
    Check(!ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              faulted,
          "a string destructor fault omits tooltips and marks faulted");

    // A null allow-block vtable cannot be described: fail closed as a fault.
    DtReset();
    runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    *reinterpret_cast<void**>(g_dtDecision + kDecisionAllowBlockOffset) = nullptr;
    faulted = false;
    Check(!ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted) &&
              faulted,
          "a null allow block vtable fails closed as a fault");

    // A corrupt string header is not trusted and not handed to the destructor.
    DtReset();
    runtime = DtRuntime();
    ck2net::SetDecisionTooltipRuntime(&runtime);
    g_dt.corruptDescriptionHeader = true;
    faulted = false;
    const bool corruptBuilt =
        ck2net::BuildDecisionTooltips(g_dtDecision, g_dtContext, strings, faulted);
    Check(!corruptBuilt && !strings.valid, "an implausible string header fails closed");
    Check(g_dt.destroyCalls == 0, "a corrupt string header is not handed to the destructor");

    ck2net::SetDecisionTooltipRuntime(nullptr);
}

}  // namespace

void RunDecisionTooltipTests() {
    TestBuildHappyPath();
    TestGateExtraClauseAndPriority();
    TestCp1252AndTrim();
    TestFailClosed();
}

}  // namespace ck2net_test
