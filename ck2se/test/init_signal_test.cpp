#include "init_signal.h"

#include <windows.h>

#include <cstdio>
#include <string>

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool condition, const char* what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL  %s\n", what);
    } else {
        std::printf("  ok    %s\n", what);
    }
}

bool is_signaled(HANDLE event) { return WaitForSingleObject(event, 0) == WAIT_OBJECT_0; }

void reset(ck2se::InitSignalHandles& handles) {
    ResetEvent(handles.ready);
    ResetEvent(handles.failed);
}

void run_name_test() {
    std::printf("\n[names]\n");
    const DWORD pid = GetCurrentProcessId();
    const std::wstring ready = ck2se::InitSignalEventName(pid, false);
    const std::wstring failed = ck2se::InitSignalEventName(pid, true);
    check(ready != failed, "ready and failed events have distinct names");
    check(ready.find(std::to_wstring(pid)) != std::wstring::npos,
          "the event name carries the target pid");
    check(ready.rfind(L"Local\\", 0) == 0, "events live in the session namespace");
    check(std::wstring(ck2se::InitSignalResultText(ck2se::InitSignalResult::Ready)) == L"ready",
          "result text names the ready case");
    check(std::wstring(ck2se::InitSignalResultText(ck2se::InitSignalResult::TimedOut)) ==
              L"timed out",
          "result text names the timeout case");
}

void run_no_launcher_test() {
    std::printf("\n[no launcher: the core side is inert]\n");
    ck2se::CloseInitSignalEvents();
    const DWORD unusedPid = GetCurrentProcessId() + 1;
    check(!ck2se::OpenInitSignalEvents(unusedPid),
          "no launcher-created events: open reports failure");
    ck2se::SignalInitReady();
    ck2se::SignalInitFailed();
    check(true, "signaling without events is a no-op, not a crash");
    ck2se::CloseInitSignalEvents();
}

void run_ready_test() {
    std::printf("\n[ready wakes the launcher]\n");
    const DWORD pid = GetCurrentProcessId();
    ck2se::InitSignalHandles handles;
    ck2se::CloseInitSignalEvents();
    check(ck2se::CreateInitSignalEvents(pid, handles), "launcher creates both events");
    check(ck2se::OpenInitSignalEvents(pid), "core opens the launcher's events");
    reset(handles);

    ck2se::SignalInitReady();
    check(is_signaled(handles.ready), "ready signal reaches the launcher's event");
    check(ck2se::WaitForInitSignal(handles, 1000) == ck2se::InitSignalResult::Ready,
          "the launcher wakes with Ready");
    check(ck2se::WaitForInitSignal(handles, 1000) == ck2se::InitSignalResult::Ready,
          "the ready signal is sticky (a core that finishes first still releases the wait)");
    check(!is_signaled(handles.failed), "a ready core does not also signal failure");

    reset(handles);
    ck2se::CloseInitSignalEvents();
    ck2se::CloseInitSignalEvents(handles);
}

void run_failed_test() {
    std::printf("\n[failure wakes the launcher]\n");
    const DWORD pid = GetCurrentProcessId();
    ck2se::InitSignalHandles handles;
    ck2se::CloseInitSignalEvents();
    check(ck2se::CreateInitSignalEvents(pid, handles), "launcher creates both events");
    check(ck2se::OpenInitSignalEvents(pid), "core opens the launcher's events");
    reset(handles);

    ck2se::SignalInitFailed();
    check(is_signaled(handles.failed), "failed signal reaches the launcher's event");
    check(ck2se::WaitForInitSignal(handles, 1000) == ck2se::InitSignalResult::Failed,
          "the launcher wakes with Failed");
    check(!is_signaled(handles.ready), "a failed core does not also signal ready");

    reset(handles);
    ck2se::CloseInitSignalEvents();
    ck2se::CloseInitSignalEvents(handles);
}

