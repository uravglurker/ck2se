#include "plugin_loader_internal.h"

namespace ck2se {
namespace plugin_loader_detail {

void CopyFaultLabel(char* out, std::size_t capacity, const std::string& text) {
    if (capacity == 0) return;
    std::size_t length = text.size();
    if (length >= capacity) length = capacity - 1;
    std::memcpy(out, text.data(), length);
    out[length] = '\0';
}

PluginFaultIdentity* NewFaultIdentity(const std::string& name, const std::string& modName) {
    auto* identity = new PluginFaultIdentity{};
    CopyFaultLabel(identity->name, sizeof(identity->name), name);
    CopyFaultLabel(identity->modName, sizeof(identity->modName), modName);
    return identity;
}

PluginIdentity IdentityOf(PluginHandle handle) {
    std::lock_guard<std::mutex> lock(g_registryMutex);
    for (const PluginRecord& record : g_plugins) {
        if (record.handle == handle) return PluginIdentity{record.name, record.modName};
    }
    return PluginIdentity{};
}

PluginFaultIdentity* FaultIdentityOf(PluginHandle handle) {
    std::lock_guard<std::mutex> lock(g_registryMutex);
    for (const PluginRecord& record : g_plugins) {
        if (record.handle == handle) return record.faultIdentity;
    }
    return nullptr;
}

const char* ExceptionText(std::uint32_t code) noexcept {
    switch (code) {
        case 0xC0000005ul: return "access violation";
        case 0xC0000006ul: return "in-page I/O error";
        case 0xC000001Dul: return "illegal instruction";
        case 0xC000008Cul: return "array bounds exceeded";
        case 0xC000008Eul: return "floating-point divide by zero";
        case 0xC0000090ul: return "floating-point invalid operation";
        case 0xC0000091ul: return "floating-point overflow";
        case 0xC0000094ul: return "integer divide by zero";
        case 0xC0000095ul: return "integer overflow";
        case 0xC0000096ul: return "privileged instruction";
        case 0x80000002ul: return "misaligned access";
        case 0xE06D7363ul: return "C++ exception";
        default: return nullptr;
    }
}

const char* FaultAccessText(HookFaultAccess access) noexcept {
    switch (access) {
        case HookFaultAccess::Read: return "reading";
        case HookFaultAccess::Write: return "writing";
        case HookFaultAccess::Execute: return "executing";
        default: return nullptr;
    }
}

const char* FaultSiteText(HookFaultSite site) noexcept {
    switch (site) {
        case HookFaultSite::TargetWindow: return "in the hooked target's own bytes";
        case HookFaultSite::HostModule: return "in the host image, not the hooked target";
        case HookFaultSite::EngineStub: return "in an engine-generated stub";
        case HookFaultSite::OtherModule: return "in another module";
        case HookFaultSite::Unmapped: return "in memory no module owns";
        default: return "at an unclassified address";
    }
}


std::string FormatVersion(std::uint32_t version) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%u.%u.%u.%u", VersionMajor(version),
                  VersionMinor(version), VersionPatch(version), VersionBuild(version));
    return buffer;
}

std::string BoundedString(const char* data, std::size_t capacity) {
    if (data == nullptr || capacity == 0) return std::string();
    std::size_t length = 0;
    while (length < capacity && data[length] != '\0') ++length;
    return std::string(data, length);
}

std::wstring JoinPath(const std::wstring& directory, const std::wstring& leaf) {
    std::wstring path = directory;
    if (!path.empty() && path.back() != L'\\' && path.back() != L'/') path.push_back(L'\\');
    path += leaf;
    return path;
}

std::string FileStem(const std::wstring& fileName) {
    std::string text = ToUtf8(fileName);
    const std::size_t dot = text.find_last_of('.');
    if (dot != std::string::npos) text.erase(dot);
    return text;
}

void LogPluginLine(LogLevel level, const std::string& label, const std::string& modName,
                   const char* format, ...) {
    char text[2048];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';

    if (modName.empty()) {
        LogWrite(level, "plugin '%s': %s", label.c_str(), text);
    } else {
        LogWrite(level, "plugin '%s' (mod '%s'): %s", label.c_str(), modName.c_str(), text);
    }
}

