// POST /game/screenshot capture, path rules, resampling and the ABI 168 state machine.
// Engine-free except for the Present detour in ck2net_screenshot_d3d.cpp: the D3D backend is
// installed there behind ScreenshotSetBackend and the tests substitute a synthetic frame.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ck2net {

constexpr int kScreenshotOpSubmit = 0;
constexpr int kScreenshotOpPoll = 1;
constexpr int kScreenshotOpCancel = 2;

constexpr int kScreenshotModeNative = 0;
constexpr int kScreenshotMode720p = 1;
constexpr int kScreenshotMode1080p = 2;
constexpr int kScreenshot720Width = 1280;
constexpr int kScreenshot720Height = 720;
constexpr int kScreenshot1080Width = 1920;
constexpr int kScreenshot1080Height = 1080;

// op 0 submit statuses (CaptureScreenshot return byte).
constexpr unsigned char kScreenshotAccepted = 0;
constexpr unsigned char kScreenshotBusy = 1;
constexpr unsigned char kScreenshotInvalid = 2;
constexpr unsigned char kScreenshotPathRefused = 3;
constexpr unsigned char kScreenshotRendererUnavailable = 4;
constexpr unsigned char kScreenshotDeviceLost = 5;
constexpr unsigned char kScreenshotUserDirUnavailable = 6;

// op 1 poll statuses (CaptureScreenshot return byte).
constexpr unsigned char kScreenshotDone = 0;
constexpr unsigned char kScreenshotPending = 1;
constexpr unsigned char kScreenshotUnknownJob = 2;
constexpr unsigned char kScreenshotCaptureFailed = 3;
constexpr unsigned char kScreenshotWriteFailed = 4;
constexpr unsigned char kScreenshotPollPathRefused = 5;
constexpr unsigned char kScreenshotPollDeviceLost = 6;

constexpr std::size_t kScreenshotPathMax = 512;
constexpr std::size_t kScreenshotWideMax = 1024;

struct ScreenshotPath {
    wchar_t target[kScreenshotWideMax];
    wchar_t root[kScreenshotWideMax];
    int createRoot;
};

struct ScreenshotLayout {
    int outWidth;
    int outHeight;
    int destWidth;
    int destHeight;
    int offsetX;
    int offsetY;
};

// The Present backend: observe is a pointer check on the game thread; capture copies the
// backbuffer into a malloc'd BGRA buffer (owned by the caller, freed with free). capture
// returns 0 ok, kScreenshotCaptureFailed (3) or kScreenshotPollDeviceLost (6).
struct ScreenshotBackend {
    void (*observe)(void* graphics, bool* rendererValid, bool* deviceCooperative);
    int (*capture)(void* graphics, int* width, int* height, unsigned char** bgra);
};

using ScreenshotLogFn = void (*)(int level, const char* text);
using ScreenshotUserDirectoryFn = std::uint32_t (*)(char* buffer, std::uint32_t capacity);

// ck2net/gen/abi.csv word 168: op 0 submit, op 1 poll, op 2 cancel.
unsigned char __cdecl CaptureScreenshot(int op, int jobId, int mode, const char* pathUtf8,
                                        int* out) noexcept;

void SetScreenshotActiveUserDirectorySource(ScreenshotUserDirectoryFn source) noexcept;
void SetScreenshotLogHandler(ScreenshotLogFn handler) noexcept;
void ScreenshotSetBackend(const ScreenshotBackend* backend) noexcept;
void ScreenshotOnPresent(void* graphics) noexcept;

// The D3D9 Present detour (ck2net_screenshot_d3d.cpp, id 22318).
void InstallScreenshotD3d() noexcept;

// Resolve the request path: relative goes under <active user dir>\Screenshots (created as
// needed, refusal on a reparse point), absolute is a normalised local drive path refused at
// or under the game install. Returns 0 ok, kScreenshotPathRefused (3) or
// kScreenshotUserDirUnavailable (6).
int ResolveScreenshotPath(const char* utf8Path, ScreenshotPath* out) noexcept;

void ScreenshotComputeLayout(int mode, int sourceWidth, int sourceHeight,
                             ScreenshotLayout* layout) noexcept;

// Resample the captured BGRA frame into output (layout.outWidth x layout.outHeight): area
// average when a dimension shrinks, half-pixel bilinear when it grows, centered opaque black
// bars, every output alpha byte 0xFF. False when the scratch buffer could not be allocated.
bool ScreenshotResample(const unsigned char* source, int sourceWidth, int sourceHeight,
                        unsigned char* output, const ScreenshotLayout& layout) noexcept;

// ck2net_screenshot_png.cpp: WIC PNG encode to a temp file in the target directory then
// MoveFileExW replace. Returns 0 ok, 1 encode failed, 2 move/replace failed; hrOut carries
// the failing HRESULT/Win32 error for the one log line.
int WriteScreenshotPngAtomic(const wchar_t* target, int width, int height,
                             const unsigned char* bgra, unsigned long long* bytesOut,
                             long* hrOut, unsigned long* errorOut) noexcept;

// Test seams (off-game harness and CK2NET_TEST_SEAMS exports). Always callable.
void ScreenshotTestReset() noexcept;
void ScreenshotTestSetUserDir(const char* utf8) noexcept;
void ScreenshotTestSetGameDir(const char* utf8) noexcept;
void ScreenshotTestSetFrame(int width, int height, const unsigned char* bgra) noexcept;
void ScreenshotTestSetCaptureFailure(int status) noexcept;
void ScreenshotTestPresent(int rendererValid, int deviceCooperative) noexcept;
void ScreenshotTestSetFailNextEncode(int enable) noexcept;
// 0 idle, 1 armed, 2 encoding, 3 done (test-only observation of the state machine).
int ScreenshotTestPhase() noexcept;

}  // namespace ck2net
