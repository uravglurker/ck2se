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

#ifndef CK2SE_FIXTURE_PLUGIN_NAME
#define CK2SE_FIXTURE_PLUGIN_NAME "AbiFixture"
#endif
constexpr const char* kPluginName = CK2SE_FIXTURE_PLUGIN_NAME;
constexpr const char* kPluginAuthor = "CK2SE";

PluginHandle g_handle = kPluginHandle_Invalid;
const Ck2seInterface* g_interface = nullptr;
const Ck2seLoggingInterface* g_logging = nullptr;
const Ck2seMessagingInterface* g_messaging = nullptr;
FILE* g_logFile = nullptr;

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

void OpenPluginLog() {
    if (g_logFile != nullptr) return;

    wchar_t directory[MAX_PATH * 4];
    if (!OwnModuleDirectory(directory, MAX_PATH * 4)) return;

    wchar_t path[MAX_PATH * 4];
    if (swprintf_s(path, L"%s\\abi_fixture.log", directory) < 0) return;

    int descriptor = -1;
    if (_wsopen_s(&descriptor, path, _O_CREAT | _O_WRONLY | _O_TRUNC, _SH_DENYNO,
                  _S_IREAD | _S_IWRITE) != 0) {
        return;
    }
    g_logFile = _fdopen(descriptor, "w");
    if (g_logFile == nullptr) {
        _close(descriptor);
    }
}

void PluginLog(const char* format, ...) {
    OpenPluginLog();
    if (g_logFile == nullptr || format == nullptr) return;

    char text[2048];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';

    std::fprintf(g_logFile, "%s\n", text);
    std::fflush(g_logFile);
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

void OnMessage(const Ck2seMessage* message) {
    if (message == nullptr) return;

    const PluginHandle context =
        g_interface != nullptr ? g_interface->GetPluginHandle() : kPluginHandle_Invalid;
    PluginLog("message: type %u sender %u len %u", static_cast<unsigned>(message->messageType),
              static_cast<unsigned>(message->sender),
              static_cast<unsigned>(message->dataLength));
    PluginLog("message: context handles match: %s",
              context == g_handle ? "yes" : "no");

    if (g_logging != nullptr) {
        g_logging->Log(g_handle, kLogLevel_Info, "abi fixture received message %u",
                       static_cast<unsigned>(message->messageType));
    }

    if (message->messageType == kMessage_PostLoad) {
        PluginLog("PostLoad received");

        const bool selfListening = g_messaging != nullptr &&
                                   g_messaging->RegisterListener(g_handle, kPluginName, &OnMessage);
        PluginLog("dispatch: self register = %s", selfListening ? "true" : "false");

        const bool sent = g_messaging != nullptr &&
                          g_messaging->Dispatch(g_handle, kMessage_UserFirst + 7, nullptr, 0,
                                                kPluginName);
        PluginLog("dispatch: user message sent = %s", sent ? "true" : "false");

        const bool reservedAccepted =
            g_messaging != nullptr &&
            g_messaging->Dispatch(g_handle, kMessage_PostLoad, nullptr, 0, nullptr);
        PluginLog("dispatch: reserved message refused = %s",
                  reservedAccepted ? "no" : "yes");

        const bool forgedAccepted =
            g_messaging != nullptr &&
            g_messaging->Dispatch(kPluginHandle_Invalid, kMessage_UserFirst + 8, nullptr, 0,
                                  nullptr);
        PluginLog("dispatch: forged sender refused = %s", forgedAccepted ? "no" : "yes");
    } else if (message->messageType == kMessage_PostPostLoad) {
        PluginLog("PostPostLoad received");
    } else if (message->messageType == kMessage_UserFirst + 7) {
        PluginLog("user message received");
    }
}

}  // namespace

CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = BuildVersionData();

CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    PluginLog("load: entered");

    if (ck2se == nullptr) {
        PluginLog("load: null Ck2seInterface, refusing");
        return false;
    }

    PluginLog("load: interface ck2se %u.%u.%u.%u runtime %u.%u.%u.%u",
              VersionMajor(ck2se->ck2seVersion), VersionMinor(ck2se->ck2seVersion),
              VersionPatch(ck2se->ck2seVersion), VersionBuild(ck2se->ck2seVersion),
              VersionMajor(ck2se->runtimeVersion), VersionMinor(ck2se->runtimeVersion),
              VersionPatch(ck2se->runtimeVersion), VersionBuild(ck2se->runtimeVersion));

    if (ck2se->ck2seVersion < kCk2seVersion) {
        PluginLog("load: core is older than this plugin, refusing");
        return false;
    }

    g_handle = ck2se->GetPluginHandle();
    g_interface = ck2se;
    PluginLog("load: GetPluginHandle = %u", static_cast<unsigned>(g_handle));

    void* trampoline = ck2se->QueryInterface(kInterface_Trampoline);
    void* script = ck2se->QueryInterface(kInterface_Script);
    void* unknown = ck2se->QueryInterface(9999u);
    PluginLog("load: interfaces trampoline=%s script=%s unknown=%s",
              trampoline == nullptr ? "null" : "present", script == nullptr ? "null" : "present",
              unknown == nullptr ? "null" : "present");
    if (trampoline == nullptr) {
        PluginLog("load: the Trampoline interface is missing, refusing");
        return false;
    }
    if (script != nullptr || unknown != nullptr) {
        PluginLog("load: a reserved interface was not null, refusing");
        return false;
    }
    const auto* trampolineInterface = static_cast<const Ck2seTrampolineInterface*>(trampoline);
    PluginLog("load: trampoline interface v%u",
              static_cast<unsigned>(trampolineInterface->interfaceVersion));

    const auto* logging =
        static_cast<const Ck2seLoggingInterface*>(ck2se->QueryInterface(kInterface_Logging));
    const auto* messaging =
        static_cast<const Ck2seMessagingInterface*>(ck2se->QueryInterface(kInterface_Messaging));
    if (logging == nullptr || messaging == nullptr) {
        PluginLog("load: Logging or Messaging unavailable, refusing");
        return false;
    }
    if (logging->interfaceVersion < 1 || messaging->interfaceVersion < 1) {
        PluginLog("load: interface versions are older than this plugin, refusing");
        return false;
    }

    g_logging = logging;
    g_messaging = messaging;
    PluginLog("load: logging v%u messaging v%u", static_cast<unsigned>(logging->interfaceVersion),
              static_cast<unsigned>(messaging->interfaceVersion));

    g_logging->Log(g_handle, kLogLevel_Info, "abi fixture is alive");

    const bool registered =
        g_messaging->RegisterListener(g_handle, kSender_Ck2se, &OnMessage);
    PluginLog("load: RegisterListener = %s", registered ? "true" : "false");
    PluginLog("load: returning %s", registered ? "true" : "false");
    return registered;
}