void LogPluginHandle(LogLevel level, PluginHandle plugin, const char* format, ...) {
    char text[2048];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';

    const PluginIdentity identity = IdentityOf(plugin);
    LogPluginLine(level, identity.name.empty() ? "?" : identity.name, identity.modName, "%s",
                  text);
}

void RemoveRecord(PluginHandle handle) {
    std::lock_guard<std::mutex> lock(g_registryMutex);
    for (auto it = g_plugins.begin(); it != g_plugins.end(); ++it) {
        if (it->handle == handle) {
            g_plugins.erase(it);
            return;
        }
    }
}

void LogThunk(PluginHandle plugin, std::uint32_t level, const char* format, ...) {
    if (format == nullptr) return;

    char text[2048];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';

    LogLevel mapped = LogLevel::Info;
    if (level == kLogLevel_Warn) {
        mapped = LogLevel::Warn;
    } else if (level == kLogLevel_Error) {
        mapped = LogLevel::Error;
    }

    if (plugin == kPluginHandle_Invalid) {
        LogWrite(mapped, "plugin '?': %s", text);
    } else {
        LogPluginHandle(mapped, plugin, "%s", text);
    }
}

bool RegisterListenerThunk(PluginHandle listener, const char* sender,
                           Ck2seMessageCallback handler) {
    if (listener != CurrentPluginHandle()) {
        LogWrite(LogLevel::Warn,
                 "messaging: register refused - handle %u does not match the calling plugin "
                 "(handle %u)",
                 static_cast<unsigned>(listener), static_cast<unsigned>(CurrentPluginHandle()));
        return false;
    }
    return EventBusRegisterListener(listener, sender, handler);
}

bool DispatchThunk(PluginHandle sender, std::uint32_t messageType, void* data,
                   std::uint32_t dataLength, const char* receiver) {
    if (sender != CurrentPluginHandle() || !IsLoadedPlugin(sender)) {
        LogWrite(LogLevel::Warn,
                 "messaging: dispatch refused - handle %u does not match the calling plugin "
                 "(handle %u)",
                 static_cast<unsigned>(sender), static_cast<unsigned>(CurrentPluginHandle()));
        return false;
    }
    if (messageType < kMessage_UserFirst) {
        LogWrite(LogLevel::Warn,
                 "messaging: plugin '%s' tried to send reserved message type %u - refused",
                 PluginNameOf(sender).c_str(), static_cast<unsigned>(messageType));
        return false;
    }
    EventBusDispatch(sender, messageType, data, dataLength, receiver);
    return true;
}

void* QueryInterfaceThunk(std::uint32_t interfaceId);

PluginHandle GetPluginHandleThunk() { return CurrentPluginHandle(); }

const Ck2seLoggingInterface& LoggingInterface() {
    static const Ck2seLoggingInterface instance{kInterfaceVersion_Logging, &LogThunk};
    return instance;
}

const Ck2seMessagingInterface& MessagingInterface() {
    static const Ck2seMessagingInterface instance{kInterfaceVersion_Messaging,
                                                  &RegisterListenerThunk, &DispatchThunk};
    return instance;
}


bool RecordHookOwner(const HookHandle& handle, PluginHandle plugin) {
    std::lock_guard<std::mutex> lock(g_hookMutex);
    for (std::size_t i = 0; i < kMaxPluginHooks; ++i) {
        if (g_ownedHooks[i].plugin == kPluginHandle_Invalid) {
            g_ownedHooks[i].handle = handle;
            g_ownedHooks[i].plugin = plugin;
            return true;
        }
    }
    return false;
}

bool FindHookOwner(const HookHandle& handle, PluginHandle& owner) {
    std::lock_guard<std::mutex> lock(g_hookMutex);
    for (std::size_t i = 0; i < kMaxPluginHooks; ++i) {
        if (g_ownedHooks[i].plugin != kPluginHandle_Invalid &&
            g_ownedHooks[i].handle.token == handle.token &&
            g_ownedHooks[i].handle.target == handle.target) {
            owner = g_ownedHooks[i].plugin;
            return true;
        }
    }
    return false;
}

