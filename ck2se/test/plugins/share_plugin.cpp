#include "ck2se_plugin_api.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>

#if !defined(SHARE_ROLE)
#error SHARE_ROLE must be defined to 1, 2 or 3
#endif

namespace {

constexpr std::uint64_t kTargetId = 0xA1A1ull;
constexpr int kInput = 42;
constexpr int kFaultInput = 77;

PluginHandle g_handle = kPluginHandle_Invalid;
FILE* g_log = nullptr;
ck2se::HookHandle g_hook{};
using TargetFn = int (*)(int);

#if SHARE_ROLE == 1
const Ck2seInterface* g_interface = nullptr;
#endif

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
#if SHARE_ROLE == 1
    const wchar_t* fileName = L"share_a.log";
#elif SHARE_ROLE == 2
    const wchar_t* fileName = L"share_b.log";
#else
    const wchar_t* fileName = L"share_cfail.log";
#endif
    wchar_t path[MAX_PATH * 4];
    if (swprintf_s(path, L"%s\\%s", directory, fileName) < 0) return;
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
#if SHARE_ROLE == 1
    if (value == kFaultInput) {
        volatile int* nowhere = nullptr;
        *nowhere = 1;
    }
#endif
    const TargetFn next = ck2se::hook_original<TargetFn>(g_hook);
    if (next == nullptr) {
        Log("detour: no trampoline for value %d", value);
        return -1;
    }
    const int result = next(value);
    Log("detour: value=%d chain_returned=%d", value, result);
    return result;
}

#if SHARE_ROLE == 1
bool g_postload_done = false;

void PostLoad(const Ck2seMessage* message) {
    if (message == nullptr || message->messageType != kMessage_PostLoad) return;
    if (g_postload_done) return;
    g_postload_done = true;

    const TargetFn target = reinterpret_cast<TargetFn>(g_hook.target);
    const int last = target(84);
    Log("postload: target(84) = %d (want 85)", last);
    const int through_trampoline = ck2se::hook_original<TargetFn>(g_hook)(84);
    Log("postload: trampoline(84) = %d (want 85)", through_trampoline);

    const auto* trampoline = static_cast<const Ck2seTrampolineInterface*>(
        g_interface->QueryInterface(kInterface_Trampoline));
    const bool removed = trampoline->Uninstall(g_handle, &g_hook);
    Log("postload: uninstall %s", removed ? "ok" : "FAILED");
    const int restored = target(84);
    Log("postload: after uninstall target(84) = %d (want 85)", restored);

    const bool ok = last == 85 && through_trampoline == 85 && removed && restored == 85;
    Log("postload: result: %s", ok ? "PASS" : "FAIL");
}
#endif

}  // namespace

CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = [] {
    Ck2sePluginVersionData data{};
    data.dataVersion = kCk2sePluginVersionDataVersion;
    data.pluginVersion = MakeVersion(1, 0, 0, 0);
    data.minimumCk2seVersion = kCk2seVersion;
    data.compatibleBuilds[0] = kCk2RuntimeVersion;
#if SHARE_ROLE == 1
    CopyText(data.name, kPluginNameMax, "ShareA");
#elif SHARE_ROLE == 2
    CopyText(data.name, kPluginNameMax, "ShareB");
#else
    CopyText(data.name, kPluginNameMax, "ShareCFail");
#endif
    CopyText(data.author, kPluginAuthorMax, "CK2SE contributors");
    return data;
}();

CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    if (ck2se == nullptr) return false;
    g_handle = ck2se->GetPluginHandle();
#if SHARE_ROLE == 1
    g_interface = ck2se;
#endif

    const auto* trampoline = static_cast<const Ck2seTrampolineInterface*>(
        ck2se->QueryInterface(kInterface_Trampoline));
    if (trampoline == nullptr) {
        Log("FAIL no Trampoline interface");
        return false;
    }
    Log("trampoline interface v%u", static_cast<unsigned>(trampoline->interfaceVersion));

#if SHARE_ROLE == 2
    const auto* addressLibrary = static_cast<const Ck2seAddressLibraryInterface*>(
        ck2se->QueryInterface(kInterface_AddressLibrary));
    const std::uintptr_t targetAddress =
        (addressLibrary != nullptr) ? addressLibrary->LookupByID(kTargetId) : 0;
    if (targetAddress == 0) {
        Log("FAIL AddressLibrary could not resolve id 0x%llx",
            static_cast<unsigned long long>(kTargetId));
        return false;
    }
    if (!trampoline->InstallByAddress(
            g_handle, reinterpret_cast<void*>(targetAddress),
            reinterpret_cast<void*>(&Detour), &g_hook)) {
        Log("FAIL InstallByAddress refused a target that was already hooked");
        return false;
    }
    Log("install by address: ok (target 0x%llx)",
        static_cast<unsigned long long>(targetAddress));
    Log("install ok: target %p trampoline %p token %u id %llu (by address)",
        g_hook.target, g_hook.trampoline, static_cast<unsigned>(g_hook.token),
        static_cast<unsigned long long>(g_hook.id));
    if (g_hook.id != 0) {
        Log("FAIL by-address handle carries id %llu, want 0",
            static_cast<unsigned long long>(g_hook.id));
        return false;
    }
#else
    if (!trampoline->InstallByID(g_handle, kTargetId, reinterpret_cast<void*>(&Detour),
                                 &g_hook)) {
        Log("FAIL InstallByID refused");
        return false;
    }
    Log("install ok: target %p trampoline %p token %u", g_hook.target, g_hook.trampoline,
        static_cast<unsigned>(g_hook.token));
#endif

    const TargetFn target = reinterpret_cast<TargetFn>(g_hook.target);
    const int through_target = target(kInput);
    Log("target(%d) = %d (want 43)", kInput, through_target);
    const int through_trampoline = ck2se::hook_original<TargetFn>(g_hook)(kInput);
    Log("trampoline(%d) = %d (want 43)", kInput, through_trampoline);

#if SHARE_ROLE == 2
    const int after_fault = target(kFaultInput);
    Log("after fault: target(%d) = %d (want 78)", kFaultInput, after_fault);
#endif

#if SHARE_ROLE == 1
    const auto* messaging = static_cast<const Ck2seMessagingInterface*>(
        ck2se->QueryInterface(kInterface_Messaging));
    if (messaging == nullptr ||
        !messaging->RegisterListener(g_handle, kSender_Ck2se, &PostLoad)) {
        Log("FAIL could not register for PostLoad");
        return false;
    }
    Log("registered for PostLoad; keeping the hook installed");
    return through_target == 43 && through_trampoline == 43;

#elif SHARE_ROLE == 2
    const bool removed = trampoline->Uninstall(g_handle, &g_hook);
    Log("uninstall %s", removed ? "ok" : "FAILED");
    if (!removed) return false;

    const int after_removal = target(53);
    Log("after uninstall: target(53) = %d (want 54)", after_removal);

    const bool stale = trampoline->Uninstall(g_handle, &g_hook);
    Log("stale handle: %s", stale ? "ACCEPTED (bad)" : "refused");

    const bool ok = through_target == 43 && through_trampoline == 43 && removed &&
                    after_fault == 78 && after_removal == 54 && !stale;
    Log("result: %s", ok ? "PASS" : "FAIL");
    return ok;

#else
    Log("returning false on purpose with the hook installed");
    return false;
#endif
}
