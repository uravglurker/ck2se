// The launcher/core handshake: the game stays suspended until the core has finished Init.
#pragma once

#include <windows.h>

#include <string>

namespace ck2se {

constexpr DWORD kInitSignalTimeoutMs = 30'000;

enum class InitSignalResult {
    Ready,    // the core reached the end of its suspended phase
    Failed,   // the core disabled itself before that point; resume anyway
    TimedOut, // no signal in time; resume anyway
};

const wchar_t* InitSignalResultText(InitSignalResult result) noexcept;

std::wstring InitSignalEventName(DWORD processId, bool failed);

struct InitSignalHandles {
    HANDLE ready = nullptr;
    HANDLE failed = nullptr;
};

bool CreateInitSignalEvents(DWORD processId, InitSignalHandles& handles);
void CloseInitSignalEvents(InitSignalHandles& handles);

InitSignalResult WaitForInitSignal(const InitSignalHandles& handles, DWORD timeoutMs);

bool OpenInitSignalEvents(DWORD processId);
void CloseInitSignalEvents();
void SignalInitReady();
void SignalInitFailed();

class InitSignalScope {
public:
    explicit InitSignalScope(DWORD processId);
    ~InitSignalScope();

    InitSignalScope(const InitSignalScope&) = delete;
    InitSignalScope& operator=(const InitSignalScope&) = delete;

    void Succeed();

private:
    bool settled_ = false;
};

}  // namespace ck2se
