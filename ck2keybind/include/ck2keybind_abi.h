// Flat C ABI between the CK2KEYBIND plugin and the CK2NET managed host.
// Nothing here crosses the DLL boundary as STL; every struct is standard-layout and
// trivially copyable, strings are NUL-terminated UTF-8 and valid only for the call or
// callback that receives them. The table and callbacks struct are append-only within
// an ABI version.
#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  if defined(CK2KEYBIND_BUILDING)
#    if defined(__cplusplus)
#      define CK2KEYBIND_API extern "C" __declspec(dllexport)
#    else
#      define CK2KEYBIND_API __declspec(dllexport)
#    endif
#  elif defined(CK2KEYBIND_IMPORTING)
#    if defined(__cplusplus)
#      define CK2KEYBIND_API extern "C" __declspec(dllimport)
#    else
#      define CK2KEYBIND_API __declspec(dllimport)
#    endif
#  else
#    if defined(__cplusplus)
#      define CK2KEYBIND_API extern "C"
#    else
#      define CK2KEYBIND_API
#    endif
#  endif
#else
#  error "CK2KEYBIND is a Windows x64 module"
#endif

#define CK2KEYBIND_CALL __cdecl

#ifdef __cplusplus
#include <type_traits>
#  define CK2KEYBIND_STATIC_ASSERT(condition, message) static_assert(condition, message)
#  define CK2KEYBIND_ASSERT_POD(type, message)                                       \
      static_assert(std::is_standard_layout_v<type>, message " must be standard-layout"); \
      static_assert(std::is_trivially_copyable_v<type>, message " must be trivially copyable")
#else
#  define CK2KEYBIND_STATIC_ASSERT(condition, message) _Static_assert(condition, message)
#  define CK2KEYBIND_ASSERT_POD(type, message)
#endif

// The ABI version the DLL and its table implement. Counts, enum values and struct
// layouts below are part of this version.
#define CK2KEYBIND_ABI_VERSION 1u
// Callbacks version 1 ends after captureCompleted; version 2 appends actionTriggered;
// version 3 appends bindingsChanged. Any append to Ck2KeybindCallbacks increments this version.
#define CK2KEYBIND_CALLBACKS_VERSION 3u

// Action kinds (match Ck2Net.Api.KeybindKind).
enum Ck2KeybindActionKind {
    kCk2KeybindKind_Gui = 0,
    kCk2KeybindKind_EngineHold = 1,
    kCk2KeybindKind_EngineTap = 2,
    kCk2KeybindKind_Mod = 3
};

// Result codes for SetChord, ResetChord, ResetAll, BeginCapture and
// RegisterCustomAction (0 is success). The managed KeybindResult mirrors these.
enum Ck2KeybindResult {
    kCk2KeybindResult_Ok = 0,
    kCk2KeybindResult_InvalidChord = 1,
    kCk2KeybindResult_NotFound = 2,
    kCk2KeybindResult_Reserved = 3,
    kCk2KeybindResult_CaptureBusy = 4,
    kCk2KeybindResult_Unavailable = 5,
    kCk2KeybindResult_Duplicate = 6,
    kCk2KeybindResult_NotAllowed = 7,
    kCk2KeybindResult_Full = 8
};

// Capture completion result passed to Ck2KeybindCaptureCompletedFn.
enum Ck2KeybindCaptureResult {
    kCk2KeybindCapture_Chosen = 0,
    kCk2KeybindCapture_Cancelled = 1,
    kCk2KeybindCapture_Invalid = 2
};

// Availability ordinals returned by Ck2KeybindApi::Availability.
enum Ck2KeybindAvailability {
    kCk2KeybindAvailability_Unavailable = 0,
    kCk2KeybindAvailability_Available = 1
};

// Synthetic input (InjectKey/InjectText). Key actions are append-only ordinals.
enum Ck2KeybindInjectAction {
    kCk2KeybindInjectAction_Tap = 0,   // KEYDOWN + key state hold, KEYUP on a later pump tick
    kCk2KeybindInjectAction_Down = 1,  // KEYDOWN + held key state until Up
    kCk2KeybindInjectAction_Up = 2     // KEYUP, releases the held key state
};