void ForgetHookOwner(const HookHandle& handle) {
    std::lock_guard<std::mutex> lock(g_hookMutex);
    for (std::size_t i = 0; i < kMaxPluginHooks; ++i) {
        if (g_ownedHooks[i].plugin != kPluginHandle_Invalid &&
            g_ownedHooks[i].handle.token == handle.token &&
            g_ownedHooks[i].handle.target == handle.target) {
            g_ownedHooks[i] = OwnedHook{};
            return;
        }
    }
}

bool InstallByIDThunk(PluginHandle plugin, std::uint64_t id, void* detour,
                      HookHandle* out_handle) {
    if (detour == nullptr || out_handle == nullptr) return false;

    if (CurrentPluginHandle() != plugin || !IsLoadedPlugin(plugin)) {
        LogWrite(LogLevel::Error,
                 "plugin: InstallByID refused - handle %u is not the calling plugin",
                 static_cast<unsigned>(plugin));
        return false;
    }

    HookHandle installed{};
    const HookResult result = hook_install_by_id_with_fault_context(
        id, detour, FaultIdentityOf(plugin), &installed);
    if (result != HookResult::Ok) {
        LogPluginHandle(LogLevel::Error, plugin, "hook id %llu refused: %s",
                        static_cast<unsigned long long>(id), hook_result_text(result));
        return false;
    }

    if (!RecordHookOwner(installed, plugin)) {
        hook_uninstall(&installed);
        LogPluginHandle(LogLevel::Error, plugin,
                        "hook id %llu refused: ownership table full",
                        static_cast<unsigned long long>(id));
        return false;
    }

    LogPluginHandle(LogLevel::Info, plugin, "hook id %llu installed at 0x%llx",
                    static_cast<unsigned long long>(id),
                    static_cast<unsigned long long>(
                        reinterpret_cast<uintptr_t>(installed.target)));
    *out_handle = installed;
    return true;
}

bool InstallByAddressThunk(PluginHandle plugin, void* target, void* detour,
                           HookHandle* out_handle) {
    if (target == nullptr || detour == nullptr || out_handle == nullptr) return false;

    if (CurrentPluginHandle() != plugin || !IsLoadedPlugin(plugin)) {
        LogWrite(LogLevel::Error,
                 "plugin: InstallByAddress refused - handle %u is not the calling plugin",
                 static_cast<unsigned>(plugin));
        return false;
    }

    HookHandle installed{};
    const HookResult result = hook_install_with_fault_context(
        target, detour, FaultIdentityOf(plugin), &installed);
    if (result != HookResult::Ok) {
        LogPluginHandle(LogLevel::Error, plugin, "hook at 0x%llx refused: %s",
                        static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(target)),
                        hook_result_text(result));
        return false;
    }

    if (!RecordHookOwner(installed, plugin)) {
        hook_uninstall(&installed);
        LogPluginHandle(LogLevel::Error, plugin,
                        "hook at 0x%llx refused: ownership table full",
                        static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(target)));
        return false;
    }

    LogPluginHandle(LogLevel::Info, plugin, "hook at 0x%llx installed (by address)",
                    static_cast<unsigned long long>(
                        reinterpret_cast<uintptr_t>(installed.target)));
    *out_handle = installed;
    return true;
}

bool UninstallThunk(PluginHandle plugin, const HookHandle* handle) {
    if (handle == nullptr) return false;
    if (CurrentPluginHandle() != plugin || !IsLoadedPlugin(plugin)) {
        LogWrite(LogLevel::Error,
                 "plugin: Uninstall refused - handle %u is not the calling plugin",
                 static_cast<unsigned>(plugin));
        return false;
    }

    PluginHandle owner = kPluginHandle_Invalid;
    if (!FindHookOwner(*handle, owner) || owner != plugin) {
        LogPluginHandle(LogLevel::Error, plugin,
                        "Uninstall refused - that hook is not owned by this plugin");
        return false;
    }

    const HookResult result = hook_uninstall(handle);
    if (result != HookResult::Ok) {
        LogPluginHandle(LogLevel::Error, plugin, "Uninstall failed: %s",
                        hook_result_text(result));
        return false;
    }

    ForgetHookOwner(*handle);
    LogPluginHandle(LogLevel::Info, plugin, "hook id %llu uninstalled",
                    static_cast<unsigned long long>(handle->id));
    return true;
}

