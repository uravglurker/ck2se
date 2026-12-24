#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace ck2se {
namespace launcher {

struct ProcessImage {
    unsigned long pid = 0;
    std::wstring imagePath;
};

enum class RunningGameState { None, Running, AlreadyInjected };

struct RunningGame {
    RunningGameState state = RunningGameState::None;
    unsigned long pid = 0;
    std::size_t count = 0;
};

struct Refusal {
    std::wstring title;
    std::wstring detail;
};

inline std::wstring NormalizePath(std::wstring path) {
    for (auto& c : path) {
        if (c == L'/') c = L'\\';
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    }
    while (path.size() > 3 && path.back() == L'\\') path.pop_back();
    return path;
}

inline bool SamePath(const std::wstring& a, const std::wstring& b) {
    if (a.empty() || b.empty()) return false;
    return NormalizePath(a) == NormalizePath(b);
}

inline RunningGame FindRunningGame(const std::wstring& gamePath,
                                   const std::vector<ProcessImage>& processes,
                                   bool (*coreLoaded)(unsigned long pid) = nullptr) {
    RunningGame result;
    for (const ProcessImage& process : processes) {
        if (!SamePath(process.imagePath, gamePath)) continue;
        if (result.count == 0) {
            result.pid = process.pid;
            result.state = (coreLoaded && coreLoaded(process.pid))
                               ? RunningGameState::AlreadyInjected
                               : RunningGameState::Running;
        }
        ++result.count;
    }
    return result;
}

inline unsigned long FindOtherLauncher(const std::wstring& launcherPath,
                                       const std::vector<ProcessImage>& processes,
                                       unsigned long selfPid) {
    for (const ProcessImage& process : processes) {
        if (process.pid == selfPid) continue;
        if (SamePath(process.imagePath, launcherPath)) return process.pid;
    }
    return 0;
}

inline Refusal RunningGameRefusal(const RunningGame& game, const std::wstring& gamePath) {
    const std::wstring pid = std::to_wstring(game.pid);
    Refusal refusal;
    refusal.title = L"CK2game.exe is already running for this install (pid " + pid;
    if (game.count > 1) {
        refusal.title += L" and " + std::to_wstring(game.count - 1) + L" more";
    }
    refusal.title += L") - refusing to start a second game";
    if (game.state == RunningGameState::AlreadyInjected) {
        refusal.detail =
            L"that process already has CK2SE.dll loaded; a second launch would inject it again and "
            L"truncate the running core's log";
    } else {
        refusal.detail =
            L"a second game would load its own core and truncate the running core's log";
    }
    refusal.detail +=
        L"\n       find it in Task Manager > Details (CK2game.exe), or run: tasklist /FI "
        L"\"IMAGENAME eq CK2game.exe\"";
    refusal.detail += L"\n       close that game (taskkill /PID " + pid + L" /F) and launch again";
    refusal.detail += L"\n       game: " + gamePath;
    return refusal;
}

inline Refusal OtherLauncherRefusal(unsigned long pid, const std::wstring& launcherPath) {
    const std::wstring text = std::to_wstring(pid);
    Refusal refusal;
    refusal.title = L"another CK2SE launcher is already running (pid " + text +
                    L") - refusing to start a second one";
    refusal.detail =
        L"it is starting or injecting the game right now; wait for the game window, or close it "
        L"if it is stuck: taskkill /PID " +
        text + L" /F";
    refusal.detail += L"\n       launcher: " + launcherPath;
    return refusal;
}

}  // namespace launcher
}  // namespace ck2se
