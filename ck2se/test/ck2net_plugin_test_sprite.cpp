// The sprite pipeline: the declaration queue (record/refuse/rollback, HasSprite), the
// engine-free transform and strip stages, the mod-root path rules, the worker thread that
// decodes and assembles and the pump-tick drain of the completion list.
#include "ck2net_plugin_test_fixture.h"
#include "ck2net_screenshot.h"
#include "ck2net_sprite.h"

#include <array>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

namespace ck2net_test {

namespace {

bool LoggedLine(const std::string& needle) {
    for (const std::string& line : g_pluginLog) {
        if (line.find(needle) != std::string::npos) return true;
    }
    return false;
}

int CountLoggedSince(std::size_t from, const std::string& needle) {
    int count = 0;
    for (std::size_t index = from; index < g_pluginLog.size(); ++index) {
        if (g_pluginLog[index].find(needle) != std::string::npos) ++count;
    }
    return count;
}

bool LoggedLineSince(std::size_t from, const std::string& needle) {
    for (std::size_t index = from; index < g_pluginLog.size(); ++index) {
        if (g_pluginLog[index].find(needle) != std::string::npos) return true;
    }
    return false;
}

std::string WideToUtf8(const std::wstring& value) {
    if (value.empty()) return std::string();
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, nullptr, 0, nullptr,
                                          nullptr);
    if (bytes <= 0) return std::string();
    std::string out(static_cast<std::size_t>(bytes - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, out.data(), bytes, nullptr, nullptr);
    return out;
}

void DeleteTree(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) return;
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        DeleteFileW(path.c_str());
        return;
    }
    if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
        RemoveDirectoryW(path.c_str());
        return;
    }
    WIN32_FIND_DATAW found{};
    HANDLE search = FindFirstFileW((path + L"\\*").c_str(), &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (std::wcscmp(found.cFileName, L".") == 0 ||
                std::wcscmp(found.cFileName, L"..") == 0)
                continue;
            DeleteTree(path + L"\\" + found.cFileName);
        } while (FindNextFileW(search, &found));
        FindClose(search);
    }
    RemoveDirectoryW(path.c_str());
}

bool WriteFileBytes(const std::wstring& path, const void* data, std::size_t size) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = size == 0 ||
                    (WriteFile(file, data, static_cast<DWORD>(size), &written, nullptr) &&
                     written == size);
    CloseHandle(file);
    return ok;
}

const unsigned char kPng2x2[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44,
    0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x72,
    0xB6, 0x0D, 0x24, 0x00, 0x00, 0x00, 0x17, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0xF8,
    0xCF, 0xC0, 0xF0, 0x9F, 0xE1, 0x3F, 0x43, 0x03, 0x23, 0x98, 0xFE, 0xCF, 0xF0, 0x1F, 0x00,
    0x3D, 0xE2, 0x07, 0x7B, 0x23, 0x03, 0x54, 0x65, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E,
    0x44, 0xAE, 0x42, 0x60, 0x82
};

// GIF header only (no image blocks): the decoder fails it as malformed.
const unsigned char kGifHeaderOnly[] = {0x47, 0x49, 0x46, 0x38, 0x39, 0x61};

// GIF header claiming 8193 x 1: the decoder refuses it on the side limit.
const unsigned char kGifSideLimit[] = {0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 0x01, 0x20, 0x01,
                                       0x00, 0x00, 0x00, 0x00};

// Animated 4x4, five full-canvas frames: strip 20x4, non-power-of-two width.
const unsigned char kGifAnim[] = {
    0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 0x04, 0x00, 0x04, 0x00, 0xF1, 0x00, 0x00, 0xFF, 0x00,
    0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0xFF, 0x21, 0xFF, 0x0B, 0x4E, 0x45,
    0x54, 0x53, 0x43, 0x41, 0x50, 0x45, 0x32, 0x2E, 0x30, 0x03, 0x01, 0x02, 0x00, 0x00, 0x21,
    0xF9, 0x04, 0x05, 0x05, 0x00, 0x03, 0x00, 0x2C, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x04,
    0x00, 0x00, 0x02, 0x0D, 0x04, 0x41, 0x10, 0x04, 0x41, 0x10, 0x04, 0x41, 0x10, 0x04, 0x41,
    0x10, 0x05, 0x00, 0x21, 0xF9, 0x04, 0x09, 0x0C, 0x00, 0x03, 0x00, 0x2C, 0x01, 0x00, 0x01,
    0x00, 0x02, 0x00, 0x02, 0x00, 0x00, 0x02, 0x04, 0x0C, 0xC7, 0x31, 0x05, 0x00, 0x21, 0xF9,
    0x04, 0x05, 0x14, 0x00, 0x03, 0x00, 0x2C, 0x03, 0x00, 0x03, 0x00, 0x01, 0x00, 0x01, 0x00,
    0x00, 0x02, 0x02, 0x54, 0x01, 0x00, 0x21, 0xF9, 0x04, 0x0D, 0x07, 0x00, 0x03, 0x00, 0x2C,
    0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x01, 0x00, 0x00, 0x02, 0x02, 0x0C, 0x53, 0x00, 0x21,
    0xF9, 0x04, 0x05, 0x03, 0x00, 0x03, 0x00, 0x2C, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x00, 0x02, 0x02, 0x54, 0x01, 0x00, 0x3B};

ck2net::ImageFrame MakeFrame(int width, int height, int index, int delayMs) {
    ck2net::ImageFrame frame;
    frame.delayMs = delayMs;
    frame.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::size_t offset =
                (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                 static_cast<std::size_t>(x)) * 4u;
            frame.rgba[offset + 0] = static_cast<std::uint8_t>(index * 40 + x * 3 + 1);
            frame.rgba[offset + 1] = static_cast<std::uint8_t>(y * 7 + 2);
            frame.rgba[offset + 2] = static_cast<std::uint8_t>(index * 5 + 3);
            frame.rgba[offset + 3] = static_cast<std::uint8_t>(200 + index);
        }
    }
    return frame;
}

}  // namespace

void RunSpritePipelineTests() {
    std::printf("\n[sprite pipeline: transform slot, strip layout, delay clamp, loop mapping]\n");
    using ck2net::ApplySpriteTransform;
    using ck2net::BuildSpriteStrip;
    using ck2net::DecodedImage;
    using ck2net::SpriteOptions;
    using ck2net::SpriteStrip;

    SpriteOptions none{};
    none.size = ck2net::kSpriteOptionsSize;
    none.version = ck2net::kSpriteOptionsVersion;
    none.flags = ck2net::kSpriteFlagPlayOnShow;
    none.loopCount = -1;

    // ---- transform: kind 0 is a no-op, unknown kinds are refused ----
    {
        DecodedImage image;
        image.width = 2;
        image.height = 2;
        image.loopCount = ck2net::kImageLoopNone;
        image.frames.push_back(MakeFrame(2, 2, 0, 0));
        image.frames.push_back(MakeFrame(2, 2, 1, 50));
        const std::uint8_t firstByte = image.frames[0].rgba[0];
        std::string error;
        SpriteOptions transform0 = none;
        transform0.transformKind = 0;
        Check(ApplySpriteTransform(&image, transform0, &error) && error.empty() &&
                  image.width == 2 && image.height == 2 && image.frames.size() == 2 &&
                  image.frames[1].delayMs == 50 && image.frames[0].rgba[0] == firstByte,
              "transformKind 0 is a no-op and keeps every decoded frame");
        for (int kind : {1, 2, -1}) {
            SpriteOptions refused = none;
            refused.transformKind = kind;
            error.clear();
            Check(!ApplySpriteTransform(&image, refused, &error) &&
                      error == "transformKind " + std::to_string(kind) +
                                   " is not carried in this build" &&
                      image.frames.size() == 2,
                  "an unknown transformKind is refused with one message and leaves the frames");
        }
        error.clear();
        Check(!ApplySpriteTransform(nullptr, none, &error) && !error.empty(),
              "the transform slot refuses a null image");
    }

    // ---- strip: one frame is the strip itself ----
    {
        DecodedImage single;
        single.width = 2;
        single.height = 2;
        single.loopCount = ck2net::kImageLoopInfinite;
        single.frames.push_back(MakeFrame(2, 2, 0, 0));
        SpriteStrip strip;
        SpriteOptions looping = none;
        looping.flags = ck2net::kSpriteFlagPlayOnShow | ck2net::kSpriteFlagLoopCount;
        looping.loopCount = 3;
        std::string error;
        Check(BuildSpriteStrip(single, looping, &strip, &error) && strip.width == 2 &&
                  strip.height == 2 && strip.frameWidth == 2 && strip.frameHeight == 2 &&
                  strip.frameCount == 1 && strip.rgba == single.frames[0].rgba &&
                  strip.delays.empty() && strip.totalPlays == 0 && !strip.looping,
              "one frame is the strip itself with unused delays and loop");
    }

    // ---- strip: three frames, frame order and row stride ----
    {
        DecodedImage three;
        three.width = 3;
        three.height = 2;
        three.loopCount = ck2net::kImageLoopNone;
        for (int index = 0; index < 3; ++index)
            three.frames.push_back(MakeFrame(3, 2, index, 100 + index * 10));
        SpriteStrip strip;
        std::string error;
        Check(BuildSpriteStrip(three, none, &strip, &error) && strip.width == 9 &&
                  strip.height == 2 && strip.frameWidth == 3 && strip.frameHeight == 2 &&
                  strip.frameCount == 3 && strip.rgba.size() == 9u * 2u * 4u,
              "three frames build a 9x2 horizontal strip");
        bool layout = strip.rgba.size() == 9u * 2u * 4u;
        for (int frame = 0; frame < 3 && layout; ++frame) {
            for (int y = 0; y < 2 && layout; ++y) {
                for (int x = 0; x < 3 && layout; ++x) {
                    const std::size_t at =
                        (static_cast<std::size_t>(y) * 9u +
                         static_cast<std::size_t>(frame * 3 + x)) * 4u;
                    if (strip.rgba[at + 0] != static_cast<std::uint8_t>(frame * 40 + x * 3 + 1) ||
                        strip.rgba[at + 1] != static_cast<std::uint8_t>(y * 7 + 2) ||
                        strip.rgba[at + 2] != static_cast<std::uint8_t>(frame * 5 + 3) ||
                        strip.rgba[at + 3] != static_cast<std::uint8_t>(200 + frame))
                        layout = false;
                }
            }
        }
        Check(layout, "frame i lands at columns [i*W, (i+1)*W) with the strip row stride");
        Check(strip.delays.size() == 3 && std::fabs(strip.delays[0] - 0.1f) < 1e-6f &&
                  std::fabs(strip.delays[1] - 0.11f) < 1e-6f &&
                  std::fabs(strip.delays[2] - 0.12f) < 1e-6f,
              "per-frame delays convert from milliseconds to seconds");
    }

    // ---- strip refusals ----
    {
        SpriteStrip strip;
        std::string error;
        DecodedImage empty;
        Check(!BuildSpriteStrip(empty, none, &strip, &error) &&
                  error == "the decoded image is empty",
              "an empty decoded image is refused by the strip stage");
        error.clear();
        DecodedImage broken;
        broken.width = 2;
        broken.height = 2;
        broken.frames.push_back(MakeFrame(2, 2, 0, 0));
        broken.frames.push_back(MakeFrame(2, 2, 1, 0));
        broken.frames[1].rgba.pop_back();
        Check(!BuildSpriteStrip(broken, none, &strip, &error) &&
                  error == "a decoded frame does not match the image canvas size",
              "a frame of the wrong size is refused");
        error.clear();
        Check(!BuildSpriteStrip(broken, none, nullptr, &error) &&
                  error == "the strip output is null",
              "a null strip output is refused");
    }

    // ---- delay clamp: <= 0 -> 100 ms, < 10 ms -> 10 ms ----
    {
        DecodedImage delays;
        delays.width = 1;
        delays.height = 1;
        delays.loopCount = ck2net::kImageLoopNone;
        const int inputMs[] = {0, -5, 5, 9, 10, 11, 100, 1500};
        for (int index = 0; index < 8; ++index)
            delays.frames.push_back(MakeFrame(1, 1, index, inputMs[index]));
        const float expectedSeconds[] = {0.1f, 0.1f, 0.01f, 0.01f,
                                         0.01f, 0.011f, 0.1f, 1.5f};
        SpriteStrip strip;
        std::string error;
        const bool built = BuildSpriteStrip(delays, none, &strip, &error);
        bool delaysMatch = built && strip.delays.size() == 8;
        for (std::size_t index = 0; delaysMatch && index < 8; ++index) {
            if (std::fabs(strip.delays[index] - expectedSeconds[index]) > 1e-6f)
                delaysMatch = false;
        }
        Check(delaysMatch,
              "delay clamp: <= 0 becomes 100 ms and < 10 ms becomes 10 ms (seconds per frame)");
    }

    // ---- loop mapping: container loop count and the explicit LoopCount override ----
    {
        auto loopCase = [&](int flags, int loopCount, int container, unsigned int plays,
                            bool looping, bool expectOk) {
            DecodedImage image;
            image.width = 1;
            image.height = 1;
            image.loopCount = container;
            image.frames.push_back(MakeFrame(1, 1, 0, 0));
            image.frames.push_back(MakeFrame(1, 1, 1, 0));
            SpriteOptions options = none;
            options.flags = flags;
            options.loopCount = loopCount;
            SpriteStrip strip;
            std::string error;
            const bool built = BuildSpriteStrip(image, options, &strip, &error);
            return built == expectOk &&
                   (!expectOk || (strip.totalPlays == plays && strip.looping == looping));
        };
        const int play = ck2net::kSpriteFlagPlayOnShow;
        const int loop = ck2net::kSpriteFlagPlayOnShow | ck2net::kSpriteFlagLoopCount;
        Check(loopCase(play, -1, ck2net::kImageLoopNone, 1, false, true),
              "loop row: LoopCount -1, container -1 -> 1 play, looping 0");
        Check(loopCase(play, -1, ck2net::kImageLoopInfinite, 0, true, true),
              "loop row: LoopCount -1, container 0 -> infinite, looping 1");
        Check(loopCase(play, -1, 3, 4, false, true),
              "loop row: LoopCount -1, container n -> n + 1 plays, looping 0");
        Check(loopCase(loop, 0, 5, 0, true, true),
              "loop row: LoopCount 0 overrides the container -> infinite, looping 1");
        Check(loopCase(loop, 1, ck2net::kImageLoopNone, 2, false, true),
              "loop row: LoopCount n -> n + 1 plays, looping 0");
        Check(loopCase(loop, 4, 0, 5, false, true),
              "loop row: LoopCount n overrides a forever container");
        Check(loopCase(loop, -1, ck2net::kImageLoopNone, 0, false, false),
              "a negative loop count with the loop flag is refused");
        Check(loopCase(play, -1, -2, 0, false, false),
              "a container loop count below -1 is refused");
    }
}