// Called from the hook engine's vectored handler on the faulting thread: no allocation, ever.
void HookFaultThunk(void* context, const HookFaultDetails& fault,
                    bool chain_continues) noexcept {
    char text[256];
    FormatHookFaultMessage(text, sizeof(text), fault, chain_continues);

    char line[512];
    const auto* identity = static_cast<const PluginFaultIdentity*>(context);
    if (identity != nullptr && identity->name[0] != '\0') {
        if (identity->modName[0] != '\0') {
            std::snprintf(line, sizeof(line), "plugin '%s' (mod '%s'): %s", identity->name,
                          identity->modName, text);
        } else {
            std::snprintf(line, sizeof(line), "plugin '%s': %s", identity->name, text);
        }
    } else {
        std::snprintf(line, sizeof(line), "hook: %s", text);
    }
    LogWrite(LogLevel::Warn, "%s", line);
}

void ReleasePluginHooks(PluginHandle plugin) {
    HookHandle doomed[kMaxPluginHooks];
    std::size_t count = 0;
    {
        std::lock_guard<std::mutex> lock(g_hookMutex);
        for (std::size_t i = 0; i < kMaxPluginHooks; ++i) {
            if (g_ownedHooks[i].plugin != plugin) continue;
            doomed[count++] = g_ownedHooks[i].handle;
            g_ownedHooks[i] = OwnedHook{};
        }
    }

    for (std::size_t i = 0; i < count; ++i) {
        const HookResult result = hook_uninstall(&doomed[i]);
        LogPluginHandle(result == HookResult::Ok ? LogLevel::Info : LogLevel::Error, plugin,
                        "hook id %llu removed because the plugin did not load (%s)",
                        static_cast<unsigned long long>(doomed[i].id),
                        hook_result_text(result));
    }
}

std::uintptr_t LookupByIDThunk(std::uint64_t id) {
    const AddressLookupFn lookup = g_addressLookup.load(std::memory_order_acquire);
    if (lookup == nullptr) return 0;
    std::uintptr_t address = 0;
    if (!lookup(id, address)) return 0;
    return address;
}

const Ck2seAddressLibraryInterface& AddressLibraryInterface() {
    static const Ck2seAddressLibraryInterface instance{kInterfaceVersion_AddressLibrary,
                                                       &LookupByIDThunk};
    return instance;
}

const Ck2seTrampolineInterface& TrampolineInterface() {
    static const Ck2seTrampolineInterface instance{kInterfaceVersion_Trampoline,
                                                   &InstallByIDThunk, &UninstallThunk,
                                                   &InstallByAddressThunk};
    return instance;
}

std::uint32_t CopyPathUtf8(const std::wstring& path, char* buffer, std::uint32_t capacity) {
    if (path.empty() || buffer == nullptr || capacity == 0) return 0;
    const int needed = WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, nullptr, 0, nullptr,
                                           nullptr);
    if (needed <= 1) return 0;
    const auto bytes = static_cast<std::uint32_t>(needed - 1);
    if (bytes >= capacity) return static_cast<std::uint32_t>(needed);
    const int written = WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, buffer,
                                            static_cast<int>(capacity), nullptr, nullptr);
    return written > 0 ? bytes : 0;
}

std::uint32_t GetUserDirectoryThunk(char* buffer, std::uint32_t capacity) {
    return CopyPathUtf8(ResolveUserDirectory().path, buffer, capacity);
}

std::uint32_t GetModDirectoryThunk(char* buffer, std::uint32_t capacity) {
    return CopyPathUtf8(ResolveModDirectory().path, buffer, capacity);
}

std::uint32_t GetActiveUserDirectoryThunk(char* buffer, std::uint32_t capacity) {
    std::wstring active;
    if (!ResolveActiveUserDirectory(active)) return 0;
    return CopyPathUtf8(active, buffer, capacity);
}

