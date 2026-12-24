#include "plugin_loader_internal.h"

namespace ck2se {
namespace plugin_loader_detail {

// SEH containment: a plugin that dereferences null in Load must not take the game down.
bool CallPluginLoad(Ck2sePluginLoadFn load, const Ck2seInterface* host,
                    unsigned long& exceptionCode) {
    __try {
        exceptionCode = 0;
        return load(host);
    } __except (GetExceptionCode() == kCppExceptionCode
                    ? EXCEPTION_CONTINUE_SEARCH
                    : (exceptionCode = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER)) {
        return false;
    }
}

bool LoadOne(const std::wstring& path, const std::wstring& fileName,
             const std::string& modName, std::string* reasonOut) {
    const std::string fallbackName = FileStem(fileName);
    LogPluginLine(LogLevel::Info, fallbackName, modName, "loading %s", ToUtf8(path).c_str());

    const auto reject = [&](const std::string& label, const std::string& why) {
        LogPluginLine(LogLevel::Error, label, modName, "rejected - %s", why.c_str());
        if (reasonOut != nullptr) *reasonOut = why;
        return false;
    };

// Full path plus LOAD_WITH_ALTERED_SEARCH_PATH: a plugin's dependencies resolve beside it.
    HMODULE module = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (module == nullptr) {
        char why[96];
        std::snprintf(why, sizeof(why), "LoadLibraryExW failed (win32 %lu)",
                      static_cast<unsigned long>(GetLastError()));
        return reject(fallbackName, why);
    }

    const auto* version = reinterpret_cast<const Ck2sePluginVersionData*>(
        GetProcAddress(module, "Ck2sePlugin_Version"));
    if (version == nullptr) {
        return reject(fallbackName, "missing export Ck2sePlugin_Version");
    }

    const auto load =
        reinterpret_cast<Ck2sePluginLoadFn>(GetProcAddress(module, "Ck2sePlugin_Load"));
    if (load == nullptr) {
        return reject(fallbackName, "missing export Ck2sePlugin_Load");
    }

    if (version->dataVersion < 1 || version->dataVersion > kCk2sePluginVersionDataVersion) {
        char why[96];
        std::snprintf(why, sizeof(why),
                      "version data version %u is not supported by this core (supports 1)",
                      static_cast<unsigned>(version->dataVersion));
        return reject(fallbackName, why);
    }

    const std::string name = BoundedString(version->name, kPluginNameMax);
    const std::string author = BoundedString(version->author, kPluginAuthorMax);
    const std::string label = name.empty() ? fallbackName : name;
    if (name.empty()) {
        return reject(fallbackName, "Ck2sePlugin_Version declares no plugin name");
    }

    if (!modName.empty()) {
        bool coreLoaded = false;
        {
            std::lock_guard<std::mutex> lock(g_registryMutex);
            for (const PluginRecord& record : g_plugins) {
                if (record.modName.empty() && _stricmp(record.name.c_str(), name.c_str()) == 0) {
                    coreLoaded = true;
                    break;
                }
            }
        }
        if (coreLoaded) {
            FreeLibrary(module);
            return reject(label,
                          "a core plugin with this name is already loaded - mod copy refused");
        }
    }

    if (version->minimumCk2seVersion > kCk2seVersion) {
        char why[128];
        std::snprintf(why, sizeof(why), "requires CK2SE %s, this core is %s",
                      FormatVersion(version->minimumCk2seVersion).c_str(),
                      FormatVersion(kCk2seVersion).c_str());
        return reject(label, why);
    }

    std::vector<std::uint32_t> compatibleBuilds;
    for (std::size_t index = 0; index < kCompatibleBuildsMax; ++index) {
        if (version->compatibleBuilds[index] == 0) break;
        compatibleBuilds.push_back(version->compatibleBuilds[index]);
    }

    if (compatibleBuilds.empty()) {
        char why[128];
        std::snprintf(why, sizeof(why),
                      "declares no compatible CK2 builds (this build is %s)",
                      FormatVersion(kCk2RuntimeVersion).c_str());
        return reject(label, why);
    }

    const bool buildMatches =
        std::find(compatibleBuilds.begin(), compatibleBuilds.end(), kCk2RuntimeVersion) !=
        compatibleBuilds.end();
    if (!buildMatches) {
        std::string declared;
        for (const std::uint32_t build : compatibleBuilds) {
            if (!declared.empty()) declared += ", ";
            declared += FormatVersion(build);
        }
        char why[192];
        std::snprintf(why, sizeof(why),
                      "compatible CK2 builds [%s] do not include this build %s", declared.c_str(),
                      FormatVersion(kCk2RuntimeVersion).c_str());
        return reject(label, why);
    }

    std::wstring knownUserDirectory;
    ResolvedUserDirectoryIfKnown(knownUserDirectory);
    ConfigLoadResult configLoad = LoadPluginConfig(path, knownUserDirectory);
    switch (configLoad.status) {
        case ConfigLoadStatus::Loaded:
            LogPluginLine(LogLevel::Info, label, modName, "config: %s",
                          ToUtf8(configLoad.path).c_str());
            break;
        case ConfigLoadStatus::Missing:
            LogPluginLine(LogLevel::Info, label, modName,
                          "config: %s.json is absent - every lookup misses", fallbackName.c_str());
            break;
        case ConfigLoadStatus::TooLarge:
            LogPluginLine(LogLevel::Warn, label, modName,
                          "config: %s is larger than %zu bytes - treated as absent",
                          ToUtf8(configLoad.path).c_str(), kMaxConfigBytes);
            break;
        case ConfigLoadStatus::Unreadable:
            LogPluginLine(LogLevel::Warn, label, modName,
                          "config: %s could not be read - treated as absent",
                          ToUtf8(configLoad.path).c_str());
            break;
        case ConfigLoadStatus::Invalid:
            LogPluginLine(LogLevel::Warn, label, modName,
                          "config: %s is not valid JSON at byte %zu (%s) - treated as absent",
                          ToUtf8(configLoad.path).c_str(), configLoad.errorOffset,
                          configLoad.error.c_str());
            break;
    }

    PluginHandle handle = kPluginHandle_Invalid;
    {
        PluginFaultIdentity* faultIdentity = NewFaultIdentity(name, modName);
        std::lock_guard<std::mutex> lock(g_registryMutex);
        handle = g_nextHandle++;
        PluginRecord record;
        record.handle = handle;
        record.name = name;
        record.modName = modName;
        record.module = module;
        record.faultIdentity = faultIdentity;
        record.dllPath = path;
        record.configPath = std::move(configLoad.path);
        record.config = std::move(configLoad.config);
        g_plugins.push_back(std::move(record));
    }

    LogPluginLine(LogLevel::Info, label, modName, "handle %u, version %s by %s",
                  static_cast<unsigned>(handle), FormatVersion(version->pluginVersion).c_str(),
                  author.empty() ? "unknown author" : author.c_str());

    bool loaded = false;
    unsigned long exceptionCode = 0;
    {
        PluginContextScope scope(handle);
        try {
            loaded = CallPluginLoad(load, &HostInterface(), exceptionCode);
        } catch (...) {
            ReleasePluginHooks(handle);
            RemoveRecord(handle);
            EventBusRemoveListeners(handle);
            SaveHookRemoveListeners(handle);
            return reject(label, "Load threw a C++ exception");
        }
    }

    if (exceptionCode != 0) {
        ReleasePluginHooks(handle);
        RemoveRecord(handle);
        EventBusRemoveListeners(handle);
        SaveHookRemoveListeners(handle);
        char why[96];
        std::snprintf(why, sizeof(why), "Load raised exception 0x%08lx", exceptionCode);
        return reject(label, why);
    }

    if (!loaded) {
        ReleasePluginHooks(handle);
        RemoveRecord(handle);
        EventBusRemoveListeners(handle);
        SaveHookRemoveListeners(handle);
        return reject(label, "Load returned false");
    }

    LogPluginLine(LogLevel::Info, label, modName, "Load returned true");
    return true;
}

void FormatFaultSite(char* out, std::size_t capacity,
                     const HookFaultDetails& fault) noexcept {
    if (out == nullptr || capacity == 0) return;
    out[0] = '\0';

    if (fault.instruction == nullptr) {
        std::snprintf(out, capacity, " at an unknown instruction");
        return;
    }

    char location[96];
    if (fault.module[0] != '\0') {
        std::snprintf(location, sizeof(location), "at %s+0x%llx", fault.module,
                      static_cast<unsigned long long>(fault.moduleOffset));
    } else {
        std::snprintf(location, sizeof(location), "at 0x%llx",
                      static_cast<unsigned long long>(
                          reinterpret_cast<std::uintptr_t>(fault.instruction)));
    }

    const char* access = FaultAccessText(fault.access);
    if (access != nullptr) {
        std::snprintf(out, capacity, " %s 0x%llx %s %s", access,
                      static_cast<unsigned long long>(
                          reinterpret_cast<std::uintptr_t>(fault.accessed)),
                      location, FaultSiteText(fault.site));
    } else {
        std::snprintf(out, capacity, " %s %s", location, FaultSiteText(fault.site));
    }
}

}  // namespace plugin_loader_detail

using namespace plugin_loader_detail;

PluginLoadSummary LoadCorePlugins(const wchar_t* pluginsDirectory) {
    PluginLoadSummary summary;

    hook_set_fault_reporter(&HookFaultThunk, nullptr);

    if (pluginsDirectory == nullptr || pluginsDirectory[0] == L'\0') {
        LogWrite(LogLevel::Error, "plugins: no core plugin directory given - loading none");
        return summary;
    }

    const std::wstring coreDirectory(pluginsDirectory);
    LogWrite(LogLevel::Info,
             "plugins: core phase: scanning %s (loads and installs hooks before any "
             "user-directory wait)",
             ToUtf8(coreDirectory).c_str());

    std::vector<std::wstring> coreNames;
    DWORD scanError = 0;
    switch (ListDllFiles(coreDirectory, coreNames, scanError)) {
        case DirScan::Ok:
            break;
        case DirScan::Missing:
            LogWrite(LogLevel::Info, "plugins: no plugins directory at %s - no core plugins",
                     ToUtf8(coreDirectory).c_str());
            break;
        case DirScan::Failed:
            LogWrite(LogLevel::Error, "plugins: FindFirstFileW failed (win32 %lu) for %s",
                     static_cast<unsigned long>(scanError), ToUtf8(coreDirectory).c_str());
            break;
    }

    summary.candidates = coreNames.size();
    for (const std::wstring& fileName : coreNames) {
        const std::wstring path = JoinPath(coreDirectory, fileName);
        if (LoadOne(path, fileName, std::string(), nullptr)) {
            ++summary.loaded;
        } else {
            ++summary.rejected;
        }
    }

    LogWrite(LogLevel::Info,
             "plugins: core phase complete: %zu candidate(s), %zu loaded, %zu rejected - hooks "
             "are installed; nothing has waited for the user directory",
             summary.candidates, summary.loaded, summary.rejected);
    return summary;
}

PluginLoadSummary LoadModPlugins(const wchar_t* pluginsDirectory,
                                 const PluginLoadSummary& coreSummary) {
    PluginLoadSummary summary;

    hook_set_fault_reporter(&HookFaultThunk, nullptr);

    if (pluginsDirectory == nullptr || pluginsDirectory[0] == L'\0') {
        LogWrite(LogLevel::Error, "plugins: no core plugin directory given - loading no mod plugins");
        return summary;
    }

    LogWrite(LogLevel::Info,
             "plugins: mod phase: discovering mod plugins (the phase a user-directory wait delays)");

    const std::wstring coreDirectory(pluginsDirectory);
    std::vector<PluginSource> sources;
    std::vector<std::wstring> coreNames;
    DWORD ignoredError = 0;
    if (ListDllFiles(coreDirectory, coreNames, ignoredError) == DirScan::Ok) {
        for (const std::wstring& fileName : coreNames) {
            sources.push_back(
                PluginSource{JoinPath(coreDirectory, fileName), fileName, std::string()});
        }
    }
    const std::size_t coreSeed = sources.size();

    CollectModPluginSources(sources);

    summary.candidates = sources.size() - coreSeed;
    LogWrite(LogLevel::Info, "plugins: %zu candidate(s)",
             coreSummary.candidates + summary.candidates);

    std::size_t modLoaded = 0;
    std::vector<std::string> modsWithPlugins;
    std::string ck2netRejection;
    bool ck2netRejected = false;
    for (std::size_t index = coreSeed; index < sources.size(); ++index) {
        const PluginSource& source = sources[index];
        const bool isHost = _stricmp(FileStem(source.fileName).c_str(), "CK2NET") == 0;

        std::string reason;
        if (LoadOne(source.path, source.fileName, source.modName, &reason)) {
            ++summary.loaded;
            ++modLoaded;
            if (std::find(modsWithPlugins.begin(), modsWithPlugins.end(), source.modName) ==
                modsWithPlugins.end()) {
                modsWithPlugins.push_back(source.modName);
            }
        } else {
            ++summary.rejected;
            if (isHost) {
                ck2netRejected = true;
                ck2netRejection = reason.empty() ? "see the rejection line above" : reason;
            }
        }
    }

    LogWrite(LogLevel::Info, "plugins: %zu loaded, %zu rejected",
             coreSummary.loaded + summary.loaded, coreSummary.rejected + summary.rejected);
    if (modLoaded == 0) {
        LogWrite(LogLevel::Info, "plugins: %zu core, no mod plugins found", coreSummary.loaded);
    } else {
        LogWrite(LogLevel::Info, "plugins: %zu core, %zu from %zu mod(s)", coreSummary.loaded,
                 modLoaded, modsWithPlugins.size());
    }

    if (!IsPluginNamedLoaded("CK2NET")) {
        const EnabledModFolders enabledMods = EnabledModFoldersInModOrder();
        std::size_t netFolders = 0;
        for (const EnabledModFolder& folder : enabledMods.mods) {
            if (DirectoryExists(JoinPath(JoinPath(folder.directory, L"ck2se"), L"net"))) {
                ++netFolders;
            }
        }

        if (ck2netRejected) {
            LogWrite(LogLevel::Error,
                     "ck2net: the CK2NET plugin was REJECTED (%s) - %zu enabled mod(s) that ship "
                     "ck2se\\net cannot configure",
                     ck2netRejection.c_str(), netFolders);
        } else if (netFolders > 0) {
            LogWrite(LogLevel::Error,
                     "ck2net: %zu enabled mod(s) ship ck2se\\net, but the CK2NET core plugin is "
                     "not loaded - %s\\CK2NET.dll and %s\\managed\\ are missing or rejected "
                     "(ck2se deploy installs them)",
                     netFolders, ToUtf8(coreDirectory).c_str(), ToUtf8(coreDirectory).c_str());
        }
    }

    if (coreSummary.loaded + summary.loaded > 0) {
        const std::size_t postLoad =
            EventBusDispatch(kPluginHandle_Invalid, kMessage_PostLoad, nullptr, 0, nullptr);
        LogWrite(LogLevel::Info, "messaging: PostLoad delivered to %zu listener(s)", postLoad);

        const std::size_t postPostLoad =
            EventBusDispatch(kPluginHandle_Invalid, kMessage_PostPostLoad, nullptr, 0, nullptr);
        LogWrite(LogLevel::Info, "messaging: PostPostLoad delivered to %zu listener(s)",
                 postPostLoad);
    } else {
        LogWrite(LogLevel::Info, "messaging: no plugins loaded - PostLoad and PostPostLoad not sent");
    }

    return summary;
}

PluginLoadSummary LoadAllPlugins(const wchar_t* pluginsDirectory) {
    PluginLoadSummary summary;

    if (pluginsDirectory == nullptr || pluginsDirectory[0] == L'\0') {
        LogWrite(LogLevel::Error, "plugins: no plugin directory given - loading none");
        return summary;
    }

    const PluginLoadSummary core = LoadCorePlugins(pluginsDirectory);
    const PluginLoadSummary mod = LoadModPlugins(pluginsDirectory, core);

    summary.candidates = core.candidates + mod.candidates;
    summary.loaded = core.loaded + mod.loaded;
    summary.rejected = core.rejected + mod.rejected;
    return summary;
}

}  // namespace ck2se
