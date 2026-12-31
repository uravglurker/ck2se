#include "save_hook.h"

#include "ck2se_hook.h"
#include "log.h"
#include "hook_internal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ck2se {
namespace {

constexpr std::uint64_t kIdSerialiser = 22048ull;       // 0x140C369D0
constexpr std::uint64_t kIdMagicSerialiser = 22049ull;  // 0x140C36F10
constexpr std::uint64_t kIdSaveCall = 12269ull;         // 0x140680E40
constexpr std::uint64_t kIdConsoleSave = 12270ull;      // 0x140681100
constexpr std::uint64_t kIdAutoSave = 12069ull;         // 0x14065B490
constexpr std::uint64_t kIdLoadBegin = 13709ull;        // 0x14077E900
constexpr std::uint64_t kIdLoadPayload = 13711ull;      // 0x14077ED90

// world+0x434 is the event counter, world+0x500 the ironman byte.
constexpr std::uintptr_t kWorldGlobalRva = 0x1666CA0;  // DAT_141666CA0
constexpr std::uintptr_t kSerialOffset = 0x434;
constexpr std::uintptr_t kIronmanOffset = 0x500;

constexpr std::size_t kPathMax = 512;
constexpr std::size_t kNameMax = 128;
constexpr std::size_t kDirMax = 512;
constexpr std::size_t kResolvedMax = 1024;
constexpr std::size_t kMaxListeners = 16;
constexpr std::size_t kPluginNameMax = 64;
constexpr std::size_t kMaxGameString = 4096;
constexpr std::size_t kMaxGameCapacity = 0x10000;

// Runs a fault-tolerant region without the hook guard armed: its first-chance VEH would
// otherwise treat the fault as a detour fault and jump to recover_call before the region's
// own __try/__except fallback could see it.
class GuardSuspendedScope {
public:
    GuardSuspendedScope() noexcept : armed_(hook_detail::suspend_guard()) {}
    ~GuardSuspendedScope() noexcept { hook_detail::restore_guard(armed_); }
    GuardSuspendedScope(const GuardSuspendedScope&) = delete;
    GuardSuspendedScope& operator=(const GuardSuspendedScope&) = delete;

private:
    std::uint32_t armed_;
};

template <typename Callable>
auto RunFaultTolerant(Callable&& callable) -> decltype(callable()) {
    GuardSuspendedScope suspended;
    return callable();
}

bool ReadGameString(const void* object, std::size_t offset, char* out,
                    std::size_t capacity, std::uint32_t* out_length,
                    bool* out_truncated) {
    if (out == nullptr || capacity == 0) return false;
    out[0] = '\0';
    if (out_length != nullptr) *out_length = 0;
    if (out_truncated != nullptr) *out_truncated = false;
    if (object == nullptr) return false;
    if ((reinterpret_cast<std::uintptr_t>(object) & 7u) != 0) return false;

    const auto* string = static_cast<const std::uint8_t*>(object) + offset;
    std::uint64_t size = 0;
    std::uint64_t string_capacity = 0;
    const char* data = nullptr;
    std::size_t copy = 0;
    __try {
        std::memcpy(&size, string + 0x10, sizeof(size));
        std::memcpy(&string_capacity, string + 0x18, sizeof(string_capacity));
        if (string_capacity < 15 || size > string_capacity ||
            size > kMaxGameString || string_capacity > kMaxGameCapacity) {
            return false;
        }
        if (string_capacity > 15) {
            std::memcpy(&data, string, sizeof(data));
        } else {
            data = reinterpret_cast<const char*>(string);
        }
        if (size > 0 && data == nullptr) return false;
        if (size == 0) return true;

        copy = static_cast<std::size_t>(size);
        if (copy > capacity - 1) {
            copy = capacity - 1;
            if (out_truncated != nullptr) *out_truncated = true;
        }
        for (std::size_t index = 0; index < copy; ++index) out[index] = data[index];
        out[copy] = '\0';
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = '\0';
        return false;
    }
    if (out_length != nullptr) *out_length = static_cast<std::uint32_t>(copy);
    return true;
}

std::size_t TextLength(const char* text) noexcept {
    std::size_t length = 0;
    if (text == nullptr) return 0;
    while (text[length] != '\0') ++length;
    return length;
}

void CopyText(char* out, std::size_t capacity, const char* source,
              std::size_t length) noexcept {
    if (out == nullptr || capacity == 0) return;
    std::size_t copy = length;
    if (copy > capacity - 1) copy = capacity - 1;
    for (std::size_t index = 0; index < copy; ++index) out[index] = source[index];
    out[copy] = '\0';
}

void SaveNameOf(const char* path, char* out, std::size_t capacity) noexcept {
    if (out == nullptr || capacity == 0) return;
    out[0] = '\0';
    if (path == nullptr) return;
    const char* leaf = path;
    for (const char* cursor = path; *cursor != '\0'; ++cursor) {
        if (*cursor == '/' || *cursor == '\\') leaf = cursor + 1;
    }
    CopyText(out, capacity, leaf, TextLength(leaf));
}

void ResolvedPathOf(const char* write_dir, const char* relative, char* out,
                    std::size_t capacity, bool* truncated) noexcept {
    if (out == nullptr || capacity == 0) return;
    out[0] = '\0';
    if (truncated != nullptr) *truncated = false;
    if (relative == nullptr) return;

    const std::size_t dir_length = TextLength(write_dir);
    const std::size_t relative_length = TextLength(relative);
    if (dir_length == 0) {
        if (relative_length >= capacity) {
            CopyText(out, capacity, relative, relative_length);
            if (truncated != nullptr) *truncated = true;
        } else {
            CopyText(out, capacity, relative, relative_length);
        }
        return;
    }

    const bool needs_separator =
        write_dir[dir_length - 1] != '/' && write_dir[dir_length - 1] != '\\';
    const std::size_t total = dir_length + (needs_separator ? 1 : 0) + relative_length;
    if (total >= capacity && truncated != nullptr) *truncated = true;

    std::size_t at = 0;
    for (; at < dir_length && at + 1 < capacity; ++at) out[at] = write_dir[at];
    if (needs_separator && at + 1 < capacity) out[at++] = '/';
    for (std::size_t index = 0; index < relative_length && at + 1 < capacity; ++index) {
        out[at++] = relative[index];
    }
    out[at] = '\0';
}

struct World {
    void* pointer;
    std::int32_t serial;
    std::uint32_t ironman;
    std::uint32_t flags;
};

World ReadWorld(void* world) {
    World result{world, 0, 0, 0};
    if (world == nullptr) {
        result.flags = kSaveFlag_WorldUnreadable | kSaveFlag_SerialUnreadable;
        return result;
    }
    __try {
        const auto* base = static_cast<const std::uint8_t*>(world);
        result.serial = *reinterpret_cast<const std::int32_t*>(base + kSerialOffset);
        result.ironman =
            (*reinterpret_cast<const std::uint8_t*>(base + kIronmanOffset) != 0) ? 1u : 0u;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        result.serial = 0;
        result.ironman = 0;
        result.flags = kSaveFlag_SerialUnreadable;
    }
    return result;
}

struct Listener {
    PluginHandle plugin;
    Ck2seSaveEventCallback callback;
    char name[kPluginNameMax];
    bool used;
};

struct Installed {
    HookHandle handle;
    bool active;
};

Listener g_listeners[kMaxListeners] = {};
Installed g_installed[7] = {};
SaveHookAddresses g_addresses{};
bool g_started = false;
bool g_use_stand_in_write_dir = false;
char g_stand_in_write_dir[kDirMax] = {};
char g_last_error[256] = {};
SRWLOCK g_listener_lock = SRWLOCK_INIT;
std::atomic<std::uint32_t> g_listener_count{0};

using GetWriteDirFn = const char* (*)();
GetWriteDirFn g_get_write_dir = nullptr;

using SerialiserFn = std::uint64_t (*)(void*, void*, void*, void*, void*, void*);
using MagicSerialiserFn = std::uint64_t (*)(void*, void*, void*, void*);
using SaveCallFn = std::uint32_t (*)(void*, void*, char, char);
using ConsoleSaveFn = char (*)(void*, void*, char, char);
using AutoSaveFn = void (*)(void*);
using LoadBeginFn = void (*)(void*, void*);
using LoadPayloadFn = void (*)(void*, void*);

SerialiserFn g_serialiser_original = nullptr;
MagicSerialiserFn g_magic_serialiser_original = nullptr;
SaveCallFn g_save_call_original = nullptr;
ConsoleSaveFn g_console_save_original = nullptr;
AutoSaveFn g_auto_save_original = nullptr;
LoadBeginFn g_load_begin_original = nullptr;
LoadPayloadFn g_load_payload_original = nullptr;

thread_local char t_load_path[kPathMax] = {};
thread_local char t_load_name[kNameMax] = {};
thread_local bool t_load_path_valid = false;

thread_local char t_save_path[kPathMax] = {};
thread_local bool t_save_path_valid = false;

void* ReadWorldGlobalTolerant() {
    void* world = nullptr;
    __try {
        world = *reinterpret_cast<void* const*>(g_addresses.world_global);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        world = nullptr;
    }
    return world;
}

const char* GetWriteDirTolerant() {
    __try {
        return g_get_write_dir();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

void SetLastError(const char* text) noexcept {
    CopyText(g_last_error, sizeof(g_last_error), text, TextLength(text));
}

void ClearListeners() {
    AcquireSRWLockExclusive(&g_listener_lock);
    std::memset(g_listeners, 0, sizeof(g_listeners));
    ReleaseSRWLockExclusive(&g_listener_lock);
    g_listener_count.store(0, std::memory_order_release);
}

std::size_t SnapshotListeners(Listener* out, std::size_t capacity) {
    std::size_t count = 0;
    AcquireSRWLockShared(&g_listener_lock);
    for (std::size_t index = 0; index < kMaxListeners && count < capacity; ++index) {
        if (g_listeners[index].used) out[count++] = g_listeners[index];
    }
    ReleaseSRWLockShared(&g_listener_lock);
    return count;
}

enum class CallStatus { Ok, Faulted };

CallStatus CallListener(Ck2seSaveEventCallback callback, const Ck2seSaveEvent* event,
                        unsigned long& seh_code) {
    __try {
        callback(event);
        seh_code = 0;
        return CallStatus::Ok;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        seh_code = GetExceptionCode();
        return CallStatus::Faulted;
    }
}

void Emit(std::uint32_t kind, const char* path, bool path_truncated, void* world,
          std::int32_t result) {
    if (g_listener_count.load(std::memory_order_acquire) == 0) return;

    Ck2seSaveEvent event{};
    char stream[kPathMax] = {};
    char name[kNameMax] = {};
    char write_dir[kDirMax] = {};
    char resolved[kResolvedMax] = {};

    event.event = kind;
    event.result = result;
    event.flags = path_truncated ? kSaveFlag_PathTruncated : 0;

    if (path == nullptr) {
        event.flags |= kSaveFlag_PathUnreadable;
    } else {
        CopyText(stream, sizeof(stream), path, TextLength(path));
        SaveNameOf(stream, name, sizeof(name));
    }

    const World world_info =
        RunFaultTolerant([&]() { return ReadWorld(world); });
    event.world = static_cast<std::uint64_t>(
        reinterpret_cast<std::uintptr_t>(world_info.pointer));
    event.serial = world_info.serial;
    event.ironman = world_info.ironman;
    event.flags |= world_info.flags;

    if (g_use_stand_in_write_dir) {
        CopyText(write_dir, sizeof(write_dir), g_stand_in_write_dir,
                 TextLength(g_stand_in_write_dir));
    } else if (g_get_write_dir != nullptr) {
        const char* directory = RunFaultTolerant(&GetWriteDirTolerant);
        if (directory != nullptr) {
            CopyText(write_dir, sizeof(write_dir), directory, TextLength(directory));
        }
    }
    if (write_dir[0] == '\0') event.flags |= kSaveFlag_NoWriteDir;

    bool resolved_truncated = false;
    ResolvedPathOf(write_dir, stream, resolved, sizeof(resolved), &resolved_truncated);
    if (resolved_truncated) event.flags |= kSaveFlag_PathTruncated;

    event.stream_path = stream;
    event.save_name = name;
    event.write_dir = write_dir;
    event.resolved_path = resolved;

    Listener snapshot[kMaxListeners];
    const std::size_t count = SnapshotListeners(snapshot, kMaxListeners);
    for (std::size_t index = 0; index < count; ++index) {
        unsigned long exception_code = 0;
        const CallStatus status = RunFaultTolerant([&]() {
            return CallListener(snapshot[index].callback, &event, exception_code);
        });
        if (status == CallStatus::Faulted) {
            LogWrite(LogLevel::Error,
                     "save events: listener '%s' faulted on event %u (exception 0x%08lx) - "
                     "skipped, the game call continues",
                     snapshot[index].name, static_cast<unsigned>(kind), exception_code);
        }
    }
}

bool ReadStreamPath(const void* stream, std::size_t offset, char* out,
                    std::size_t capacity, bool* truncated) {
    std::uint32_t length = 0;
    const bool readable = RunFaultTolerant([&]() {
        return ReadGameString(stream, offset, out, capacity, &length, truncated);
    });
    if (!readable) {
        out[0] = '\0';
        return false;
    }
    return true;
}

void RememberSavePath(const char* path) {
    if (t_save_path_valid || path == nullptr || path[0] == '\0') return;
    CopyText(t_save_path, sizeof(t_save_path), path, TextLength(path));
    t_save_path_valid = true;
}

void ForgetSavePath() {
    t_save_path[0] = '\0';
    t_save_path_valid = false;
}

std::uint64_t SerialiserDetour(void* stream, void* a2, void* a3, void* a4, void* a5,
                               void* a6) {
    if (g_listener_count.load(std::memory_order_acquire) != 0) {
        char path[kPathMax] = {};
        bool truncated = false;
        const bool readable = ReadStreamPath(stream, 0x18, path, sizeof(path), &truncated);
        if (readable) RememberSavePath(path);
        void* world = RunFaultTolerant(&ReadWorldGlobalTolerant);
        Emit(kSaveEvent_Serialiser, readable ? path : nullptr, truncated, world, 0);
    }
    return g_serialiser_original(stream, a2, a3, a4, a5, a6);
}

std::uint64_t MagicSerialiserDetour(void* stream, void* a2, void* a3, void* a4) {
    if (g_listener_count.load(std::memory_order_acquire) != 0) {
        char path[kPathMax] = {};
        bool truncated = false;
        const bool readable = ReadStreamPath(stream, 0x18, path, sizeof(path), &truncated);
        if (readable) RememberSavePath(path);
        void* world = RunFaultTolerant(&ReadWorldGlobalTolerant);
        Emit(kSaveEvent_MagicSerialiser, readable ? path : nullptr, truncated, world, 0);
    }
    return g_magic_serialiser_original(stream, a2, a3, a4);
}

std::uint32_t SaveCallDetour(void* context, void* save_object, char a3, char a4) {
    ForgetSavePath();  // a named save is not an autosave; its serialiser path is not reused
    const std::uint32_t result = g_save_call_original(context, save_object, a3, a4);
    ForgetSavePath();
    if (g_listener_count.load(std::memory_order_acquire) != 0) {
        char path[kPathMax] = {};
        bool truncated = false;
        const bool readable =
            ReadStreamPath(save_object, 0x28, path, sizeof(path), &truncated);
        void* world = RunFaultTolerant(&ReadWorldGlobalTolerant);
        Emit(kSaveEvent_Written, readable ? path : nullptr, truncated, world,
             static_cast<std::int32_t>(result));
    }
    return result;
}

// The console save body returns the serialiser result as a char and takes the path as a
// std::string at param_2 offset 0. The string stays valid through the call; read it first so a
// faulted read can retry after the call without losing the completion event.
char ConsoleSaveDetour(void* context, void* path_object, char a3, char a4) {
    char path[kPathMax] = {};
    bool truncated = false;
    bool readable = false;
    if (g_listener_count.load(std::memory_order_acquire) != 0) {
        readable = ReadStreamPath(path_object, 0x0, path, sizeof(path), &truncated);
    }
    const char result = g_console_save_original(context, path_object, a3, a4);
    if (g_listener_count.load(std::memory_order_acquire) != 0) {
        if (!readable) {
            readable = ReadStreamPath(path_object, 0x0, path, sizeof(path), &truncated);
        }
        void* world = RunFaultTolerant(&ReadWorldGlobalTolerant);
        Emit(kSaveEvent_Written, readable ? path : nullptr, truncated, world,
             result != '\0' ? 0 : 6);
    }
    return result;
}

// The path local is gone by the time the write returns: copy it before the call.
void AutoSaveDetour(void* context) {
    ForgetSavePath();
    g_auto_save_original(context);
    if (g_listener_count.load(std::memory_order_acquire) != 0 && t_save_path_valid) {
        char path[kPathMax] = {};
        CopyText(path, sizeof(path), t_save_path, TextLength(t_save_path));
        void* world = RunFaultTolerant(&ReadWorldGlobalTolerant);
        Emit(kSaveEvent_AutoWritten, path, false, world, 0);
    }
    ForgetSavePath();
}

void LoadBeginDetour(void* world, void* path_object) {
    if (g_listener_count.load(std::memory_order_acquire) != 0) {
        char path[kPathMax] = {};
        bool truncated = false;
        const bool readable =
            ReadStreamPath(path_object, 0x0, path, sizeof(path), &truncated);
        if (readable) {
            CopyText(t_load_path, sizeof(t_load_path), path, TextLength(path));
            SaveNameOf(path, t_load_name, sizeof(t_load_name));
            t_load_path_valid = true;
        } else {
            t_load_path[0] = '\0';
            t_load_name[0] = '\0';
            t_load_path_valid = false;
        }
        Emit(kSaveEvent_LoadBegin, readable ? path : nullptr, truncated, world, 0);
    }
    g_load_begin_original(world, path_object);
}

void LoadPayloadDetour(void* world, void* stream) {
    g_load_payload_original(world, stream);
    if (g_listener_count.load(std::memory_order_acquire) != 0) {
        char path[kPathMax] = {};
        const bool valid = t_load_path_valid;
        if (valid) CopyText(path, sizeof(path), t_load_path, TextLength(t_load_path));
        t_load_path_valid = false;
        Emit(kSaveEvent_LoadEnd, valid ? path : nullptr, false, world, 0);
    }
}

void* ResolvePhysfsWriteDir() {
    HMODULE module = GetModuleHandleW(L"PHYSFS.dll");
    if (module == nullptr) module = GetModuleHandleW(L"physfs.dll");
    if (module == nullptr) return nullptr;
    return reinterpret_cast<void*>(GetProcAddress(module, "PHYSFS_getWriteDir"));
}

struct TargetSpec {
    std::uint64_t id;
    void* detour;
    const char* name;
};

const TargetSpec kTargets[7] = {
    {kIdSerialiser, reinterpret_cast<void*>(&SerialiserDetour), "save serialiser"},
    {kIdMagicSerialiser, reinterpret_cast<void*>(&MagicSerialiserDetour),
     "magic serialiser"},
    {kIdSaveCall, reinterpret_cast<void*>(&SaveCallDetour), "named save"},
    {kIdConsoleSave, reinterpret_cast<void*>(&ConsoleSaveDetour), "console save body"},
    {kIdLoadBegin, reinterpret_cast<void*>(&LoadBeginDetour), "load entry"},
    {kIdLoadPayload, reinterpret_cast<void*>(&LoadPayloadDetour), "payload loader"},
    {kIdAutoSave, reinterpret_cast<void*>(&AutoSaveDetour), "autosave body"},
};

void ClearOriginal(std::size_t index) {
    switch (index) {
        case 0: g_serialiser_original = nullptr; break;
        case 1: g_magic_serialiser_original = nullptr; break;
        case 2: g_save_call_original = nullptr; break;
        case 3: g_console_save_original = nullptr; break;
        case 4: g_load_begin_original = nullptr; break;
        case 5: g_load_payload_original = nullptr; break;
        case 6: g_auto_save_original = nullptr; break;
        default: break;
    }
}

void UninstallAll() {
    for (std::size_t index = 0; index < 7; ++index) {
        if (!g_installed[index].active) continue;
        const HookResult result = hook_uninstall(&g_installed[index].handle);
        if (result == HookResult::Ok) {
            g_installed[index].active = false;
            ClearOriginal(index);
        } else {
            LogWrite(LogLevel::Error,
                     "save hooks: %s could not be removed (%s); its detour stays installed",
                     kTargets[index].name, hook_result_text(result));
        }
    }
    g_started = false;
}

void CaptureOriginal(std::size_t index) {
    const HookHandle& handle = g_installed[index].handle;
    switch (index) {
        case 0: g_serialiser_original = hook_original<SerialiserFn>(handle); break;
        case 1:
            g_magic_serialiser_original = hook_original<MagicSerialiserFn>(handle);
            break;
        case 2: g_save_call_original = hook_original<SaveCallFn>(handle); break;
        case 3: g_console_save_original = hook_original<ConsoleSaveFn>(handle); break;
        case 4: g_load_begin_original = hook_original<LoadBeginFn>(handle); break;
        case 5: g_load_payload_original = hook_original<LoadPayloadFn>(handle); break;
        case 6: g_auto_save_original = hook_original<AutoSaveFn>(handle); break;
        default: break;
    }
}

bool InstallOne(std::size_t index, void* target, void* detour, HookResult* result) {
    HookHandle handle{};
    *result = (target == nullptr)
                  ? HookResult::RefusedInvalidArgument
                  : hook_install(target, detour, &handle);
    if (*result != HookResult::Ok) return false;
    g_installed[index].handle = handle;
    g_installed[index].active = true;
    CaptureOriginal(index);
    return true;
}

}  // namespace

bool SaveHookStart() {
    if (g_started) return true;

    HMODULE host = GetModuleHandleW(nullptr);
    if (host == nullptr) {
        SetLastError("the host module is unavailable");
        LogWrite(LogLevel::Error, "save hooks: declined - %s", g_last_error);
        return false;
    }

    g_use_stand_in_write_dir = false;
    g_stand_in_write_dir[0] = '\0';
    g_get_write_dir = reinterpret_cast<GetWriteDirFn>(ResolvePhysfsWriteDir());
    if (g_get_write_dir == nullptr) {
        LogWrite(LogLevel::Warn,
                 "save hooks: PHYSFS_getWriteDir is unavailable - events carry no write "
                 "directory");
    }

    g_addresses = SaveHookAddresses{};
    g_addresses.world_global = reinterpret_cast<void*>(
        reinterpret_cast<std::uintptr_t>(host) + kWorldGlobalRva);

    for (std::size_t index = 0; index < 7; ++index) {
        HookHandle handle{};
        const HookResult result = hook_install_by_id_with_fault_context(
            kTargets[index].id, kTargets[index].detour, nullptr, &handle);
        if (result != HookResult::Ok) {
            UninstallAll();
            char reason[256];
            std::snprintf(reason, sizeof(reason), "id %llu (%s) refused: %s",
                          static_cast<unsigned long long>(kTargets[index].id),
                          kTargets[index].name, hook_result_text(result));
            SetLastError(reason);
            LogWrite(LogLevel::Error,
                     "save hooks: declined - %s; the game runs normally and no save event "
                     "is emitted",
                     reason);
            return false;
        }
        g_installed[index].handle = handle;
        g_installed[index].active = true;
        CaptureOriginal(index);
    }

    g_started = true;
    LogWrite(LogLevel::Info,
             "save hooks: installed on the two serialisers, the named save, the console save "
             "body, the autosave body and the loader pair; %zu listener(s)",
             SaveHookListenerCount());
    return true;
}

void SaveHookStop() {
    UninstallAll();
    ClearListeners();
}

bool SaveHookAddListener(PluginHandle plugin, const char* plugin_name,
                         Ck2seSaveEventCallback callback) {
    if (plugin == kPluginHandle_Invalid || callback == nullptr) return false;
    if (!g_started) {
        LogWrite(LogLevel::Error,
                 "save events: register refused - the save/load hooks are not installed "
                 "(SaveHookStart declined); a listener would hear nothing");
        return false;
    }

    AcquireSRWLockExclusive(&g_listener_lock);
    std::size_t free_slot = kMaxListeners;
    for (std::size_t index = 0; index < kMaxListeners; ++index) {
        if (g_listeners[index].used && g_listeners[index].plugin == plugin &&
            g_listeners[index].callback == callback) {
            ReleaseSRWLockExclusive(&g_listener_lock);
            return false;
        }
        if (!g_listeners[index].used && free_slot == kMaxListeners) free_slot = index;
    }
    if (free_slot == kMaxListeners) {
        ReleaseSRWLockExclusive(&g_listener_lock);
        LogWrite(LogLevel::Warn,
                 "save events: refused - the %zu listener slots are full",
                 kMaxListeners);
        return false;
    }
    Listener& listener = g_listeners[free_slot];
    listener.plugin = plugin;
    listener.callback = callback;
    listener.used = true;
    CopyText(listener.name, sizeof(listener.name),
             plugin_name != nullptr ? plugin_name : "?", TextLength(plugin_name));
    char registered[kPluginNameMax] = {};
    CopyText(registered, sizeof(registered), listener.name, TextLength(listener.name));
    g_listener_count.store(g_listener_count.load(std::memory_order_relaxed) + 1,
                           std::memory_order_release);
    ReleaseSRWLockExclusive(&g_listener_lock);

    LogWrite(LogLevel::Info, "save events: plugin '%s' listens", registered);
    return true;
}

void SaveHookRemoveListeners(PluginHandle plugin) {
    std::size_t removed = 0;
    AcquireSRWLockExclusive(&g_listener_lock);
    for (std::size_t index = 0; index < kMaxListeners; ++index) {
        if (g_listeners[index].used && g_listeners[index].plugin == plugin) {
            std::memset(&g_listeners[index], 0, sizeof(g_listeners[index]));
            ++removed;
        }
    }
    if (removed > 0) {
        const std::uint32_t remaining = g_listener_count.load(std::memory_order_relaxed) -
                                        static_cast<std::uint32_t>(removed);
        g_listener_count.store(remaining, std::memory_order_release);
    }
    ReleaseSRWLockExclusive(&g_listener_lock);
    if (removed > 0) {
        LogWrite(LogLevel::Info,
                 "save events: dropped %zu listener(s) of plugin %u", removed,
                 static_cast<unsigned>(plugin));
    }
}

std::size_t SaveHookListenerCount() {
    return g_listener_count.load(std::memory_order_acquire);
}

bool SaveHookStartForTests(const SaveHookAddresses& addresses, const char* write_dir) {
    if (g_started) SaveHookStopForTests();

    g_addresses = addresses;
    g_use_stand_in_write_dir = true;
    CopyText(g_stand_in_write_dir, sizeof(g_stand_in_write_dir),
             write_dir != nullptr ? write_dir : "", TextLength(write_dir));
    g_get_write_dir = nullptr;

    struct TestTarget {
        void* target;
        void* detour;
        const char* name;
    };
    const TestTarget targets[7] = {
        {addresses.serialiser, reinterpret_cast<void*>(&SerialiserDetour), "save serialiser"},
        {addresses.magic_serialiser, reinterpret_cast<void*>(&MagicSerialiserDetour),
         "magic serialiser"},
        {addresses.save_call, reinterpret_cast<void*>(&SaveCallDetour), "named save"},
        {addresses.console_save, reinterpret_cast<void*>(&ConsoleSaveDetour),
         "console save body"},
        {addresses.load_begin, reinterpret_cast<void*>(&LoadBeginDetour), "load entry"},
        {addresses.load_payload, reinterpret_cast<void*>(&LoadPayloadDetour),
         "payload loader"},
        {addresses.auto_save, reinterpret_cast<void*>(&AutoSaveDetour), "autosave body"},
    };

    for (std::size_t index = 0; index < 7; ++index) {
        if (targets[index].target == nullptr) continue;
        HookResult result = HookResult::Ok;
        if (!InstallOne(index, targets[index].target, targets[index].detour, &result)) {
            UninstallAll();
            char reason[256];
            std::snprintf(reason, sizeof(reason), "%s refused: %s",
                          targets[index].name, hook_result_text(result));
            SetLastError(reason);
            return false;
        }
    }

    g_started = true;
    return true;
}

void SaveHookStopForTests() {
    UninstallAll();
    ClearListeners();
    g_use_stand_in_write_dir = false;
    g_stand_in_write_dir[0] = '\0';
    g_addresses = SaveHookAddresses{};
}

const char* SaveHookLastError() { return g_last_error; }

}  // namespace ck2se
