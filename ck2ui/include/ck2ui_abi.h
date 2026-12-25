// Flat C ABI between the CK2UI plugin and the CK2NET managed host.
// Nothing here crosses the DLL boundary as STL; every struct is standard-layout and
// trivially copyable, strings are NUL-terminated UTF-8 and valid only for the call or
// callback that receives them. The table is append-only within an ABI version.
#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  if defined(CK2UI_BUILDING)
#    if defined(__cplusplus)
#      define CK2UI_API extern "C" __declspec(dllexport)
#    else
#      define CK2UI_API __declspec(dllexport)
#    endif
#  elif defined(CK2UI_IMPORTING)
#    if defined(__cplusplus)
#      define CK2UI_API extern "C" __declspec(dllimport)
#    else
#      define CK2UI_API __declspec(dllimport)
#    endif
#  else
#    if defined(__cplusplus)
#      define CK2UI_API extern "C"
#    else
#      define CK2UI_API
#    endif
#  endif
#else
#  error "CK2UI is a Windows x64 module"
#endif

#define CK2UI_CALL __cdecl

#ifdef __cplusplus
#include <type_traits>
#  define CK2UI_STATIC_ASSERT(condition, message) static_assert(condition, message)
#  define CK2UI_ASSERT_POD(type, message)                                       \
      static_assert(std::is_standard_layout_v<type>, message " must be standard-layout"); \
      static_assert(std::is_trivially_copyable_v<type>, message " must be trivially copyable")
#else
#  define CK2UI_STATIC_ASSERT(condition, message) _Static_assert(condition, message)
#  define CK2UI_ASSERT_POD(type, message)
#endif

// The ABI version the DLL and its table implement. Counts, enum values and struct
// layouts below are part of this version.
#define CK2UI_ABI_VERSION 1u
#define CK2UI_CALLBACKS_VERSION 2u

// UiAvailability ordinals (match Ck2Net.Api.UiAvailability).
enum Ck2UiAvailability {
    kCk2UiAvailability_Starting = 0,
    kCk2UiAvailability_Available = 1,
    kCk2UiAvailability_Unavailable = 2
};

// UiCloseReason ordinals (match Ck2Net.Api.UiCloseReason).
enum Ck2UiCloseReason {
    kCk2UiCloseReason_ModRequest = 0,
    kCk2UiCloseReason_PageRequest = 1,
    kCk2UiCloseReason_HostShutdown = 2,
    kCk2UiCloseReason_Failed = 3
};

// Page-initiated view requests sent to the host: run the same managed methods as the
// C# API (Show another view of the same mod, or Hide this view).
enum Ck2UiViewRequest {
    kCk2UiViewRequest_Show = 1,
    kCk2UiViewRequest_Hide = 2
};

// UiViewState ordinals (match Ck2Net.Api.UiViewState).
enum Ck2UiViewState {
    kCk2UiViewState_Registered = 0,
    kCk2UiViewState_Loading = 1,
    kCk2UiViewState_Shown = 2,
    kCk2UiViewState_Hidden = 3,
    kCk2UiViewState_Closed = 4,
    kCk2UiViewState_RuntimeFailed = 5,
    kCk2UiViewState_RegistrationFailed = 6
};

// UiZMode ordinals (match Ck2Net.Api.UiZMode).
enum Ck2UiZMode {
    kCk2UiZMode_Auto = 0,
    kCk2UiZMode_HardcodedTop = 1,
    kCk2UiZMode_HardcodedBottom = 2
};

// UiHorizontalAnchor / UiVerticalAnchor ordinals (match Ck2Net.Api).
enum Ck2UiHorizontalAnchor {
    kCk2UiHorizontalAnchor_None = 0,
    kCk2UiHorizontalAnchor_Left = 1,
    kCk2UiHorizontalAnchor_Right = 2,
    kCk2UiHorizontalAnchor_Stretch = 3,
    kCk2UiHorizontalAnchor_Center = 4
};

enum Ck2UiVerticalAnchor {
    kCk2UiVerticalAnchor_None = 0,
    kCk2UiVerticalAnchor_Top = 1,
    kCk2UiVerticalAnchor_Bottom = 2,
    kCk2UiVerticalAnchor_Stretch = 3,
    kCk2UiVerticalAnchor_Center = 4
};

// GamePhase ordinals (match Ck2Net.Api.GamePhase).
enum Ck2UiGamePhase {
    kCk2UiGamePhase_Unknown = 0,
    kCk2UiGamePhase_Launcher = 1,
    kCk2UiGamePhase_MainMenu = 2,
    kCk2UiGamePhase_InGame = 3
};

