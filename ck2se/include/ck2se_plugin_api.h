// The plugin ABI: nothing crosses as STL, every struct is standard-layout and append-only.
#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "ck2se_hook.h"

#if !defined(_WIN32)
#error "CK2SE is a Windows x64 project"
#endif
static_assert(sizeof(void*) == 8, "CK2SE plugins are x64 only");
static_assert(sizeof(std::uint32_t) == 4, "uint32 must be exactly 32 bits");

#define CK2SE_PLUGIN_EXPORT extern "C" __declspec(dllexport)

constexpr std::uint32_t MakeVersion(std::uint32_t major, std::uint32_t minor,
                                    std::uint32_t patch, std::uint32_t build) noexcept {
    return (major << 24) | (minor << 16) | (patch << 8) | build;
}

constexpr std::uint32_t VersionMajor(std::uint32_t version) noexcept { return version >> 24; }
constexpr std::uint32_t VersionMinor(std::uint32_t version) noexcept {
    return (version >> 16) & 0xFFu;
}
constexpr std::uint32_t VersionPatch(std::uint32_t version) noexcept {
    return (version >> 8) & 0xFFu;
}
constexpr std::uint32_t VersionBuild(std::uint32_t version) noexcept { return version & 0xFFu; }

// A plugin's minimumCk2seVersion is checked against this; an older core refuses it.
inline constexpr std::uint32_t kCk2seVersion = MakeVersion(0, 5, 0, 0);

inline constexpr std::uint32_t kCk2RuntimeVersion = MakeVersion(3, 3, 3, 0);

// 0 is a valid handle; kPluginHandle_Invalid (all ones) is the only invalid value.
using PluginHandle = std::uint32_t;
inline constexpr PluginHandle kPluginHandle_Invalid = 0xFFFFFFFFu;

inline constexpr std::uint32_t kInterface_Logging = 1;
inline constexpr std::uint32_t kInterface_Messaging = 2;
// Installs a detour at a CK2AL id; see ck2se_hook.h for the refusals.
inline constexpr std::uint32_t kInterface_Trampoline = 3;
// Reserved; answers nullptr until the script surface ships.
inline constexpr std::uint32_t kInterface_Script = 4;
// Reads a global, vtable or table; answers nullptr in log-only mode.
inline constexpr std::uint32_t kInterface_AddressLibrary = 5;
// The game's resolved user directory, honouring -userdir= and userdir.txt. v2 appends the live
// active user directory the game mounts when enabled mods carry user_dir.
inline constexpr std::uint32_t kInterface_UserDirectory = 6;
// The plugin's own <dll base name>.json; a missing or invalid file is not a load failure.
inline constexpr std::uint32_t kInterface_Config = 7;
// The save/load observer: one callback per event on the game's save and load paths.
inline constexpr std::uint32_t kInterface_SaveEvents = 10;

inline constexpr std::uint32_t kInterfaceVersion_Logging = 1;
inline constexpr std::uint32_t kInterfaceVersion_Messaging = 1;
// v2 appends InstallByAddress; sharing a target adds listeners, not a version.
inline constexpr std::uint32_t kInterfaceVersion_Trampoline = 2;
inline constexpr std::uint32_t kInterfaceVersion_AddressLibrary = 1;
// v2 appends GetActiveUserDirectory.
inline constexpr std::uint32_t kInterfaceVersion_UserDirectory = 2;
inline constexpr std::uint32_t kInterfaceVersion_Config = 1;
inline constexpr std::uint32_t kInterfaceVersion_SaveEvents = 1;

// Sent by the extender itself; plugins never need to fake these.
inline constexpr std::uint32_t kMessage_PostLoad = 0;
inline constexpr std::uint32_t kMessage_PostPostLoad = 1;

// Defined but not emitted: the core has no detour on CEvent::Fire or COnAction::Fire yet.
inline constexpr std::uint32_t kMessage_OnActionFired = 2;
inline constexpr std::uint32_t kMessage_EventFired = 3;
inline constexpr std::uint32_t kMessage_OptionChosen = 4;

// Plugin-to-plugin messages must use ids at or above this one.
inline constexpr std::uint32_t kMessage_UserFirst = 0x10000;

inline constexpr const char kSender_Ck2se[] = "CK2SE";

