#include "ck2net_internal.h"

namespace ck2net_internal {


// ck2net.host sits in managed\ beside this DLL; ck2net.api comes with it.

template <typename T>
T HostExport(HMODULE module, const char* name) {
    return reinterpret_cast<T>(GetProcAddress(module, name));
}

bool FileExists(const wchar_t* path) {
    const DWORD attributes = GetFileAttributesW(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

int CompareVersions(const wchar_t* left, const wchar_t* right) {
    const wchar_t* a = left;
    const wchar_t* b = right;
    for (int field = 0; field < 4; ++field) {
        int numberA = 0;
        int numberB = 0;
        while (*a >= L'0' && *a <= L'9') numberA = numberA * 10 + (*a++ - L'0');
        while (*b >= L'0' && *b <= L'9') numberB = numberB * 10 + (*b++ - L'0');
        if (numberA != numberB) return numberA - numberB;
        if (*a == L'.') ++a;
        if (*b == L'.') ++b;
    }
    return 0;
}

bool FindHostfxr(wchar_t* out, std::size_t capacity) {
    wchar_t root[MAX_PATH * 4] = {};
    DWORD length = GetEnvironmentVariableW(L"DOTNET_ROOT", root,
                                           static_cast<DWORD>(sizeof(root) / sizeof(root[0])));
    if (length == 0 || length >= sizeof(root) / sizeof(root[0])) {
        wchar_t programFiles[MAX_PATH * 4] = {};
        length = GetEnvironmentVariableW(L"ProgramFiles", programFiles,
                                         static_cast<DWORD>(sizeof(programFiles) / sizeof(programFiles[0])));
        if (length == 0 || length >= sizeof(programFiles) / sizeof(programFiles[0])) return false;
        if (swprintf_s(root, L"%ls\\dotnet", programFiles) < 0) return false;
    }

    wchar_t pattern[MAX_PATH * 4];
    if (swprintf_s(pattern, L"%ls\\host\\fxr\\*", root) < 0) return false;

    WIN32_FIND_DATAW found{};
    HANDLE search = FindFirstFileW(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) return false;

    wchar_t best[MAX_PATH] = {};
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) continue;
        if (found.cFileName[0] < L'0' || found.cFileName[0] > L'9') continue;
        if (best[0] != L'\0' && CompareVersions(found.cFileName, best) <= 0) continue;

        wchar_t candidate[MAX_PATH * 4];
        if (swprintf_s(candidate, L"%ls\\host\\fxr\\%ls\\hostfxr.dll", root, found.cFileName) < 0) {
            continue;
        }
        if (FileExists(candidate)) {
            const std::size_t nameLength = std::wcslen(found.cFileName);
            if (nameLength < MAX_PATH) {
                std::memcpy(best, found.cFileName, (nameLength + 1) * sizeof(wchar_t));
            }
        }
    } while (FindNextFileW(search, &found));
    FindClose(search);

    if (best[0] == L'\0') return false;
    return swprintf_s(out, capacity, L"%ls\\host\\fxr\\%ls\\hostfxr.dll", root, best) > 0;
}

using VersionFn = int(__cdecl*)();
using SizeOfTableFn = int(__cdecl*)();
using InitializeHostFn = int(__cdecl*)(void* table);

bool StartManagedHost(const wchar_t* directory) {
    wchar_t runtimeConfig[MAX_PATH * 4];
    wchar_t assembly[MAX_PATH * 4];
    if (swprintf_s(runtimeConfig, L"%ls\\managed\\ck2net.host.runtimeconfig.json", directory) < 0 ||
        swprintf_s(assembly, L"%ls\\managed\\ck2net.host.dll", directory) < 0) {
        Log(1, "the managed host path is longer than MAX_PATH - not started");
        return false;
    }
    if (!FileExists(runtimeConfig) || !FileExists(assembly)) {
        Log(1, "ck2net.host is not in the plugin's managed\\ folder (%ls) - the detour stays "
               "installed but no mod Configure runs, so no key is registered",
            runtimeConfig);
        return false;
    }

    wchar_t hostfxrPath[MAX_PATH];
    if (!FindHostfxr(hostfxrPath, MAX_PATH)) {
        Log(2, "no hostfxr under DOTNET_ROOT or %%ProgramFiles%%\\dotnet\\host\\fxr - the managed "
               "host is not started (is a .NET runtime installed?)");
        return false;
    }

    g_hostfxr = LoadLibraryW(hostfxrPath);
    if (g_hostfxr == nullptr) {
        Log(2, "LoadLibraryW(hostfxr) failed (%lu)", GetLastError());
        return false;
    }

    auto initialize = HostExport<hostfxr_initialize_for_runtime_config_fn>(
        g_hostfxr, "hostfxr_initialize_for_runtime_config");
    auto getDelegate = HostExport<hostfxr_get_runtime_delegate_fn>(
        g_hostfxr, "hostfxr_get_runtime_delegate");
    auto close = HostExport<hostfxr_close_fn>(g_hostfxr, "hostfxr_close");
    if (initialize == nullptr || getDelegate == nullptr || close == nullptr) {
        Log(2, "hostfxr is missing one of its three exports - the managed host is not started");
        return false;
    }

    hostfxr_initialize_parameters parameters{};
    parameters.size = sizeof(hostfxr_initialize_parameters);
    int rc = initialize(runtimeConfig, &parameters, &g_hostContext);
    if (rc < 0 || g_hostContext == nullptr) {
        Log(2, "hostfxr could not initialize ck2net.host (0x%08x) - no mod Configure runs",
            static_cast<unsigned>(rc));
        return false;
    }

    load_assembly_and_get_function_pointer_fn load = nullptr;
    rc = getDelegate(g_hostContext, hdt_load_assembly_and_get_function_pointer,
                     reinterpret_cast<void**>(&load));
    if (rc != 0 || load == nullptr) {
        Log(2, "hostfxr gave no load_assembly_and_get_function_pointer (0x%08x)",
            static_cast<unsigned>(rc));
        return false;
    }

    const wchar_t* assemblyName = L"Ck2Net.Host.HostEntry, ck2net.host";
    void* version = nullptr;
    void* sizeOfTable = nullptr;
    void* initializeHost = nullptr;
    void* loadMod = nullptr;
    struct Entry {
        const wchar_t* name;
        void** slot;
    };
    const Entry entries[] = {
        {L"Ck2NetHost_Version", &version},
        {L"Ck2NetHost_SizeOfTable", &sizeOfTable},
        {L"Ck2NetHost_Initialize", &initializeHost},
        {L"Ck2NetHost_LoadMod", &loadMod},
    };
    for (const Entry& entry : entries) {
        rc = load(assembly, assemblyName, entry.name, UNMANAGEDCALLERSONLY_METHOD, nullptr,
                  entry.slot);
        if (rc != 0 || *entry.slot == nullptr) {
            Log(2, "ck2net.host has no entry point %ls (0x%08x)", entry.name,
                static_cast<unsigned>(rc));
            return false;
        }
    }

    const int abi = reinterpret_cast<VersionFn>(version)();
    const int bytes = reinterpret_cast<SizeOfTableFn>(sizeOfTable)();
    constexpr int kHostAbiVersion = kAbiTableVersion;
    if (abi != kHostAbiVersion) {
        Log(2, "ck2net.host speaks ABI version %d, this plugin speaks %d", abi,
            kHostAbiVersion);
        return false;
    }
    if (bytes != static_cast<int>(sizeof(Table))) {
        Log(2, "ck2net.host expects a %d byte table, this plugin has %d", bytes,
            static_cast<int>(sizeof(Table)));
        return false;
    }

    g_hostTable = std::calloc(1, static_cast<std::size_t>(bytes));
    if (g_hostTable == nullptr) {
        Log(2, "out of memory for the host table");
        return false;
    }
    FillTable(static_cast<Table*>(g_hostTable), abi);
    if (!AbiTableComplete(*static_cast<Table*>(g_hostTable))) {
        Log(2, "the ABI table has an unfilled word - refusing to bind");
        return false;
    }

    const int bound = reinterpret_cast<InitializeHostFn>(initializeHost)(g_hostTable);
    if (bound != 0) {
        Log(2, "Ck2NetHost_Initialize answered %d - no mod Configure runs", bound);
        return false;
    }
    g_loadMod = reinterpret_cast<int(__cdecl*)(const char*)>(loadMod);

    Log(0, "managed host ready: hostfxr %ls, ABI %d, table %d bytes, body model "
           "(character, value, state)",
        hostfxrPath, abi, bytes);
    return true;
}

bool ModIdFromNetFolder(const char* netFolder, char* out, std::size_t capacity) {
    if (netFolder == nullptr || capacity == 0) return false;

    std::string path(netFolder);
    while (path.size() > 1 && (path.back() == '\\' || path.back() == '/')) path.pop_back();
    for (const char* suffix : {"\\net", "/net"}) {
        const std::size_t length = std::strlen(suffix);
        if (path.size() >= length &&
            _stricmp(path.c_str() + path.size() - length, suffix) == 0) {
            path.erase(path.size() - length);
            break;
        }
    }
    const std::size_t ck2se = path.find_last_of("\\/");
    if (ck2se == std::string::npos) return false;
    path.erase(ck2se);
    const std::size_t parent = path.find_last_of("\\/");
    const std::string id = parent == std::string::npos ? path : path.substr(parent + 1);
    if (id.empty() || id.size() > ck2net::kModIdMax) return false;
    std::memcpy(out, id.c_str(), id.size() + 1);
    return true;
}

bool ModRootFromNetFolder(const char* netFolder, char* out, std::size_t capacity) {
    if (netFolder == nullptr || out == nullptr || capacity == 0) return false;
    std::string path(netFolder);
    while (path.size() > 1 && (path.back() == '\\' || path.back() == '/')) path.pop_back();
    for (const char* suffix : {"\\net", "/net"}) {
        const std::size_t length = std::strlen(suffix);
        if (path.size() >= length &&
            _stricmp(path.c_str() + path.size() - length, suffix) == 0) {
            path.erase(path.size() - length);
            break;
        }
    }
    for (const char* suffix : {"\\ck2se", "/ck2se"}) {
        const std::size_t length = std::strlen(suffix);
        if (path.size() >= length &&
            _stricmp(path.c_str() + path.size() - length, suffix) == 0) {
            path.erase(path.size() - length);
            break;
        }
    }
    if (path.empty() || path.size() >= capacity) return false;
    std::memcpy(out, path.c_str(), path.size() + 1);
    return true;
}

int ConfigureFolder(const char* netFolder, const char* modId) {
    if (g_loadMod == nullptr || netFolder == nullptr || modId == nullptr) return -1;

    std::snprintf(g_currentMod, sizeof(g_currentMod), "%s", modId);
    if (!ModRootFromNetFolder(netFolder, g_currentModRoot, sizeof(g_currentModRoot)))
        g_currentModRoot[0] = '\0';
    const std::size_t mark = g_keys.Mark();
    const std::size_t overrideMark = OverrideMark();
    const std::size_t scoreValueMark = ScoreValueMark();
    const ContentPendingMark contentMark = ContentPendingMarkNow();
    Log(0, "configuring mod folder '%s' (%s)", g_currentMod, netFolder);
    const int result = g_loadMod(netFolder);
    g_currentMod[0] = '\0';
    g_currentModRoot[0] = '\0';

    if (result == 0) {
        Log(0, "mod folder configured: %zu key(s) registered so far", g_keys.Size());
    } else {
        const std::size_t dropped = g_keys.Size() - mark;
        g_keys.Rollback(mark);
        OverrideRollback(overrideMark);
        ScoreValueRollback(scoreValueMark);
        const std::size_t contentDropped = ContentPendingRollback(contentMark);
        Log(1, "mod folder rejected (result %d): %zu registration(s) dropped, %zu content "
               "record(s) dropped, table now %zu",
            result, dropped, contentDropped, g_keys.Size());
    }
    return result;
}

// The enabled-mod rule lives in the core (EnabledModFoldersInModOrder): a mod that is not enabled is never configured.
std::size_t ConfigureList(const char* list, std::size_t bytes) {
    if (list == nullptr || bytes == 0) return 0;

    std::size_t configured = 0;
    for (const char* entry = list; entry < list + bytes && entry[0] != '\0';
         entry += std::strlen(entry) + 1) {
        char modId[ck2net::kModIdMax + 1] = {};
        if (!ModIdFromNetFolder(entry, modId, sizeof(modId))) {
            Log(1, "cannot derive a mod id from '%s' - skipped", entry);
            continue;
        }
        if (ConfigureFolder(entry, modId) == 0) ++configured;
    }
    return configured;
}

std::size_t ConfigureMods() {
    if (g_loadMod == nullptr) return 0;

#if defined(CK2NET_TEST_SEAMS)
    if (g_testFolderList != nullptr && g_testFolderListBytes > 0) {
        return ConfigureList(g_testFolderList, static_cast<std::size_t>(g_testFolderListBytes));
    }
#endif

    HMODULE core = GetModuleHandleW(L"ck2se.dll");
    if (core == nullptr) {
        Log(2, "ck2se.dll is not loaded in this process - the enabled mod list is unavailable, so "
               "no mod is configured");
        return 0;
    }
    using NetFoldersFn = unsigned(__cdecl*)(char*, unsigned);
    auto netFolders = reinterpret_cast<NetFoldersFn>(GetProcAddress(core, "CK2SE_EnabledNetFolders"));
    if (netFolders == nullptr) {
        Log(2, "this ck2se.dll does not export CK2SE_EnabledNetFolders - no mod is configured "
               "(plugin and core come from different builds)");
        return 0;
    }

    char list[16384] = {};
    unsigned bytes = netFolders(list, static_cast<unsigned>(sizeof(list)));
    if (bytes == 0) {
        Log(1, "no enabled mod ships a ck2se\\net folder - nothing to configure");
        return 0;
    }
    if (bytes > sizeof(list)) {
        Log(2, "the enabled mod list needs %u bytes and the plugin holds %zu - no mod is "
               "configured",
            bytes, sizeof(list));
        return 0;
    }
    return ConfigureList(list, bytes);
}

// The managed host (hostfxr, the table bind, the HTTP listener) starts on the first pump tick,
// launcher phase included, so /game/* routes answer before Play while mod Configure stays gated
// on the script-registry handshake in OnGameTick. The state is game-thread-only.
enum class ManagedHostState : int { NotStarted = 0, Started = 1, Failed = 2 };
ManagedHostState g_managedHostState = ManagedHostState::NotStarted;

bool EnsureManagedHost(std::uint64_t tick) {
    if (g_managedHostState == ManagedHostState::Started) return true;
    if (g_managedHostState == ManagedHostState::Failed) return false;

    wchar_t pluginDirectory[MAX_PATH * 4];
    if (!OwnModuleDirectory(pluginDirectory, MAX_PATH * 4)) {
        Log(2, "managed host: the plugin directory is unknown on pump tick %llu - no mod is "
               "configured and the HTTP routes stay off",
            static_cast<unsigned long long>(tick));
        g_managedHostState = ManagedHostState::Failed;
        return false;
    }
    if (!StartManagedHost(pluginDirectory)) {
        Log(2, "managed host: did not start on pump tick %llu - no mod is configured and the "
               "HTTP routes stay off (a build or deploy fault, not timing)",
            static_cast<unsigned long long>(tick));
        g_managedHostState = ManagedHostState::Failed;
        return false;
    }
    g_managedHostState = ManagedHostState::Started;
    Log(0, "managed host started on pump tick %llu, before the script-registry handshake: HTTP "
           "routes are live; mod Configure waits for the registry",
        static_cast<unsigned long long>(tick));
    return true;
}

void __cdecl TableSetGameThreadExecutor(void* executor) {
    g_gameThreadExecutor.store(reinterpret_cast<GameThreadExecutorFn>(executor),
                               std::memory_order_release);
}

void __cdecl TableSetSaveEventObserver(void* observer) {
    g_saveEventObserver.store(reinterpret_cast<CoSaveEventObserverFn>(observer),
                              std::memory_order_release);
}

int __cdecl TableQueueGameThreadWork(void* item) {
    AcquireSRWLockExclusive(&g_gameThreadWorkLock);
    bool queued = item != nullptr && g_gameThreadWorkCount < kGameThreadWorkCapacity;
    if (queued) {
        const int tail = (g_gameThreadWorkHead + g_gameThreadWorkCount) % kGameThreadWorkCapacity;
        g_gameThreadWork[tail] = item;
        ++g_gameThreadWorkCount;
    }
    ReleaseSRWLockExclusive(&g_gameThreadWorkLock);
    if (!queued) {
        g_gameThreadWorkRefused.fetch_add(1, std::memory_order_relaxed);
        return 0;
    }
    return 1;
}

void DrainGameThreadWork() {
    // One writer and the save guard: nothing drains while a save or load is serialising.
    if (g_saveSerialising.load(std::memory_order_acquire)) {
        AcquireSRWLockExclusive(&g_gameThreadWorkLock);
        const bool pending = g_gameThreadWorkCount > 0;
        ReleaseSRWLockExclusive(&g_gameThreadWorkLock);
        if (pending) g_gameThreadWorkDeferredSave.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const GameThreadExecutorFn executor = g_gameThreadExecutor.load(std::memory_order_acquire);
    if (executor == nullptr) return;

    for (;;) {
        void* item = nullptr;
        bool hasItem = false;
        AcquireSRWLockExclusive(&g_gameThreadWorkLock);
        if (g_gameThreadWorkCount > 0) {
            item = g_gameThreadWork[g_gameThreadWorkHead];
            g_gameThreadWorkHead = (g_gameThreadWorkHead + 1) % kGameThreadWorkCapacity;
            --g_gameThreadWorkCount;
            hasItem = true;
        }
        ReleaseSRWLockExclusive(&g_gameThreadWorkLock);
        if (!hasItem) return;
        executor(item);
        g_gameThreadWorkDrained.fetch_add(1, std::memory_order_relaxed);
    }
}

void SaveEventObserver(const Ck2seSaveEvent* event) {
    if (event == nullptr) return;
    switch (event->event) {
        case kSaveEvent_Serialiser:
        case kSaveEvent_MagicSerialiser:
            g_saveSerialising.store(true, std::memory_order_release);
            break;
        case kSaveEvent_LoadBegin:
            // A save load clears an armed pauseOn date.
            ck2net::GameTimeClearPauseOn();
            g_saveSerialising.store(true, std::memory_order_release);
            break;
        case kSaveEvent_Written:
        case kSaveEvent_AutoWritten:
            g_saveSerialising.store(false, std::memory_order_release);
            break;
        case kSaveEvent_LoadEnd:
            ck2net::GameTimeClearPauseOn();
            g_saveSerialising.store(false, std::memory_order_release);
            break;
        default:
            break;
    }

    // The serialiser events only drive the guard; the co-save observer sees the completed
    // save/load events with the relative path the game used.
    std::int32_t mapped = -1;
    switch (event->event) {
        case kSaveEvent_Written: mapped = 1; break;
        case kSaveEvent_AutoWritten: mapped = 2; break;
        case kSaveEvent_LoadBegin: mapped = 3; break;
        case kSaveEvent_LoadEnd: mapped = 4; break;
        default: return;
    }
    CoSaveEventObserverFn observer = g_saveEventObserver.load(std::memory_order_acquire);
    if (observer == nullptr) return;

    CoSaveEvent record{};
    record.event = mapped;
    record.flags = static_cast<std::int32_t>(event->flags);
    record.result = event->result;
    record.ironman = event->ironman != 0 ? 1 : 0;
    char saveName[512] = {};
    char absolutePath[1024] = {};
    const char* stream = event->stream_path;
    if (stream != nullptr && stream[0] != '\0') {
        record.streamPath = stream;
        const char* leaf = stream;
        for (const char* at = stream; *at != '\0'; ++at) {
            if (*at == '/' || *at == '\\') leaf = at + 1;
        }
        if (*leaf != '\0') {
            std::snprintf(saveName, sizeof(saveName), "%s", leaf);
            record.saveName = saveName;
        }
        if (ck2net::ResolveSaveEventPath(stream, absolutePath,
                                         static_cast<int>(sizeof(absolutePath)))) {
            record.absolutePath = absolutePath;
        }
    }
    observer(&record);
}

void InstallSaveGuard(const Ck2seInterface* ck2se) {
    const auto* events = ck2se != nullptr && ck2se->QueryInterface != nullptr
                             ? static_cast<const Ck2seSaveEventsInterface*>(
                                   ck2se->QueryInterface(kInterface_SaveEvents))
                             : nullptr;
    if (events == nullptr || events->Register == nullptr) {
        Log(1, "save guard: the SaveEvents interface is absent - the dispatch drain is not "
               "held during a save (the pump does not tick during a synchronous save)");
        return;
    }
    if (!events->Register(g_handle, &SaveEventObserver)) {
        Log(1, "save guard: SaveEvents refused the observer - the dispatch drain is not held "
               "during a save");
    }
}

void NoteGameThread() {
    unsigned long expected = 0;
    g_gameThreadId.compare_exchange_strong(expected, GetCurrentThreadId(),
                                           std::memory_order_acq_rel);
}

bool g_sessionWasInGame = false;

// Leaves the loaded session when the phase no longer reports inGame; the observer clears the
// co-save store once per transition, and the save guard defers the transition while it is held.
void CheckSessionReset() {
    void* world = nullptr;
    void* idler = nullptr;
    const int phase = ck2net::SessionWorldIdlerRead(&world, &idler);
    if (phase == 3) {
        g_sessionWasInGame = true;
        return;
    }
    if (!g_sessionWasInGame) return;
    if (g_saveSerialising.load(std::memory_order_acquire)) return;
    g_sessionWasInGame = false;
    CoSaveEventObserverFn observer = g_saveEventObserver.load(std::memory_order_acquire);
    if (observer == nullptr) return;
    CoSaveEvent record{};
    record.event = 0;
    observer(&record);
}

void OnGameTick() {
    NoteGameThread();
    // A save/load is synchronous on the game thread, so a tick cannot run while the guard is
    // legitimately held. A guard still set here means the serialiser ran without a completion
    // event (an unhooked save path); clear it so the drain resumes.
    if (g_saveSerialising.load(std::memory_order_acquire)) {
        g_saveSerialising.store(false, std::memory_order_release);
        g_saveGuardClearedCount.fetch_add(1, std::memory_order_relaxed);
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true, std::memory_order_acq_rel)) {
            Log(1, "save guard: cleared at pump tick - a serialiser ran without a completion "
                   "event (unhooked save path?)");
        }
    }
    const std::uint64_t tick = g_pumpTicks.fetch_add(1, std::memory_order_relaxed) + 1;
    EnsureManagedHost(tick);
    if (g_registration.load(std::memory_order_acquire) ==
        static_cast<int>(RegistrationState::Waiting)) {
        const RegistryProbe probe = g_registryProbe.load(std::memory_order_acquire);
        const ck2se::RegistrySignal signal =
            probe != nullptr ? probe(nullptr) : ck2se::RegistrySignal{};
        if (ck2se::RegistrySignalReady(signal)) {
            int expected = static_cast<int>(RegistrationState::Waiting);
            if (g_registration.compare_exchange_strong(
                    expected, static_cast<int>(RegistrationState::Running))) {
                const std::uint64_t elapsed =
                    g_registrationStart != 0 ? GetTickCount64() - g_registrationStart : 0;
                const std::size_t configured = EnsureManagedHost(tick) ? ConfigureMods() : 0;
                ContentAfterConfigure();
                RebuildEventIndex();
                Log(0, "content registration ran on game tick %llu, %llu ms after load: %zu "
                       "script key(s) from %zu mod folder(s); a key of kind 0xF is ours whether "
                       "it is a trigger (slot 6) or an effect (slot 12), everything else reaches "
                       "the engine",
                    tick, static_cast<unsigned long long>(elapsed), g_keys.Size(), configured);
                g_registration.store(static_cast<int>(RegistrationState::Done),
                                     std::memory_order_release);
            }
        }
    }
    CheckSessionReset();
    ck2net::GameTimeTick(g_saveSerialising.load(std::memory_order_acquire));
    DrainGameThreadWork();
    SpriteTick();
}