// UiGeometrySource ordinals (match the internal M2 geometry source). Player and
// Explicit updates re-derive anchor margins; Bounceoff and Clamp results do not.
enum Ck2UiGeometrySource {
    kCk2UiGeometrySource_Player = 0,
    kCk2UiGeometrySource_Explicit = 1,
    kCk2UiGeometrySource_Bounceoff = 2,
    kCk2UiGeometrySource_Clamp = 3
};

typedef struct Ck2UiRect {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
} Ck2UiRect;

typedef struct Ck2UiSize {
    int32_t width;
    int32_t height;
} Ck2UiSize;

// Opaque native view handle owned by the plugin; valid until ViewDestroy.
typedef struct Ck2UiView Ck2UiView;

// Effective view configuration sent once after ViewCreate. Strings are borrowed for
// the call. has_rect says rect is an explicit non-empty assignment; when zero the
// plugin uses its centered 320 x 240 default. Null source means "index.html".
typedef struct Ck2UiViewConfig {
    uint32_t structSize;        // sizeof(Ck2UiViewConfig)
    uint32_t reserved0;         // 0
    const char* source;         // UTF-8 local source path
    Ck2UiRect rect;             // backbuffer pixels
    int32_t minWidth;
    int32_t minHeight;
    int32_t maxWidth;
    int32_t maxHeight;
    double opacity;             // 0.0 - 1.0
    int32_t z;
    uint32_t zMode;             // kCk2UiZMode_*
    uint32_t horizontalAnchor;  // kCk2UiHorizontalAnchor_*
    uint32_t verticalAnchor;    // kCk2UiVerticalAnchor_*
    uint8_t resizable;
    uint8_t movable;
    uint8_t draggable;
    uint8_t tossable;
    uint8_t clickThrough;
    uint8_t bounceoff;
    uint8_t keyboardCapture;
    uint8_t pinned;
    uint8_t visibleOnStart;
    uint8_t audioEnabled;
    uint8_t hasRect;
    uint8_t reserved1[5];       // 0
} Ck2UiViewConfig;

// Callback notification signatures. user is the pointer stored in Ck2UiCallbacks.
// All callbacks run on the game thread and must not throw or block. The host does
// not call back into the table from inside a callback; it may queue the work and
// call the API after the callback returns, so a plugin holding an internal lock
// while invoking a callback does not deadlock. document is the host document
// generation; zero when the notification does not belong to a document. Points to
// UTF-8 strings are valid only while the callback runs.
typedef void (CK2UI_CALL* Ck2UiAvailabilityChangedFn)(void* user, uint32_t availability,
                                                      const char* lastError);
typedef void (CK2UI_CALL* Ck2UiClientAreaChangedFn)(void* user, Ck2UiSize clientArea);
typedef void (CK2UI_CALL* Ck2UiViewShownFn)(void* user, Ck2UiView* view, uint64_t document);
typedef void (CK2UI_CALL* Ck2UiViewReadyFn)(void* user, Ck2UiView* view, uint64_t document);
typedef void (CK2UI_CALL* Ck2UiViewMessageFn)(void* user, Ck2UiView* view, uint64_t document,
                                              const char* type, const char* json);
typedef void (CK2UI_CALL* Ck2UiViewClosedFn)(void* user, Ck2UiView* view, uint64_t document,
                                             uint32_t reason);
typedef void (CK2UI_CALL* Ck2UiViewFailedFn)(void* user, Ck2UiView* view, uint64_t document,
                                             const char* error);
typedef void (CK2UI_CALL* Ck2UiViewKeyboardChangedFn)(void* user, Ck2UiView* view,
                                                      uint64_t document, uint8_t captured);
typedef void (CK2UI_CALL* Ck2UiViewGeometryChangedFn)(void* user, Ck2UiView* view,
                                                      uint64_t document, Ck2UiRect rect,
                                                      uint32_t source);
typedef void (CK2UI_CALL* Ck2UiViewRequestFn)(void* user, Ck2UiView* view, uint64_t document,
                                             uint32_t request);