// Modifier bits for InjectKey (match ck2keybind::ModifierBits order).
enum Ck2KeybindInjectModifier {
    kCk2KeybindInjectMod_Ctrl = 1u << 0,
    kCk2KeybindInjectMod_Alt = 1u << 1,
    kCk2KeybindInjectMod_Shift = 1u << 2
};

// Synthetic mouse injection (InjectMouse). Actions and buttons are append-only ordinals.
enum Ck2KeybindMouseAction {
    kCk2KeybindMouseAction_Move = 0,   // move the virtual pointer and hover at x,y
    kCk2KeybindMouseAction_Click = 1,  // down+up at x,y (clicks times)
    kCk2KeybindMouseAction_Down = 2,   // button down at x,y, held until Up
    kCk2KeybindMouseAction_Up = 3,     // button up at x,y
    kCk2KeybindMouseAction_Wheel = 4   // wheel notch delta at x,y
};

enum Ck2KeybindMouseButton {
    kCk2KeybindMouseButton_Left = 0,
    kCk2KeybindMouseButton_Right = 1,
    kCk2KeybindMouseButton_Middle = 2
};

// Result codes for InjectKey and InjectText (0 is success).
enum Ck2KeybindInjectResult {
    kCk2KeybindInject_Ok = 0,
    kCk2KeybindInject_InvalidKey = 1,    // unknown key name, action or modifier bits
    kCk2KeybindInject_InvalidText = 2,   // empty, too long, NUL or invalid UTF-8
    kCk2KeybindInject_Unavailable = 3,   // plugin not loaded, SDL_PushEvent or pump hook missing
    kCk2KeybindInject_Faulted = 4,       // SDL_PushEvent refused the event, hold table full or fault
    kCk2KeybindInject_InvalidPointer = 5, // bad mouse action, button, clicks or delta
    kCk2KeybindInject_OutOfBounds = 6    // x,y outside the render grid
};

// What an InjectKey/InjectText call pushed. info is optional; when non-null structSize
// must equal sizeof(Ck2KeybindInjectInfo). Pushed counts are SDL events queued by this call;
// scheduledKeyups counts KEYUP events still pending on later pump ticks.
typedef struct Ck2KeybindInjectInfo {
    uint32_t structSize;       // sizeof(Ck2KeybindInjectInfo)
    uint32_t scancode;         // resolved SDL2 scancode (0 for InjectText)
    uint32_t keydownEvents;    // SDL_KEYDOWN events pushed by this call
    uint32_t keyupEvents;      // SDL_KEYUP events pushed by this call
    uint32_t textEvents;       // SDL_TEXTINPUT events pushed by this call
    uint32_t scheduledKeyups;  // KEYUP events pending on later pump ticks
    uint8_t isCharacter;       // 1 when the key also pushes SDL_TEXTINPUT
    uint8_t reserved[3];
} Ck2KeybindInjectInfo;

// What an InjectMouse call accepted. info is optional; when non-null structSize must equal
// sizeof(Ck2KeybindMouseInfo). x,y and renderWidth/renderHeight are client/render pixels
// (origin top-left, the native screenshot grid); events counts SDL mouse events pushed by
// this call; scheduled counts button/wheel events queued for a later pump tick (after the
// engine has refreshed its hovered control from the new pointer position); pointerActive
// is 1 while a synthetic pointer position is active.
typedef struct Ck2KeybindMouseInfo {
    uint32_t structSize;       // sizeof(Ck2KeybindMouseInfo)
    int32_t x;                 // virtual pointer client x
    int32_t y;                 // virtual pointer client y
    int32_t renderWidth;       // client/render grid width used for bounds
    int32_t renderHeight;      // client/render grid height used for bounds
    uint32_t events;           // SDL mouse events pushed by this call
    uint32_t scheduled;        // SDL mouse events queued for a later pump tick
    uint8_t pointerActive;     // 1 while a synthetic pointer position is active
    uint8_t reserved[3];
} Ck2KeybindMouseInfo;

typedef struct Ck2KeybindActionInfo {
    uint32_t structSize;              // sizeof(Ck2KeybindActionInfo), append-only
    uint32_t kind;                    // Ck2KeybindActionKind
    char id[64];                      // "mapmode_realms.shortcut", "engine.camera.up", "mymod_panel"
    char group[192];                  // display path or "multiple" / "Engine" / mod id
    char label[96];                   // fallback label (generator or mod label)
    char defaultChord[48];            // canonical chord, "" unbound
    char currentChord[48];            // override else representative default, "" unbound
    uint8_t isOverride;
    uint8_t divergent;
    uint16_t declarationCount;        // 0 for engine and mod actions
    char property[20];                // "shortcut" / "priority_shortcut" / "custom" / ""
    uint8_t reserved[7];
    uint8_t padding0;                 // explicit pad: source starts at the pinned offset 488
    char source[32];                  // appended: "vanilla" | "ck2keybind" | "<modId>"
} Ck2KeybindActionInfo;