int RunSpriteExitProbe(const wchar_t* pluginPath) {
    HMODULE module = LoadLibraryW(pluginPath);
    if (module == nullptr) return 1;
    using DeclareSpriteFn = int (*)(const char*, const char*, const char*, const char*, int, int,
                                    int, int, int, int, int, int, int);
    using CountFn = int (*)();
    auto declareSprite = reinterpret_cast<DeclareSpriteFn>(
        GetProcAddress(module, "Ck2NetTest_DeclareSprite"));
    auto applyContent = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    auto workerIdle = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_SpriteWorkerIdle"));
    auto workerRunning = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_SpriteWorkerRunning"));
    if (declareSprite == nullptr || applyContent == nullptr || workerIdle == nullptr ||
        workerRunning == nullptr)
        return 2;
    wchar_t tempBase[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, tempBase) == 0) return 3;
    std::wstring modRoot(tempBase);
    if (!modRoot.empty() && modRoot.back() == L'\\') modRoot.pop_back();
    modRoot += L"\\ck2net-sprite-exit-probe";
    const std::string modRootUtf8 = WideToUtf8(modRoot);
    if (declareSprite("spritemod", "GFX_exit_probe", "gfx/missing.png", modRootUtf8.c_str(), 32, 1,
                      1, -1, 0, 0, 0, 0, 1) != 1)
        return 4;
    applyContent();
    const ULONGLONG deadline = GetTickCount64() + 10000;
    while (GetTickCount64() < deadline && !(workerIdle() == 1 && workerRunning() == 1)) Sleep(10);
    if (workerRunning() != 1) return 5;
    std::printf("[sprite exit probe] worker running, exiting without SpriteShutdown\n");
    return 0;
}

void RunSpriteExitCheck(const wchar_t* pluginPath) {
    std::printf("\n[sprites: process exit with a running worker]\n");
    wchar_t self[MAX_PATH * 4] = {};
    const DWORD selfLength = GetModuleFileNameW(nullptr, self, MAX_PATH * 4);
    if (selfLength == 0 || selfLength >= MAX_PATH * 4 || pluginPath == nullptr) {
        Check(false, "the sprite exit probe can find the harness path");
        return;
    }
    std::wstring command = L"\"" + std::wstring(self) +
                           L"\" --sprite-exit-probe \"" + std::wstring(pluginPath) + L"\"";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    const BOOL started = CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE,
                                        CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);
    if (!started) {
        Check(false, "the sprite exit probe starts");
        return;
    }
    const DWORD wait = WaitForSingleObject(process.hProcess, 30000);
    if (wait != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, 5000);
    }
    DWORD exitCode = 1;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    char what[256];
    if (wait == WAIT_TIMEOUT) {
        std::snprintf(what, sizeof(what),
                      "a process exiting with the sprite worker still running exits 0 (timed out "
                      "after 30 s; child terminated)");
    } else if (wait != WAIT_OBJECT_0) {
        std::snprintf(what, sizeof(what),
                      "a process exiting with the sprite worker still running exits 0 (wait "
                      "failed, 0x%08lx)",
                      static_cast<unsigned long>(wait));
    } else {
        std::snprintf(what, sizeof(what),
                      "a process exiting with the sprite worker still running exits 0 (got "
                      "0x%08lx)",
                      static_cast<unsigned long>(exitCode));
    }
    Check(wait == WAIT_OBJECT_0 && exitCode == 0, what);
}

