// Wires the active-event core to the live engine at plugin load: the world/idler phase read, the
// six class vtable RVAs and the four selection/default-button bodies resolved through CK2AL.
#include "ck2net_internal.h"
#include "ck2net_active_events.h"

namespace ck2net_internal {

namespace {

// Vtable addresses as image RVAs:
// event window 0x141063A48, instantTextBox 0x1410DE578, windowType 0x1410E7B58,
// guiButtonType 0x1410E6A90, evaluation context 0x140FF6C78, succession view 0x14108D470.
constexpr std::uint32_t kActiveEventWindowVtableRva = 0x1063A48;
constexpr std::uint32_t kActiveInstantTextBoxVtableRva = 0x10DE578;
constexpr std::uint32_t kActiveGuiWindowVtableRva = 0x10E7B58;
constexpr std::uint32_t kActiveGuiButtonVtableRva = 0x10E6A90;
constexpr std::uint32_t kActiveContextVtableRva = 0xFF6C78;
constexpr std::uint32_t kActiveSuccessionViewVtableRva = 0x108D470;

void ActiveEventLogAdapter(int level, const char* text) {
    Log(level, "%s", text != nullptr ? text : "");
}

int ActiveEventSessionPointers(void** outWorld, void** outIdler) {
    return ck2net::SessionWorldIdlerRead(outWorld, outIdler);
}

bool ActiveEventHostIdentity(const void* event, char* outName, int outNameCapacity, int* outId) {
    if (event == nullptr) return false;
    for (const EventRecord& record : g_events) {
        if (record.object != event) continue;
        if (record.name[0] == '\0' && record.id <= 0) return false;
        if (outName != nullptr && outNameCapacity > 0) {
            std::snprintf(outName, static_cast<std::size_t>(outNameCapacity), "%s", record.name);
        }
        if (outId != nullptr) *outId = record.id;
        return true;
    }
    return false;
}

}  // namespace

void BuildActiveEventEngine() {
    ck2net::ActiveEventRuntime runtime{};
    runtime.version = ck2net::kActiveEventRuntimeVersion;
    runtime.sessionPointers = &ActiveEventSessionPointers;
    runtime.eventWindowVtable = ContentResolveRva(kActiveEventWindowVtableRva);
    runtime.instantTextBoxVtable = ContentResolveRva(kActiveInstantTextBoxVtableRva);
    runtime.guiWindowVtable = ContentResolveRva(kActiveGuiWindowVtableRva);
    runtime.guiButtonVtable = ContentResolveRva(kActiveGuiButtonVtableRva);
    runtime.contextVtable = ContentResolveRva(kActiveContextVtableRva);
    runtime.successionViewVtable = ContentResolveRva(kActiveSuccessionViewVtableRva);

    std::uintptr_t allocate = 0;
    std::uintptr_t createCommand = 0;
    std::uintptr_t submitCommand = 0;
    std::uintptr_t messageOkClick = 0;
    std::uintptr_t optionTooltip = 0;
    std::uintptr_t stringDestroy = 0;
    const bool haveAllocate =
        ResolveId(kIdActiveEventAlloc, "active-event command allocation (operator_new)", allocate);
    const bool haveCreate = ResolveId(kIdEventOptionCommandCtor,
                                      "active-event option command ctor", createCommand);
    const bool haveSubmit = ResolveId(kIdEventOptionCommandSubmit,
                                      "active-event option command submit", submitCommand);
    const bool haveMessageOk = ResolveId(kIdActiveEventMessageOk,
                                         "active-event Message_Ok click delegate", messageOkClick);
    const bool haveOptionTooltip = ResolveId(kIdActiveEventOptionTooltip,
                                             "active-event option tooltip builder", optionTooltip);
    const bool haveStringDestroy = ResolveId(kIdActiveEventStringDestroy,
                                             "active-event engine string destructor", stringDestroy);
    runtime.allocate = haveAllocate ? reinterpret_cast<void* (*)(std::size_t)>(allocate) : nullptr;
    runtime.createCommand =
        haveCreate ? reinterpret_cast<void* (*)(void*, void*, void*, int, int)>(createCommand)
                   : nullptr;
    runtime.enqueueCommand =
        haveSubmit ? reinterpret_cast<void (*)(void*, void*)>(submitCommand) : nullptr;
    runtime.messageOkClick =
        haveMessageOk ? reinterpret_cast<void (*)(void*)>(messageOkClick) : nullptr;
    runtime.eventOptionTooltip =
        haveOptionTooltip
            ? reinterpret_cast<void* (*)(void*, void*, void*, int)>(optionTooltip)
            : nullptr;
    runtime.destroyEngineString =
        haveStringDestroy ? reinterpret_cast<void (*)(void*)>(stringDestroy) : nullptr;
    runtime.hostEventIdentity = &ActiveEventHostIdentity;
    runtime.log = &ActiveEventLogAdapter;

    ck2net::SetActiveEventRuntime(&runtime);
    if (runtime.eventWindowVtable == nullptr || runtime.instantTextBoxVtable == nullptr ||
        runtime.guiWindowVtable == nullptr || runtime.guiButtonVtable == nullptr ||
        runtime.contextVtable == nullptr) {
        Log(1, "active events: a ui vtable rva did not resolve in this image - the active-event "
               "routes answer 503");
    }
    if (!haveAllocate || !haveCreate || !haveSubmit) {
        Log(1, "active events: the option-selection path did not resolve - GET works, POST "
               "/game/events/choice answers 503");
    }
    if (!haveMessageOk) {
        Log(1, "active events: the Message_Ok default-button callback did not resolve - default "
               "options answer 503");
    }
    if (runtime.successionViewVtable == nullptr) {
        Log(1, "active events: the succession view vtable did not resolve - the succession "
               "dialog is not listed");
    }
    if (!haveOptionTooltip || !haveStringDestroy) {
        Log(1, "active events: the option tooltip builder or string destructor did not resolve - "
               "GET /game/events/active?tooltips=1 omits tooltips");
    }
}

}  // namespace ck2net_internal