void run_timeout_test() {
    std::printf("\n[no signal times out]\n");
    const DWORD pid = GetCurrentProcessId();
    ck2se::InitSignalHandles handles;
    ck2se::CloseInitSignalEvents();
    check(ck2se::CreateInitSignalEvents(pid, handles), "launcher creates both events");
    check(ck2se::OpenInitSignalEvents(pid), "core opens the launcher's events");
    reset(handles);

    const ULONGLONG start = GetTickCount64();
    const ck2se::InitSignalResult result = ck2se::WaitForInitSignal(handles, 100);
    const ULONGLONG elapsed = GetTickCount64() - start;
    check(result == ck2se::InitSignalResult::TimedOut, "an unsignaled core returns TimedOut");
    check(elapsed >= 90, "the timeout actually waited its budget");

    check(ck2se::WaitForInitSignal(ck2se::InitSignalHandles{}, 1000) ==
              ck2se::InitSignalResult::Ready,
          "without events the wait returns immediately (the launcher never blocks)");

    ck2se::CloseInitSignalEvents();
    ck2se::CloseInitSignalEvents(handles);
}

void run_stale_event_test() {
    std::printf("\n[stale events from a reused pid are reset]\n");
    const DWORD pid = GetCurrentProcessId();
    ck2se::CloseInitSignalEvents();

    const std::wstring readyName = ck2se::InitSignalEventName(pid, false);
    const std::wstring failedName = ck2se::InitSignalEventName(pid, true);
    HANDLE staleReady = CreateEventW(nullptr, TRUE, TRUE, readyName.c_str());
    HANDLE staleFailed = CreateEventW(nullptr, TRUE, TRUE, failedName.c_str());
    check(staleReady != nullptr && staleFailed != nullptr,
          "pre-signaled events exist under this pid's names");
    check(is_signaled(staleReady) && is_signaled(staleFailed), "both stale events start signaled");

    ck2se::InitSignalHandles handles;
    check(ck2se::CreateInitSignalEvents(pid, handles),
          "the launcher creates its events over the stale ones");
    check(!is_signaled(handles.ready) && !is_signaled(handles.failed),
          "stale signals are cleared, so a reused pid cannot release the next game early");
    check(ck2se::WaitForInitSignal(handles, 50) == ck2se::InitSignalResult::TimedOut,
          "the next launch waits for its own core, not the stale signal");

    ck2se::CloseInitSignalEvents(handles);
    CloseHandle(staleReady);
    CloseHandle(staleFailed);
    ck2se::CloseInitSignalEvents();
}

void run_error_propagation_test() {
    std::printf("\n[a failed create leaves the real win32 error]\n");
    const DWORD pid = GetCurrentProcessId();
    ck2se::CloseInitSignalEvents();

    const std::wstring failedName = ck2se::InitSignalEventName(pid, true);
    HANDLE blocker = CreateMutexW(nullptr, FALSE, failedName.c_str());
    check(blocker != nullptr, "a mutex occupies the failed event's name");

    ck2se::InitSignalHandles handles;
    const bool created = ck2se::CreateInitSignalEvents(pid, handles);
    const DWORD error = GetLastError();
    check(!created, "creating over a different object type fails");
    check(error == ERROR_INVALID_HANDLE,
          "the real win32 code survives the cleanup, not a CloseHandle side effect");
    check(handles.ready == nullptr && handles.failed == nullptr,
          "the half-created pair is cleaned up");

    CloseHandle(blocker);
    ck2se::CloseInitSignalEvents();
}

void run_scope_test() {
    std::printf("\n[InitSignalScope releases every return path]\n");
    const DWORD pid = GetCurrentProcessId();
    ck2se::InitSignalHandles handles;
    ck2se::CloseInitSignalEvents();
    check(ck2se::CreateInitSignalEvents(pid, handles), "launcher creates both events");
    reset(handles);

    {
        ck2se::InitSignalScope scope(pid);
        scope.Succeed();
    }
    check(ck2se::WaitForInitSignal(handles, 1000) == ck2se::InitSignalResult::Ready,
          "Succeed() signals ready before the scope dies");
    check(!is_signaled(handles.failed), "a successful scope does not signal failure");

    reset(handles);
    {
        ck2se::InitSignalScope scope(pid);
    }
    check(ck2se::WaitForInitSignal(handles, 1000) == ck2se::InitSignalResult::Failed,
          "an abandoned scope signals failed, so a failed init cannot hang the launch");
    check(!is_signaled(handles.ready), "an abandoned scope does not signal ready");

    reset(handles);
    ck2se::CloseInitSignalEvents();
    ck2se::CloseInitSignalEvents(handles);
}

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("CK2SE init signal test\n");
    run_name_test();
    run_no_launcher_test();
    run_ready_test();
    run_failed_test();
    run_timeout_test();
    run_stale_event_test();
    run_error_propagation_test();
    run_scope_test();

    std::printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