// Borrowed strings; valid for this call only.
typedef struct Ck2KeybindCustomAction {
    uint32_t structSize;              // sizeof(Ck2KeybindCustomAction)
    uint32_t reserved0;               // 0
    const char* id;                   // "<modId>_<name>"
    const char* modId;                // registering mod id
    const char* label;                // display fallback (literal or localisation key)
    const char* defaultChord;         // canonical chord or "" (unbound)
} Ck2KeybindCustomAction;

// Callback signatures. user is the pointer stored in Ck2KeybindCallbacks. All callbacks
// run on the game thread with no plugin lock held and must not call back into the API
// inline; string pointers are valid only while the callback runs.
typedef void (CK2KEYBIND_CALL* Ck2KeybindToggleRequestedFn)(void* user);
typedef void (CK2KEYBIND_CALL* Ck2KeybindCaptureCompletedFn)(void* user, const char* actionId,
                                                             const char* chord,
                                                             uint32_t result);
typedef void (CK2KEYBIND_CALL* Ck2KeybindActionTriggeredFn)(void* user, const char* actionId);
// Fired on the game thread when the native plugin reloads keybinds.json (for example after
// the active user directory changes); the host should refresh its action snapshot.
typedef void (CK2KEYBIND_CALL* Ck2KeybindBindingsChangedFn)(void* user);

typedef struct Ck2KeybindCallbacks {
    uint32_t version;                 // CK2KEYBIND_CALLBACKS_VERSION
    uint32_t structSize;              // sizeof(Ck2KeybindCallbacks)
    void* user;
    Ck2KeybindToggleRequestedFn toggleRequested;
    Ck2KeybindCaptureCompletedFn captureCompleted;
    Ck2KeybindActionTriggeredFn actionTriggered;  // appended; callbacks version 2
    Ck2KeybindBindingsChangedFn bindingsChanged;  // appended; callbacks version 3
} Ck2KeybindCallbacks;

// Flat function table returned by Ck2keybind_GetApi. All functions run on the game
// thread. ActionAt returns 0 for an out-of-range index or a bad structSize and fills a
// copy (no pointers outlive the call). BeginCapture returns a Ck2KeybindResult ordinal
// (0 = capture armed). ToggleChord copies the canonical toggle chord into buffer and
// returns 1 on success, 0 when the buffer is too small or null.
//
// InjectKey pushes synthetic SDL_KEYDOWN/SDL_KEYUP/SDL_TEXTINPUT events into SDL's queue
// and mirrors the held key (and modifier scancodes) in the SDL_GetKeyboardState view while
// held; key is a case-insensitive chord-vocabulary key name (F10, ESCAPE, SPACE, a-z, 0-9,
// LEFT, ...), action is Ck2KeybindInjectAction, modifiers is a bitmask of
// Ck2KeybindInjectModifier. InjectText pushes one SDL_TEXTINPUT per UTF-8 codepoint of a
// non-empty string of at most 1024 bytes. InjectMouse moves a virtual client-pixel pointer
// (origin top-left, same grid as the native screenshot) and pushes synthetic SDL mouse
// events for move/click/down/up/wheel; x,y must be inside the current render grid. It never
// moves the OS cursor. All three return a Ck2KeybindInjectResult and set LastError on
// failure; queued events then flow through the normal SDL_PollEvent path, so the keybind
// menu/capture gates and ck2ui capture/views behave as for real hardware.
typedef struct Ck2KeybindApi {
    uint32_t abiVersion;              // CK2KEYBIND_ABI_VERSION
    uint32_t structSize;              // sizeof(Ck2KeybindApi) at DLL build time
    uint8_t (CK2KEYBIND_CALL* SetCallbacks)(const Ck2KeybindCallbacks* callbacks);
    uint32_t (CK2KEYBIND_CALL* Availability)(void);
    const char* (CK2KEYBIND_CALL* LastError)(void);
    uint32_t (CK2KEYBIND_CALL* ActionCount)(void);
    uint8_t (CK2KEYBIND_CALL* ActionAt)(uint32_t index, Ck2KeybindActionInfo* out);
    uint32_t (CK2KEYBIND_CALL* SetChord)(const char* actionId, const char* chord);
    uint32_t (CK2KEYBIND_CALL* ResetChord)(const char* actionId);
    uint32_t (CK2KEYBIND_CALL* ResetAll)(void);
    uint8_t (CK2KEYBIND_CALL* MenuOpen)(void);
    uint8_t (CK2KEYBIND_CALL* SetMenuOpen)(uint8_t open);
    uint8_t (CK2KEYBIND_CALL* BeginCapture)(const char* actionId);
    void (CK2KEYBIND_CALL* CancelCapture)(void);
    uint8_t (CK2KEYBIND_CALL* ToggleChord)(char* buffer, uint32_t capacity);
    uint32_t (CK2KEYBIND_CALL* RegisterCustomAction)(const Ck2KeybindCustomAction* action);
    uint32_t (CK2KEYBIND_CALL* InjectKey)(const char* key, uint32_t action, uint32_t modifiers,
                                          Ck2KeybindInjectInfo* info);
    uint32_t (CK2KEYBIND_CALL* InjectText)(const char* text, Ck2KeybindInjectInfo* info);
    uint32_t (CK2KEYBIND_CALL* InjectMouse)(int32_t x, int32_t y, uint32_t action,
                                            uint32_t button, uint32_t clicks, int32_t delta,
                                            Ck2KeybindMouseInfo* info);
} Ck2KeybindApi;

