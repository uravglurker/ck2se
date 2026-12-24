#include "ck2net_internal.h"

namespace ck2net_internal {


void Log(int level, const char* format, ...) {
    if (g_logging == nullptr || format == nullptr) return;
    char text[1024];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';
    g_logging->Log(g_handle, level == 2 ? kLogLevel_Error : level == 1 ? kLogLevel_Warn
                                                                       : kLogLevel_Info,
                   "%s", text);
}

void ClauseLog(int level, const char* text) { Log(level, "%s", text); }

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
    if (slash == 0 || slash + 1 > capacity) return false;
    std::memcpy(out, path, slash * sizeof(wchar_t));
    out[slash] = L'\0';
    return true;
}

// managed\ must be on the process search path before any mod Configure runs: the managed host and its native dependencies load from there.
DLL_DIRECTORY_COOKIE g_nativeSearchCookie = nullptr;
bool AddNativeSearchPath(const wchar_t* directory) {
    if (g_nativeSearchCookie != nullptr) return true;

    wchar_t nativeDir[MAX_PATH * 4];
    if (swprintf_s(nativeDir, L"%ls\\managed", directory) < 0) {
        Log(1, "native dependencies: the managed path is longer than MAX_PATH - not on the search path");
        return false;
    }
    const DWORD attributes = GetFileAttributesW(nativeDir);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return false;
    }
    if (!SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)) {
        Log(1, "native dependencies: SetDefaultDllDirectories failed (%lu) - a mod's native "
               "library cannot fall back to the host's copy",
            GetLastError());
        return false;
    }
    g_nativeSearchCookie = AddDllDirectory(nativeDir);
    if (g_nativeSearchCookie == nullptr) {
        Log(1, "native dependencies: AddDllDirectory(%ls) failed (%lu) - a mod's native library "
               "cannot fall back to the host's copy",
            nativeDir, GetLastError());
        return false;
    }
    Log(0, "native search: %ls on the process path (AddDllDirectory)", nativeDir);
    return true;
}

void CopyText(char* out, std::size_t capacity, const char* text) {
    if (out == nullptr || capacity == 0) return;
    if (text == nullptr) {
        out[0] = '\0';
        return;
    }
    std::snprintf(out, capacity, "%s", text);
}

Ck2sePluginVersionData BuildVersionData() {
#ifndef CK2NET_PLUGIN_VERSION
#error "CK2NET_PLUGIN_VERSION must be defined by the build (CMakeLists.txt reads VERSION)."
#endif
    Ck2sePluginVersionData data{};
    data.dataVersion = kCk2sePluginVersionDataVersion;
    data.pluginVersion = CK2NET_PLUGIN_VERSION;
    data.minimumCk2seVersion = kCk2seVersion;
    data.compatibleBuilds[0] = kCk2RuntimeVersion;
    CopyText(data.name, kPluginNameMax, kPluginName);
    CopyText(data.author, kPluginAuthorMax, kPluginAuthor);
    return data;
}

bool ResolveId(std::uint64_t id, const char* label, std::uintptr_t& out) {
    out = 0;
    if (g_addressLibrary == nullptr || g_addressLibrary->LookupByID == nullptr) {
        Log(1, "no address library - %s (id %llu) cannot be resolved", label,
            static_cast<unsigned long long>(id));
        return false;
    }
    if (g_addressLibrary->interfaceVersion < 1) {
        Log(1, "address library interface is version %u, need 1", g_addressLibrary->interfaceVersion);
        return false;
    }
    out = g_addressLibrary->LookupByID(id);
    if (out == 0) {
        Log(2, "%s (id %llu) is not in this build's address library - refusing to guess",
            label, static_cast<unsigned long long>(id));
        return false;
    }
    return true;
}

// A trigger clause's Evaluate reads the character at context+0x48 (FUN_140B0E450).
void* __cdecl ResolveScope(void* context) {
    if (context == nullptr) return nullptr;
    __try {
        return *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + 0x48);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

}  // namespace ck2net_internal
