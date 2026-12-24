// Decision row tooltip lines: the headless builders FUN_1404654C0 (description), FUN_140465890
// (effects), FUN_14086DF90 (modifiers) and the +0x428 / +0x3c0 condition clauses through vtable
// slot 0x60, assembled the way FUN_140474930 assembles the row's hover strings.
#include "ck2net_decision_tooltips.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

namespace ck2net {

namespace {

constexpr std::size_t kMsStringSizeOffset = 0x10;
constexpr std::size_t kMsStringCapacityOffset = 0x18;
constexpr std::uint64_t kMsStringSmallCapacity = 0x0f;
constexpr std::uint64_t kMsStringMaxBytes = 0x100000;
constexpr std::size_t kContextScratchC8Offset = 0xc8;
constexpr std::size_t kContextScratchCcOffset = 0xcc;
constexpr std::size_t kContextScratchD0Offset = 0xd0;
constexpr std::size_t kContextScratchD5Offset = 0xd5;
constexpr std::size_t kDecisionAllowBlockOffset = 0x428;
constexpr std::size_t kDecisionConditionsGateOffset = 0x3c0;
constexpr std::size_t kDecisionHighPriorityOffset = 0x91d;
constexpr std::size_t kClauseDescribeSlotOffset = 0x60;  // trigger describe (FUN_140474930#L140)

struct TooltipState {
    DecisionTooltipRuntime runtime{};
    bool installed = false;
};

TooltipState g_tooltipState;

const DecisionTooltipRuntime* Runtime() noexcept {
    return g_tooltipState.installed ? &g_tooltipState.runtime : nullptr;
}

template <typename T>
bool ReadAt(const void* base, std::size_t offset, T& out) noexcept {
    out = T{};
    if (base == nullptr) return false;
    __try {
        std::memcpy(&out, static_cast<const unsigned char*>(base) + offset, sizeof(T));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

template <typename T>
bool WriteAt(void* base, std::size_t offset, T value) noexcept {
    if (base == nullptr) return false;
    __try {
        std::memcpy(static_cast<unsigned char*>(base) + offset, &value, sizeof(T));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadBytesAt(const void* base, std::size_t offset, void* out, std::size_t length) noexcept {
    if (base == nullptr || out == nullptr || length == 0) return false;
    __try {
        std::memcpy(out, static_cast<const unsigned char*>(base) + offset, length);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

struct ContextScratch {
    int c8 = 0;
    int cc = 0;
    int d0 = 0;
    unsigned char d5 = 0;
};

bool SaveScratch(void* context, ContextScratch& out) noexcept {
    return ReadAt(context, kContextScratchC8Offset, out.c8) &&
           ReadAt(context, kContextScratchCcOffset, out.cc) &&
           ReadAt(context, kContextScratchD0Offset, out.d0) &&
           ReadAt(context, kContextScratchD5Offset, out.d5);
}

void RestoreScratch(void* context, const ContextScratch& saved) noexcept {
    WriteAt(context, kContextScratchC8Offset, saved.c8);
    WriteAt(context, kContextScratchCcOffset, saved.cc);
    WriteAt(context, kContextScratchD0Offset, saved.d0);
    WriteAt(context, kContextScratchD5Offset, saved.d5);
}

// Copies one engine MSVC std::string storage into raw bytes (clamped to the string cap) and
// releases it through the runtime destructor. An implausible header or a destructor fault fails
// closed without copying (the destructor is skipped on a corrupt header, like the events reader).
bool TakeEngineString(const DecisionTooltipRuntime* runtime, unsigned char* storage, char* raw,
                      std::size_t& length, bool& destroyFaulted) noexcept {
    length = 0;
    destroyFaulted = false;
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    std::memcpy(&size, storage + kMsStringSizeOffset, sizeof(size));
    std::memcpy(&capacity, storage + kMsStringCapacityOffset, sizeof(capacity));
    const bool plausible = size <= kMsStringMaxBytes && capacity <= kMsStringMaxBytes &&
                           size <= capacity;
    std::size_t copyLength = plausible ? static_cast<std::size_t>(size) : 0;
    if (copyLength > static_cast<std::size_t>(kDecisionTooltipStringMax)) {
        copyLength = static_cast<std::size_t>(kDecisionTooltipStringMax);
    }
    bool readable = plausible;
    if (plausible) {
        if (capacity > kMsStringSmallCapacity) {
            void* data = nullptr;
            std::memcpy(&data, storage, sizeof(data));
            if (data == nullptr) {
                readable = size == 0;
            } else if (copyLength > 0) {
                readable = ReadBytesAt(data, 0, raw, copyLength);
            }
        } else if (copyLength > 0) {
            std::memcpy(raw, storage, copyLength);
        }
    }
    if (plausible && runtime->destroyEngineString != nullptr) {
        __try {
            runtime->destroyEngineString(storage);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            destroyFaulted = true;
        }
    }
    if (destroyFaulted) return false;
    if (!readable) return false;
    length = copyLength;
    return true;
}

bool CallDescriptionBuilder(const DecisionTooltipRuntime* runtime, void* decision, void* context,
                            char* raw, std::size_t& length, bool& faulted) noexcept {
    length = 0;
    faulted = false;
    if (runtime == nullptr || runtime->descriptionTooltip == nullptr) return false;
    ContextScratch scratch;
    if (!SaveScratch(context, scratch)) {
        faulted = true;
        return false;
    }
    alignas(8) unsigned char storage[0x20] = {};
    alignas(8) unsigned char extra[0x20] = {};
    WriteAt(extra, kMsStringCapacityOffset, static_cast<std::uint64_t>(kMsStringSmallCapacity));
    bool callFaulted = false;
    __try {
        runtime->descriptionTooltip(decision, storage, context, extra);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        callFaulted = true;
    }
    RestoreScratch(context, scratch);
    if (callFaulted) {
        faulted = true;
        return false;
    }
    bool destroyFaulted = false;
    const bool ok = TakeEngineString(runtime, storage, raw, length, destroyFaulted);
    if (destroyFaulted) {
        faulted = true;
        return false;
    }
    return ok;
}

bool CallEffectsBuilder(const DecisionTooltipRuntime* runtime, void* decision, void* context,
                        char* raw, std::size_t& length, bool& faulted) noexcept {
    length = 0;
    faulted = false;
    if (runtime == nullptr || runtime->effectsTooltip == nullptr) return false;
    ContextScratch scratch;
    if (!SaveScratch(context, scratch)) {
        faulted = true;
        return false;
    }
    alignas(8) unsigned char storage[0x20] = {};
    bool callFaulted = false;
    __try {
        runtime->effectsTooltip(decision, storage, context);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        callFaulted = true;
    }
    RestoreScratch(context, scratch);
    if (callFaulted) {
        faulted = true;
        return false;
    }
    bool destroyFaulted = false;
    const bool ok = TakeEngineString(runtime, storage, raw, length, destroyFaulted);
    if (destroyFaulted) {
        faulted = true;
        return false;
    }
    return ok;
}

bool CallModifiersBuilder(const DecisionTooltipRuntime* runtime, void* decision, void* context,
                          char* raw, std::size_t& length, bool& faulted) noexcept {
    length = 0;
    faulted = false;
    if (runtime == nullptr || runtime->modifiersTooltip == nullptr) return false;
    ContextScratch scratch;
    if (!SaveScratch(context, scratch)) {
        faulted = true;
        return false;
    }
    alignas(8) unsigned char storage[0x20] = {};
    bool callFaulted = false;
    __try {
        runtime->modifiersTooltip(decision, storage, 2, 0, nullptr, 0, 1, 0xbf);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        callFaulted = true;
    }
    RestoreScratch(context, scratch);
    if (callFaulted) {
        faulted = true;
        return false;
    }
    bool destroyFaulted = false;
    const bool ok = TakeEngineString(runtime, storage, raw, length, destroyFaulted);
    if (destroyFaulted) {
        faulted = true;
        return false;
    }
    return ok;
}

bool CallLocalize(const DecisionTooltipRuntime* runtime, const char* key, char* raw,
                  std::size_t& length, bool& faulted) noexcept {
    length = 0;
    faulted = false;
    if (runtime == nullptr || runtime->localize == nullptr || key == nullptr) return false;
    alignas(8) unsigned char storage[0x20] = {};
    bool callFaulted = false;
    __try {
        runtime->localize(storage, key);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        callFaulted = true;
    }
    if (callFaulted) {
        faulted = true;
        return false;
    }
    bool destroyFaulted = false;
    const bool ok = TakeEngineString(runtime, storage, raw, length, destroyFaulted);
    if (destroyFaulted) {
        faulted = true;
        return false;
    }
    return ok;
}

// One trigger/condition clause block's describe (vtable slot 0x60): FUN_140474930 calls it with
// (clause, outString, context, 0, 0) on the inline allow block and on the optional +0x3c0 clause.
bool CallClauseDescribe(const DecisionTooltipRuntime* runtime, void* clause, void* context,
                        char* raw, std::size_t& length, bool& faulted) noexcept {
    length = 0;
    faulted = false;
    if (clause == nullptr) {
        faulted = true;
        return false;
    }
    void* vtable = nullptr;
    if (!ReadAt(clause, 0, vtable) || vtable == nullptr) {
        faulted = true;
        return false;
    }
    void* slot = nullptr;
    if (!ReadAt(vtable, kClauseDescribeSlotOffset, slot) || slot == nullptr) {
        faulted = true;
        return false;
    }
    ContextScratch scratch;
    if (!SaveScratch(context, scratch)) {
        faulted = true;
        return false;
    }
    alignas(8) unsigned char storage[0x20] = {};
    auto describe = reinterpret_cast<void* (__cdecl*)(void*, void*, void*, int, int)>(slot);
    bool callFaulted = false;
    __try {
        describe(clause, storage, context, 0, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        callFaulted = true;
    }
    RestoreScratch(context, scratch);
    if (callFaulted) {
        faulted = true;
        return false;
    }
    bool destroyFaulted = false;
    const bool ok = TakeEngineString(runtime, storage, raw, length, destroyFaulted);
    if (destroyFaulted) {
        faulted = true;
        return false;
    }
    return ok;
}

bool IsTooltipWhitespace(char c) noexcept {
    // The set FUN_140D5CDA0 trims (DAT_1410f22dc = "\n\t\r ").
    return c == '\n' || c == '\t' || c == '\r' || c == ' ';
}

bool DecodeCp1252(const char* raw, std::size_t length, std::string& out) {
    out.clear();
    if (length == 0) return true;
    const std::size_t cap = static_cast<std::size_t>(kDecisionTooltipStringMax);
    if (length > cap) length = cap;
    wchar_t wide[cap + 1];
    const int wideLength = MultiByteToWideChar(1252, 0, raw, static_cast<int>(length), wide,
                                               static_cast<int>(sizeof(wide) / sizeof(wide[0])));
    if (wideLength <= 0) return false;
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide, wideLength, nullptr, 0, nullptr,
                                          nullptr);
    if (bytes <= 0) return true;
    out.resize(static_cast<std::size_t>(bytes));
    WideCharToMultiByte(CP_UTF8, 0, wide, wideLength, out.data(), bytes, nullptr, nullptr);
    return true;
}

// Trim leading/trailing whitespace like FUN_140D5CD20 (FUN_140D5CDA0) then decode CP1252 -> UTF-8.
bool FinishSurface(const std::string& raw, std::string& out) {
    std::size_t first = 0;
    std::size_t last = raw.size();
    while (first < last && IsTooltipWhitespace(raw[first])) ++first;
    while (last > first && IsTooltipWhitespace(raw[last - 1])) --last;
    return DecodeCp1252(raw.data() + first, last - first, out);
}

}  // namespace

void SetDecisionTooltipRuntime(const DecisionTooltipRuntime* runtime) noexcept {
    if (runtime == nullptr) {
        g_tooltipState.runtime = DecisionTooltipRuntime{};
        g_tooltipState.installed = false;
        return;
    }
    g_tooltipState.runtime = *runtime;
    g_tooltipState.installed = true;
}

bool DecisionTooltipRuntimeReady() noexcept {
    const DecisionTooltipRuntime* runtime = Runtime();
    return runtime != nullptr && runtime->version == kDecisionTooltipRuntimeVersion &&
           runtime->descriptionTooltip != nullptr && runtime->effectsTooltip != nullptr &&
           runtime->modifiersTooltip != nullptr && runtime->localize != nullptr &&
           runtime->destroyEngineString != nullptr;
}

bool BuildDecisionTooltips(void* decision, void* context, DecisionTooltipStrings& out,
                           bool& faulted) {
    out = DecisionTooltipStrings{};
    faulted = false;
    const DecisionTooltipRuntime* runtime = Runtime();
    if (runtime == nullptr || runtime->version != kDecisionTooltipRuntimeVersion ||
        decision == nullptr || context == nullptr) {
        return false;
    }
    if (runtime->descriptionTooltip == nullptr || runtime->effectsTooltip == nullptr ||
        runtime->modifiersTooltip == nullptr || runtime->localize == nullptr ||
        runtime->destroyEngineString == nullptr) {
        return false;
    }

    char raw[kDecisionTooltipStringMax + 1];
    std::size_t length = 0;

    std::string descriptionRaw;
    if (!CallDescriptionBuilder(runtime, decision, context, raw, length, faulted)) return false;
    descriptionRaw.assign(raw, length);

    std::string effectsRaw;
    if (!CallEffectsBuilder(runtime, decision, context, raw, length, faulted)) return false;
    effectsRaw.assign(raw, length);

    std::string modifiersRaw;
    if (!CallModifiersBuilder(runtime, decision, context, raw, length, faulted)) return false;
    modifiersRaw.assign(raw, length);

    std::string modifiersLabel;
    if (!modifiersRaw.empty()) {
        if (!CallLocalize(runtime, "MODIFIERS", raw, length, faulted)) return false;
        modifiersLabel.assign(raw, length);
    }

    std::string conditionsLabel;
    if (!CallLocalize(runtime, "CONDITIONS", raw, length, faulted)) return false;
    conditionsLabel.assign(raw, length);

    std::string conditionsBody;
    if (!CallClauseDescribe(runtime, static_cast<unsigned char*>(decision) + kDecisionAllowBlockOffset,
                            context, raw, length, faulted)) {
        return false;
    }
    conditionsBody.assign(raw, length);

    void* extraClause = nullptr;
    if (!ReadAt(decision, kDecisionConditionsGateOffset, extraClause)) {
        faulted = true;
        return false;
    }
    if (extraClause != nullptr) {
        if (!CallClauseDescribe(runtime, extraClause, context, raw, length, faulted)) {
            return false;
        }
        conditionsBody.append(raw, length);
    }

    unsigned char highPriority = 1;
    if (!ReadAt(decision, kDecisionHighPriorityOffset, highPriority)) {
        faulted = true;
        return false;
    }
    const char* priorityKey = highPriority == 0 ? "HIGH_PRIO_ON" : "HIGH_PRIO_OFF";
    std::string priorityRaw;
    if (!CallLocalize(runtime, priorityKey, raw, length, faulted)) return false;
    priorityRaw.assign(raw, length);

    // FUN_140474930: the select_button hover appends "\n\n" + localised MODIFIERS + "\n" + the
    // modifier list only when the list is non-empty; the info_icon hover prefixes "\xA7Y" +
    // localised CONDITIONS + "\xA7W:\n". Every branch ends through FUN_140D5CD20's trim.
    std::string effectsFinal = effectsRaw;
    if (!modifiersRaw.empty()) {
        effectsFinal += "\n\n";
        effectsFinal += modifiersLabel;
        effectsFinal += "\n";
        effectsFinal += modifiersRaw;
    }
    std::string conditionsRaw;
    conditionsRaw.reserve(conditionsLabel.size() + conditionsBody.size() + 8);
    conditionsRaw.append("\xA7Y", 2);
    conditionsRaw += conditionsLabel;
    conditionsRaw.append("\xA7W:\n", 4);
    conditionsRaw += conditionsBody;

    if (!FinishSurface(descriptionRaw, out.description) ||
        !FinishSurface(effectsFinal, out.effects) ||
        !FinishSurface(conditionsRaw, out.conditions) ||
        !FinishSurface(priorityRaw, out.highPriority)) {
        out = DecisionTooltipStrings{};
        return false;
    }
    out.valid = true;
    return true;
}

}  // namespace ck2net