// Exported by ck2keybind.dll. Ck2keybind_GetApi returns the process-wide table; the
// host checks abiVersion and structSize before calling members it knows.
CK2KEYBIND_API uint32_t CK2KEYBIND_CALL Ck2keybind_AbiVersion(void);
CK2KEYBIND_API const Ck2KeybindApi* CK2KEYBIND_CALL Ck2keybind_GetApi(void);

CK2KEYBIND_ASSERT_POD(Ck2KeybindActionInfo, "Ck2KeybindActionInfo");
CK2KEYBIND_ASSERT_POD(Ck2KeybindInjectInfo, "Ck2KeybindInjectInfo");
CK2KEYBIND_ASSERT_POD(Ck2KeybindMouseInfo, "Ck2KeybindMouseInfo");
CK2KEYBIND_ASSERT_POD(Ck2KeybindCustomAction, "Ck2KeybindCustomAction");
CK2KEYBIND_ASSERT_POD(Ck2KeybindCallbacks, "Ck2KeybindCallbacks");
CK2KEYBIND_ASSERT_POD(Ck2KeybindApi, "Ck2KeybindApi");

CK2KEYBIND_STATIC_ASSERT(sizeof(Ck2KeybindActionInfo) == 520,
                         "Ck2KeybindActionInfo layout is part of the ABI");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, structSize) == 0,
                         "Ck2KeybindActionInfo::structSize must be first");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, kind) == 4,
                         "Ck2KeybindActionInfo::kind offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, id) == 8,
                         "Ck2KeybindActionInfo::id offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, group) == 72,
                         "Ck2KeybindActionInfo::group offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, label) == 264,
                         "Ck2KeybindActionInfo::label offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, defaultChord) == 360,
                         "Ck2KeybindActionInfo::defaultChord offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, currentChord) == 408,
                         "Ck2KeybindActionInfo::currentChord offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, isOverride) == 456,
                         "Ck2KeybindActionInfo::isOverride offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, divergent) == 457,
                         "Ck2KeybindActionInfo::divergent offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, declarationCount) == 458,
                         "Ck2KeybindActionInfo::declarationCount offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, property) == 460,
                         "Ck2KeybindActionInfo::property offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, reserved) == 480,
                         "Ck2KeybindActionInfo::reserved offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindActionInfo, source) == 488,
                         "Ck2KeybindActionInfo::source is appended last in ABI 1");

