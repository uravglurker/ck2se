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

constexpr std::uint64_t kTargetId = 0xA1A1ull;
constexpr int kInput = 42;
constexpr int kDetourMultiplier = 10;

PluginHandle g_handle = kPluginHandle_Invalid;
FILE* g_log = nullptr;
ck2se::HookHandle g_hook{};
using TargetFn = int (*)(int);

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
    if (swprintf_s(path, L"%s\\hook_plugin.log", directory) < 0) return;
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
    if (g_log == nullptr) return;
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

int Detour(int value) {
    TargetFn original = ck2se::hook_original<TargetFn>(g_hook);
    if (original == nullptr) return -1;
    return original(value) * kDetourMultiplier;
}

}  // namespace

CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = [] {
    Ck2sePluginVersionData data{};
    data.dataVersion = kCk2sePluginVersionDataVersion;
    data.pluginVersion = MakeVersion(1, 0, 0, 0);
    data.minimumCk2seVersion = kCk2seVersion;
    data.compatibleBuilds[0] = kCk2RuntimeVersion;
    CopyText(data.name, kPluginNameMax, "HookFixture");
    CopyText(data.author, kPluginAuthorMax, "CK2SE contributors");
    return data;
}();

CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    if (ck2se == nullptr) return false;
    g_handle = ck2se->GetPluginHandle();

    const auto* trampoline =
        static_cast<const Ck2seTrampolineInterface*>(ck2se->QueryInterface(kInterface_Trampoline));
    if (trampoline == nullptr) {
        Log("FAIL no Trampoline interface");
        return false;
    }
    Log("trampoline interface v%u", static_cast<unsigned>(trampoline->interfaceVersion));

    if (!trampoline->InstallByID(g_handle, kTargetId, reinterpret_cast<void*>(&Detour), &g_hook)) {
        Log("FAIL InstallByID refused");
        return false;
    }
    Log("install ok: target %p detour %p trampoline %p", g_hook.target, g_hook.detour,
        g_hook.trampoline);

    TargetFn target = reinterpret_cast<TargetFn>(g_hook.target);
    TargetFn original = ck2se::hook_original<TargetFn>(g_hook);

    const int throughTarget = target(kInput);
    const int throughTrampoline = original(kInput);
    Log("detour: target(%d) = %d (want %d)", kInput, throughTarget,
        (kInput + 1) * kDetourMultiplier);
    Log("detour: trampoline(%d) = %d (want %d)", kInput, throughTrampoline, kInput + 1);

    const bool forged = trampoline->Uninstall(kPluginHandle_Invalid, &g_hook);
    Log("forgery: uninstall with a foreign handle %s", forged ? "ACCEPTED (bad)" : "refused");

    const bool removed = trampoline->Uninstall(g_handle, &g_hook);
    Log("uninstall %s", removed ? "ok" : "FAILED");
    if (!removed) return false;

    const int afterRemoval = target(kInput);
    Log("after uninstall: target(%d) = %d (want %d)", kInput, afterRemoval, kInput + 1);

    const bool stale = trampoline->Uninstall(g_handle, &g_hook);
    Log("stale handle: %s", stale ? "ACCEPTED (bad)" : "refused");

    static ck2se::HookHandle addressHook{};
    const bool addressInstalled =
        trampoline->InstallByAddress(g_handle, g_hook.target, reinterpret_cast<void*>(&Detour),
                                     &addressHook);
    Log("install by address: %s", addressInstalled ? "ok" : "FAILED");
    int throughAddress = 0;
    if (addressInstalled) {
        g_hook = addressHook;  // the detour reads the trampoline from g_hook
        throughAddress = target(kInput);
        Log("by address: target(%d) = %d (want %d)", kInput, throughAddress,
            (kInput + 1) * kDetourMultiplier);
        const bool removedAgain = trampoline->Uninstall(g_handle, &addressHook);
        Log("by address: uninstall %s", removedAgain ? "ok" : "FAILED");
        const int restored = target(kInput);
        Log("by address: after uninstall target(%d) = %d (want %d)", kInput, restored, kInput + 1);
        if (!removedAgain || restored != kInput + 1) return false;
    }

    const bool ok = throughTarget == (kInput + 1) * kDetourMultiplier &&
                    throughTrampoline == kInput + 1 && !forged && !stale &&
                    afterRemoval == kInput + 1 && addressInstalled &&
                    throughAddress == (kInput + 1) * kDetourMultiplier;
    Log("result: %s", ok ? "PASS" : "FAIL");
    return ok;
}