const Ck2seUserDirectoryInterface& UserDirectoryInterface() {
    static const Ck2seUserDirectoryInterface instance{kInterfaceVersion_UserDirectory,
                                                      &GetUserDirectoryThunk,
                                                      &GetModDirectoryThunk,
                                                      &GetActiveUserDirectoryThunk};
    return instance;
}

bool ConfigGetStringThunk(PluginHandle plugin, const char* key, char* out,
                          std::uint32_t capacity) {
    if (key == nullptr || out == nullptr || capacity == 0) return false;
    std::lock_guard<std::mutex> lock(g_registryMutex);
    for (const PluginRecord& record : g_plugins) {
        if (record.handle != plugin) continue;
        std::string value;
        if (!record.config.GetString(key, value)) return false;
        if (value.size() >= capacity) return false;  // the NUL would not fit
        std::memcpy(out, value.data(), value.size());
        out[value.size()] = '\0';
        return true;
    }
    return false;
}

bool ConfigGetIntThunk(PluginHandle plugin, const char* key, std::int64_t* out) {
    if (key == nullptr || out == nullptr) return false;
    std::lock_guard<std::mutex> lock(g_registryMutex);
    for (const PluginRecord& record : g_plugins) {
        if (record.handle == plugin) return record.config.GetInt(key, *out);
    }
    return false;
}

bool ConfigGetBoolThunk(PluginHandle plugin, const char* key, bool* out) {
    if (key == nullptr || out == nullptr) return false;
    std::lock_guard<std::mutex> lock(g_registryMutex);
    for (const PluginRecord& record : g_plugins) {
        if (record.handle == plugin) return record.config.GetBool(key, *out);
    }
    return false;
}

std::uint32_t ConfigGetSourcePathThunk(PluginHandle plugin, char* buffer,
                                       std::uint32_t capacity) {
    std::lock_guard<std::mutex> lock(g_registryMutex);
    for (const PluginRecord& record : g_plugins) {
        if (record.handle == plugin) return CopyPathUtf8(record.configPath, buffer, capacity);
    }
    return 0;
}

const Ck2seConfigInterface& ConfigInterface() {
    static const Ck2seConfigInterface instance{kInterfaceVersion_Config, &ConfigGetStringThunk,
                                               &ConfigGetIntThunk, &ConfigGetBoolThunk,
                                               &ConfigGetSourcePathThunk};
    return instance;
}

bool SaveEventListenerThunk(PluginHandle plugin, Ck2seSaveEventCallback callback) {
    if (plugin != CurrentPluginHandle()) {
        LogWrite(LogLevel::Warn,
                 "save events: register refused - handle %u does not match the calling "
                 "plugin (handle %u)",
                 static_cast<unsigned>(plugin), static_cast<unsigned>(CurrentPluginHandle()));
        return false;
    }
    if (callback == nullptr || !IsLoadedPlugin(plugin)) {
        LogWrite(LogLevel::Warn,
                 "save events: register refused - 0x%x is not a loaded plugin",
                 static_cast<unsigned>(plugin));
        return false;
    }
    const std::string name = PluginNameOf(plugin);
    return SaveHookAddListener(plugin, name.c_str(), callback);
}

const Ck2seSaveEventsInterface& SaveEventsInterface() {
    static const Ck2seSaveEventsInterface instance{kInterfaceVersion_SaveEvents,
                                                   &SaveEventListenerThunk};
    return instance;
}

const Ck2seInterface& HostInterface() {
    static const Ck2seInterface instance{kCk2seVersion, kCk2RuntimeVersion, &QueryInterfaceThunk,
                                         &GetPluginHandleThunk};
    return instance;
}

