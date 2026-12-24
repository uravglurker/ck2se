#include "ck2se_plugin_api.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>

namespace {

constexpr const char* kPluginName = "ConfigPlugin";
constexpr const char* kPluginAuthor = "ck2se";

PluginHandle g_handle = kPluginHandle_Invalid;
FILE* g_log = nullptr;

bool OwnModuleDirectory(wchar_t* out, std::size_t capacity) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(&OwnModuleDirectory), &self)) {
        return false;
    }

    wchar_t path[MAX_PATH * 4];
    const DWORD length = GetModuleFileNameW(self, path, MAX_PATH * 4);
    if (length == 0 || length >= MAX_PATH * 4) return false;

    std::size_t slash = length;
    while (slash > 0 && path[slash - 1] != L'\\' && path[slash - 1] != L'/') --slash;
    if (slash == 0 || slash + 1 >= capacity) return false;
    std::memcpy(out, path, slash * sizeof(wchar_t));
    out[slash] = L'\0';
    return true;
}

void OpenLog() {
    if (g_log != nullptr) return;
    wchar_t directory[MAX_PATH * 4];
    if (!OwnModuleDirectory(directory, MAX_PATH * 4)) return;
    wchar_t path[MAX_PATH * 4];
    if (swprintf_s(path, L"%s\\zconfig.log", directory) < 0) return;
    int descriptor = -1;
    if (_wsopen_s(&descriptor, path, _O_CREAT | _O_WRONLY | _O_TRUNC, _SH_DENYNO,
                  _S_IREAD | _S_IWRITE) != 0) {
        return;
    }
    g_log = _fdopen(descriptor, "w");
    if (g_log == nullptr) _close(descriptor);
}

void Log(const char* format, ...) {
    OpenLog();
    if (g_log == nullptr || format == nullptr) return;
    char text[1024];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';
    std::fprintf(g_log, "%s\n", text);
    std::fflush(g_log);
}

void CopyText(char* destination, std::size_t capacity, const char* source) {
    if (capacity == 0) return;
    std::size_t index = 0;
    while (index + 1 < capacity && source[index] != '\0') {
        destination[index] = source[index];
        ++index;
    }
    destination[index] = '\0';
}

Ck2sePluginVersionData BuildVersionData() {
    Ck2sePluginVersionData data{};
    data.dataVersion = kCk2sePluginVersionDataVersion;
    data.pluginVersion = MakeVersion(1, 0, 0, 0);
    data.minimumCk2seVersion = kCk2seVersion;
    data.compatibleBuilds[0] = kCk2RuntimeVersion;
    CopyText(data.name, kPluginNameMax, kPluginName);
    CopyText(data.author, kPluginAuthorMax, kPluginAuthor);
    return data;
}

void RunChecks(const Ck2seInterface* ck2se, PluginHandle handle) {
    if (ck2se == nullptr) {
        Log("result: FAIL (no interface)");
        return;
    }
    const auto* config =
        static_cast<const Ck2seConfigInterface*>(ck2se->QueryInterface(kInterface_Config));
    if (config == nullptr) {
        Log("result: FAIL (interface 7 is missing)");
        return;
    }

    bool passed = true;
    Log("config version = %u", static_cast<unsigned>(config->interfaceVersion));
    passed = passed && config->interfaceVersion == kInterfaceVersion_Config;

    char value[256] = {};
    const bool modelOk = config->GetString(handle, "example.model", value, sizeof(value));
    Log("example.model = %s", modelOk ? value : "<miss>");
    passed = passed && modelOk && std::strcmp(value, "from-user-dir") == 0;

    std::int64_t maxTokens = 0;
    const bool intOk = config->GetInt(handle, "example.max_tokens", &maxTokens);
    Log("example.max_tokens = %lld", intOk ? static_cast<long long>(maxTokens) : -1ll);
    passed = passed && intOk && maxTokens == 4242;

    bool stream = false;
    const bool boolOk = config->GetBool(handle, "example.stream", &stream);
    Log("example.stream = %s", boolOk ? (stream ? "true" : "false") : "<miss>");
    passed = passed && boolOk && stream;

    char arrayValue[256] = {};
    const bool arrayOk =
        config->GetString(handle, "models[0].name", arrayValue, sizeof(arrayValue));
    Log("models[0].name = %s", arrayOk ? arrayValue : "<miss>");
    passed = passed && arrayOk && std::strcmp(arrayValue, "override-zero") == 0;

    char objectValue[64] = {};
    const bool objectHit = config->GetString(handle, "example", objectValue, sizeof(objectValue));
    Log("object key example = %s", objectHit ? "hit" : "miss");
    passed = passed && !objectHit;

    char unknown[64] = {};
    const bool unknownHit = config->GetString(handle, "example.none", unknown, sizeof(unknown));
    Log("unknown key example.none = %s", unknownHit ? "hit" : "miss");
    passed = passed && !unknownHit;

    char tiny[2] = {'X', 'X'};
    const bool shortHit = config->GetString(handle, "example.model", tiny, sizeof(tiny));
    Log("short buffer = %s untouched=%s", shortHit ? "accepted" : "refused",
        (tiny[0] == 'X' && tiny[1] == 'X') ? "yes" : "no");
    passed = passed && !shortHit && tiny[0] == 'X' && tiny[1] == 'X';

    char source[1024] = {};
    const std::uint32_t sourceBytes =
        config->GetSourcePath(handle, source, sizeof(source));
    Log("source = %s (%u bytes)", sourceBytes > 0 ? source : "<none>",
        static_cast<unsigned>(sourceBytes));
    passed = passed && sourceBytes > 0 &&
             std::strstr(source, "userdir") != nullptr;

    Log("result: %s", passed ? "PASS" : "FAIL");
}

}  // namespace

CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = BuildVersionData();

CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    if (ck2se == nullptr) return false;
    g_handle = ck2se->GetPluginHandle();
    Log("handle = %u", static_cast<unsigned>(g_handle));
    RunChecks(ck2se, g_handle);
    return true;
}