// Registered once with Ck2UiApi::SetCallbacks. The plugin copies the struct; any
// callback pointer may be null. Messages are non-null JSON ("null" when omitted).
typedef struct Ck2UiCallbacks {
    uint32_t version;  // CK2UI_CALLBACKS_VERSION
    uint32_t structSize;  // sizeof(Ck2UiCallbacks)
    void* user;
    Ck2UiAvailabilityChangedFn availabilityChanged;
    Ck2UiClientAreaChangedFn clientAreaChanged;
    Ck2UiViewShownFn viewShown;
    Ck2UiViewReadyFn viewReady;
    Ck2UiViewMessageFn viewMessage;
    Ck2UiViewClosedFn viewClosed;
    Ck2UiViewFailedFn viewFailed;
    Ck2UiViewKeyboardChangedFn viewKeyboardChanged;
    Ck2UiViewGeometryChangedFn viewGeometryChanged;
    Ck2UiViewRequestFn viewRequest;  // appended in callbacks version 2
} Ck2UiCallbacks;

// Flat function table returned by Ck2ui_GetApi. Functions return 1 on acceptance and
// 0 on refusal (the request was not taken); "void" calls have no result. All commands
// are safe from any thread; SetCallbacks, callbacks and ClientArea/availability state
// stay on the game thread contract described in ck2ui/README.md.
typedef struct Ck2UiApi {
    uint32_t abiVersion;  // CK2UI_ABI_VERSION
    uint32_t structSize;  // sizeof(Ck2UiApi) at DLL build time
    uint8_t (CK2UI_CALL* SetCallbacks)(const Ck2UiCallbacks* callbacks);
    uint32_t (CK2UI_CALL* Availability)(void);
    const char* (CK2UI_CALL* LastError)(void);
    uint32_t (CK2UI_CALL* Phase)(void);
    uint8_t (CK2UI_CALL* DevToolsEnabled)(void);
    Ck2UiSize (CK2UI_CALL* ClientArea)(void);
    uint8_t (CK2UI_CALL* ViewCreate)(const char* modId, const char* viewId,
                                     Ck2UiView** outView);
    uint8_t (CK2UI_CALL* ViewConfigure)(Ck2UiView* view, const Ck2UiViewConfig* config);
    void (CK2UI_CALL* ViewDestroy)(Ck2UiView* view);
    uint8_t (CK2UI_CALL* ViewShow)(Ck2UiView* view);
    uint8_t (CK2UI_CALL* ViewHide)(Ck2UiView* view);
    uint8_t (CK2UI_CALL* ViewClose)(Ck2UiView* view);
    uint8_t (CK2UI_CALL* ViewReload)(Ck2UiView* view);
    uint8_t (CK2UI_CALL* ViewNavigate)(Ck2UiView* view, const char* source);
    uint8_t (CK2UI_CALL* ViewSetRect)(Ck2UiView* view, Ck2UiRect rect);
    uint8_t (CK2UI_CALL* ViewMoveTo)(Ck2UiView* view, int32_t x, int32_t y);
    uint8_t (CK2UI_CALL* ViewResize)(Ck2UiView* view, int32_t width, int32_t height);
    uint8_t (CK2UI_CALL* ViewSetAnchors)(Ck2UiView* view, uint32_t horizontal,
                                         uint32_t vertical);
    uint8_t (CK2UI_CALL* ViewFocus)(Ck2UiView* view);
    uint8_t (CK2UI_CALL* ViewReleaseKeyboard)(Ck2UiView* view);
    uint8_t (CK2UI_CALL* ViewSend)(Ck2UiView* view, const char* type, const char* json);
    uint8_t (CK2UI_CALL* ViewSetAudioEnabled)(Ck2UiView* view, uint8_t enabled);
    uint8_t (CK2UI_CALL* ViewOpenDevTools)(Ck2UiView* view);
    uint8_t (CK2UI_CALL* AllowRemoteOrigin)(const char* modId, const char* origin);
    uint8_t (CK2UI_CALL* SetAudio)(const char* modId, uint8_t muted, double volume);
    // Host listener origin, "http://127.0.0.1:<port>", borrowed for the call. The
    // plugin builds view URLs under origin + "/ui/<mod>/" and uses the origin for
    // bridge injection and navigation checks; returns 1 on acceptance, 0 for a
    // malformed or non-loopback origin.
    uint8_t (CK2UI_CALL* SetOrigin)(const char* origin);
} Ck2UiApi;

// Exported by CK2UI.dll. Ck2ui_GetApi returns the process-wide table; the host checks
// abiVersion and structSize before calling members it knows.
CK2UI_API uint32_t CK2UI_CALL Ck2ui_AbiVersion(void);
CK2UI_API const Ck2UiApi* CK2UI_CALL Ck2ui_GetApi(void);

