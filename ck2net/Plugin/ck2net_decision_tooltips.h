// Decision row tooltip lines (GET /game/decisions?tooltips=1): the four hover surfaces
// FUN_140474930 builds for a decision row - description (name), effects + modifiers
// (select_button), conditions (info_icon) and the high-priority toggle label (important_button).
// Engine-free core: the plugin supplies the live addresses through DecisionTooltipRuntime; the
// off-game tests supply stand-in functions and a stand-in decision block.
#pragma once

#include <string>

namespace ck2net {

constexpr int kDecisionTooltipRuntimeVersion = 1;
constexpr int kDecisionTooltipStringMax = 16384;

// The live engine bodies the core calls; every pointer is resolved through CK2AL by the caller,
// never compiled in.
struct DecisionTooltipRuntime {
    int version;  // kDecisionTooltipRuntimeVersion
    // FUN_1404654C0(decision, outString, context, extraString): the row description, key
    // <name>_desc localised and [...] expanded with a cloned context; destroys extraString.
    void* (*descriptionTooltip)(void* decision, void* outString, void* context, void* extraString);
    // FUN_140465890(decision, outString, context): the effect block's describe (slot 0x40) into
    // outString; mutates context scratch +0xc8/+0xcc/+0xd5 after the call.
    void* (*effectsTooltip)(void* decision, void* outString, void* context);
    // FUN_14086DF90(decision, outString, 2, 0, 0, 0, 1, 0xbf): the decision vtable slot 0x70
    // modifier list the select_button hover appends after the effect lines.
    void* (*modifiersTooltip)(void* decision, void* outString, int mode, int a, void* separator,
                              int b, int includeHidden, int lastModifier);
    // FUN_1406996A0(outString, key): a localisation key ("CONDITIONS", "MODIFIERS",
    // "HIGH_PRIO_ON"/"HIGH_PRIO_OFF") to its rendered text.
    void* (*localize)(void* outString, const char* key);
    // FUN_1400AF430: release an engine-built MSVC std::string (frees the heap buffer).
    void (*destroyEngineString)(void* string);
    void (*log)(int level, const char* text);
};

struct DecisionTooltipStrings {
    std::string description;
    std::string effects;
    std::string conditions;
    std::string highPriority;
    bool valid = false;
};

// Installs the runtime the core uses; null clears it (every build fails closed).
void SetDecisionTooltipRuntime(const DecisionTooltipRuntime* runtime) noexcept;

bool DecisionTooltipRuntimeReady() noexcept;

// Builds the four rendered hover strings for one decision in a character context. The context
// scratch fields +0xc8/+0xcc/+0xd0/+0xd5 are saved before and restored after every engine call,
// faults included. Returns false (valid stays false, no string trusted) when the installed
// runtime is missing a builder/localizer, the allow clause block or a string header is
// unreadable, or any call faults; *faulted marks an engine fault. The condition clauses are the
// inline allow block at decision+0x428 and the optional pointer at decision+0x3c0, both through
// vtable slot 0x60, the way FUN_140474930 calls them.
bool BuildDecisionTooltips(void* decision, void* context, DecisionTooltipStrings& out,
                           bool& faulted);

}  // namespace ck2net
