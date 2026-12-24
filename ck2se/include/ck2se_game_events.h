#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

#if !defined(_WIN32)
#error "CK2SE is a Windows x64 project"
#endif
static_assert(sizeof(void*) == 8, "CK2SE is x64 only");

inline constexpr std::uint32_t kCk2seGameEventPayloadVersion = 1;

// Driver 0x1406CE130 CEvent::Fire; eventId is *(int32*)(event + 0x14).
struct Ck2seEventFiredPayload {
    std::uint32_t size;            // sizeof(Ck2seEventFiredPayload)
    std::uint32_t payloadVersion;  // kCk2seGameEventPayloadVersion
    std::uint32_t eventId;         // event + 0x14   (quoted; see above)
    std::uint32_t isPlayer;        // CEvent::Fire's 4th argument
    void* event;                   // CEvent*
    void* scope;                   // evaluation context
    void* scopeObject;             // best effort: *(scope + 0x48)
};

struct Ck2seOnActionFiredPayload {
    std::uint32_t size;            // sizeof(Ck2seOnActionFiredPayload)
    std::uint32_t payloadVersion;  // kCk2seGameEventPayloadVersion
    void* onAction;                // COnAction*
    void* scope;                   // evaluation context
    void* scopeObject;             // best effort: *(scope + 0x48)
};

static_assert(std::is_standard_layout_v<Ck2seEventFiredPayload>,
              "Ck2seEventFiredPayload must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seEventFiredPayload>,
              "Ck2seEventFiredPayload must be trivially copyable");
static_assert(sizeof(Ck2seEventFiredPayload) == 40,
              "Ck2seEventFiredPayload layout is part of the ABI");
static_assert(offsetof(Ck2seEventFiredPayload, size) == 0x00, "size offset");
static_assert(offsetof(Ck2seEventFiredPayload, payloadVersion) == 0x04, "payloadVersion offset");
static_assert(offsetof(Ck2seEventFiredPayload, eventId) == 0x08, "eventId offset");
static_assert(offsetof(Ck2seEventFiredPayload, isPlayer) == 0x0C, "isPlayer offset");
static_assert(offsetof(Ck2seEventFiredPayload, event) == 0x10, "event offset");
static_assert(offsetof(Ck2seEventFiredPayload, scope) == 0x18, "scope offset");
static_assert(offsetof(Ck2seEventFiredPayload, scopeObject) == 0x20, "scopeObject offset");

static_assert(std::is_standard_layout_v<Ck2seOnActionFiredPayload>,
              "Ck2seOnActionFiredPayload must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seOnActionFiredPayload>,
              "Ck2seOnActionFiredPayload must be trivially copyable");
static_assert(sizeof(Ck2seOnActionFiredPayload) == 32,
              "Ck2seOnActionFiredPayload layout is part of the ABI");
static_assert(offsetof(Ck2seOnActionFiredPayload, size) == 0x00, "size offset");
static_assert(offsetof(Ck2seOnActionFiredPayload, payloadVersion) == 0x04, "payloadVersion offset");
static_assert(offsetof(Ck2seOnActionFiredPayload, onAction) == 0x08, "onAction offset");
static_assert(offsetof(Ck2seOnActionFiredPayload, scope) == 0x10, "scope offset");
static_assert(offsetof(Ck2seOnActionFiredPayload, scopeObject) == 0x18, "scopeObject offset");