CK2UI_ASSERT_POD(Ck2UiRect, "Ck2UiRect");
CK2UI_ASSERT_POD(Ck2UiSize, "Ck2UiSize");
CK2UI_ASSERT_POD(Ck2UiViewConfig, "Ck2UiViewConfig");
CK2UI_ASSERT_POD(Ck2UiCallbacks, "Ck2UiCallbacks");
CK2UI_ASSERT_POD(Ck2UiApi, "Ck2UiApi");

CK2UI_STATIC_ASSERT(sizeof(Ck2UiRect) == 16, "Ck2UiRect layout is part of the ABI");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiRect, x) == 0, "Ck2UiRect::x offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiRect, y) == 4, "Ck2UiRect::y offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiRect, width) == 8, "Ck2UiRect::width offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiRect, height) == 12, "Ck2UiRect::height offset");
CK2UI_STATIC_ASSERT(sizeof(Ck2UiSize) == 8, "Ck2UiSize layout is part of the ABI");

CK2UI_STATIC_ASSERT(sizeof(Ck2UiViewConfig) == 88,
                    "Ck2UiViewConfig layout is part of the ABI");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, structSize) == 0,
                    "Ck2UiViewConfig::structSize must be first");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, source) == 8,
                    "Ck2UiViewConfig::source offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, rect) == 16, "Ck2UiViewConfig::rect offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, minWidth) == 32,
                    "Ck2UiViewConfig::minWidth offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, opacity) == 48,
                    "Ck2UiViewConfig::opacity offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, z) == 56, "Ck2UiViewConfig::z offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, zMode) == 60,
                    "Ck2UiViewConfig::zMode offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, horizontalAnchor) == 64,
                    "Ck2UiViewConfig::horizontalAnchor offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, verticalAnchor) == 68,
                    "Ck2UiViewConfig::verticalAnchor offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, resizable) == 72,
                    "Ck2UiViewConfig::resizable offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiViewConfig, reserved1) == 83,
                    "Ck2UiViewConfig::reserved1 offset");

CK2UI_STATIC_ASSERT(sizeof(Ck2UiCallbacks) == 96,
                    "Ck2UiCallbacks layout is part of the ABI");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, version) == 0,
                    "Ck2UiCallbacks::version must be first");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, structSize) == 4,
                    "Ck2UiCallbacks::structSize offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, user) == 8, "Ck2UiCallbacks::user offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, availabilityChanged) == 16,
                    "Ck2UiCallbacks::availabilityChanged offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, clientAreaChanged) == 24,
                    "Ck2UiCallbacks::clientAreaChanged offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, viewShown) == 32,
                    "Ck2UiCallbacks::viewShown offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, viewReady) == 40,
                    "Ck2UiCallbacks::viewReady offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, viewMessage) == 48,
                    "Ck2UiCallbacks::viewMessage offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, viewClosed) == 56,
                    "Ck2UiCallbacks::viewClosed offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, viewFailed) == 64,
                    "Ck2UiCallbacks::viewFailed offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, viewKeyboardChanged) == 72,
                    "Ck2UiCallbacks::viewKeyboardChanged offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, viewGeometryChanged) == 80,
                    "Ck2UiCallbacks::viewGeometryChanged offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiCallbacks, viewRequest) == 88,
                    "Ck2UiCallbacks::viewRequest is appended last in callbacks version 2");

CK2UI_STATIC_ASSERT(sizeof(Ck2UiApi) == 216, "Ck2UiApi layout is part of the ABI");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiApi, abiVersion) == 0,
                    "Ck2UiApi::abiVersion must be first");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiApi, structSize) == 4,
                    "Ck2UiApi::structSize offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiApi, SetCallbacks) == 8,
                    "Ck2UiApi::SetCallbacks offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiApi, ClientArea) == 48,
                    "Ck2UiApi::ClientArea offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiApi, ViewCreate) == 56,
                    "Ck2UiApi::ViewCreate offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiApi, ViewDestroy) == 72,
                    "Ck2UiApi::ViewDestroy offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiApi, ViewSetAnchors) == 144,
                    "Ck2UiApi::ViewSetAnchors offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiApi, SetAudio) == 200,
                    "Ck2UiApi::SetAudio offset");
CK2UI_STATIC_ASSERT(offsetof(Ck2UiApi, SetOrigin) == 208,
                    "Ck2UiApi::SetOrigin is appended last in version 1");

CK2UI_STATIC_ASSERT(kCk2UiAvailability_Unavailable == 2,
                    "availability ordinals follow Ck2Net.Api.UiAvailability");
CK2UI_STATIC_ASSERT(kCk2UiGeometrySource_Explicit == 1,
                    "geometry source ordinals follow the managed seam");