CK2KEYBIND_STATIC_ASSERT(sizeof(Ck2KeybindCustomAction) == 40,
                         "Ck2KeybindCustomAction layout is part of the ABI");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCustomAction, structSize) == 0,
                         "Ck2KeybindCustomAction::structSize must be first");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCustomAction, reserved0) == 4,
                         "Ck2KeybindCustomAction::reserved0 offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCustomAction, id) == 8,
                         "Ck2KeybindCustomAction::id offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCustomAction, modId) == 16,
                         "Ck2KeybindCustomAction::modId offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCustomAction, label) == 24,
                         "Ck2KeybindCustomAction::label offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCustomAction, defaultChord) == 32,
                         "Ck2KeybindCustomAction::defaultChord offset");

CK2KEYBIND_STATIC_ASSERT(sizeof(Ck2KeybindInjectInfo) == 28,
                         "Ck2KeybindInjectInfo layout is part of the ABI");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindInjectInfo, structSize) == 0,
                         "Ck2KeybindInjectInfo::structSize must be first");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindInjectInfo, scancode) == 4,
                         "Ck2KeybindInjectInfo::scancode offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindInjectInfo, keydownEvents) == 8,
                         "Ck2KeybindInjectInfo::keydownEvents offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindInjectInfo, keyupEvents) == 12,
                         "Ck2KeybindInjectInfo::keyupEvents offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindInjectInfo, textEvents) == 16,
                         "Ck2KeybindInjectInfo::textEvents offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindInjectInfo, scheduledKeyups) == 20,
                         "Ck2KeybindInjectInfo::scheduledKeyups offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindInjectInfo, isCharacter) == 24,
                         "Ck2KeybindInjectInfo::isCharacter offset");

CK2KEYBIND_STATIC_ASSERT(sizeof(Ck2KeybindMouseInfo) == 32,
                         "Ck2KeybindMouseInfo layout is part of the ABI");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindMouseInfo, structSize) == 0,
                         "Ck2KeybindMouseInfo::structSize must be first");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindMouseInfo, x) == 4,
                         "Ck2KeybindMouseInfo::x offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindMouseInfo, y) == 8,
                         "Ck2KeybindMouseInfo::y offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindMouseInfo, renderWidth) == 12,
                         "Ck2KeybindMouseInfo::renderWidth offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindMouseInfo, renderHeight) == 16,
                         "Ck2KeybindMouseInfo::renderHeight offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindMouseInfo, events) == 20,
                         "Ck2KeybindMouseInfo::events offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindMouseInfo, scheduled) == 24,
                         "Ck2KeybindMouseInfo::scheduled offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindMouseInfo, pointerActive) == 28,
                         "Ck2KeybindMouseInfo::pointerActive offset");

CK2KEYBIND_STATIC_ASSERT(sizeof(Ck2KeybindCallbacks) == 48,
                         "Ck2KeybindCallbacks layout is part of the ABI");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCallbacks, version) == 0,
                         "Ck2KeybindCallbacks::version must be first");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCallbacks, structSize) == 4,
                         "Ck2KeybindCallbacks::structSize offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCallbacks, user) == 8,
                         "Ck2KeybindCallbacks::user offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCallbacks, toggleRequested) == 16,
                         "Ck2KeybindCallbacks::toggleRequested offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCallbacks, captureCompleted) == 24,
                         "Ck2KeybindCallbacks::captureCompleted offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCallbacks, actionTriggered) == 32,
                         "Ck2KeybindCallbacks::actionTriggered is appended in callbacks version 2");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindCallbacks, bindingsChanged) == 40,
                         "Ck2KeybindCallbacks::bindingsChanged is appended in callbacks version 3");

CK2KEYBIND_STATIC_ASSERT(sizeof(Ck2KeybindApi) == 144,
                         "Ck2KeybindApi layout is part of the ABI");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, abiVersion) == 0,
                         "Ck2KeybindApi::abiVersion must be first");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, structSize) == 4,
                         "Ck2KeybindApi::structSize offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, SetCallbacks) == 8,
                         "Ck2KeybindApi::SetCallbacks offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, Availability) == 16,
                         "Ck2KeybindApi::Availability offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, LastError) == 24,
                         "Ck2KeybindApi::LastError offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, ActionCount) == 32,
                         "Ck2KeybindApi::ActionCount offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, ActionAt) == 40,
                         "Ck2KeybindApi::ActionAt offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, SetChord) == 48,
                         "Ck2KeybindApi::SetChord offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, ResetChord) == 56,
                         "Ck2KeybindApi::ResetChord offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, ResetAll) == 64,
                         "Ck2KeybindApi::ResetAll offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, MenuOpen) == 72,
                         "Ck2KeybindApi::MenuOpen offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, SetMenuOpen) == 80,
                         "Ck2KeybindApi::SetMenuOpen offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, BeginCapture) == 88,
                         "Ck2KeybindApi::BeginCapture offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, CancelCapture) == 96,
                         "Ck2KeybindApi::CancelCapture offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, ToggleChord) == 104,
                         "Ck2KeybindApi::ToggleChord offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, RegisterCustomAction) == 112,
                         "Ck2KeybindApi::RegisterCustomAction offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, InjectKey) == 120,
                         "Ck2KeybindApi::InjectKey is appended in ABI 1");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, InjectText) == 128,
                         "Ck2KeybindApi::InjectText offset");