struct Ck2seMessage {
    PluginHandle sender;      // originating plugin, or kPluginHandle_Invalid for CK2SE
    std::uint32_t messageType;
    std::uint32_t dataLength; // bytes in data, 0 when there is no payload
    void* data;               // non-owning; valid only for the duration of the callback
};

// Runs on the dispatching thread; must not throw.
using Ck2seMessageCallback = void (*)(const Ck2seMessage* message);

struct Ck2seLoggingInterface {
    std::uint32_t interfaceVersion;

// One line to the dated core log tagged with the plugin's name; 2047 bytes maximum.
    void (*Log)(PluginHandle plugin, std::uint32_t level, const char* format, ...);
};

inline constexpr std::uint32_t kLogLevel_Info = 0;
inline constexpr std::uint32_t kLogLevel_Warn = 1;
inline constexpr std::uint32_t kLogLevel_Error = 2;

struct Ck2seMessagingInterface {
    std::uint32_t interfaceVersion;

// Registers handler for messages from `sender`; call during Ck2sePlugin_Load.
    bool (*RegisterListener)(PluginHandle listener, const char* sender,
                             Ck2seMessageCallback handler);

// Sends now; only valid inside Load or a callback; extender-reserved ids are refused.
    bool (*Dispatch)(PluginHandle sender, std::uint32_t messageType, void* data,
                     std::uint32_t dataLength, const char* receiver);
};

// A target is patched once; each install adds a listener and returns its own handle.
struct Ck2seTrampolineInterface {
    std::uint32_t interfaceVersion;

// Patches id to jump to detour; false when unknown or unpatchable, reason in the core log.
    bool (*InstallByID)(PluginHandle plugin, std::uint64_t id, void* detour,
                        ck2se::HookHandle* out);

// Removes one listener; the patch is restored only when the last one on the target leaves.
    bool (*Uninstall)(PluginHandle plugin, const ck2se::HookHandle* handle);

// Install at an arbitrary address; the core does not verify what target points at.
    bool (*InstallByAddress)(PluginHandle plugin, void* target, void* detour,
                             ck2se::HookHandle* out_handle);
};

// Ids come from the CK2AL manifest and are stable across builds; the addresses are not.
struct Ck2seAddressLibraryInterface {
    std::uint32_t interfaceVersion;

// 0 means "cannot proceed": unknown id, no library, or host stamp mismatch.
    std::uintptr_t (*LookupByID)(std::uint64_t id);
};

// Do not build the Documents path yourself: the game honours -userdir= and userdir.txt.
struct Ck2seUserDirectoryInterface {
    std::uint32_t interfaceVersion;

// The CK2 user directory (the base user dir: mod discovery and config live here); append a file
// name to it.
    std::uint32_t (*GetUserDirectory)(char* buffer, std::uint32_t capacity);

    std::uint32_t (*GetModDirectory)(char* buffer, std::uint32_t capacity);

// The engine's live active user directory, read fresh from the game's published value: after the
// app is built this includes the enabled mods' user_dir mount (the folder save games resolve
// under); before it equals GetUserDirectory. Call on the game thread after the game is past its
// mod mount. 0 when the game has not published an existing directory.
    std::uint32_t (*GetActiveUserDirectory)(char* buffer, std::uint32_t capacity);
};

// The plugin's own <dll base name>.json, read once at load.
struct Ck2seConfigInterface {
    std::uint32_t interfaceVersion;

// Writes a NUL-terminated value when it fits; false when absent or too small.
    bool (*GetString)(PluginHandle plugin, const char* key, char* out, std::uint32_t capacity);

// A JSON integer; an integral float counts. False for a string, boolean or miss.
    bool (*GetInt)(PluginHandle plugin, const char* key, std::int64_t* out);

// A JSON boolean; false for anything else or a miss.
    bool (*GetBool)(PluginHandle plugin, const char* key, bool* out);

// The file actually used, UTF-8, with the UserDirectory convention.
    std::uint32_t (*GetSourcePath)(PluginHandle plugin, char* buffer, std::uint32_t capacity);
};

