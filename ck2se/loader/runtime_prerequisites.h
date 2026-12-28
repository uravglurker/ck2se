#pragma once

#include <windows.h>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

// Boot-time prerequisites for CK2SE.exe: the .NET 10 (ASP.NET Core) runtime
// CK2NET loads through hostfxr, and the WebView2 Runtime CK2UI uses for
// web-UI mods. Detection, prompt text and the install flow live here as pure
// rules over injected readers and callbacks so they are testable without a
// dialog, a network or the real registry; the launcher wires the Win32 side.
namespace ck2se {
namespace launcher {

// Pinned official Microsoft downloads: the .NET 10 ASP.NET Core Runtime
// win-x64 bundle (10.0.16, carries Microsoft.NETCore.App and
// Microsoft.AspNetCore.App) and the WebView2 Evergreen Bootstrapper.
constexpr const wchar_t* kDotnetInstallerUrl =
    L"https://builds.dotnet.microsoft.com/dotnet/aspnetcore/Runtime/10.0.16/"
    L"aspnetcore-runtime-10.0.16-win-x64.exe";
constexpr const wchar_t* kWebView2BootstrapperUrl =
    L"https://go.microsoft.com/fwlink/p/?LinkId=2124703";
constexpr const wchar_t* kDotnetInstallerFileName = L"ck2se-dotnet10-aspnetcore-runtime.exe";
constexpr const wchar_t* kWebView2InstallerFileName = L"ck2se-webview2-bootstrapper.exe";

constexpr const wchar_t* kLauncherDialogTitle = L"CK2SE launcher";
constexpr const wchar_t* kSimulatedMissingReason = L"simulated missing for preview";

enum class SimulatedMissing { None, Dotnet, WebView2, Both };

inline bool ParseSimulatedMissing(const std::wstring& text, SimulatedMissing& simulated) {
    if (text == L"dotnet") {
        simulated = SimulatedMissing::Dotnet;
    } else if (text == L"webview2") {
        simulated = SimulatedMissing::WebView2;
    } else if (text == L"both") {
        simulated = SimulatedMissing::Both;
    } else {
        return false;
    }
    return true;
}

inline bool SimulatesDotnetMissing(SimulatedMissing simulated) {
    return simulated == SimulatedMissing::Dotnet || simulated == SimulatedMissing::Both;
}

inline bool SimulatesWebView2Missing(SimulatedMissing simulated) {
    return simulated == SimulatedMissing::WebView2 || simulated == SimulatedMissing::Both;
}

constexpr const wchar_t* kWebView2ClientKey =
    L"Software\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}";
constexpr const wchar_t* kWebView2MachineClientKey =
    L"SOFTWARE\\WOW6432Node\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}";
constexpr const wchar_t* kWebView2MachineClientKeyNative =
    L"SOFTWARE\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}";

constexpr int kRequiredDotnetMajor = 10;

struct PrerequisiteFileSystem {
    std::function<bool(const std::wstring&)> fileExists;
    std::function<bool(const std::wstring&)> directoryExists;
    std::function<std::vector<std::wstring>(const std::wstring&)> listSubdirectories;
};

inline std::wstring JoinPrerequisitePath(const std::wstring& dir, const wchar_t* name) {
    if (dir.empty()) return name;
    if (dir.back() == L'\\' || dir.back() == L'/') return dir + name;
    return dir + L"\\" + name;
}

inline std::wstring TrimPrerequisitePath(std::wstring path) {
    while (path.size() > 3 && (path.back() == L'\\' || path.back() == L'/')) path.pop_back();
    return path;
}

inline PrerequisiteFileSystem Win32PrerequisiteFileSystem() {
    PrerequisiteFileSystem fs;
    fs.fileExists = [](const std::wstring& path) {
        const DWORD attrs = GetFileAttributesW(path.c_str());
        return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
    };
    fs.directoryExists = [](const std::wstring& path) {
        const DWORD attrs = GetFileAttributesW(path.c_str());
        return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
    };
    fs.listSubdirectories = [](const std::wstring& dir) {
        std::vector<std::wstring> names;
        WIN32_FIND_DATAW item{};
        const std::wstring pattern = JoinPrerequisitePath(dir, L"*");
        HANDLE find = FindFirstFileW(pattern.c_str(), &item);
        if (find == INVALID_HANDLE_VALUE) return names;
        do {
            if ((item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) continue;
            if (wcscmp(item.cFileName, L".") == 0 || wcscmp(item.cFileName, L"..") == 0) continue;
            names.emplace_back(item.cFileName);
        } while (FindNextFileW(find, &item));
        FindClose(find);
        return names;
    };
    return fs;
}

using EnvironmentReader = std::function<std::wstring(const wchar_t*)>;

inline EnvironmentReader Win32EnvironmentReader() {
    return [](const wchar_t* name) {
        std::vector<wchar_t> buffer(32768, L'\0');
        const DWORD length =
            GetEnvironmentVariableW(name, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0 || length >= buffer.size()) return std::wstring();
        return std::wstring(buffer.data(), length);
    };
}

inline bool ParseDotnetVersion(const std::wstring& text, std::vector<int>& fields) {
    fields.clear();
    if (text.empty() || text[0] < L'0' || text[0] > L'9') return false;
    std::size_t pos = 0;
    for (;;) {
        const std::size_t dot = text.find(L'.', pos);
        const std::size_t end = dot == std::wstring::npos ? text.size() : dot;
        if (end == pos || end - pos > 6) return false;
        int value = 0;
        for (std::size_t i = pos; i < end; ++i) {
            if (text[i] < L'0' || text[i] > L'9') return false;
            value = value * 10 + (text[i] - L'0');
        }
        fields.push_back(value);
        if (dot == std::wstring::npos) break;
        pos = dot + 1;
    }
    return !fields.empty();
}

inline int CompareDotnetVersions(const std::wstring& left, const std::wstring& right) {
    std::vector<int> a;
    std::vector<int> b;
    ParseDotnetVersion(left, a);
    ParseDotnetVersion(right, b);
    for (std::size_t i = 0; i < 4; ++i) {
        const int x = i < a.size() ? a[i] : 0;
        const int y = i < b.size() ? b[i] : 0;
        if (x != y) return x - y;
    }
    return 0;
}

// Same scan as ck2net_host.cpp: the highest dotted version folder under
// <root>\host\fxr that holds hostfxr.dll.
inline std::wstring FindHostfxrVersion(const PrerequisiteFileSystem& fs,
                                       const std::wstring& root) {
    if (!fs.listSubdirectories || !fs.fileExists) return std::wstring();
    const std::wstring fxrRoot = JoinPrerequisitePath(JoinPrerequisitePath(root, L"host"), L"fxr");
    std::wstring best;
    for (const std::wstring& name : fs.listSubdirectories(fxrRoot)) {
        std::vector<int> fields;
        if (!ParseDotnetVersion(name, fields)) continue;
        if (!fs.fileExists(JoinPrerequisitePath(JoinPrerequisitePath(fxrRoot, name.c_str()),
                                                L"hostfxr.dll"))) {
            continue;
        }
        if (!best.empty() && CompareDotnetVersions(name, best) <= 0) continue;
        best = name;
    }
    return best;
}

// The runtimeconfig pins 10.0.0 with rollForward LatestMinor: any 10.x.y with
// the framework's marker assembly satisfies it, while another major does not.
inline std::wstring FindDotnetFrameworkVersion(const PrerequisiteFileSystem& fs,
                                               const std::wstring& root,
                                               const wchar_t* framework,
                                               const wchar_t* markerFile) {
    if (!fs.listSubdirectories || !fs.fileExists) return std::wstring();
    const std::wstring shared = JoinPrerequisitePath(root, L"shared");
    const std::wstring frameworkRoot = JoinPrerequisitePath(shared, framework);
    std::wstring best;
    for (const std::wstring& name : fs.listSubdirectories(frameworkRoot)) {
        std::vector<int> fields;
        if (!ParseDotnetVersion(name, fields) || fields.size() < 2) continue;
        if (fields[0] != kRequiredDotnetMajor) continue;
        const std::wstring versionDir = JoinPrerequisitePath(frameworkRoot, name.c_str());
        if (!fs.fileExists(JoinPrerequisitePath(versionDir, markerFile))) continue;
        if (!best.empty() && CompareDotnetVersions(name, best) <= 0) continue;
        best = name;
    }
    return best;
}

struct DotnetRuntimeCheck {
    bool present = false;
    std::wstring root;
    std::wstring hostfxrVersion;
    std::wstring netCoreVersion;
    std::wstring aspNetVersion;
    std::wstring reason;

    std::wstring Summary() const {
        if (!present) return reason;
        return L".NET 10 (Microsoft.NETCore.App " + netCoreVersion +
               L", Microsoft.AspNetCore.App " + aspNetVersion + L", hostfxr " + hostfxrVersion +
               L") under " + root;
    }
};

// Mirrors ck2net_host.cpp's FindHostfxr: DOTNET_ROOT wins when non-empty,
// otherwise %ProgramFiles%\dotnet; there is no fallback between the two.
inline DotnetRuntimeCheck CheckDotnetRuntime(const PrerequisiteFileSystem& fs,
                                             const EnvironmentReader& environment) {
    DotnetRuntimeCheck check;
    const std::wstring dotnetRoot = environment ? environment(L"DOTNET_ROOT") : std::wstring();
    if (!dotnetRoot.empty() && dotnetRoot.size() < 32768) {
        check.root = TrimPrerequisitePath(dotnetRoot);
    } else {
        const std::wstring programFiles = environment ? environment(L"ProgramFiles") : std::wstring();
        if (programFiles.empty()) {
            check.reason = L"neither DOTNET_ROOT nor ProgramFiles is set";
            return check;
        }
        check.root = JoinPrerequisitePath(TrimPrerequisitePath(programFiles), L"dotnet");
    }

    if (!fs.directoryExists || !fs.directoryExists(check.root)) {
        check.reason = L"there is no .NET installation folder at " + check.root;
        return check;
    }
    check.hostfxrVersion = FindHostfxrVersion(fs, check.root);
    if (check.hostfxrVersion.empty()) {
        check.reason = L"hostfxr.dll is missing under " + check.root + L"\\host\\fxr";
        return check;
    }
    check.netCoreVersion = FindDotnetFrameworkVersion(fs, check.root, L"Microsoft.NETCore.App",
                                                      L"System.Private.CoreLib.dll");
    if (check.netCoreVersion.empty()) {
        check.reason = L"Microsoft.NETCore.App 10.x is missing under " + check.root + L"\\shared";
        return check;
    }
    check.aspNetVersion = FindDotnetFrameworkVersion(fs, check.root, L"Microsoft.AspNetCore.App",
                                                     L"Microsoft.AspNetCore.dll");
    if (check.aspNetVersion.empty()) {
        check.reason = L"Microsoft.AspNetCore.App 10.x is missing under " + check.root + L"\\shared";
        return check;
    }
    check.present = true;
    return check;
}

using RegistryValueReader =
    std::function<std::wstring(HKEY, const wchar_t*, const wchar_t*)>;

inline std::wstring NormalizeWebView2Version(const std::wstring& raw) {
    std::size_t first = 0;
    while (first < raw.size() &&
           (raw[first] == L' ' || raw[first] == L'\t' || raw[first] == L'\r' || raw[first] == L'\n')) {
        ++first;
    }
    std::size_t last = raw.size();
    while (last > first && (raw[last - 1] == L' ' || raw[last - 1] == L'\t' ||
                            raw[last - 1] == L'\r' || raw[last - 1] == L'\n')) {
        --last;
    }
    const std::wstring version = raw.substr(first, last - first);
    if (version.empty() || version == L"0.0.0.0") return std::wstring();
    for (const wchar_t ch : version) {
        if ((ch < L'0' || ch > L'9') && ch != L'.') return std::wstring();
    }
    return version;
}

struct WebView2RuntimeCheck {
    bool present = false;
    std::wstring version;
    std::wstring source;
    std::wstring reason;

    std::wstring Summary() const {
        if (!present) return reason;
        return L"WebView2 Runtime " + version + L" (" + source + L")";
    }
};

inline WebView2RuntimeCheck CheckWebView2Runtime(const RegistryValueReader& readRegistry) {
    WebView2RuntimeCheck check;
    if (!readRegistry) {
        check.reason = L"the WebView2 Runtime registry could not be read";
        return check;
    }
    struct Candidate {
        HKEY hive;
        const wchar_t* key;
        const wchar_t* label;
    };
    const Candidate candidates[] = {
        {HKEY_CURRENT_USER, kWebView2ClientKey, L"HKCU\\"},
        {HKEY_LOCAL_MACHINE, kWebView2MachineClientKey, L"HKLM\\"},
        {HKEY_LOCAL_MACHINE, kWebView2MachineClientKeyNative, L"HKLM\\"},
    };
    for (const Candidate& candidate : candidates) {
        const std::wstring version =
            NormalizeWebView2Version(readRegistry(candidate.hive, candidate.key, L"pv"));
        if (version.empty()) continue;
        check.present = true;
        check.version = version;
        check.source = std::wstring(candidate.label) + candidate.key;
        return check;
    }
    check.reason = std::wstring(L"no WebView2 Runtime version under HKCU\\") + kWebView2ClientKey +
                   L" or HKLM\\" + kWebView2MachineClientKey;
    return check;
}

inline std::wstring DotnetManualDetail(const std::wstring& reason) {
    return reason + L"\nInstall the .NET 10 ASP.NET Core Runtime (x64): " + kDotnetInstallerUrl;
}

inline std::wstring WebView2ManualDetail(const std::wstring& reason) {
    return reason + L"\nInstall the Microsoft Edge WebView2 Runtime: " + kWebView2BootstrapperUrl;
}

inline std::wstring DotnetMissingPrompt(const std::wstring& reason) {
    return L"You need .NET 10 runtime installed in order to start CK2SE. Would you like to install "
           L"it?\n\n" + reason;
}

inline std::wstring WebView2MissingPrompt(const std::wstring& reason) {
    return L"You need the WebView2 Runtime installed in order to start CK2SE. Would you like to "
           L"install it?\n\n" + reason;
}

struct InstallerLaunch {
    bool launched = false;
    bool completed = false;
    unsigned long exitCode = 0;
};

struct PrerequisiteFlow {
    const wchar_t* url = L"";
    const wchar_t* fileName = L"";
    std::wstring (*prompt)(const std::wstring& reason) = nullptr;
    std::wstring (*manualDetail)(const std::wstring& reason) = nullptr;
    const wchar_t* refusedWhat = L"";
    const wchar_t* downloadFailedWhat = L"";
    const wchar_t* launchFailedWhat = L"";
    const wchar_t* stillMissingWhat = L"";
};

inline PrerequisiteFlow DotnetFlow() {
    PrerequisiteFlow flow;
    flow.url = kDotnetInstallerUrl;
    flow.fileName = kDotnetInstallerFileName;
    flow.prompt = &DotnetMissingPrompt;
    flow.manualDetail = &DotnetManualDetail;
    flow.refusedWhat = L"the .NET 10 runtime is required to start CK2SE";
    flow.downloadFailedWhat = L"could not download the .NET 10 runtime installer";
    flow.launchFailedWhat = L"could not start the .NET 10 runtime installer";
    flow.stillMissingWhat = L"the .NET 10 runtime is still not installed";
    return flow;
}

inline PrerequisiteFlow WebView2Flow() {
    PrerequisiteFlow flow;
    flow.url = kWebView2BootstrapperUrl;
    flow.fileName = kWebView2InstallerFileName;
    flow.prompt = &WebView2MissingPrompt;
    flow.manualDetail = &WebView2ManualDetail;
    flow.refusedWhat = L"the WebView2 Runtime is required to start CK2SE";
    flow.downloadFailedWhat = L"could not download the WebView2 Runtime installer";
    flow.launchFailedWhat = L"could not start the WebView2 Runtime installer";
    flow.stillMissingWhat = L"the WebView2 Runtime is still not installed";
    return flow;
}

inline std::vector<std::wstring> SimulatedMissingDryRunLines(const PrerequisiteFlow& flow) {
    const std::wstring reason = kSimulatedMissingReason;
    return {
        L"dialog title: " + std::wstring(kLauncherDialogTitle),
        L"dialog text: " + flow.prompt(reason),
        L"would install: " + std::wstring(flow.url),
        L"would refuse: " + std::wstring(flow.refusedWhat),
        L"refusal detail: " + flow.manualDetail(reason),
    };
}

struct PrerequisiteCallbacks {
    bool simulated = false;
    std::function<bool(std::wstring& reason)> check;
    std::function<bool(const std::wstring& prompt)> ask;
    std::function<bool(const wchar_t* url, const wchar_t* fileName, std::wstring& error)> download;
    std::function<InstallerLaunch(const wchar_t* fileName, std::wstring& error)> runInstaller;
    std::function<void(const wchar_t* fileName)> cleanup;
};

struct PrerequisiteOutcome {
    bool present = false;
    bool prompted = false;
    bool installAttempted = false;
    std::wstring reason;
    std::wstring what;
    std::wstring detail;
};

// Missing prerequisite: prompt; Yes downloads and runs the installer, then
// re-checks; No, a failed download/launch or a still-missing re-check leaves
// present false with a what/detail pair for the launcher's refusal.
inline PrerequisiteOutcome RunPrerequisiteFlow(const PrerequisiteFlow& flow,
                                               const PrerequisiteCallbacks& callbacks) {
    PrerequisiteOutcome outcome;
    if (!callbacks.check) {
        outcome.what = flow.refusedWhat;
        outcome.detail = L"the prerequisite check is unavailable";
        return outcome;
    }
    if (callbacks.check(outcome.reason)) {
        outcome.present = true;
        outcome.reason.clear();
        return outcome;
    }
    if (!callbacks.ask) {
        outcome.what = flow.refusedWhat;
        outcome.detail = flow.manualDetail(outcome.reason);
        return outcome;
    }
    outcome.prompted = true;
    if (!callbacks.ask(flow.prompt(outcome.reason))) {
        outcome.what = flow.refusedWhat;
        outcome.detail = flow.manualDetail(outcome.reason);
        return outcome;
    }
    if (callbacks.simulated) {
        outcome.what = flow.refusedWhat;
        outcome.detail = flow.manualDetail(std::wstring(kSimulatedMissingReason) +
                                           L"; the installer was not downloaded or run");
        return outcome;
    }
    outcome.installAttempted = true;
    std::wstring error;
    if (!callbacks.download || !callbacks.download(flow.url, flow.fileName, error)) {
        outcome.what = flow.downloadFailedWhat;
        outcome.detail = error.empty() ? flow.manualDetail(outcome.reason)
                                       : error + L"\n" + flow.manualDetail(outcome.reason);
        return outcome;
    }
    InstallerLaunch launch;
    if (callbacks.runInstaller) {
        launch = callbacks.runInstaller(flow.fileName, error);
        if (!launch.launched) {
            if (callbacks.cleanup) callbacks.cleanup(flow.fileName);
            outcome.what = flow.launchFailedWhat;
            outcome.detail = error.empty() ? flow.manualDetail(outcome.reason) : error;
            return outcome;
        }
    }
    if (callbacks.cleanup) callbacks.cleanup(flow.fileName);
    std::wstring againReason;
    if (callbacks.check(againReason)) {
        outcome.present = true;
        outcome.reason.clear();
        return outcome;
    }
    outcome.reason = againReason;
    outcome.what = flow.stillMissingWhat;
    outcome.detail = flow.manualDetail(againReason);
    if (launch.completed) {
        outcome.detail += L"\nthe installer exited with code " + std::to_wstring(launch.exitCode);
    }
    return outcome;
}

}  // namespace launcher
}  // namespace ck2se
