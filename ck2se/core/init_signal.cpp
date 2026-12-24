#include "init_signal.h"

#include <cstdio>

namespace ck2se {
namespace {

HANDLE g_ready = nullptr;
HANDLE g_failed = nullptr;
bool g_openAttempted = false;

}  // namespace

const wchar_t* InitSignalResultText(InitSignalResult result) noexcept {
    switch (result) {
        case InitSignalResult::Ready:
            return L"ready";
        case InitSignalResult::Failed:
            return L"failed";
        case InitSignalResult::TimedOut:
            return L"timed out";
        default:
            return L"unknown";
    }
}

std::wstring InitSignalEventName(DWORD processId, bool failed) {
    wchar_t buffer[64] = {};
    swprintf_s(buffer, L"Local\\CK2SE.Core.%s.%lu", failed ? L"Failed" : L"Ready",
               static_cast<unsigned long>(processId));
    return std::wstring(buffer);
}

bool CreateInitSignalEvents(DWORD processId, InitSignalHandles& handles) {
    handles = InitSignalHandles{};
    handles.ready = CreateEventW(nullptr, TRUE, FALSE,
                                 InitSignalEventName(processId, false).c_str());
    if (handles.ready == nullptr) {
        return false;
    }
    handles.failed = CreateEventW(nullptr, TRUE, FALSE,
                                  InitSignalEventName(processId, true).c_str());
    if (handles.failed == nullptr) {
        const DWORD error = GetLastError();
        CloseHandle(handles.ready);
        handles.ready = nullptr;
        SetLastError(error);
        return false;
    }
    ResetEvent(handles.ready);
    ResetEvent(handles.failed);
    return true;
}

void CloseInitSignalEvents(InitSignalHandles& handles) {
    if (handles.ready != nullptr) {
        CloseHandle(handles.ready);
    }
    if (handles.failed != nullptr) {
        CloseHandle(handles.failed);
    }
    handles = InitSignalHandles{};
}

InitSignalResult WaitForInitSignal(const InitSignalHandles& handles, DWORD timeoutMs) {
    if (handles.ready == nullptr || handles.failed == nullptr) {
        return InitSignalResult::Ready;
    }
    HANDLE events[2] = {handles.ready, handles.failed};
    const DWORD wait = WaitForMultipleObjects(2, events, FALSE, timeoutMs);
    if (wait == WAIT_OBJECT_0) {
        return InitSignalResult::Ready;
    }
    if (wait == WAIT_OBJECT_0 + 1) {
        return InitSignalResult::Failed;
    }
    return InitSignalResult::TimedOut;
}

bool OpenInitSignalEvents(DWORD processId) {
    if (g_openAttempted) {
        return g_ready != nullptr && g_failed != nullptr;
    }
    g_openAttempted = true;
    g_ready = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE,
                         InitSignalEventName(processId, false).c_str());
    g_failed = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE,
                          InitSignalEventName(processId, true).c_str());
    if (g_ready == nullptr || g_failed == nullptr) {
        if (g_ready != nullptr) {
            CloseHandle(g_ready);
            g_ready = nullptr;
        }
        if (g_failed != nullptr) {
            CloseHandle(g_failed);
            g_failed = nullptr;
        }
        return false;
    }
    return true;
}

void CloseInitSignalEvents() {
    if (g_ready != nullptr) {
        CloseHandle(g_ready);
        g_ready = nullptr;
    }
    if (g_failed != nullptr) {
        CloseHandle(g_failed);
        g_failed = nullptr;
    }
    g_openAttempted = false;
}

void SignalInitReady() {
    if (g_ready != nullptr) {
        SetEvent(g_ready);
    }
}

void SignalInitFailed() {
    if (g_failed != nullptr) {
        SetEvent(g_failed);
    }
}

InitSignalScope::InitSignalScope(DWORD processId) { OpenInitSignalEvents(processId); }

InitSignalScope::~InitSignalScope() {
    if (!settled_) {
        SignalInitFailed();
    }
}

void InitSignalScope::Succeed() {
    settled_ = true;
    SignalInitReady();
}

}  // namespace ck2se