// Save and load events, from the game's serialisers and named-save call.
inline constexpr std::uint32_t kSaveEvent_Serialiser = 1;       // save serialiser entry
inline constexpr std::uint32_t kSaveEvent_MagicSerialiser = 2;  // magic serialiser entry
inline constexpr std::uint32_t kSaveEvent_Written = 3;          // named-save call return
inline constexpr std::uint32_t kSaveEvent_LoadBegin = 4;        // load entry
inline constexpr std::uint32_t kSaveEvent_LoadEnd = 5;          // payload loader return
inline constexpr std::uint32_t kSaveEvent_AutoWritten = 6;      // autosave body return

inline constexpr std::uint32_t kSaveFlag_PathTruncated = 1;
inline constexpr std::uint32_t kSaveFlag_NoWriteDir = 2;
inline constexpr std::uint32_t kSaveFlag_WorldUnreadable = 4;
inline constexpr std::uint32_t kSaveFlag_SerialUnreadable = 8;
inline constexpr std::uint32_t kSaveFlag_PathUnreadable = 16;

struct Ck2seSaveEvent {
    std::uint32_t event;        // kSaveEvent_*
    std::uint32_t flags;        // kSaveFlag_*
    std::int32_t result;        // hooked call's return for the return events, else 0
    std::int32_t serial;        // world+0x434 at the event; 0 when unreadable
    std::uint32_t ironman;      // world+0x500, a byte read as 0 or 1
    std::uint32_t reserved;     // 0
    std::uint64_t world;        // 0 when unreadable
    const char* stream_path;    // the relative path the game handed the writer/loader, UTF-8
    const char* save_name;      // basename of stream_path
    const char* write_dir;      // PHYSFS_getWriteDir() at the event, UTF-8
    const char* resolved_path;  // write_dir joined with stream_path
};

// Runs inside the hooked game call. Never store the event or its strings.
using Ck2seSaveEventCallback = void (*)(const Ck2seSaveEvent* event);

struct Ck2seSaveEventsInterface {
    std::uint32_t interfaceVersion;

// Registers one observer; call during Ck2sePlugin_Load.
    bool (*Register)(PluginHandle plugin, Ck2seSaveEventCallback callback);
};

struct Ck2seInterface {
// Same value as kCk2seVersion at the time the core was built.
    std::uint32_t ck2seVersion;
// The packed CK2 version of the host the core is running in.
    std::uint32_t runtimeVersion;

// Borrowed for the process lifetime; nullptr when this core lacks the id.
    void* (*QueryInterface)(std::uint32_t interfaceId);

// Valid only inside Ck2sePlugin_Load and messaging callbacks; cache it there.
    PluginHandle (*GetPluginHandle)(void);
};

inline constexpr std::uint32_t kCk2sePluginVersionDataVersion = 1;
inline constexpr std::size_t kPluginNameMax = 256;
inline constexpr std::size_t kPluginAuthorMax = 128;

// A plugin declares up to 16 supported CK2 builds, zero-terminated.
inline constexpr std::size_t kCompatibleBuildsMax = 16;

// Read before Load; a newer dataVersion is refused.
struct Ck2sePluginVersionData {
    std::uint32_t dataVersion;           // = kCk2sePluginVersionDataVersion
    std::uint32_t pluginVersion;         // packed with MakeVersion
    std::uint32_t minimumCk2seVersion;   // packed; core must be >= this
    std::uint32_t compatibleBuilds[kCompatibleBuildsMax];
    char name[kPluginNameMax];           // NUL-terminated when shorter than max
    char author[kPluginAuthorMax];       // informational only
};

// Both exports are required. Return false to decline; do not call the game before true.
using Ck2sePluginLoadFn = bool (*)(const Ck2seInterface* ck2se);

static_assert(std::is_standard_layout_v<Ck2seMessage>, "Ck2seMessage must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seMessage>,
              "Ck2seMessage must be trivially copyable");
static_assert(sizeof(Ck2seMessage) == 24, "Ck2seMessage layout is part of the ABI");
static_assert(offsetof(Ck2seMessage, sender) == 0x00, "Ck2seMessage::sender offset");
static_assert(offsetof(Ck2seMessage, messageType) == 0x04, "Ck2seMessage::messageType offset");
static_assert(offsetof(Ck2seMessage, dataLength) == 0x08, "Ck2seMessage::dataLength offset");
static_assert(offsetof(Ck2seMessage, data) == 0x10, "Ck2seMessage::data offset");

static_assert(std::is_standard_layout_v<Ck2seLoggingInterface>,
              "Ck2seLoggingInterface must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seLoggingInterface>,
              "Ck2seLoggingInterface must be trivially copyable");