void RunSpriteTests(HMODULE module) {
    std::printf("\n[sprites: declaration queue, worker pipeline, path resolution, lifetime]\n");

    using DeclareSpriteFn = int (*)(const char*, const char*, const char*, const char*, int, int,
                                    int, int, int, int, int, int, int);
    using NameFn = int (*)(const char*);
    using CountFn = int (*)();

    auto declareSprite = reinterpret_cast<DeclareSpriteFn>(
        GetProcAddress(module, "Ck2NetTest_DeclareSprite"));
    auto hasSprite = reinterpret_cast<NameFn>(GetProcAddress(module, "Ck2NetTest_HasSprite"));
    auto pendingCount = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_SpritePendingCount"));
    auto workerCount = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_SpriteWorkerCount"));
    auto markSprites = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_ContentMarkSprites"));
    auto rollbackTo = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteRollbackTo"));
    auto applyContent = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    auto resetApplied = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetContentApplied"));
    auto clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    auto modRootFrom = reinterpret_cast<int (*)(const char*, char*, int)>(
        GetProcAddress(module, "Ck2NetTest_ModRootFromNetFolder"));
    auto resolvePath = reinterpret_cast<int (*)(const char*, const char*, char*, int, char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteResolvePath"));
    auto readyCount = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_SpriteReadyCount"));
    auto readyName = reinterpret_cast<int (*)(int, char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteReadyName"));
    auto readyInfo = reinterpret_cast<int (*)(const char*, int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteReadyInfo"));
    auto readyPixel = reinterpret_cast<int (*)(const char*, int, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteReadyPixel"));
    auto readyTrimDelays = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteReadyTrimDelays"));
    auto workerIdle = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_SpriteWorkerIdle"));
    auto workerRunning = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_SpriteWorkerRunning"));
    auto spriteShutdown = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_SpriteShutdown"));
    auto setGameDir = reinterpret_cast<void (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteSetGameDir"));
    auto tick = reinterpret_cast<CountFn>(GetProcAddress(module, "Ck2NetTest_Tick"));
    auto uploadReset = reinterpret_cast<void (*)(int, int, int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteUploadReset"));
    auto uploadScene = reinterpret_cast<void (*)(int, int, int, int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteUploadScene"));
    auto uploadFault = reinterpret_cast<void (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteUploadFault"));
    auto uploadMapHit = reinterpret_cast<void (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteUploadMapHit"));
    auto uploadMetrics = reinterpret_cast<void (*)(int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteUploadMetrics"));
    auto uploadPixel = reinterpret_cast<int (*)(int, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteUploadPixel"));
    auto textureSlot = reinterpret_cast<int (*)(const char*, int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteTextureSlot"));
    auto textureSlotKey = reinterpret_cast<int (*)(const char*, char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteTextureSlotKey"));
    auto releaseTextureSlot = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteReleaseTextureSlot"));
    auto registryFault = reinterpret_cast<void (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteRegistryFault"));
    auto registryMetrics = reinterpret_cast<void (*)(int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteRegistryMetrics"));
    auto typeInfo = reinterpret_cast<int (*)(const char*, int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteTypeInfo"));
    auto typeName = reinterpret_cast<int (*)(const char*, char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteTypeName"));
    auto typeKey = reinterpret_cast<int (*)(const char*, char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteTypeKey"));
    auto typeDelayBits = reinterpret_cast<int (*)(const char*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteTypeDelayBits"));
    auto typePointer = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteTypePointer"));
    auto typeMappedCount = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteTypeMappedCount"));
    auto seedType = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteRegistrySeedType"));
    auto seedAnimatedType = reinterpret_cast<void* (*)(const char*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteRegistrySeedAnimatedType"));
    auto readSpriteOptions = reinterpret_cast<int (*)(const char*, int*, int*)>(
        GetProcAddress(module, "Ck2NetTest_ReadSpriteOptions"));
    auto simulateModeSwitch = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteRegistrySimulateModeSwitch"));
    auto createInstance = reinterpret_cast<void* (*)(const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteRegistryCreateInstance"));
    auto destroyType = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteRegistryDestroyType"));
    auto instanceInfo = reinterpret_cast<void (*)(void*, int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteInstanceInfo"));
    auto gfxHelper = reinterpret_cast<int (*)(const char*, int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteGfxHelper"));
    auto animStep = reinterpret_cast<void (*)(const int*, int, int, int, const int*, float,
                                              int*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteAnimStep"));
    auto animTick = reinterpret_cast<int (*)(void*, float)>(
        GetProcAddress(module, "Ck2NetTest_SpriteAnimTick"));
    auto spriteFrame = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteFrame"));
    auto definitionCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_SpriteDefinitionCount"));
    auto isDefinition = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SpriteIsDefinition"));
    Check(declareSprite != nullptr && hasSprite != nullptr && pendingCount != nullptr &&
              workerCount != nullptr && markSprites != nullptr && rollbackTo != nullptr &&
              applyContent != nullptr && resetApplied != nullptr && clearPending != nullptr &&
              modRootFrom != nullptr && resolvePath != nullptr && readyCount != nullptr &&
              readyName != nullptr && readyInfo != nullptr && readyPixel != nullptr &&
              workerIdle != nullptr && workerRunning != nullptr && spriteShutdown != nullptr &&
              setGameDir != nullptr && tick != nullptr && uploadReset != nullptr &&
              readyTrimDelays != nullptr && uploadScene != nullptr && uploadFault != nullptr &&
              uploadMapHit != nullptr &&
              uploadMetrics != nullptr && uploadPixel != nullptr && textureSlot != nullptr &&
              textureSlotKey != nullptr && releaseTextureSlot != nullptr &&
              registryFault != nullptr && registryMetrics != nullptr && typeInfo != nullptr &&
              typeName != nullptr && typeKey != nullptr && typeDelayBits != nullptr &&
              typePointer != nullptr && typeMappedCount != nullptr && seedType != nullptr &&
              seedAnimatedType != nullptr && readSpriteOptions != nullptr &&
              simulateModeSwitch != nullptr &&
              createInstance != nullptr && destroyType != nullptr && instanceInfo != nullptr &&
              gfxHelper != nullptr,
          "the sprite seams are exported");
    if (declareSprite == nullptr || hasSprite == nullptr || pendingCount == nullptr ||
        workerCount == nullptr || markSprites == nullptr || rollbackTo == nullptr ||
        applyContent == nullptr || resetApplied == nullptr || clearPending == nullptr ||
        modRootFrom == nullptr || resolvePath == nullptr || readyCount == nullptr ||
        readyName == nullptr || readyInfo == nullptr || readyPixel == nullptr ||
        workerIdle == nullptr || workerRunning == nullptr || spriteShutdown == nullptr ||
        setGameDir == nullptr || tick == nullptr || uploadReset == nullptr ||
        readyTrimDelays == nullptr || uploadScene == nullptr || uploadFault == nullptr ||
        uploadMapHit == nullptr ||
        uploadMetrics == nullptr || uploadPixel == nullptr || textureSlot == nullptr ||
        textureSlotKey == nullptr || releaseTextureSlot == nullptr || registryFault == nullptr ||
        registryMetrics == nullptr || typeInfo == nullptr || typeName == nullptr ||
        typeKey == nullptr || typeDelayBits == nullptr || typePointer == nullptr ||
        typeMappedCount == nullptr || seedType == nullptr || seedAnimatedType == nullptr ||
        readSpriteOptions == nullptr || simulateModeSwitch == nullptr ||
        createInstance == nullptr || destroyType == nullptr || instanceInfo == nullptr ||
        gfxHelper == nullptr)
        return;

    Check(animStep != nullptr && animTick != nullptr && spriteFrame != nullptr &&
              definitionCount != nullptr && isDefinition != nullptr,
          "the sprite animation seams are exported");
    if (animStep == nullptr || animTick == nullptr || spriteFrame == nullptr ||
        definitionCount == nullptr || isDefinition == nullptr)
        return;

    // ---- the animation schedule (engine-free): SpriteAnimAdvance ----
    {
        auto bits = [](float value) {
            int valueBits = 0;
            std::memcpy(&valueBits, &value, 4);
            return valueBits;
        };
        auto asFloat = [](int valueBits) {
            float value = 0.0f;
            std::memcpy(&value, &valueBits, 4);
            return value;
        };
        using StepState = std::array<int, 4>;  // frame, playing, accumulator bits, playsDone
        auto stateOf = [&](int frame, int playing, float acc, int plays) {
            return StepState{frame, playing, bits(acc), plays};
        };
        auto step = [&](const std::vector<float>& delays, int totalPlays, int playOnShow,
                        const StepState& state, float delta) {
            std::vector<int> delayBits;
            for (float delay : delays) delayBits.push_back(bits(delay));
            int out[4] = {};
            animStep(delayBits.data(), static_cast<int>(delayBits.size()), totalPlays,
                     playOnShow, state.data(), delta, out);
            return StepState{out[0], out[1], out[2], out[3]};
        };

        // Constant delays, one play, 3 frames: advances one delay at a time and holds frame 3.
        {
            const std::vector<float> delays{0.1f, 0.1f, 0.1f};
            StepState s = stateOf(1, 0, 0.0f, 0);
            s = step(delays, 1, 1, s, 0.05f);
            Check(s[0] == 1 && std::fabs(asFloat(s[2]) - 0.05f) < 1e-6f && s[3] == 0,
                  "schedule: a delta below the delay only accumulates");
            s = step(delays, 1, 1, s, 0.05f);
            Check(s[0] == 2 && std::fabs(asFloat(s[2])) < 1e-6f,
                  "schedule: the accumulated time reaches the delay and moves to frame 2");
            s = step(delays, 1, 1, s, 0.29f);
            Check(s[0] == 3 && s[3] == 1 && s[1] == 0 && std::fabs(asFloat(s[2])) < 1e-6f,
                  "schedule: constant delays finish the play on frame 3, clear playing and stop "
                  "on the last frame");
            s = step(delays, 1, 1, s, 5.0f);
            Check(s[0] == 3 && s[3] == 1 && s[1] == 0 && std::fabs(asFloat(s[2])) < 1e-6f,
                  "schedule: a finished animation stays on the last frame with playsDone frozen");
        }

        // Variable delays (100 ms and 400 ms), forever: frame 2 lasts the 400 ms delay.
        {
            const std::vector<float> delays{0.1f, 0.4f};
            StepState s = stateOf(1, 0, 0.0f, 0);
            s = step(delays, 0, 1, s, 0.15f);
            Check(s[0] == 2 && std::fabs(asFloat(s[2]) - 0.05f) < 1e-6f,
                  "schedule: 150 ms lands on frame 2 with 50 ms carried");
            s = step(delays, 0, 1, s, 0.2f);
            Check(s[0] == 2 && std::fabs(asFloat(s[2]) - 0.25f) < 1e-6f && s[3] == 0,
                  "schedule: 250 ms into the 400 ms frame 2 still shows frame 2");
            s = step(delays, 0, 1, s, 0.2f);
            Check(s[0] == 1 && std::fabs(asFloat(s[2]) - 0.05f) < 1e-6f && s[3] == 1,
                  "schedule: frame 2 lasts its own 400 ms delay, then frame 1 returns and one "
                  "play is done");
            s = step(delays, 0, 1, s, 0.06f);
            Check(s[0] == 2 && s[3] == 1,
                  "schedule: a forever loop keeps the play count moving and never finishes");
        }

        // Loop counts 1 / n+1 / forever over two frames with 100 ms delays.
        {
            const std::vector<float> delays{0.1f, 0.1f};
            StepState one = stateOf(2, 0, 0.05f, 0);
            one = step(delays, 1, 1, one, 0.05f);
            Check(one[0] == 2 && one[3] == 1 && one[1] == 0,
                  "schedule: total plays 1 finishes at the end of the first play on frame 2");

            StepState two = stateOf(2, 0, 0.05f, 0);
            two = step(delays, 2, 1, two, 0.05f);
            Check(two[0] == 1 && two[3] == 1 && two[1] == 0,
                  "schedule: total plays 2 wraps to frame 1 after the first play");
            two = step(delays, 2, 1, two, 0.25f);
            Check(two[0] == 2 && two[3] == 2 && two[1] == 0,
                  "schedule: total plays 2 holds frame 2 after the second play");

            StepState forever = stateOf(2, 0, 0.05f, 0);
            forever = step(delays, 0, 1, forever, 0.05f);
            Check(forever[0] == 1 && forever[3] == 1,
                  "schedule: forever wraps after a play and never stops");
        }

        // PlayOnShow off holds frame 1; the playing byte opens the gate.
        {
            const std::vector<float> delays{0.1f, 0.1f};
            StepState held = stateOf(1, 0, 0.0f, 0);
            held = step(delays, 0, 0, held, 10.0f);
            Check(held[0] == 1 && held[3] == 0 && std::fabs(asFloat(held[2])) < 1e-6f,
                  "schedule: PlayOnShow off with playing clear stays on frame 1 without "
                  "accumulating");
            StepState started = stateOf(1, 1, 0.0f, 0);
            started = step(delays, 0, 0, started, 0.1f);
            Check(started[0] == 2,
                  "schedule: the playing byte opens the gate even with PlayOnShow off");
        }

        // A large delta spans several delays and several plays without skipping the last frame.
        {
            const std::vector<float> delays{0.1f, 0.1f, 0.1f, 0.1f};
            StepState s = stateOf(1, 0, 0.0f, 0);
            s = step(delays, 0, 1, s, 0.35f);
            Check(s[0] == 4 && std::fabs(asFloat(s[2]) - 0.05f) < 1e-6f && s[3] == 0,
                  "schedule: a 350 ms delta spans three 100 ms delays to frame 4 with 50 ms "
                  "left");
            StepState single = stateOf(1, 0, 0.0f, 0);
            single = step(delays, 1, 1, single, 0.95f);
            Check(single[0] == 4 && single[3] == 1 && single[1] == 0,
                  "schedule: a 950 ms delta spans several delays and stops on frame 4, never "
                  "frame 5, with the finished state");
            StepState multiPlay = stateOf(1, 0, 0.0f, 0);
            multiPlay = step(delays, 0, 1, multiPlay, 0.95f);
            Check(multiPlay[0] == 2 && multiPlay[3] == 2 &&
                      std::fabs(asFloat(multiPlay[2]) - 0.05f) < 1e-6f,
                  "schedule: a 950 ms delta spans two plays and lands on frame 2 with two plays "
                  "done");
        }
    }

    // The upload double: a fake device/handler scene so SpriteTick's game-thread half runs
    // without D3D or the game image.
    uploadReset(0, 4096, 4096);

    const int size = 32;
    const int version = 1;
    auto declareIn = [&](const char* modId, const char* name, const char* source,
                         const char* modRoot, int optionsSize, int optionsVersion, int flags,
                         int loopCount, int transformKind, int reserved, int inConfigure) {
        return declareSprite(modId, name, source, modRoot, optionsSize, optionsVersion, flags,
                             loopCount, transformKind, 0, 0, reserved, inConfigure);
    };
    auto declare = [&](const char* modId, const char* name, const char* source, int optionsSize,
                       int optionsVersion, int flags, int loopCount, int transformKind,
                       int reserved, int inConfigure) {
        return declareIn(modId, name, source, "", optionsSize, optionsVersion, flags, loopCount,
                         transformKind, reserved, inConfigure);
    };
    auto declareValid = [&](const char* modId, const char* name, const char* source) {
        return declare(modId, name, source, size, version, 1, -1, 0, 0, 1);
    };
    // The worker logs from its own thread; wait until it is idle before reading g_pluginLog.
    auto waitWorkerIdle = [&]() {
        for (int attempt = 0; attempt < 5000; ++attempt) {
            if (workerIdle() != 0) return true;
            Sleep(1);
        }
        return workerIdle() != 0;
    };

    clearPending();
    resetApplied();

    // ---- record: mixed-case GFX names and the backslash normalisation ----
    {
        const std::size_t beforeLog = g_pluginLog.size();
        Check(declareValid("spritemod", "GFX_evt_Test", "gfx/event/test.png") == 1,
              "GFX_evt_Test records a declaration");
        Check(pendingCount() == 1 && markSprites() == 1,
              "the pending queue and the content mark carry the sprite");
        Check(hasSprite("GFX_evt_Test") == 1, "HasSprite answers 1 while pending");
        Check(hasSprite("GFX_absent") == 0, "HasSprite answers 0 for an absent name");
        Check(g_pluginLog.size() == beforeLog + 1 &&
                  LoggedLine("sprite 'GFX_evt_Test' (mod 'spritemod'): recorded for the content "
                             "window (source 'gfx/event/test.png')"),
              "a recorded declaration logs one line");

        Check(declareValid("spritemod", "evt_plain", "gfx\\event\\plain.png") == 1,
              "a second sprite records");
        Check(LoggedLine("sprite 'evt_plain' (mod 'spritemod'): recorded for the content window "
                         "(source 'gfx/event/plain.png')"),
              "the source backslash is normalised to a forward slash in the log");
        Check(hasSprite("evt_plain") == 1, "HasSprite answers 1 for the second pending sprite");

        std::string longest(511, 'a');
        Check(declareValid("spritemod", longest.c_str(), "gfx/a.png") == 1,
              "a 511-byte name records");
        std::string tooLong(512, 'a');
        const std::size_t refusedLog = g_pluginLog.size();
        Check(declareValid("spritemod", tooLong.c_str(), "gfx/a.png") == 0,
              "a 512-byte name is refused");
        Check(g_pluginLog.size() == refusedLog + 1 && hasSprite(tooLong.c_str()) == 0,
              "the 512-byte name refusal is one line and the name is not pending");
    }

    // ---- refusals: every one is 0, one log line, and nothing queued ----
    auto expectRefusal = [&](const char* name, const char* needled, auto&& call, const char* what) {
        const int before = pendingCount();
        const std::size_t beforeLog = g_pluginLog.size();
        const int result = call();
        Check(result == 0 && pendingCount() == before,
              (std::string(what) + " is refused with nothing queued").c_str());
        Check(g_pluginLog.size() == beforeLog + 1 && LoggedLine(needled),
              (std::string(what) + " logs one line: " + needled).c_str());
        if (name != nullptr && name[0] != '\0')
            Check(hasSprite(name) == 0,
                  (std::string(what) + " leaves HasSprite at 0").c_str());
    };

    expectRefusal("GFX bad", "the name has a character outside printable ASCII",
                  [&] { return declareValid("spritemod", "GFX bad", "gfx/a.png"); },
                  "a name with a space");
    expectRefusal("a/b", "the name contains a path separator",
                  [&] { return declareValid("spritemod", "a/b", "gfx/a.png"); },
                  "a name with '/'");
    expectRefusal("a\\b", "the name contains a path separator",
                  [&] { return declareValid("spritemod", "a\\b", "gfx/a.png"); },
                  "a name with '\\'");
    expectRefusal("GFX_bad_source", "the source is missing",
                  [&] { return declareValid("spritemod", "GFX_bad_source", ""); },
                  "an empty source");
    expectRefusal("GFX_bad_drive", "is rooted (drive letter)",
                  [&] { return declareValid("spritemod", "GFX_bad_drive", "C:/x.png"); },
                  "a drive-rooted source");
    expectRefusal("GFX_bad_absolute", "is rooted (leading separator)",
                  [&] { return declareValid("spritemod", "GFX_bad_absolute", "/abs.png"); },
                  "a leading-separator source");
    expectRefusal("GFX_bad_parent", "has a '..' segment",
                  [&] { return declareValid("spritemod", "GFX_bad_parent", "a/../b.png"); },
                  "a '..' source");
    expectRefusal("GFX_bad_control", "has a control character",
                  [&] { return declareValid("spritemod", "GFX_bad_control", "a\nb.png"); },
                  "a control-character source");

    expectRefusal("GFX_outside", "declared outside a mod's Configure",
                  [&] {
                      return declare("spritemod", "GFX_outside", "gfx/a.png", size, version, 1, -1,
                                     0, 0, 0);
                  },
                  "a declaration outside Configure");
    expectRefusal("GFX_nomod", "without a mod",
                  [&] { return declareValid("", "GFX_nomod", "gfx/a.png"); },
                  "a declaration without a mod");
    expectRefusal("", "without a name",
                  [&] { return declareValid("spritemod", "", "gfx/a.png"); },
                  "a declaration without a name");
    expectRefusal("GFX_nullopts", "the options block is missing",
                  [&] {
                      return declare("spritemod", "GFX_nullopts", "gfx/a.png", -1, version, 1, -1,
                                     0, 0, 1);
                  },
                  "a null options block");
    expectRefusal("GFX_shortopts", "the options block is 16 bytes, need at least 32",
                  [&] {
                      return declare("spritemod", "GFX_shortopts", "gfx/a.png", 16, version, 1, -1,
                                     0, 0, 1);
                  },
                  "a short options block");
    expectRefusal("GFX_badversion", "options version 2 is not supported",
                  [&] {
                      return declare("spritemod", "GFX_badversion", "gfx/a.png", size, 2, 1, -1,
                                     0, 0, 1);
                  },
                  "an unknown options version");
    expectRefusal("GFX_badtransform", "transformKind 1 is not carried",
                  [&] {
                      return declare("spritemod", "GFX_badtransform", "gfx/a.png", size, version, 1,
                                     -1, 1, 0, 1);
                  },
                  "an unknown transformKind");
    expectRefusal("GFX_badloop", "loop count -2 is below -1",
                  [&] {
                      return declare("spritemod", "GFX_badloop", "gfx/a.png", size, version, 1, -2,
                                     0, 0, 1);
                  },
                  "a loop count below -1");
    expectRefusal("GFX_badflags", "is negative with the loop flag set",
                  [&] {
                      return declare("spritemod", "GFX_badflags", "gfx/a.png", size, version, 3,
                                     -1, 0, 0, 1);
                  },
                  "a negative loop count with the loop flag");
    expectRefusal("GFX_badreserved", "the options reserved word is not zero",
                  [&] {
                      return declare("spritemod", "GFX_badreserved", "gfx/a.png", size, version, 1,
                                     -1, 0, 1, 1);
                  },
                  "a non-zero reserved word");

    // ---- rollback through the ContentPendingMark hook ----
    {
        clearPending();
        resetApplied();
        Check(declareValid("spritemod", "GFX_roll_one", "gfx/one.png") == 1 &&
                  declareValid("spritemod", "GFX_roll_two", "gfx/two.png") == 1,
              "two sprites record for the rollback check");
        Check(pendingCount() == 2 && markSprites() == 2,
              "the content mark carries both sprites");
        Check(rollbackTo(0) == 2, "ContentPendingRollback drops both sprite records");
        Check(pendingCount() == 0 && markSprites() == 0 && hasSprite("GFX_roll_one") == 0 &&
                  hasSprite("GFX_roll_two") == 0,
              "a rolled-back declaration is gone and HasSprite answers 0");
    }

    // ---- apply gating: a sprite-only mod runs the content window and hands to the worker ----
    {
        clearPending();
        resetApplied();
        Check(declareValid("spritemod", "GFX_worker_one", "gfx/event/one.png") == 1,
              "a sprite-only mod records its declaration");
        Check(workerCount() == 0, "nothing is handed to the worker before the content window");
        const std::size_t beforeLog = g_pluginLog.size();
        applyContent();
        Check(workerCount() == 1,
              "the sprite-only content window runs and hands the declaration to the worker");
        Check(waitWorkerIdle(), "the worker has finished before the log is read");
        Check(g_pluginLog.size() >= beforeLog + 1 &&
                  LoggedLine("sprite 'GFX_worker_one' (mod 'spritemod'): handed to the worker "
                             "(source 'gfx/event/one.png')"),
              "the worker handoff logs one line per declaration");
        Check(hasSprite("GFX_worker_one") == 1,
              "HasSprite still answers 1 once the declaration is queued for the worker");
    }
    clearPending();
    resetApplied();

    // ---- ModRootFromNetFolder: the mod root captured for a net folder ----
    {
        char buffer[1024] = {};
        Check(modRootFrom("C:\\mods\\MyMod\\net", buffer, 1024) == 1 &&
                  std::string(buffer) == "C:\\mods\\MyMod",
              "ModRootFromNetFolder strips a trailing net folder");
        Check(modRootFrom("C:\\mods\\MyMod\\ck2se\\net", buffer, 1024) == 1 &&
                  std::string(buffer) == "C:\\mods\\MyMod",
              "ModRootFromNetFolder strips the ck2se\\net suffix");
        Check(modRootFrom("C:\\mods\\MyMod\\ck2se\\net\\", buffer, 1024) == 1 &&
                  std::string(buffer) == "C:\\mods\\MyMod",
              "ModRootFromNetFolder strips the suffix with a trailing separator");
        Check(modRootFrom("C:/mods/MyMod/ck2se/net", buffer, 1024) == 1 &&
                  std::string(buffer) == "C:/mods/MyMod",
              "ModRootFromNetFolder accepts forward slashes");
        Check(modRootFrom("C:\\mods\\MyMod\\CK2SE\\NET", buffer, 1024) == 1 &&
                  std::string(buffer) == "C:\\mods\\MyMod",
              "ModRootFromNetFolder matches the suffix case-insensitively");
        Check(modRootFrom("C:\\mods\\MyMod\\ck2se", buffer, 1024) == 1 &&
                  std::string(buffer) == "C:\\mods\\MyMod",
              "ModRootFromNetFolder strips a ck2se folder without net");
        Check(modRootFrom("C:\\mods\\MyMod", buffer, 1024) == 1 &&
                  std::string(buffer) == "C:\\mods\\MyMod",
              "ModRootFromNetFolder keeps a folder without a suffix");
        Check(modRootFrom("C:\\mods\\MyMod\\net", buffer, 4) == 0,
              "ModRootFromNetFolder refuses a short output buffer");
        Check(modRootFrom(nullptr, buffer, 1024) == 0,
              "ModRootFromNetFolder refuses a null net folder");
    }

    // ---- fixture tree: a mod root, an outside folder, a fake game install ----
    wchar_t tempBase[MAX_PATH] = {};
    const bool haveTemp = GetTempPathW(MAX_PATH, tempBase) > 0;
    wchar_t baseBuffer[MAX_PATH * 2] = {};
    if (haveTemp) {
        swprintf_s(baseBuffer, L"%lsck2net-sprite-test-%lu", tempBase,
                   static_cast<unsigned long>(GetCurrentProcessId()));
    }
    const std::wstring base = baseBuffer;
    DeleteTree(base);
    CreateDirectoryW(base.c_str(), nullptr);
    const std::wstring modRoot = base + L"\\mod";
    const std::wstring gfxDir = modRoot + L"\\gfx";
    const std::wstring outside = base + L"\\outside";
    const std::wstring gameDir = base + L"\\game";
    const std::wstring gameModRoot = gameDir + L"\\mod";
    CreateDirectoryW(modRoot.c_str(), nullptr);
    CreateDirectoryW(gfxDir.c_str(), nullptr);
    CreateDirectoryW(outside.c_str(), nullptr);
    CreateDirectoryW(gameDir.c_str(), nullptr);
    CreateDirectoryW(gameModRoot.c_str(), nullptr);
    CreateDirectoryW((gameModRoot + L"\\gfx").c_str(), nullptr);
    // 3x3 opaque red BGRA: a non-power-of-two single-frame strip for the POT option check.
    unsigned char wideBgra[3 * 3 * 4] = {};
    for (std::size_t pixel = 0; pixel < 9; ++pixel) {
        wideBgra[pixel * 4 + 0] = 0;
        wideBgra[pixel * 4 + 1] = 0;
        wideBgra[pixel * 4 + 2] = 255;
        wideBgra[pixel * 4 + 3] = 255;
    }
    unsigned long long wideBytes = 0;
    long wideHr = 0;
    unsigned long wideError = 0;
    const bool wideWritten =
        ck2net::WriteScreenshotPngAtomic((gfxDir + L"\\wide.png").c_str(), 3, 3, wideBgra,
                                         &wideBytes, &wideHr, &wideError) == 0;
    const bool fixtures =
        WriteFileBytes(gfxDir + L"\\pixel.png", kPng2x2, sizeof(kPng2x2)) &&
        WriteFileBytes(gfxDir + L"\\anim.gif", kGifAnim, sizeof(kGifAnim)) &&
        WriteFileBytes(gfxDir + L"\\truncated.gif", kGifHeaderOnly, sizeof(kGifHeaderOnly)) &&
        WriteFileBytes(gfxDir + L"\\overlimit.gif", kGifSideLimit, sizeof(kGifSideLimit)) &&
        WriteFileBytes(outside + L"\\secret.png", kPng2x2, sizeof(kPng2x2)) &&
        WriteFileBytes(gameModRoot + L"\\gfx\\a.png", kPng2x2, sizeof(kPng2x2)) && wideWritten;
    Check(haveTemp && fixtures, "wrote the sprite fixture tree");
    const std::string modRootUtf8 = WideToUtf8(modRoot);
    const std::string gameModRootUtf8 = WideToUtf8(gameModRoot);
    const std::string gameDirUtf8 = WideToUtf8(gameDir);

    // ---- path resolution: mod-root rules, refusals and junctions ----
    {
        char out[1024] = {};
        char problem[512] = {};
        Check(resolvePath(modRootUtf8.c_str(), "gfx/pixel.png", out, 1024, problem, 512) == 1 &&
                  _stricmp(out, (modRootUtf8 + "\\gfx\\pixel.png").c_str()) == 0,
              "a mod-relative source resolves under the captured mod root");
        Check(resolvePath(modRootUtf8.c_str(), "gfx\\pixel.png", out, 1024, problem, 512) == 1 &&
                  _stricmp(out, (modRootUtf8 + "\\gfx\\pixel.png").c_str()) == 0,
              "a backslash source resolves to the same path");
        const std::string rootSlash = modRootUtf8 + "\\";
        Check(resolvePath(rootSlash.c_str(), "gfx/pixel.png", out, 1024, problem, 512) == 1 &&
                  _stricmp(out, (modRootUtf8 + "\\gfx\\pixel.png").c_str()) == 0,
              "a trailing separator on the mod root is accepted");

        auto expectPathRefused = [&](const char* root, const char* source, const char* needle,
                                     const char* what) {
            char refusedOut[1024] = {};
            char refusedProblem[512] = {};
            const int result =
                resolvePath(root, source, refusedOut, 1024, refusedProblem, 512);
            Check(result == 0 && refusedOut[0] == '\0' &&
                      std::string(refusedProblem).find(needle) != std::string::npos,
                  (std::string(what) + " (" + needle + ")").c_str());
        };
        expectPathRefused(modRootUtf8.c_str(), "gfx/../pixel.png", "'..'",
                          "a path traversing out of the mod root is refused");
        expectPathRefused(modRootUtf8.c_str(), "gfx/./pixel.png", "'.'",
                          "a single-dot segment is refused");
        expectPathRefused(modRootUtf8.c_str(), "../pixel.png", "'..'",
                          "a leading parent segment is refused");
        expectPathRefused(modRootUtf8.c_str(), "/abs.png", "rooted",
                          "a leading '/' source is refused");
        expectPathRefused(modRootUtf8.c_str(), "\\abs.png", "rooted",
                          "a leading backslash source is refused");
        expectPathRefused(modRootUtf8.c_str(), "C:/x.png", "rooted",
                          "a drive-letter source is refused");
        expectPathRefused(modRootUtf8.c_str(), "C:x.png", "rooted",
                          "a drive-relative source is refused");
        expectPathRefused(modRootUtf8.c_str(), "gfx//pixel.png", "empty path segment",
                          "an empty path segment is refused");
        expectPathRefused(modRootUtf8.c_str(), "gfx/pixel.png/", "ends with a separator",
                          "a trailing separator is refused");
        expectPathRefused(modRootUtf8.c_str(), "CON.png", "reserved device",
                          "a reserved device name is refused");
        expectPathRefused(modRootUtf8.c_str(), "gfx/pix?le.png", "invalid character",
                          "a wildcard character is refused");
        expectPathRefused("", "gfx/pixel.png", "mod root is empty",
                          "an empty mod root is refused");
        expectPathRefused(nullptr, "gfx/pixel.png", "mod root is empty",
                          "a null mod root is refused");
        expectPathRefused("relative\\mod", "gfx/pixel.png", "not an absolute path",
                          "a relative mod root is refused");
        char small[8] = {};
        char smallProblem[128] = {};
        Check(resolvePath(modRootUtf8.c_str(), "gfx/pixel.png", small, 8, smallProblem, 128) ==
                      0 &&
                  std::string(smallProblem) == "the resolved path is too long",
              "a resolved path longer than the output buffer is refused");

        setGameDir(gameDirUtf8.c_str());
        expectPathRefused(gameModRootUtf8.c_str(), "gfx/a.png", "inside the game install",
                          "a path inside the game install is refused");
        setGameDir("");

        const std::wstring linked = gfxDir + L"\\linked";
        const std::wstring command =
            L"cmd.exe /c mklink /J \"" + linked + L"\" \"" + outside + L"\"";
        const bool linkedCreated = _wsystem(command.c_str()) == 0;
        Check(linkedCreated, "created the sprite junction fixture");
        if (linkedCreated) {
            expectPathRefused(modRootUtf8.c_str(), "gfx/linked/secret.png", "reparse point",
                              "a path through a junction inside the mod root is refused");
            RemoveDirectoryW(linked.c_str());
        }
        const std::wstring rootLink = base + L"\\modlink";
        const std::wstring rootCommand =
            L"cmd.exe /c mklink /J \"" + rootLink + L"\" \"" + modRoot + L"\"";
        const bool rootLinked = _wsystem(rootCommand.c_str()) == 0;
        Check(rootLinked, "created the sprite mod-root junction fixture");
        if (rootLinked) {
            const std::string rootLinkUtf8 = WideToUtf8(rootLink);
            expectPathRefused(rootLinkUtf8.c_str(), "gfx/pixel.png", "reparse point",
                              "a reparse-point mod root is refused");
            RemoveDirectoryW(rootLink.c_str());
        }
    }

    // ---- worker: FIFO decode and the finished job in the completion list ----
    {
        clearPending();
        resetApplied();
        Check(workerRunning() == 0, "no worker thread exists before a handoff");
        const std::size_t beforeLog = g_pluginLog.size();
        Check(declareIn("spritemod", "GFX_worker_ok", "gfx/pixel.png", modRootUtf8.c_str(), size,
                        version, 1, -1, 0, 0, 1) == 1,
              "a sprite records with a non-empty captured mod root");
        Check(declareIn("spritemod", "GFX_worker_quiet", "gfx/pixel.png", modRootUtf8.c_str(),
                        size, version, 0, -1, 0, 0, 1) == 1,
              "a second sprite records for the same root");
        applyContent();
        Check(pendingCount() == 0, "the content handoff consumes the pending queue");
        Check(workerCount() == 2, "both declarations are handed to the worker");
        Check(waitWorkerIdle(), "the worker drains the FIFO");
        Check(readyCount() == 2, "two finished jobs land in the completion list");
        char firstName[128] = {};
        char secondName[128] = {};
        Check(readyName(0, firstName, 128) == 1 &&
                  std::string(firstName) == "GFX_worker_ok" &&
                  readyName(1, secondName, 128) == 1 &&
                  std::string(secondName) == "GFX_worker_quiet",
              "finished jobs keep declaration (FIFO) order");
        int info[9] = {};
        Check(readyInfo("GFX_worker_ok", info) == 1 && info[0] == 2 && info[1] == 2 &&
                  info[2] == 2 && info[3] == 2 && info[4] == 1 && info[5] == 0 &&
                  info[6] == 0 && info[7] == 1 && info[8] == 0,
              "the finished strip is one 2x2 frame, PlayOnShow true, no delays");
        int quiet[9] = {};
        Check(readyInfo("GFX_worker_quiet", quiet) == 1 && quiet[7] == 0,
              "PlayOnShow false maps into the finished job");
        int pixel[4] = {};
        Check(readyPixel("GFX_worker_ok", 0, 0, pixel) == 1 && pixel[0] == 255 &&
                  pixel[1] == 0 && pixel[2] == 0 && pixel[3] == 255,
              "the worker strip keeps the top-left pixel");
        Check(readyPixel("GFX_worker_ok", 1, 1, pixel) == 1 && pixel[0] == 255 &&
                  pixel[1] == 255 && pixel[2] == 255 && pixel[3] == 255,
              "the worker strip keeps the bottom-right pixel");
        Check(readyPixel("GFX_worker_ok", 2, 0, pixel) == 0 &&
                  readyPixel("GFX_absent", 0, 0, pixel) == 0,
              "a pixel outside the strip or an unknown job is refused");
        Check(CountLoggedSince(beforeLog, "handed to the worker") == 2 &&
                  CountLoggedSince(beforeLog, "failed:") == 0,
              "the successful handoff logs two handoff lines and no failure line");

        // Re-running the content window must not hand the same declarations over again.
        resetApplied();
        applyContent();
        Check(waitWorkerIdle(), "the second content window drains nothing");
        Check(workerCount() == 2 && readyCount() == 2 && pendingCount() == 0,
              "re-running ApplyContent does not duplicate the worker handoff");

        // The pump tick drains the completion list through the no-op consumer.
        tick();
        Check(readyCount() == 0, "the pump tick drains the completion list");
        Check(hasSprite("GFX_worker_ok") == 1 && hasSprite("GFX_worker_quiet") == 1,
              "handed names stay known after the drain");
        resetApplied();
        applyContent();
        Check(readyCount() == 0, "a repeated tick keeps the drained list empty");
    }
    clearPending();
    resetApplied();

    // ---- decoder and path failures: one warning line, no job emitted ----
    auto runFailureCase = [&](const char* spriteName, const char* source, const char* modRoot,
                              const char* expectedLine, const char* what) {
        clearPending();
        resetApplied();
        Check(declareIn("spritemod", spriteName, source, modRoot, size, version, 1, -1, 0, 0, 1) ==
                  1,
              (std::string(what) + ": the declaration records").c_str());
        const std::size_t beforeLog = g_pluginLog.size();
        applyContent();
        Check(waitWorkerIdle(), (std::string(what) + ": the worker finishes the job").c_str());
        Check(readyCount() == 0, (std::string(what) + ": no finished job is emitted").c_str());
        Check(CountLoggedSince(beforeLog, "failed:") == 1 &&
                  LoggedLineSince(beforeLog, expectedLine),
              (std::string(what) + ": one warning line says " + expectedLine).c_str());
        tick();
        Check(hasSprite(spriteName) == 0,
              (std::string(what) + ": the failed name is no longer known after the tick").c_str());
        clearPending();
        resetApplied();
    };
    runFailureCase("GFX_missing", "gfx/missing.png", modRootUtf8.c_str(),
                   "sprite 'GFX_missing' (mod 'spritemod'): source 'gfx/missing.png' failed: "
                   "malformed (cannot open image file) - nothing registered",
                   "a missing file");
    runFailureCase("GFX_malformed", "gfx/truncated.gif", modRootUtf8.c_str(),
                   "sprite 'GFX_malformed' (mod 'spritemod'): source 'gfx/truncated.gif' failed: "
                   "malformed (truncated GIF header) - nothing registered",
                   "a malformed image");
    runFailureCase("GFX_overlimit", "gfx/overlimit.gif", modRootUtf8.c_str(),
                   "sprite 'GFX_overlimit' (mod 'spritemod'): source 'gfx/overlimit.gif' failed: "
                   "limit exceeded (image dimensions exceed the pixel side limit) - nothing "
                   "registered",
                   "an image over the decoder limits");
    runFailureCase("GFX_noroot", "gfx/pixel.png", "",
                   "sprite 'GFX_noroot' (mod 'spritemod'): source 'gfx/pixel.png' failed: path "
                   "refused: the mod root is empty - nothing registered",
                   "a declaration without a captured mod root");
    tick();
    Check(readyCount() == 0, "failure cases leave the completion list empty");

    // ---- lifetime: shutdown stops and joins the worker; later handoffs are dropped ----
    {
        clearPending();
        resetApplied();
        Check(workerRunning() == 0, "the worker is stopped after the reset");
        Check(declareIn("spritemod", "GFX_shutdown", "gfx/pixel.png", modRootUtf8.c_str(), size,
                        version, 1, -1, 0, 0, 1) == 1,
              "a sprite records before the shutdown check");
        applyContent();
        Check(waitWorkerIdle(), "the worker finishes the pre-shutdown job");
        Check(workerRunning() == 1, "the worker thread runs while the plugin lives");
        Check(readyCount() == 1, "the pre-shutdown job waits in the completion list");
        spriteShutdown();
        Check(workerRunning() == 0, "SpriteShutdown stops and joins the worker");
        Check(readyCount() == 0, "SpriteShutdown drops the completion list");
        Check(declareIn("spritemod", "GFX_after_shutdown", "gfx/pixel.png", modRootUtf8.c_str(),
                        size, version, 1, -1, 0, 0, 1) == 1,
              "a declaration still records after the shutdown check");
        const std::size_t beforeLog = g_pluginLog.size();
        resetApplied();
        applyContent();
        Check(workerRunning() == 0 && readyCount() == 0 &&
                  hasSprite("GFX_after_shutdown") == 0 && workerCount() == 0,
              "a handoff after shutdown starts no worker and emits no job");
        Check(CountLoggedSince(beforeLog, "sprite worker: shut down - 1 declaration(s) dropped") ==
                  1,
              "the refused post-shutdown handoff logs one line");
        tick();
        Check(readyCount() == 0, "the pump tick is a no-op after shutdown");
        clearPending();
        resetApplied();
    }

    // ---- game-thread upload: CreateTexture, swizzle, wrapper, slot registration ----
    auto queueSprite = [&](const char* spriteName, const char* source) {
        if (declareIn("spritemod", spriteName, source, modRootUtf8.c_str(), size, version, 1, -1,
                      0, 0, 1) != 1)
            return false;
        resetApplied();
        applyContent();
        return waitWorkerIdle();
    };
    auto getMetrics = [&](int* metrics) { uploadMetrics(metrics); };

    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        Check(queueSprite("GFX_upload_ok", "gfx/pixel.png"), "upload: worker finishes one job");
        Check(readyCount() == 1, "upload: one finished job waits for the tick");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(readyCount() == 0 && hasSprite("GFX_upload_ok") == 1 && workerCount() == 0,
              "upload: the tick drains the job, registers the name and clears the worker entry");
        int metrics[17] = {};
        getMetrics(metrics);
        Check(metrics[0] == 1 && metrics[1] == 1 && metrics[2] == 1 && metrics[3] == 0 &&
                  metrics[4] == 1 && metrics[5] == 0 && metrics[6] == 1 && metrics[7] == 0 &&
                  metrics[8] == 0 && metrics[9] == 2 && metrics[10] == 2 && metrics[11] == 16 &&
                  metrics[12] == 0 && metrics[13] == 1 && metrics[14] == 1 && metrics[15] == 0 &&
                  metrics[16] == 1,
              "upload: CreateTexture/Lock/Unlock once, one 0x20 wrapper {texture, 0, 0, 0}, one "
              "slot");
        Check(LoggedLineSince(beforeLog, "sprite 'GFX_upload_ok' (mod 'spritemod'): texture slot 0 "
                                         "registered (key 'ck2net/sprite/spritemod/GFX_upload_ok', "
                                         "2x2, 1 frame(s), source 'gfx/pixel.png')"),
              "upload: one registration line names the slot, key, dims and source");
        int slot[4] = {};
        Check(textureSlot("GFX_upload_ok", slot) == 1 && slot[0] == 2 && slot[1] == 2 &&
                  slot[2] == 0 && slot[3] == 1,
              "upload: the texture handler map answers the key with 2x2 at slot 0");
        char key[128] = {};
        Check(textureSlotKey("GFX_upload_ok", key, 128) == 1 &&
                  std::string(key) == "ck2net/sprite/spritemod/GFX_upload_ok",
              "upload: the registration key is ck2net/sprite/<mod>/<name>");
        int pixel[4] = {};
        Check(uploadPixel(0, 0, pixel) == 1 && pixel[0] == 0 && pixel[1] == 0 &&
                  pixel[2] == 255 && pixel[3] == 255,
              "upload: straight red RGBA is stored as BGRA (0,0,255,255)");
        Check(uploadPixel(1, 1, pixel) == 1 && pixel[0] == 255 && pixel[1] == 255 &&
                  pixel[2] == 255 && pixel[3] == 255,
              "upload: the bottom-right pixel follows the locked row pitch");
        Check(textureSlot("GFX_absent", slot) == 0 &&
                  textureSlotKey("GFX_absent", key, 128) == 0,
              "upload: an unregistered name has no texture slot");
    }

    // ---- same-mod duplicate refused; later mod overrides an earlier CK2NET sprite ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        Check(queueSprite("GFX_dup", "gfx/pixel.png") && readyCount() == 1,
              "duplicate: the first declaration reaches the tick");
        tick();
        Check(readyCount() == 0 && hasSprite("GFX_dup") == 1, "duplicate: the first upload wins");
        int metrics[17] = {};
        getMetrics(metrics);
        Check(metrics[0] == 1 && metrics[4] == 1 && metrics[6] == 1 &&
                  metrics[13] == 1 && metrics[14] == 1,
              "duplicate: the first registration created one texture, wrapper and slot");
        Check(declareIn("spritemod", "GFX_dup", "gfx/pixel.png", modRootUtf8.c_str(), size,
                        version, 1, -1, 0, 0, 1) == 1,
              "duplicate: the same mod declares the name twice");
        resetApplied();
        applyContent();
        Check(waitWorkerIdle() && readyCount() == 1,
              "duplicate: the same-mod duplicate reaches the tick");
        const std::size_t sameLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(sameLog, "sprite 'GFX_dup' (mod 'spritemod'): this mod already "
                                        "registered that name - refused, nothing registered") == 1,
              "duplicate: a same-mod duplicate is refused with one line before any allocation");
        getMetrics(metrics);
        Check(metrics[0] == 1 && metrics[4] == 1 && metrics[6] == 1 && hasSprite("GFX_dup") == 1,
              "duplicate: the refused same-mod job creates no texture, wrapper or slot");
        Check(textureSlot("GFX_dup", nullptr) == 0, "duplicate: the seam refuses a null output");

        Check(declareIn("othermod", "GFX_dup", "gfx/pixel.png", modRootUtf8.c_str(), size,
                        version, 1, -1, 0, 0, 1) == 1,
              "override: a second mod declares the same name");
        resetApplied();
        applyContent();
        Check(waitWorkerIdle() && readyCount() == 1, "override: the second job reaches the tick");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(beforeLog, "sprite 'GFX_dup' (mod 'othermod'): overrides the "
                                          "existing sprite definition (previous: CK2NET sprite "
                                          "from mod 'spritemod', texture slot 0 retained)") == 1,
              "override: the later mod overrides the earlier CK2NET sprite with one line");
        Check(CountLoggedSince(beforeLog, "refused") == 0,
              "override: no refusal line is logged");
        getMetrics(metrics);
        Check(metrics[0] == 2 && metrics[4] == 2 && metrics[6] == 2 && metrics[3] == 0 &&
                  metrics[7] == 0 && metrics[13] == 2 && metrics[14] == 2 &&
                  hasSprite("GFX_dup") == 1,
              "override: a second texture, wrapper and slot are created and the old slot is "
              "retained (no release)");
        int slot[4] = {};
        char key[128] = {};
        Check(textureSlot("GFX_dup", slot) == 1 && slot[0] == 2 && slot[2] == 1 &&
                  textureSlotKey("GFX_dup", key, 128) == 1 &&
                  std::string(key) == "ck2net/sprite/othermod/GFX_dup",
              "override: the name query answers the newest registration's slot and key");

        // Overriding an engine map hit (uploadMapHit simulates the map lookup) is an override too.
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        uploadMapHit(1);
        Check(queueSprite("GFX_mapdup", "gfx/pixel.png") && readyCount() == 1,
              "override: the engine-map case reaches the tick");
        const std::size_t mapLog = g_pluginLog.size();
        tick();
        uploadMapHit(0);
        Check(CountLoggedSince(mapLog, "sprite 'GFX_mapdup' (mod 'spritemod'): overrides the "
                                       "existing sprite definition (previous: .gfx engine type") ==
                  1 &&
                  CountLoggedSince(mapLog, "refused") == 0,
              "override: an existing sprite-type map entry is overridden with one line");
        getMetrics(metrics);
        Check(metrics[0] == 1 && metrics[4] == 1 && metrics[6] == 1 && hasSprite("GFX_mapdup") == 1,
              "override: the engine-map override uploads and registers");
    }

    // ---- over-limit: GetDeviceCaps dimensions refuse before any allocation ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 1, 4096);
        Check(queueSprite("GFX_overcaps", "gfx/pixel.png") && readyCount() == 1,
              "over-limit: the job reaches the tick");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(beforeLog, "sprite 'GFX_overcaps' (mod 'spritemod'): strip 2x2 "
                                          "exceeds the device texture limit 1x4096 - refused, "
                                          "nothing registered") == 1,
              "over-limit: one warning names the dimensions and the cap");
        int metrics[17] = {};
        getMetrics(metrics);
        Check(metrics[0] == 0 && metrics[4] == 0 && metrics[6] == 0 && hasSprite("GFX_overcaps") == 0,
              "over-limit: nothing is created, wrapped or registered");
    }

    // ---- device failures: one line and every created object is released ----
    {
        struct FaultCase {
            const char* name;
            int mask;
            const char* expected;
            int createCalls;
            int lockCalls;
            int unlockCalls;
            int releaseTextureCalls;
            int allocCalls;
            int freeCalls;
            int registerCalls;
            int legacyOk;
        };
        const FaultCase cases[] = {
            {"GFX_fail_create", 1,
             "sprite 'GFX_fail_create' (mod 'spritemod'): CreateTexture 2x2 A8R8G8B8 MANAGED "
             "failed - nothing registered", 1, 0, 0, 0, 0, 0, 0, 0},
            {"GFX_fail_lock", 2,
             "sprite 'GFX_fail_lock' (mod 'spritemod'): LockRect 2x2 failed - nothing registered",
             1, 1, 0, 1, 0, 0, 0, 0},
            {"GFX_fail_unlock", 4,
             "sprite 'GFX_fail_unlock' (mod 'spritemod'): UnlockRect 2x2 failed - nothing "
             "registered", 1, 1, 1, 1, 0, 0, 0, 0},
            {"GFX_fail_alloc", 8,
             "sprite 'GFX_fail_alloc' (mod 'spritemod'): the 0x20 texture wrapper allocation "
             "failed - nothing registered", 1, 1, 1, 1, 1, 0, 0, 0},
            {"GFX_fail_register", 16,
             "sprite 'GFX_fail_register' (mod 'spritemod'): the texture handler refused the slot "
             "(10000 slots) - nothing registered", 1, 1, 1, 1, 1, 1, 1, 1},
        };
        for (const FaultCase& fault : cases) {
            clearPending();
            resetApplied();
            uploadReset(0, 4096, 4096);
            uploadFault(fault.mask);
            Check(queueSprite(fault.name, "gfx/pixel.png") && readyCount() == 1,
                  (std::string(fault.name) + ": the job reaches the tick").c_str());
            const std::size_t beforeLog = g_pluginLog.size();
            tick();
            Check(CountLoggedSince(beforeLog, fault.expected) == 1 &&
                      hasSprite(fault.name) == 0,
                  (std::string(fault.name) + ": one warning line and the name is dropped").c_str());
            int metrics[17] = {};
            getMetrics(metrics);
            Check(metrics[0] == fault.createCalls && metrics[1] == fault.lockCalls &&
                      metrics[2] == fault.unlockCalls &&
                      metrics[3] == fault.releaseTextureCalls && metrics[4] == fault.allocCalls &&
                      metrics[5] == fault.freeCalls && metrics[6] == fault.registerCalls &&
                      metrics[13] == 0 && metrics[14] == 0 &&
                      (fault.legacyOk == 0 || metrics[16] == 1),
                  (std::string(fault.name) + ": every created texture and wrapper is released")
                      .c_str());
            uploadFault(0);
        }

        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        uploadFault(64);
        Check(queueSprite("GFX_slots_full", "gfx/pixel.png") && readyCount() == 1,
              "slot table full: the job reaches the tick");
        const std::size_t fullLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(fullLog, "sprite 'GFX_slots_full' (mod 'spritemod'): the texture "
                                        "handler has no free slot (10000 slots) - refused, nothing "
                                        "registered") == 1 &&
                  hasSprite("GFX_slots_full") == 0,
              "slot table full: the pre-check refuses with one line");
        int fullMetrics[17] = {};
        getMetrics(fullMetrics);
        Check(fullMetrics[0] == 0 && fullMetrics[4] == 0 && fullMetrics[6] == 0,
              "slot table full: the engine registration is not called");
        uploadFault(0);

        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        uploadFault(32);
        Check(queueSprite("GFX_caps_fail", "gfx/pixel.png") && readyCount() == 1,
              "caps failure: the job reaches the tick");
        const std::size_t capsLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(capsLog, "sprite 'GFX_caps_fail' (mod 'spritemod'): the device "
                                        "texture limits did not resolve - dropped") == 1 &&
                  hasSprite("GFX_caps_fail") == 0,
              "caps failure: GetDeviceCaps failure drops with one line");
        uploadFault(0);
    }

    // ---- device not cooperative: keep the jobs and retry on a later tick, one line ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        uploadScene(1, 1, 1, 0);
        Check(queueSprite("GFX_retry_a", "gfx/pixel.png") &&
                  queueSprite("GFX_retry_b", "gfx/pixel.png"),
              "retry: two jobs finish while the device is lost");
        Check(readyCount() == 2 && hasSprite("GFX_retry_a") == 1 &&
                  hasSprite("GFX_retry_b") == 1,
              "retry: both finished jobs wait in the completion list");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(readyCount() == 2 && hasSprite("GFX_retry_a") == 1 &&
                  hasSprite("GFX_retry_b") == 1,
              "retry: the lost device keeps both jobs for the next tick");
        int metrics[17] = {};
        getMetrics(metrics);
        Check(metrics[0] == 0 && CountLoggedSince(beforeLog, "device is not cooperative") == 1,
              "retry: one line says the device is not cooperative and nothing is created");
        tick();
        Check(readyCount() == 2 && CountLoggedSince(beforeLog, "device is not cooperative") == 1,
              "retry: the second lost tick stays silent");
        uploadScene(1, 1, 1, 1);
        const std::size_t retryLog = g_pluginLog.size();
        tick();
        Check(readyCount() == 0 && hasSprite("GFX_retry_a") == 1 &&
                  hasSprite("GFX_retry_b") == 1,
              "retry: the cooperative tick drains both jobs");
        getMetrics(metrics);
        Check(metrics[0] == 2 && metrics[6] == 2 && metrics[13] == 2 && metrics[14] == 2,
              "retry: both textures, wrappers and slots are created once");
        int slotA[4] = {};
        int slotB[4] = {};
        Check(textureSlot("GFX_retry_a", slotA) == 1 && textureSlot("GFX_retry_b", slotB) == 1 &&
                  slotA[2] != slotB[2] && slotA[0] == 2 && slotB[1] == 2,
              "retry: both retried sprites are registered in the handler map");
        Check(LoggedLineSince(retryLog, "texture slot 0 registered") &&
                  LoggedLineSince(retryLog, "texture slot 1 registered"),
              "retry: the retried tick logs one registration line per sprite");
    }

    // ---- deferral warning resets with the pending queue ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        uploadScene(1, 1, 1, 0);
        Check(queueSprite("GFX_defer_a", "gfx/pixel.png") && readyCount() == 1,
              "defer reset: a job finishes while the device is lost");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(beforeLog, "device is not cooperative") == 1 && readyCount() == 1,
              "defer reset: the first lost tick logs one line");
        tick();
        Check(CountLoggedSince(beforeLog, "device is not cooperative") == 1 && readyCount() == 1,
              "defer reset: the next lost tick stays silent");
        clearPending();
        resetApplied();
        Check(queueSprite("GFX_defer_b", "gfx/pixel.png") && readyCount() == 1,
              "defer reset: clearPending drops the waiting job and a new one finishes");
        tick();
        Check(CountLoggedSince(beforeLog, "device is not cooperative") == 2 && readyCount() == 1,
              "defer reset: clearPending clears the one-shot deferral flag");
        uploadScene(1, 1, 1, 1);
        tick();
        Check(readyCount() == 0 && hasSprite("GFX_defer_b") == 1,
              "defer reset: a later cooperative tick drains the waiting job");
    }

    // ---- renderer/handler unavailable: one warning line and drop ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        uploadScene(0, 1, 1, 1);
        Check(queueSprite("GFX_norender", "gfx/pixel.png") && readyCount() == 1,
              "renderer null: the job reaches the tick");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(beforeLog, "sprite 'GFX_norender' (mod 'spritemod'): the renderer is "
                                          "not ready - dropped") == 1 &&
                  hasSprite("GFX_norender") == 0 && readyCount() == 0,
              "renderer null: one warning line drops the job");
        int metrics[17] = {};
        getMetrics(metrics);
        Check(metrics[0] == 0, "renderer null: no texture is created");

        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        uploadScene(1, 1, 0, 1);
        Check(queueSprite("GFX_nohandler", "gfx/pixel.png") && readyCount() == 1,
              "handler null: the job reaches the tick");
        const std::size_t handlerLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(handlerLog, "sprite 'GFX_nohandler' (mod 'spritemod'): the texture "
                                           "handler is unavailable - dropped") == 1 &&
                  hasSprite("GFX_nohandler") == 0,
              "handler null: one warning line drops the job");
        getMetrics(metrics);
        Check(metrics[0] == 0, "handler null: no texture is created");
    }

    // ---- forced power-of-two option: pad single frames, refuse non-POT multi-frame widths ----
    {
        clearPending();
        resetApplied();
        uploadReset(1, 4096, 4096);
        Check(queueSprite("GFX_pot_pad", "gfx/wide.png") && readyCount() == 1,
              "POT: a 3x3 single frame reaches the tick with the option set");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(hasSprite("GFX_pot_pad") == 1, "POT: the padded single frame registers");
        Check(CountLoggedSince(beforeLog, "sprite 'GFX_pot_pad' (mod 'spritemod'): strip 3x3 padded "
                                          "to 4x4 for the forced power-of-two texture option") == 1,
              "POT: one info line says the strip was padded");
        Check(LoggedLineSince(beforeLog, "texture slot 0 registered (key "
                                         "'ck2net/sprite/spritemod/GFX_pot_pad', 4x4, 1 frame(s)"),
              "POT: the registration line carries the padded 4x4 dimensions");
        int metrics[17] = {};
        getMetrics(metrics);
        Check(metrics[0] == 1 && metrics[9] == 4 && metrics[10] == 4 && metrics[11] == 24,
              "POT: CreateTexture receives the padded 4x4 size");
        int slot[4] = {};
        Check(textureSlot("GFX_pot_pad", slot) == 1 && slot[0] == 4 && slot[1] == 4 &&
                  slot[3] == 1,
              "POT: the handler map answers 4x4 for the padded texture");
        int pixel[4] = {};
        Check(uploadPixel(0, 0, pixel) == 1 && pixel[0] == 0 && pixel[1] == 0 &&
                  pixel[2] == 255 && pixel[3] == 255 &&
                  uploadPixel(2, 2, pixel) == 1 && pixel[0] == 0 && pixel[1] == 0 &&
                  pixel[2] == 255 && pixel[3] == 255 &&
                  uploadPixel(3, 0, pixel) == 1 && pixel[0] == 0 && pixel[1] == 0 &&
                  pixel[2] == 0 && pixel[3] == 0 &&
                  uploadPixel(3, 3, pixel) == 1 && pixel[0] == 0 && pixel[1] == 0 &&
                  pixel[2] == 0 && pixel[3] == 0,
              "POT: the content stays top-left and the padding is transparent black");

        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        Check(queueSprite("GFX_wide_ok", "gfx/wide.png") && readyCount() == 1,
              "POT off: the 3x3 single frame reaches the tick");
        const std::size_t wideLog = g_pluginLog.size();
        tick();
        Check(hasSprite("GFX_wide_ok") == 1 &&
                  CountLoggedSince(wideLog, "padded to") == 0,
              "POT off: no padding line is logged");
        getMetrics(metrics);
        Check(metrics[9] == 3 && metrics[10] == 3 &&
                  textureSlot("GFX_wide_ok", slot) == 1 && slot[0] == 3 && slot[1] == 3,
              "POT off: the texture keeps its 3x3 strip dimensions");

        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        Check(queueSprite("GFX_anim_ok", "gfx/anim.gif") && readyCount() == 1,
              "POT off: the animated 20x4 strip reaches the tick");
        tick();
        Check(hasSprite("GFX_anim_ok") == 1 && textureSlot("GFX_anim_ok", slot) == 1 &&
                  slot[0] == 20 && slot[1] == 4 && slot[3] == 5,
              "POT off: a five-frame 20x4 strip registers at 20x4");

        clearPending();
        resetApplied();
        uploadReset(1, 4096, 4096);
        Check(queueSprite("GFX_pot_anim", "gfx/anim.gif") && readyCount() == 1,
              "POT on: the five-frame non-POT strip reaches the tick");
        const std::size_t animLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(animLog, "sprite 'GFX_pot_anim' (mod 'spritemod'): forced "
                                        "power-of-two textures is on and the 20x4 strip of 5 "
                                        "frames has a non-power-of-two width - refused, nothing "
                                        "registered") == 1 &&
                  hasSprite("GFX_pot_anim") == 0,
              "POT on: a multi-frame non-POT width is refused with one line (O4)");
        getMetrics(metrics);
        Check(metrics[0] == 0 && metrics[4] == 0 && metrics[6] == 0,
              "POT on: the refused multi-frame job allocates nothing");

        // The caps check covers the padded texture size and runs before the padded vector is
        // allocated; the refusal line stays in source dimensions.
        clearPending();
        resetApplied();
        uploadReset(1, 3, 3);
        Check(queueSprite("GFX_pot_overcaps", "gfx/wide.png") && readyCount() == 1,
              "POT caps: the 3x3 single frame reaches the tick with a 3x3 device limit");
        const std::size_t capsLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(capsLog, "sprite 'GFX_pot_overcaps' (mod 'spritemod'): strip 3x3 "
                                        "exceeds the device texture limit 3x3 - refused, nothing "
                                        "registered") == 1 &&
                  CountLoggedSince(capsLog, "padded to") == 0 &&
                  hasSprite("GFX_pot_overcaps") == 0,
              "POT caps: the padded 4x4 exceeds the 3x3 cap; one line in source dims, no pad line");
        getMetrics(metrics);
        Check(metrics[0] == 0 && metrics[1] == 0 && metrics[4] == 0 && metrics[6] == 0,
              "POT caps: refused before CreateTexture, wrapper allocation or slot registration");
    }

    // ---- slot release helper: FUN_140c97570 cleanup releases the texture and wrapper ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        Check(queueSprite("GFX_release", "gfx/pixel.png") && readyCount() == 1,
              "slot release: the job reaches the tick");
        tick();
        int metrics[17] = {};
        getMetrics(metrics);
        Check(hasSprite("GFX_release") == 1 && metrics[13] == 1 && metrics[14] == 1,
              "slot release: the upload holds one texture, wrapper and slot");
        int slot[4] = {};
        Check(textureSlot("GFX_release", slot) == 1, "slot release: the slot is mapped before");
        Check(releaseTextureSlot("GFX_release") == 1 && releaseTextureSlot("GFX_release") == 0,
              "slot release: the slot is released once");
        Check(hasSprite("GFX_release") == 0,
              "slot release: the released sprite name is no longer known");
        getMetrics(metrics);
        Check(metrics[7] == 1 && metrics[3] == 1 && metrics[5] == 1 && metrics[13] == 0 &&
                  metrics[14] == 0,
              "slot release: FUN_140c97570 releases the texture and frees the wrapper");
        char releaseKey[128] = {};
        Check(textureSlot("GFX_release", slot) == 0 &&
                  textureSlotKey("GFX_release", releaseKey, 128) == 0,
              "slot release: the seam query no longer answers the released slot");
    }

    // ---- sprite type registration: plain spriteType (0x1a8, vtable 0x1410E1A90) ----
    auto getRegistryMetrics = [&](int* metrics) { registryMetrics(metrics); };
    auto floatBits = [](float value) {
        int bits = 0;
        std::memcpy(&bits, &value, 4);
        return bits;
    };
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(0);
        Check(queueSprite("GFX_type_plain", "gfx/pixel.png") && readyCount() == 1,
              "type plain: the finished job reaches the tick");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(readyCount() == 0 && hasSprite("GFX_type_plain") == 1,
              "type plain: the tick registers the name");
        int registry[18] = {};
        getRegistryMetrics(registry);
        Check(registry[0] == 1 && registry[1] == 0 && registry[2] == 1 &&
                  registry[3] == 0 && registry[4] == 1 && registry[5] == 2 &&
                  registry[6] == 1 && registry[8] == 1 && registry[9] == 1 &&
                  registry[10] == 0 && registry[12] == 0,
              "type plain: one 0x1a8 allocation, ctor, two string writes, insert, finalise");
        int info[18] = {};
        Check(typeInfo("GFX_type_plain", info) == 1 && info[0] == 1 && info[1] == 0x36 &&
                  info[2] == 1 && info[3] == 0x434B3253 && info[4] == 1 && info[5] == 0 &&
                  info[6] == 0 && info[7] == 0 && info[8] == 1 && info[12] == 1 &&
                  info[13] == 0 && info[14] == 0,
              "type plain: kind 0x36, noOfFrames 1, magic, plain vtable, +0x4c set before slot "
              "0x30");
        char typeNameOut[128] = {};
        char typeKeyOut[256] = {};
        Check(typeName("GFX_type_plain", typeNameOut, 128) == 1 &&
                  std::string(typeNameOut) == "GFX_type_plain",
              "type plain: the map key name at +0x10 matches");
        Check(typeKey("GFX_type_plain", typeKeyOut, 256) == 1 &&
                  std::string(typeKeyOut) == "ck2net/sprite/spritemod/GFX_type_plain",
              "type plain: textureFile at +0x78 is the injected key");
        Check(typePointer("GFX_type_plain") != nullptr,
              "type plain: the type object is in the sprite-type map");
        Check(LoggedLineSince(beforeLog, "sprite 'GFX_type_plain' (mod 'spritemod'): registered "
                                         "(plain, 2x2 x 1 frames, strip 2x2, texture slot 0, "
                                         "source 'gfx/pixel.png')"),
              "type plain: one registration line names plain, frame and strip dims and slot");
    }

    // ---- sprite type registration: animated frameAnimatedSpriteType (vtable copy) ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(0);
        Check(queueSprite("GFX_type_anim", "gfx/anim.gif") && readyCount() == 1,
              "type animated: the five-frame gif reaches the tick");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(readyCount() == 0 && hasSprite("GFX_type_anim") == 1,
              "type animated: the tick registers the name");
        int registry[18] = {};
        getRegistryMetrics(registry);
        Check(registry[0] == 1 && registry[2] == 2 && registry[3] == 1 && registry[4] == 1 &&
                  registry[6] == 1 && registry[8] == 1 && registry[9] == 1 &&
                  registry[12] == 1,
              "type animated: type + delay table allocations, one vtable copy, insert, finalise");
        int info[18] = {};
        Check(typeInfo("GFX_type_anim", info) == 1 && info[1] == 0x1E2 && info[2] == 5 &&
                  info[3] == 0x434B3253 && info[4] == 5 && info[5] == 1 && info[6] == 3 &&
                  info[7] == 0 && info[8] == 1 && info[9] == floatBits(1.0f) &&
                  info[10] == 0 && info[11] == 1 && info[13] == 1 && info[15] == 1 &&
                  info[16] == 1 && info[17] == 1,
              "type animated: kind 0x1e2, 5 frames, loop 1+1=2 total plays, rate 1.0f, not "
              "looping, PlayOnShow 1, patched vtable copy with base words identical");
        int delayBitsOut = 0;
        Check(typeDelayBits("GFX_type_anim", 0, &delayBitsOut) == 1 &&
                  delayBitsOut == floatBits(0.05f) &&
                  typeDelayBits("GFX_type_anim", 4, &delayBitsOut) == 1 &&
                  delayBitsOut == floatBits(0.03f),
              "type animated: the delay table holds the per-frame seconds");
        Check(LoggedLineSince(beforeLog, "sprite 'GFX_type_anim' (mod 'spritemod'): registered "
                                         "(animated, 4x4 x 5 frames, strip 20x4, texture slot 0, "
                                         "source 'gfx/anim.gif')"),
              "type animated: one registration line names animated, frame and strip dims");
        void* instanceObject = createInstance("GFX_type_anim", 0x1234);
        int instance[9] = {};
        instanceInfo(instanceObject, instance);
        Check(instanceObject != nullptr && instance[0] == 1 && instance[1] == 1 &&
                  instance[2] == 0 && instance[3] == 0 && instance[4] == 0 &&
                  instance[5] == 0 && instance[6] == 1 && instance[7] == 1 &&
                  instance[8] == 0x200,
              "type animated: the patched factory builds a 0x200 instance with +0x62 = 1, "
              "playsDone 0 and def at +0x1e8");
        int afterInstance[18] = {};
        getRegistryMetrics(afterInstance);
        Check(afterInstance[14] == 1 && afterInstance[15] == 1,
              "type animated: the factory allocates 0x200 and registers the instance once");
        Check(destroyType("GFX_type_anim") == 1,
              "type animated: the map entry can be destroyed for the lifetime check");
        int afterDestroy[18] = {};
        getRegistryMetrics(afterDestroy);
        Check(afterDestroy[11] == 1 && afterDestroy[1] == 2 && afterDestroy[2] == 1 &&
                  typePointer("GFX_type_anim") == nullptr,
              "type animated: the patched destructor frees the delay table then calls "
              "FUN_140c9c540 (delay table and type freed; the live instance block remains)");
    }

    // ---- override: an engine (.gfx) sprite type is replaced by the new type ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(0);
        void* seeded = seedType("GFX_gfx_collide");
        Check(seeded != nullptr, "map override: seeded an engine sprite-type object");
        Check(queueSprite("GFX_gfx_collide", "gfx/pixel.png") && readyCount() == 1,
              "map override: the job reaches the tick");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(beforeLog, "sprite 'GFX_gfx_collide' (mod 'spritemod'): overrides "
                                          "the existing sprite definition (previous: .gfx engine "
                                          "type, the old type object stays mapped for its live "
                                          "instances)") == 1 &&
                  CountLoggedSince(beforeLog, "refused") == 0,
              "map override: one override line, no refusal line");
        int metrics[17] = {};
        getMetrics(metrics);
        int registry[18] = {};
        getRegistryMetrics(registry);
        void* replacement = typePointer("GFX_gfx_collide");
        Check(hasSprite("GFX_gfx_collide") == 1 && replacement != nullptr &&
                  replacement != seeded && typeMappedCount("GFX_gfx_collide") == 2 &&
                  metrics[0] == 1 && metrics[4] == 1 && metrics[6] == 1 &&
                  registry[0] == 1 && registry[6] == 1 && registry[10] == 0 &&
                  registry[11] == 0,
              "map override: the new type is inserted under the same key, the old object stays "
              "in the map chain and is never freed");
        int info[18] = {};
        Check(typeInfo("GFX_gfx_collide", info) == 1 && info[3] == 0x434B3253 && info[2] == 1,
              "map override: the map now answers the CK2NET type");
        int helperOut[6] = {};
        Check(gfxHelper("gfx_collide", helperOut) == 1 && helperOut[0] == 1 &&
                  helperOut[1] == 0 && helperOut[2] == 0,
              "map override: the GFX_ helper resolves the new CK2NET type without the file probe");
    }

    // ---- override: an earlier CK2NET sprite is replaced; its type, instances and slot stay ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(0);
        Check(queueSprite("GFX_dup_typed", "gfx/anim.gif") && readyCount() == 1,
              "net override: the first declaration reaches the tick");
        tick();
        void* first = typePointer("GFX_dup_typed");
        void* oldInstance = createInstance("GFX_dup_typed", 0);
        Check(first != nullptr && hasSprite("GFX_dup_typed") == 1 && oldInstance != nullptr &&
                  isDefinition(first) == 1 && spriteFrame("GFX_dup_typed") == 1,
              "net override: the first declaration registers its animated type and an instance");
        Check(animTick(oldInstance, 0.06f) == 0 && spriteFrame("GFX_dup_typed") == 2,
              "net override: the first instance advances on the CK2NET schedule");
        int registryBefore[18] = {};
        getRegistryMetrics(registryBefore);
        int metricsBefore[17] = {};
        getMetrics(metricsBefore);
        Check(declareIn("othermod", "GFX_dup_typed", "gfx/pixel.png", modRootUtf8.c_str(), size,
                        version, 1, -1, 0, 0, 1) == 1,
              "net override: a second mod declares the same name");
        resetApplied();
        applyContent();
        Check(waitWorkerIdle() && readyCount() == 1, "net override: the second job reaches the "
                                                     "tick");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(beforeLog, "sprite 'GFX_dup_typed' (mod 'othermod'): overrides the "
                                          "existing sprite definition (previous: CK2NET sprite "
                                          "from mod 'spritemod', texture slot 0 retained)") == 1 &&
                  CountLoggedSince(beforeLog, "refused") == 0,
              "net override: the later mod wins with one override line and no refusal");
        void* second = typePointer("GFX_dup_typed");
        int registryAfter[18] = {};
        getRegistryMetrics(registryAfter);
        int metricsAfter[17] = {};
        getMetrics(metricsAfter);
        Check(second != nullptr && second != first && typeMappedCount("GFX_dup_typed") == 2 &&
                  definitionCount() == 2 && isDefinition(first) == 1 && isDefinition(second) == 1,
              "net override: the new type heads the map, the old type stays mapped and in the "
              "origin set");
        Check(registryAfter[10] == registryBefore[10] &&
                  registryAfter[11] == registryBefore[11] &&
                  registryAfter[2] == registryBefore[2] + 1 &&
                  metricsAfter[3] == 0 && metricsAfter[13] == 2 && metricsAfter[14] == 2 &&
                  metricsAfter[6] == 2 && metricsBefore[3] == 0,
              "net override: no old object is destroyed, its texture slot is retained and the "
              "new texture is uploaded");
        Check(animTick(oldInstance, 0.11f) == 0 && spriteFrame("GFX_dup_typed") == 3,
              "net override: the old instance still runs its CK2NET schedule on the old "
              "definition");
        Check(declareIn("othermod", "GFX_dup_typed", "gfx/pixel.png", modRootUtf8.c_str(), size,
                        version, 1, -1, 0, 0, 1) == 1,
              "net override: the same mod declares the overridden name again");
        resetApplied();
        applyContent();
        Check(waitWorkerIdle() && readyCount() == 1, "net override: the duplicate reaches the tick");
        const std::size_t dupLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(dupLog, "sprite 'GFX_dup_typed' (mod 'othermod'): this mod already "
                                       "registered that name - refused, nothing registered") == 1 &&
                  typePointer("GFX_dup_typed") == second,
              "net override: a same-mod duplicate after an override is refused and leaves the "
              "map untouched");
    }

    // ---- prefill read (ABI ReadSpriteOptions): previous CK2NET declaration or live .gfx type ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(0);
        int play = -1;
        int loop = -1;
        Check(readSpriteOptions(nullptr, &play, &loop) == 6 &&
                  readSpriteOptions("GFX_x", nullptr, &loop) == 6 &&
                  readSpriteOptions("GFX_x", &play, nullptr) == 6 &&
                  readSpriteOptions("", &play, &loop) == 6,
              "prefill: a null or empty request answers 6 (invalid request)");
        Check(readSpriteOptions("GFX_prefill_absent", &play, &loop) == 1,
              "prefill: a name with no previous definition answers 1");

        // An earlier pending CK2NET declaration answers its declared options.
        Check(declareIn("moda", "GFX_prefill", "gfx/pixel.png", modRootUtf8.c_str(), size,
                        version, 2, 3, 0, 0, 1) == 1,
              "prefill: an earlier pending declaration with PlayOnShow off and LoopCount 3");
        play = -1;
        loop = -1;
        Check(readSpriteOptions("GFX_prefill", &play, &loop) == 0 && play == 0 && loop == 3,
              "prefill: a pending CK2NET declaration answers its declared PlayOnShow and "
              "LoopCount");
        resetApplied();
        applyContent();
        Check(waitWorkerIdle(), "prefill: the declaration reaches the completion list");
        play = -1;
        loop = -1;
        Check(readSpriteOptions("GFX_prefill", &play, &loop) == 0 && play == 0 && loop == 3,
              "prefill: a queued declaration answers the same options");
        tick();
        play = -1;
        loop = -1;
        Check(readSpriteOptions("GFX_prefill", &play, &loop) == 0 && play == 0 && loop == 3,
              "prefill: a registered CK2NET declaration answers the options it was built with");

        // A registered animated CK2NET declaration keeps its raw LoopCount even when the strip's
        // loop mapping would turn it into totalPlays.
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        Check(declareIn("moda", "GFX_prefill_anim2", "gfx/anim.gif", modRootUtf8.c_str(), size,
                        version, 2, 2, 0, 0, 1) == 1,
              "prefill: an animated declaration with PlayOnShow off and LoopCount 2");
        resetApplied();
        applyContent();
        Check(waitWorkerIdle() && readyCount() == 1,
              "prefill: the animated declaration reaches the completion list");
        tick();
        play = -1;
        loop = -1;
        Check(readSpriteOptions("GFX_prefill_anim2", &play, &loop) == 0 && play == 0 && loop == 2,
              "prefill: a registered animated CK2NET sprite answers its declared LoopCount 2, "
              "not the strip's totalPlays mapping");
        int prefillInfo[18] = {};
        Check(typeInfo("GFX_prefill_anim2", prefillInfo) == 1 && prefillInfo[6] == 3 &&
                  prefillInfo[11] == 0,
              "prefill: `LoopCount 2` built totalPlays 3 (n + 1) with PlayOnShow 0 on the type");

        // Engine .gfx sprite types: a plain type has no animation fields (builder defaults); an
        // animated type answers play_on_show (+0x18d) and looping (+0x18c -> LoopCount 0).
        void* plain = seedType("GFX_engine_plain");
        void* animatedForever = seedAnimatedType("GFX_engine_anim_a", 0, 1);
        void* animatedOnce = seedAnimatedType("GFX_engine_anim_b", 1, 0);
        Check(plain != nullptr && animatedForever != nullptr && animatedOnce != nullptr,
              "prefill: seeded the engine sprite-type objects");
        play = -1;
        loop = -1;
        Check(readSpriteOptions("GFX_engine_plain", &play, &loop) == 0 && play == 1 && loop == -1,
              "prefill: a plain .gfx sprite type answers the builder defaults");
        play = -1;
        loop = -1;
        Check(readSpriteOptions("GFX_engine_anim_a", &play, &loop) == 0 && play == 0 && loop == 0,
              "prefill: an animated .gfx sprite type answers play_on_show 0 and looping 1 -> "
              "LoopCount 0");
        play = -1;
        loop = -1;
        Check(readSpriteOptions("GFX_engine_anim_b", &play, &loop) == 0 && play == 1 && loop == -1,
              "prefill: looping 0 has no builder value and answers LoopCount -1");
    }

    // ---- type build failure after the slot was registered releases the slot and the name ----
    {
        struct TypeFaultCase {
            const char* name;
            const char* source;
            int mask;
            const char* reason;
            int typeAllocs;
            int delayAllocs;
            int liveBlocks;
            int engineDestroyed;
            int destroyCalls;
        };
        const TypeFaultCase cases[] = {
            {"GFX_typefail_alloc", "gfx/pixel.png", 1,
             "the 0x1a8 sprite type allocation failed", 1, 0, 0, 0, 0},
            {"GFX_typefail_delay", "gfx/anim.gif", 2,
             "the frame delay table allocation failed", 1, 1, 0, 1, 0},
            {"GFX_typefail_vtable", "gfx/anim.gif", 4,
             "the animated definition vtable could not be built", 0, 0, 0, 0, 0},
        };
        for (const TypeFaultCase& fault : cases) {
            clearPending();
            resetApplied();
            uploadReset(0, 4096, 4096);
            registryFault(fault.mask);
            Check(queueSprite(fault.name, fault.source) && readyCount() == 1,
                  (std::string(fault.name) + ": the job reaches the tick").c_str());
            const std::size_t beforeLog = g_pluginLog.size();
            tick();
            Check(CountLoggedSince(beforeLog, std::string("sprite '") + fault.name +
                                                  "' (mod 'spritemod'): registering the sprite "
                                                  "type failed (" + fault.reason +
                                                  ") - the texture slot was released, nothing "
                                                  "registered") == 1 &&
                      hasSprite(fault.name) == 0,
                  (std::string(fault.name) + ": one warning line and the name is dropped")
                      .c_str());
            int metrics[17] = {};
            getMetrics(metrics);
            int registry[18] = {};
            getRegistryMetrics(registry);
            Check(metrics[0] == 1 && metrics[7] == 1 && metrics[3] == 1 &&
                      metrics[5] == 1 && metrics[13] == 0 && metrics[14] == 0,
                  (std::string(fault.name) + ": the texture, wrapper and slot are released")
                      .c_str());
            Check(registry[0] == fault.typeAllocs && registry[3] == fault.delayAllocs &&
                      registry[2] == fault.liveBlocks &&
                      registry[11] == fault.engineDestroyed &&
                      registry[10] == fault.destroyCalls,
                  (std::string(fault.name) + ": the type build left no block behind").c_str());
            int slot[4] = {};
            Check(textureSlot(fault.name, slot) == 0,
                  (std::string(fault.name) + ": the texture slot record is gone").c_str());
        }

        // The name and slot do not linger: the same name registers once the fault is cleared.
        registryFault(0);
        Check(queueSprite("GFX_typefail_alloc", "gfx/pixel.png") && readyCount() == 1,
              "type failure: the same name can be declared again after the cleanup");
        tick();
        Check(hasSprite("GFX_typefail_alloc") == 1 &&
                  typePointer("GFX_typefail_alloc") != nullptr,
              "type failure: the retry registers normally");
    }

    // ---- finalise slot 0x30 faults after the insert: warn, keep the type mapped ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(16);
        Check(queueSprite("GFX_finalise_fault", "gfx/pixel.png") && readyCount() == 1,
              "finalise fault: the job reaches the tick");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(beforeLog, "sprite 'GFX_finalise_fault' (mod 'spritemod'): the "
                                          "sprite type finalise (slot 0x30) faulted after the "
                                          "insert - the type stays in the sprite-type map") == 1,
              "finalise fault: one warning says the type stays in the sprite-type map");
        Check(LoggedLineSince(beforeLog, "sprite 'GFX_finalise_fault' (mod 'spritemod'): "
                                         "registered (plain, 2x2 x 1 frames, strip 2x2, texture "
                                         "slot 0, source 'gfx/pixel.png')") &&
                  hasSprite("GFX_finalise_fault") == 1,
              "finalise fault: the build still succeeds and the name is registered");
        void* object = typePointer("GFX_finalise_fault");
        int registry[18] = {};
        getRegistryMetrics(registry);
        int info[18] = {};
        Check(object != nullptr && isDefinition(object) == 1 && registry[8] == 1 &&
                  registry[9] == -1 && typeInfo("GFX_finalise_fault", info) == 1 && info[8] == 1,
              "finalise fault: the type is mapped and in the origin set with +0x4c set before "
              "slot 0x30 ran");
        int metrics[17] = {};
        getMetrics(metrics);
        int slot[4] = {};
        Check(metrics[7] == 0 && metrics[13] == 1 && textureSlot("GFX_finalise_fault", slot) == 1,
              "finalise fault: the texture slot stays registered");
    }
    registryFault(0);

    // ---- animated job whose delay table is shorter than frameCount is refused ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(0);
        Check(queueSprite("GFX_delays_short", "gfx/anim.gif") && readyCount() == 1,
              "delays short: the animated job reaches the tick");
        Check(readyTrimDelays("GFX_delays_short") == 1 && readyTrimDelays("GFX_absent") == 0,
              "delays short: the seam can drop one delay from a ready job");
        const std::size_t beforeLog = g_pluginLog.size();
        tick();
        Check(CountLoggedSince(beforeLog, "sprite 'GFX_delays_short' (mod 'spritemod'): "
                                          "registering the sprite type failed (the frame delay "
                                          "table is missing) - the texture slot was released, "
                                          "nothing registered") == 1 &&
                  hasSprite("GFX_delays_short") == 0,
              "delays short: one warning line and the name is dropped");
        int registry[18] = {};
        getRegistryMetrics(registry);
        Check(registry[0] == 1 && registry[3] == 0 && registry[2] == 0 &&
                  registry[11] == 1 && registry[10] == 0 && definitionCount() == 0 &&
                  typePointer("GFX_delays_short") == nullptr,
              "delays short: the type block is abandoned and the definition never enters the "
              "origin set");
        int metrics[17] = {};
        getMetrics(metrics);
        int slot[4] = {};
        Check(metrics[0] == 1 && metrics[7] == 1 && metrics[3] == 1 && metrics[5] == 1 &&
                  metrics[13] == 0 && metrics[14] == 0 && textureSlot("GFX_delays_short", slot) == 0,
              "delays short: the texture, wrapper and slot are released");
    }

    // ---- screen-mode switch: unload (slot 0x38) then reload (+0x4c, slot 0x30) keeps the type ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(0);
        Check(queueSprite("GFX_mode_switch", "gfx/pixel.png") && readyCount() == 1,
              "mode switch: the sprite reaches the tick");
        tick();
        void* object = typePointer("GFX_mode_switch");
        int registry[18] = {};
        getRegistryMetrics(registry);
        Check(object != nullptr && registry[8] == 1 && registry[9] == 1,
              "mode switch: registered and finalised once");
        Check(simulateModeSwitch("GFX_mode_switch") == 1,
              "mode switch: unload and reload run the engine slots");
        int after[18] = {};
        getRegistryMetrics(after);
        Check(after[8] == 2 && after[9] == 1 && after[16] == 1 && after[17] == 1 &&
                  after[5] == 2 && after[6] == 1,
              "mode switch: the reload finalise ran with +0x4c = 1 and the release slot ran");
        int info[18] = {};
        char key[256] = {};
        Check(typePointer("GFX_mode_switch") == object && typeInfo("GFX_mode_switch", info) == 1 &&
                  info[3] == 0x434B3253 && info[8] == 1 &&
                  typeKey("GFX_mode_switch", key, 256) == 1 &&
                  std::string(key) == "ck2net/sprite/spritemod/GFX_mode_switch" &&
                  hasSprite("GFX_mode_switch") == 1,
              "mode switch: the same type object, magic, key and name survive");
        int slot[4] = {};
        Check(textureSlot("GFX_mode_switch", slot) == 1 && slot[0] == 2 && slot[1] == 2,
              "mode switch: the texture slot is still mapped");
    }

    // ---- GFX_ helper detour: CK2NET names resolve before the PHYSFS probe ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(0);
        Check(queueSprite("GFX_plain_base", "gfx/pixel.png") &&
                  queueSprite("GFX_anim_base", "gfx/anim.gif") && readyCount() == 2,
              "GFX helper: plain and animated CK2NET sprites reach the tick");
        tick();
        Check(hasSprite("GFX_plain_base") == 1 && hasSprite("GFX_anim_base") == 1,
              "GFX helper: plain and animated CK2NET sprites register");
        int out[6] = {};
        const std::size_t beforeLog = g_pluginLog.size();
        Check(gfxHelper("plain_base", out) == 1 && out[0] == 1 && out[1] == 0 &&
                  out[2] == 0 && out[3] == 0 && out[4] >= 1 && out[5] == 0,
              "GFX helper: a plain CK2NET GFX_ name answers 1 with no PHYSFS probe, slot 0xd0 "
              "call or trampoline");
        Check(gfxHelper("anim_base", out) == 1 && out[0] == 1 && out[1] == 0 &&
                  out[2] == 0 && out[3] == 0 && out[5] == 0,
              "GFX helper: an animated CK2NET GFX_ name answers 1 with no PHYSFS probe");
        Check(CountLoggedSince(beforeLog, "Attempting to interface texture on inexistent sprite "
                                          "type") == 0,
              "GFX helper: no engine miss line is logged for a CK2NET name");
        Check(gfxHelper("no_such_base", out) == 0 && out[0] == 0 && out[1] == 0 &&
                  out[2] == 0 && out[3] == 1 && out[5] == 1,
              "GFX helper: an unknown base trampolines and answers 0");
        Check(CountLoggedSince(beforeLog, "Attempting to interface texture on inexistent sprite "
                                          "type: GFX_no_such_base") == 1,
              "GFX helper: the engine's miss line comes from the trampoline");
        void* seeded = seedType("GFX_engine_base");
        Check(seeded != nullptr && gfxHelper("engine_base", out) == 1 && out[0] == 1 &&
                  out[1] == 1 && out[2] == 1 && out[3] == 2 && out[5] == 1,
              "GFX helper: an engine type without the CK2NET magic takes the trampoline "
              "(PHYSFS probe and slot 0xd0 run)");
        // Same engine type with the CK2NET magic planted at +0x190: membership, not the magic,
        // decides, so a planted magic cannot claim an engine definition.
        std::uint32_t plantedMagic = 0x434B3253;
        std::memcpy(static_cast<unsigned char*>(seeded) + 0x190, &plantedMagic, 4);
        Check(gfxHelper("engine_base", out) == 1 && out[0] == 1 && out[1] == 2 &&
                  out[2] == 2 && out[3] == 3 && out[5] == 1,
              "GFX helper: an engine type with the magic planted at +0x190 still takes the "
              "trampoline (pointer-set hit test)");
        Check(typePointer("GFX_missing_type") == nullptr,
              "GFX helper: an unregistered name stays absent from the map");
    }

    // ---- animation tick: pointer-set origin test, schedule on the instance, trampoline ----
    {
        clearPending();
        resetApplied();
        uploadReset(0, 4096, 4096);
        registryFault(0);
        Check(definitionCount() == 0 && spriteFrame("GFX_tick_anim") == 0,
              "anim tick: no definitions and no live instances after a clear");
        Check(queueSprite("GFX_tick_anim", "gfx/anim.gif") &&
                  queueSprite("GFX_tick_plain", "gfx/pixel.png") && readyCount() == 2,
              "anim tick: the animated and plain sprites reach the tick");
        tick();
        void* animDef = typePointer("GFX_tick_anim");
        void* plainDef = typePointer("GFX_tick_plain");
        Check(animDef != nullptr && plainDef != nullptr && isDefinition(animDef) == 1 &&
                  isDefinition(plainDef) == 1 && definitionCount() == 2,
              "anim tick: BuildSpriteType inserts both definitions into the origin set");

        // An instance whose definition is not in the set takes the trampoline. Its fake
        // engine-like definition is 0x194 bytes with the CK2NET magic planted at +0x190, so a
        // magic-based origin test would have claimed it: the pointer set must not.
        std::vector<unsigned char> engineDef(0x194, 0);
        const std::uint32_t magic = 0x434B3253;
        std::memcpy(engineDef.data() + 0x190, &magic, 4);
        std::vector<unsigned char> engineInstance(0x200, 0);
        void* engineDefPtr = engineDef.data();
        std::memcpy(engineInstance.data() + 0x1e8, &engineDefPtr, sizeof(engineDefPtr));
        Check(animTick(engineInstance.data(), 0.25f) == 1,
              "anim tick: an unregistered definition with the magic planted takes the "
              "trampoline (pointer-set origin test, no +0x190 read)");
        std::vector<unsigned char> engineDefSmall(0x190, 0);
        void* smallDefPtr = engineDefSmall.data();
        std::memcpy(engineInstance.data() + 0x1e8, &smallDefPtr, sizeof(smallDefPtr));
        Check(animTick(engineInstance.data(), 0.25f) == 1,
              "anim tick: a definition exactly 0x190 bytes (engine size) takes the trampoline "
              "without reading past it");
        Check(animTick(nullptr, 0.25f) == 1,
              "anim tick: a null instance takes the trampoline");

        // A PlayOnShow=false animated sprite holds frame 1 and never advances.
        Check(declareIn("spritemod", "GFX_tick_hold", "gfx/anim.gif", modRootUtf8.c_str(), size,
                        version, 0, -1, 0, 0, 1) == 1,
              "anim tick: a PlayOnShow=false animated declaration records");
        resetApplied();
        applyContent();
        Check(waitWorkerIdle() && readyCount() == 1, "anim tick: the hold sprite reaches the tick");
        tick();
        void* holdDef = typePointer("GFX_tick_hold");
        void* holdInstance = createInstance("GFX_tick_hold", 0);
        int holdInfo[9] = {};
        Check(holdDef != nullptr && holdInstance != nullptr &&
                  animTick(holdInstance, 10.0f) == 0,
              "anim tick: the PlayOnShow=false instance runs the CK2NET branch");
        instanceInfo(holdInstance, holdInfo);
        Check(holdInfo[1] == 1 && holdInfo[2] == 0 && holdInfo[3] == 0 && holdInfo[4] == 0 &&
                  spriteFrame("GFX_tick_hold") == 1,
              "anim tick: PlayOnShow=false stays on frame 1 with no accumulator and no plays");

        // The CK2NET animated instance: 5 frames, delays 50/120/200/70/30 ms, 3 total plays.
        void* instance = createInstance("GFX_tick_anim", 0);
        int info[9] = {};
        Check(instance != nullptr && spriteFrame("GFX_tick_anim") == 1,
              "anim tick: the live frame query finds the displayed instance at frame 1");
        Check(spriteFrame("GFX_tick_absent") == 0,
              "anim tick: the live frame query answers 0 for a name with no live instance");
        Check(animTick(instance, 0.06f) == 0,
              "anim tick: the CK2NET definition runs the schedule, not the trampoline");
        instanceInfo(instance, info);
        Check(info[1] == 2 && info[3] == 0 && info[4] == 0 &&
                  spriteFrame("GFX_tick_anim") == 2,
              "anim tick: 60 ms crosses the 50 ms first delay to frame 2");
        Check(animTick(instance, 0.0f) == 0 && spriteFrame("GFX_tick_anim") == 2,
              "anim tick: a zero delta changes nothing");
        Check(animTick(instance, 0.11f) == 0 && spriteFrame("GFX_tick_anim") == 3,
              "anim tick: the 10 ms carried from the first step plus 110 ms crosses the 120 ms "
              "second delay to frame 3");
        Check(animTick(instance, 10.0f) == 0 && animTick(instance, 10.0f) == 0,
              "anim tick: further ticks run the schedule");
        instanceInfo(instance, info);
        Check(info[1] == 5 && info[2] == 0 && info[3] == 0 && info[4] == 3 &&
                  spriteFrame("GFX_tick_anim") == 5,
              "anim tick: the animation finishes on frame 5 (never frame 6) with 3 plays, "
              "playing cleared and accumulator reset");
        Check(animTick(instance, 1.0f) == 0,
              "anim tick: a finished instance still runs the CK2NET branch");
        instanceInfo(instance, info);
        Check(info[1] == 5 && info[2] == 0 && info[3] == 0 && info[4] == 3 &&
                  spriteFrame("GFX_tick_anim") == 5,
              "anim tick: a finished animation holds frame 5 with playsDone frozen");

        // Destroying an animated type removes it from the origin set.
        Check(destroyType("GFX_tick_anim") == 1 && isDefinition(animDef) == 0 &&
                  definitionCount() == 2 && isDefinition(holdDef) == 1 &&
                  isDefinition(plainDef) == 1,
              "anim tick: the destroyed animated definition leaves the origin set");
        Check(destroyType("GFX_tick_plain") == 1 && isDefinition(plainDef) == 0 &&
                  definitionCount() == 1,
              "anim tick: the destroyed plain definition leaves the origin set");
    }

    setGameDir("");
    DeleteTree(base);
    clearPending();
    resetApplied();
}

}  // namespace ck2net_test