void* QueryInterfaceThunk(std::uint32_t interfaceId) {
    switch (interfaceId) {
        case kInterface_Logging:
            return const_cast<Ck2seLoggingInterface*>(&LoggingInterface());
        case kInterface_Messaging:
            return const_cast<Ck2seMessagingInterface*>(&MessagingInterface());
        case kInterface_AddressLibrary:
            return const_cast<Ck2seAddressLibraryInterface*>(&AddressLibraryInterface());
        case kInterface_Trampoline:
            return const_cast<Ck2seTrampolineInterface*>(&TrampolineInterface());
        case kInterface_UserDirectory:
            return const_cast<Ck2seUserDirectoryInterface*>(&UserDirectoryInterface());
        case kInterface_Config:
            return const_cast<Ck2seConfigInterface*>(&ConfigInterface());
        case kInterface_SaveEvents:
            return const_cast<Ck2seSaveEventsInterface*>(&SaveEventsInterface());
        case kInterface_Script:
        default:
            return nullptr;
    }
}

}  // namespace plugin_loader_detail

using namespace plugin_loader_detail;

EnabledModFolders EnabledModFoldersInModOrder() {
    EnabledModFolders result;

    const UserDirResolution mod = ResolveModDirectory();
    if (mod.path.empty() || !DirectoryExists(mod.path)) return result;

    const std::wstring baseDirectory = ParentDirectory(mod.path);
    const std::vector<ModDescriptor> descriptors =
        ReadModDescriptors(mod.path, baseDirectory, true);
    const EnabledModList enabled = ReadEnabledModList();
    result.listKnown = enabled.known;
    if (enabled.known) result.source = enabled.source;

    const auto add = [&result](const ModDescriptor& descriptor) {
        for (const EnabledModFolder& known : result.mods) {
            if (SamePath(known.directory, descriptor.directory)) {
                return;  // two descriptors, one folder: one source
            }
        }
        result.mods.push_back(EnabledModFolder{descriptor.directory, descriptor.name});
    };

    if (!enabled.known) {
        for (const ModDescriptor& descriptor : descriptors) add(descriptor);
        return result;
    }

    std::vector<char> claimed(descriptors.size(), 0);
    for (const std::wstring& token : enabled.tokens) {
        for (std::size_t index = 0; index < descriptors.size(); ++index) {
            if (claimed[index] != 0) continue;
            if (!DescriptorMatchesToken(descriptors[index], baseDirectory, token)) continue;
            claimed[index] = 1;
            add(descriptors[index]);
            break;
        }
    }

    for (std::size_t index = 0; index < descriptors.size(); ++index) {
        if (claimed[index] != 0) continue;
        if (!DescriptorIsEnabled(descriptors[index], baseDirectory, enabled.tokens)) continue;
        add(descriptors[index]);
    }
    return result;
}

void FormatHookFaultMessage(char* out, std::size_t capacity,
                            const HookFaultDetails& fault,
                            bool chainContinues) noexcept {
    if (out == nullptr || capacity == 0) return;
    out[0] = '\0';

    char site[192];
    FormatFaultSite(site, sizeof(site), fault);

    const char* name = ExceptionText(fault.exceptionCode);
    const auto target =
        static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(fault.target));
    if (!chainContinues) {
        if (name != nullptr) {
            std::snprintf(out, capacity,
                          "detour at 0x%llx faulted: %s (noncontinuable)%s; "
                          "the call cannot continue",
                          target, name, site);
        } else {
            std::snprintf(out, capacity,
                          "detour at 0x%llx faulted: exception 0x%08x (noncontinuable)%s; "
                          "the call cannot continue",
                          target, fault.exceptionCode, site);
        }
        return;
    }

    if (name != nullptr) {
        std::snprintf(out, capacity,
                      "detour at 0x%llx faulted: %s (0x%08x)%s; call skipped, chain continued",
                      target, name, fault.exceptionCode, site);
    } else {
        std::snprintf(out, capacity,
                      "detour at 0x%llx faulted: exception 0x%08x%s; call skipped, chain continued",
                      target, fault.exceptionCode, site);
    }
}

void SetAddressLookup(AddressLookupFn lookup) {
    g_addressLookup.store(lookup, std::memory_order_release);
}

const Ck2seInterface& HostInterfaceForPlugins() { return HostInterface(); }

PluginHandle CurrentPluginHandle() noexcept { return t_currentPlugin; }

