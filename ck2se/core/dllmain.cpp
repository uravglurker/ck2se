#include <windows.h>

#include "init.h"
#include "log.h"

namespace {

DWORD WINAPI InitThreadProc(LPVOID) {
    ck2se::InitializeCore();
    return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID /*reserved*/) {
    switch (reason) {
        case DLL_PROCESS_ATTACH: {
            DisableThreadLibraryCalls(module);
            ck2se::LogInitCriticalSection();
            HANDLE thread = CreateThread(nullptr, 0, InitThreadProc, nullptr, 0, nullptr);
            if (thread) {
                CloseHandle(thread);  // detached: init must not block the loader
            } else {
                ck2se::LogWrite(ck2se::LogLevel::Error,
                                "CreateThread for init failed (win32 %lu); core will not load",
                                static_cast<unsigned long>(GetLastError()));
            }
            break;
        }
        case DLL_PROCESS_DETACH:
            ck2se::LogDetach("process detach: CK2SE core unloaded");
            break;
        default:
            break;
    }
    return TRUE;
}