// The hook can be live before the trampoline is stored; a frame lost that way is the documented race.
unsigned long long PumpDetour(void* arg0, void* arg1, void* arg2) {
    PumpFn original = g_pumpOriginal.load(std::memory_order_acquire);
    if (original == nullptr) return 0;
    // A launcher-phase frame passes the launcher UI object as arg0 (0x140D76F90#L19-L20); the
    // capture ignores any other phase, so /game/launch only ever holds the launcher's object.
    ck2net::NoteLauncherUiObject(arg0);
    OnGameTick();
    return original(arg0, arg1, arg2);
}

int ManagedHostStatus() {
    return static_cast<int>(g_managedHostState);
}

void DeferRegistration(const ck2se::RegistrySignal& signal) {
    if (ck2se::RegistrySignalReady(signal)) {
        Log(0, "content registration deferred to the first game tick: the script id table is "
               "already up at load, and a Configure here would run before the script parse");
    } else {
        Log(0, "content registration deferred: the script registry is not ready yet (%s) - it "
               "runs on the first game tick that finds it ready, and never if the session stays "
               "on the main menu",
            ck2se::RegistrySignalUnmet(signal));
    }

    if (!g_trampoline->InstallByID(g_handle, kIdGamePump, reinterpret_cast<void*>(&PumpDetour),
                                   &g_pumpHook)) {
        Log(2, "the per-frame pump (id %llu) could not be hooked - content registration can never "
               "run this session; the script hooks stay installed",
            static_cast<unsigned long long>(kIdGamePump));
        g_registration.store(static_cast<int>(RegistrationState::Done));
        return;
    }
    g_pumpOriginal.store(ck2se::hook_original<PumpFn>(g_pumpHook), std::memory_order_release);
    Log(0, "per-frame pump hooked (id %llu); the first tick is where Configure runs, on the game "
           "thread",
        static_cast<unsigned long long>(kIdGamePump));
}

}  // namespace ck2net_internal