static_assert(sizeof(Ck2seLoggingInterface) == 16, "logging interface layout is part of the ABI");
static_assert(offsetof(Ck2seLoggingInterface, interfaceVersion) == 0x00,
              "logging interfaceVersion must be first");
static_assert(offsetof(Ck2seLoggingInterface, Log) == 0x08,
              "logging Log must follow the version");

static_assert(std::is_standard_layout_v<Ck2seMessagingInterface>,
              "Ck2seMessagingInterface must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seMessagingInterface>,
              "Ck2seMessagingInterface must be trivially copyable");
static_assert(sizeof(Ck2seMessagingInterface) == 24,
              "messaging interface layout is part of the ABI");
static_assert(offsetof(Ck2seMessagingInterface, interfaceVersion) == 0x00,
              "messaging interfaceVersion must be first");
static_assert(offsetof(Ck2seMessagingInterface, RegisterListener) == 0x08,
              "messaging RegisterListener must follow the version");
static_assert(offsetof(Ck2seMessagingInterface, Dispatch) == 0x10,
              "messaging Dispatch must follow RegisterListener");

static_assert(std::is_standard_layout_v<Ck2seTrampolineInterface>,
              "Ck2seTrampolineInterface must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seTrampolineInterface>,
              "Ck2seTrampolineInterface must be trivially copyable");
static_assert(sizeof(Ck2seTrampolineInterface) == 32,
              "trampoline interface layout is part of the ABI");
static_assert(offsetof(Ck2seTrampolineInterface, interfaceVersion) == 0x00,
              "trampoline interfaceVersion must be first");
static_assert(offsetof(Ck2seTrampolineInterface, InstallByID) == 0x08,
              "trampoline InstallByID must follow the version");
static_assert(offsetof(Ck2seTrampolineInterface, Uninstall) == 0x10,
              "trampoline Uninstall must follow InstallByID");
static_assert(offsetof(Ck2seTrampolineInterface, InstallByAddress) == 0x18,
              "trampoline InstallByAddress is appended last, as the ABI requires");

static_assert(std::is_standard_layout_v<Ck2seAddressLibraryInterface>,
              "Ck2seAddressLibraryInterface must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seAddressLibraryInterface>,
              "Ck2seAddressLibraryInterface must be trivially copyable");
static_assert(sizeof(Ck2seAddressLibraryInterface) == 16,
              "address library interface layout is part of the ABI");
static_assert(offsetof(Ck2seAddressLibraryInterface, interfaceVersion) == 0x00,
              "address library interfaceVersion must be first");
static_assert(offsetof(Ck2seAddressLibraryInterface, LookupByID) == 0x08,
              "address library LookupByID must follow the version");

static_assert(std::is_standard_layout_v<Ck2seUserDirectoryInterface>,
              "Ck2seUserDirectoryInterface must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seUserDirectoryInterface>,
              "Ck2seUserDirectoryInterface must be trivially copyable");
static_assert(sizeof(Ck2seUserDirectoryInterface) == 32,
              "user directory interface layout is part of the ABI");
static_assert(offsetof(Ck2seUserDirectoryInterface, interfaceVersion) == 0x00,
              "user directory interfaceVersion must be first");
static_assert(offsetof(Ck2seUserDirectoryInterface, GetUserDirectory) == 0x08,
              "user directory GetUserDirectory must follow the version");
static_assert(offsetof(Ck2seUserDirectoryInterface, GetModDirectory) == 0x10,
              "user directory GetModDirectory must follow GetUserDirectory");
static_assert(offsetof(Ck2seUserDirectoryInterface, GetActiveUserDirectory) == 0x18,
              "user directory GetActiveUserDirectory is appended last, as the ABI requires");

static_assert(std::is_standard_layout_v<Ck2seConfigInterface>,
              "Ck2seConfigInterface must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seConfigInterface>,
              "Ck2seConfigInterface must be trivially copyable");
static_assert(sizeof(Ck2seConfigInterface) == 40,
              "config interface layout is part of the ABI");
static_assert(offsetof(Ck2seConfigInterface, interfaceVersion) == 0x00,
              "config interfaceVersion must be first");
static_assert(offsetof(Ck2seConfigInterface, GetString) == 0x08,
              "config GetString must follow the version");