PluginContextScope::PluginContextScope(PluginHandle handle) noexcept : previous_(t_currentPlugin) {
    t_currentPlugin = handle;
}

PluginContextScope::~PluginContextScope() { t_currentPlugin = previous_; }

bool IsLoadedPlugin(PluginHandle handle) {
    std::lock_guard<std::mutex> lock(g_registryMutex);
    for (const PluginRecord& record : g_plugins) {
        if (record.handle == handle) return true;
    }
    return false;
}

void HoldRegistryLocksForTest(bool hold) noexcept {
    if (hold) {
        g_hookMutex.lock();
        g_registryMutex.lock();
    } else {
        g_registryMutex.unlock();
        g_hookMutex.unlock();
    }
}

std::string PluginNameOf(PluginHandle handle) {
    std::lock_guard<std::mutex> lock(g_registryMutex);
    for (const PluginRecord& record : g_plugins) {
        if (record.handle == handle) return record.name;
    }
    return std::string();
}

namespace {

std::wstring ModuleDirectory(const void* address) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(address), &self)) {
        return std::wstring();
    }
    wchar_t path[MAX_PATH * 4];
    const DWORD length = GetModuleFileNameW(self, path, MAX_PATH * 4);
    if (length == 0 || length >= MAX_PATH * 4) return std::wstring();
    return ParentDirectory(std::wstring(path, length));
}

}  // namespace

std::vector<std::wstring> BundledNetFoldersIn(const std::wstring& coreDirectory) {
    std::vector<std::wstring> folders;
    if (coreDirectory.empty()) return folders;
    const std::wstring mods = JoinPath(coreDirectory, L"mods");
    if (!DirectoryExists(mods)) return folders;

    std::vector<std::wstring> names;
    WIN32_FIND_DATAW found{};
    HANDLE search = FindFirstFileW(JoinPath(mods, L"*").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return folders;
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) continue;
        if (wcscmp(found.cFileName, L".") == 0 || wcscmp(found.cFileName, L"..") == 0) continue;
        names.emplace_back(found.cFileName);
    } while (FindNextFileW(search, &found) != FALSE);
    FindClose(search);

    SortFileNames(names);
    for (const std::wstring& name : names) {
        const std::wstring net = JoinPath(JoinPath(JoinPath(mods, name), L"ck2se"), L"net");
        if (DirectoryExists(net)) folders.push_back(net);
    }
    return folders;
}

std::size_t EnabledNetFoldersFor(const std::wstring& coreDirectory, char* buffer,
                                 std::size_t capacity) {
    const EnabledModFolders enabled = EnabledModFoldersInModOrder();
    std::vector<std::wstring> folders = BundledNetFoldersIn(coreDirectory);
    for (const EnabledModFolder& folder : enabled.mods) {
        folders.push_back(JoinPath(JoinPath(folder.directory, L"ck2se"), L"net"));
    }

    std::string list;
    for (const std::wstring& net : folders) {
        if (!DirectoryExists(net)) continue;
        const std::string utf8 = ToUtf8(net);
        if (utf8.empty()) continue;
        list += utf8;
        list.push_back('\0');
    }
    if (list.empty()) return 0;
    list.push_back('\0');  // the list's own terminator

    const std::size_t required = list.size();
    if (buffer == nullptr || capacity < required) return required;
    std::memcpy(buffer, list.data(), required);
    return required;
}

std::size_t EnabledNetFolders(char* buffer, std::size_t capacity) {
    const std::wstring core =
        ModuleDirectory(reinterpret_cast<const void*>(&EnabledNetFoldersFor));
    return EnabledNetFoldersFor(core, buffer, capacity);
}

bool IsPluginNamedLoaded(const char* name) {
    if (name == nullptr || name[0] == '\0') return false;
    for (const PluginRecord& record : g_plugins) {
        if (_stricmp(record.name.c_str(), name) == 0) return true;
    }
    return false;
}

}  // namespace ck2se

extern "C" __declspec(dllexport) unsigned CK2SE_EnabledNetFolders(char* buffer,
                                                                  unsigned capacity) {
    return static_cast<unsigned>(ck2se::EnabledNetFolders(buffer, capacity));
}
