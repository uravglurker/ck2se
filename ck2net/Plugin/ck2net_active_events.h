// Active displayed event state: the GET /game/events/active flat read buffer, the opaque
// per-window token table and the POST /game/events/choice selection path (ABI words 169/170).
// Engine-free core: the plugin supplies the live addresses and function pointers through
// ActiveEventRuntime; the off-game tests supply stand-in buffers and sinks.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ck2net {

constexpr int kActiveEventsBufferVersion = 1;
constexpr int kActiveEventsTooltipsBufferVersion = 2;
constexpr int kActiveEventMaxOptions = 4;
constexpr int kActiveEventMaxEvents = 32;
constexpr int kActiveEventStringMax = 4096;

// One option in the flat buffer. displayIndex is the on-screen 0-based position (the HTTP index);
// rawIndex is the engine's 0-based option vector index parsed from the button instance name, or -1
// for a default acknowledgement choice (the drawn Message_Ok / succession proceed_button of a window
// with no scripted option buttons).
struct ActiveEventOptionRecord {
    int displayIndex;
    int rawIndex;
    int textOffset;     // NUL-terminated UTF-8 at this byte offset from the buffer start
    int tooltipOffset;  // ReadActiveEvents: reserved 0. ReadActiveEventsWithTooltips: -1 omitted,
                        // else NUL-terminated UTF-8 tooltip text at this offset
};
static_assert(sizeof(ActiveEventOptionRecord) == 16,
              "ActiveEventOptionRecord is the ABI wire shape");

// One displayed event in the flat buffer. All fields are plain ints; string offsets are from the
// buffer start and -1 marks an omitted/unknown field (title/description/token are always present).
struct ActiveEventRecord {
    int tokenOffset;
    int eventNameOffset;      // -1 omitted (no engine or host identity)
    int eventId;              // -1 omitted (no engine or host identity)
    int kind;                 // -1 omitted; 0..7 engine kind
    int windowVariant;        // -1 omitted; window+0x7b0 (0 for normal events)
    int characterId;          // -1 omitted
    int characterNameOffset;  // -1 omitted
    int provinceId;           // -1 omitted
    int titleOffset;
    int descriptionOffset;
    int optionCount;          // 0..kActiveEventMaxOptions
    int reserved;
    ActiveEventOptionRecord options[kActiveEventMaxOptions];
};
static_assert(sizeof(ActiveEventRecord) == 112, "ActiveEventRecord is the ABI wire shape");

struct ActiveEventsHeader {
    int version;     // kActiveEventsBufferVersion
    int recordSize;  // sizeof(ActiveEventRecord)
    int eventCount;
    int reserved;
};
static_assert(sizeof(ActiveEventsHeader) == 16, "ActiveEventsHeader is the ABI wire shape");

// ReadActiveEvents status byte (ABI word 169).
constexpr unsigned char kActiveEventsOk = 0;
constexpr unsigned char kActiveEventsLauncher = 1;
constexpr unsigned char kActiveEventsMainMenu = 2;
constexpr unsigned char kActiveEventsPhaseUnknown = 3;
constexpr unsigned char kActiveEventsBufferTooSmall = 4;
constexpr unsigned char kActiveEventsUnavailable = 5;

// SelectActiveEventOption status byte (ABI word 170).
constexpr unsigned char kActiveChoiceSelected = 0;
constexpr unsigned char kActiveChoiceLauncher = 1;
constexpr unsigned char kActiveChoiceMainMenu = 2;
constexpr unsigned char kActiveChoicePhaseUnknown = 3;
constexpr unsigned char kActiveChoiceStale = 4;
constexpr unsigned char kActiveChoiceOutOfRange = 5;
constexpr unsigned char kActiveChoiceEngine = 6;

constexpr int kActiveEventRuntimeVersion = 4;