static_assert(offsetof(Ck2seConfigInterface, GetInt) == 0x10,
              "config GetInt must follow GetString");
static_assert(offsetof(Ck2seConfigInterface, GetBool) == 0x18,
              "config GetBool must follow GetInt");
static_assert(offsetof(Ck2seConfigInterface, GetSourcePath) == 0x20,
              "config GetSourcePath is appended last, as the ABI requires");

static_assert(std::is_standard_layout_v<Ck2seSaveEvent>,
              "Ck2seSaveEvent must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seSaveEvent>,
              "Ck2seSaveEvent must be trivially copyable");
static_assert(sizeof(Ck2seSaveEvent) == 0x40, "save event layout is part of the ABI");
static_assert(offsetof(Ck2seSaveEvent, event) == 0x00, "save event event offset");
static_assert(offsetof(Ck2seSaveEvent, flags) == 0x04, "save event flags offset");
static_assert(offsetof(Ck2seSaveEvent, result) == 0x08, "save event result offset");
static_assert(offsetof(Ck2seSaveEvent, serial) == 0x0C, "save event serial offset");
static_assert(offsetof(Ck2seSaveEvent, ironman) == 0x10, "save event ironman offset");
static_assert(offsetof(Ck2seSaveEvent, reserved) == 0x14, "save event reserved offset");
static_assert(offsetof(Ck2seSaveEvent, world) == 0x18, "save event world offset");
static_assert(offsetof(Ck2seSaveEvent, stream_path) == 0x20,
              "save event stream_path offset");
static_assert(offsetof(Ck2seSaveEvent, save_name) == 0x28, "save event save_name offset");
static_assert(offsetof(Ck2seSaveEvent, write_dir) == 0x30, "save event write_dir offset");
static_assert(offsetof(Ck2seSaveEvent, resolved_path) == 0x38,
              "save event resolved_path offset");

static_assert(std::is_standard_layout_v<Ck2seSaveEventsInterface>,
              "Ck2seSaveEventsInterface must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seSaveEventsInterface>,
              "Ck2seSaveEventsInterface must be trivially copyable");
static_assert(sizeof(Ck2seSaveEventsInterface) == 16,
              "save events interface layout is part of the ABI");
static_assert(offsetof(Ck2seSaveEventsInterface, interfaceVersion) == 0x00,
              "save events interfaceVersion must be first");
static_assert(offsetof(Ck2seSaveEventsInterface, Register) == 0x08,
              "save events Register must follow the version");

static_assert(std::is_standard_layout_v<Ck2seInterface>, "Ck2seInterface must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2seInterface>,
              "Ck2seInterface must be trivially copyable");
static_assert(sizeof(Ck2seInterface) == 24, "Ck2seInterface layout is part of the ABI");
static_assert(offsetof(Ck2seInterface, ck2seVersion) == 0x00, "ck2seVersion offset");
static_assert(offsetof(Ck2seInterface, runtimeVersion) == 0x04, "runtimeVersion offset");
static_assert(offsetof(Ck2seInterface, QueryInterface) == 0x08, "QueryInterface offset");
static_assert(offsetof(Ck2seInterface, GetPluginHandle) == 0x10, "GetPluginHandle offset");

static_assert(std::is_standard_layout_v<Ck2sePluginVersionData>,
              "Ck2sePluginVersionData must be standard-layout");
static_assert(std::is_trivially_copyable_v<Ck2sePluginVersionData>,
              "Ck2sePluginVersionData must be trivially copyable");
static_assert(sizeof(Ck2sePluginVersionData) == 460,
              "version data 1 layout is fixed; append-only changes need a dataVersion bump");
static_assert(offsetof(Ck2sePluginVersionData, dataVersion) == 0x000, "dataVersion offset");
static_assert(offsetof(Ck2sePluginVersionData, pluginVersion) == 0x004, "pluginVersion offset");
static_assert(offsetof(Ck2sePluginVersionData, minimumCk2seVersion) == 0x008,
              "minimumCk2seVersion offset");
static_assert(offsetof(Ck2sePluginVersionData, compatibleBuilds) == 0x00C,
              "compatibleBuilds offset");
static_assert(offsetof(Ck2sePluginVersionData, name) == 0x04C, "name offset");
static_assert(offsetof(Ck2sePluginVersionData, author) == 0x14C, "author offset");