CK2KEYBIND_STATIC_ASSERT(offsetof(Ck2KeybindApi, InjectMouse) == 136,
                         "Ck2KeybindApi::InjectMouse is appended last in ABI 1");

CK2KEYBIND_STATIC_ASSERT(kCk2KeybindKind_Gui == 0 && kCk2KeybindKind_EngineHold == 1 &&
                             kCk2KeybindKind_EngineTap == 2 && kCk2KeybindKind_Mod == 3,
                         "action kind ordinals follow Ck2Net.Api.KeybindKind");
CK2KEYBIND_STATIC_ASSERT(kCk2KeybindResult_Ok == 0 && kCk2KeybindResult_InvalidChord == 1 &&
                             kCk2KeybindResult_NotFound == 2 && kCk2KeybindResult_Reserved == 3 &&
                             kCk2KeybindResult_CaptureBusy == 4 &&
                             kCk2KeybindResult_Unavailable == 5 &&
                             kCk2KeybindResult_Duplicate == 6 &&
                             kCk2KeybindResult_NotAllowed == 7 &&
                             kCk2KeybindResult_Full == 8,
                         "result ordinals follow Ck2Net.Api.KeybindResult");
CK2KEYBIND_STATIC_ASSERT(kCk2KeybindCapture_Chosen == 0 &&
                             kCk2KeybindCapture_Cancelled == 1 &&
                             kCk2KeybindCapture_Invalid == 2,
                         "capture result ordinals follow the managed seam");
CK2KEYBIND_STATIC_ASSERT(kCk2KeybindAvailability_Available == 1 &&
                             kCk2KeybindAvailability_Unavailable == 0,
                         "availability ordinals follow the managed seam");
CK2KEYBIND_STATIC_ASSERT(kCk2KeybindInjectAction_Tap == 0 &&
                             kCk2KeybindInjectAction_Down == 1 &&
                             kCk2KeybindInjectAction_Up == 2,
                         "inject action ordinals follow the managed seam");
CK2KEYBIND_STATIC_ASSERT(kCk2KeybindInjectMod_Ctrl == 1u &&
                             kCk2KeybindInjectMod_Alt == 2u &&
                             kCk2KeybindInjectMod_Shift == 4u,
                         "inject modifier bits follow ck2keybind::ModifierBits");
CK2KEYBIND_STATIC_ASSERT(kCk2KeybindInject_Ok == 0 &&
                             kCk2KeybindInject_InvalidKey == 1 &&
                             kCk2KeybindInject_InvalidText == 2 &&
                             kCk2KeybindInject_Unavailable == 3 &&
                             kCk2KeybindInject_Faulted == 4 &&
                             kCk2KeybindInject_InvalidPointer == 5 &&
                             kCk2KeybindInject_OutOfBounds == 6,
                         "inject result ordinals follow the managed seam");
CK2KEYBIND_STATIC_ASSERT(kCk2KeybindMouseAction_Move == 0 &&
                             kCk2KeybindMouseAction_Click == 1 &&
                             kCk2KeybindMouseAction_Down == 2 &&
                             kCk2KeybindMouseAction_Up == 3 &&
                             kCk2KeybindMouseAction_Wheel == 4,
                         "mouse action ordinals follow the managed seam");
CK2KEYBIND_STATIC_ASSERT(kCk2KeybindMouseButton_Left == 0 &&
                             kCk2KeybindMouseButton_Right == 1 &&
                             kCk2KeybindMouseButton_Middle == 2,
                         "mouse button ordinals follow the managed seam");