// The live engine surface the core needs, supplied once by the plugin at Load (or by a test
// stand-in). Every pointer is resolved through CK2AL/RVA by the caller; none is compiled in.
struct ActiveEventRuntime {
    int version;  // kActiveEventRuntimeVersion
    // Reads the phase on the game thread; fills world/idler only for phase 3 (inGame).
    // Returns the GameStatusRead phase code: 0 unknown, 1 launcher, 2 mainMenu, 3 inGame.
    int (*sessionPointers)(void** outWorld, void** outIdler);
    void* eventWindowVtable;    // 0x141063A48 event window (0x7d8)
    void* instantTextBoxVtable; // 0x1410DE578 instantTextBox (0x1b8)
    void* guiWindowVtable;      // 0x1410E7B58 windowType object (child accessors)
    void* guiButtonVtable;      // 0x1410E6A90 guiButtonType control
    void* contextVtable;        // 0x140FF6C78 evaluation context
    void* successionViewVtable; // 0x14108D470 succession dialog view (idler+0x6728)
    void* (*allocate)(std::size_t size);  // operator_new 0x140DC423C
    // FUN_1406CB940(cmd, event, context, rawOptionIndex, instanceSerial).
    void* (*createCommand)(void* cmd, void* event, void* context, int rawOption, int serial);
    // FUN_140C3AE70(session, cmd): hand the command to the session transport (frees it on refusal).
    void (*enqueueCommand)(void* session, void* cmd);
    // FUN_1406F3D70(window): the Message_Ok click callback bound to the window's Message_Ok
    // delegate (window+0x350, wired by the event-window builder). Clears window+0x168 and runs
    // the variant 1..6 creation command when present.
    void (*messageOkClick)(void* window);
    void (*log)(int level, const char* text);
    // FUN_1406C7520(event, outString, context, rawIndex): builds the option tooltip string the
    // hover callback renders (calls FUN_1406D0D70). Null = tooltips fail closed (omitted).
    void* (*eventOptionTooltip)(void* event, void* outString, void* context, int rawIndex);
    // FUN_1400AF430: release an engine-built MSVC std::string (frees the heap buffer).
    void (*destroyEngineString)(void* string);
    // Copies the registered script id (e.g. "casper.6", truncated to the buffer capacity) and
    // numeric id of an event object the host built at runtime (the plugin's event table), for a
    // displayed window whose engine +0x280/+0x2a0 the script loader never wrote. Returns false
    // when the object is not a host-built event. Null = such windows keep event/eventId omitted.
    bool (*hostEventIdentity)(const void* event, char* outName, int outNameCapacity, int* outId);
};

// Copies the runtime into the core. Null clears it (every read answers unavailable).
void SetActiveEventRuntime(const ActiveEventRuntime* runtime) noexcept;

// ABI word 169. Runs on the game thread. Returns a status byte; when ok or buffer-too-small,
// *outWrittenBytes is the byte count needed/written and *outEventCount the displayed event count.
unsigned char __cdecl ReadActiveEvents(void* outBuffer, int outCapacity, int* outWrittenBytes,
                                       int* outEventCount) noexcept;

// ABI word 186. The ReadActiveEvents buffer with buffer version 2: each option record's fourth
// int is tooltipOffset (-1 omitted, else UTF-8 tooltip text offset), built on the game thread
// through FUN_1406C7520 for every scripted option. Unresolved builder: every tooltip omitted.
unsigned char __cdecl ReadActiveEventsWithTooltips(void* outBuffer, int outCapacity,
                                                   int* outWrittenBytes,
                                                   int* outEventCount) noexcept;

// ABI word 170. Runs on the game thread. displayOptionIndex is the HTTP display index.
unsigned char __cdecl SelectActiveEventOption(const char* tokenUtf8,
                                              int displayOptionIndex) noexcept;

// Shared engine event-wait read for pausedByEvent: 1 when the engine's
// event-wait stop is active (single-player byte idler+0x328 == 0, valid active player and the live
// waiting-event-window counter idler+0x16c8 > 0), 0 inGame otherwise, -1 phase not inGame or the
// cells unreadable.
int ActiveEventWaitState() noexcept;

// Test seam: drops the token table and the remembered world/idler generation, keeping the
// monotonic token sequence so tokens are never reused. The runtime stays installed.
void ResetActiveEventState() noexcept;

}  // namespace ck2net
