// POST /game/screenshot core: path rules and reparse refusal, layout/resample math, the WIC
// PNG output and atomic overwrite, and the submit/poll/cancel state machine with a synthetic
// frame. No D3D device and no game process.
#include "ck2net_plugin_test_fixture.h"
#include "ck2net_screenshot.h"

#include <objbase.h>
#include <wincodec.h>

#include <atomic>
#include <cwchar>
#include <mutex>
#include <string>
#include <vector>

namespace ck2net_test {

namespace {

std::mutex g_screenshotLogMutex;
std::vector<std::string> g_screenshotLog;

void ScreenshotTestLog(int level, const char* text) {
    (void)level;
    std::lock_guard<std::mutex> lock(g_screenshotLogMutex);
    g_screenshotLog.push_back(text != nullptr ? text : "");
}

void ClearScreenshotLog() {
    std::lock_guard<std::mutex> lock(g_screenshotLogMutex);
    g_screenshotLog.clear();
}

int CountScreenshotLog(const char* needle) {
    std::lock_guard<std::mutex> lock(g_screenshotLogMutex);
    int count = 0;
    for (const std::string& line : g_screenshotLog) {
        if (line.find(needle) != std::string::npos) ++count;
    }
    return count;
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

std::wstring Utf8ToWideTest(const std::string& value) {
    const int chars = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
    if (chars <= 0) return std::wstring();
    std::wstring out(static_cast<std::size_t>(chars - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, out.data(), chars);
    return out;
}

template <typename T>
class ComRef {
public:
    ComRef() = default;
    ~ComRef() {
        if (pointer != nullptr) pointer->Release();
    }
    T** Put() { return &pointer; }
    T* Get() const { return pointer; }
    T* operator->() const { return pointer; }
private:
    T* pointer = nullptr;
};

bool ReadFileBytes(const std::wstring& path, std::vector<unsigned char>& bytes) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > 64 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    bytes.resize(static_cast<std::size_t>(size.QuadPart));
    DWORD read = 0;
    const bool ok = bytes.empty() ||
                    (ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr) &&
                     read == bytes.size());
    CloseHandle(file);
    return ok;
}

bool DecodePng(const std::wstring& path, int* outWidth, int* outHeight,
               std::vector<unsigned char>* pixels, std::string* error) {
    ComRef<IWICImagingFactory> factory;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IWICImagingFactory,
                                  reinterpret_cast<void**>(factory.Put()));
    if (FAILED(hr)) {
        if (error) *error = "CoCreateInstance failed";
        return false;
    }
    ComRef<IWICBitmapDecoder> decoder;
    hr = factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                            WICDecodeMetadataCacheOnDemand, decoder.Put());
    if (FAILED(hr) || decoder.Get() == nullptr) {
        if (error) *error = "CreateDecoderFromFilename failed";
        return false;
    }
    ComRef<IWICBitmapFrameDecode> frame;
    hr = decoder->GetFrame(0, frame.Put());
    if (FAILED(hr)) {
        if (error) *error = "GetFrame failed";
        return false;
    }
    UINT width = 0;
    UINT height = 0;
    hr = frame->GetSize(&width, &height);
    if (FAILED(hr) || width == 0 || height == 0) {
        if (error) *error = "GetSize failed";
        return false;
    }
    ComRef<IWICFormatConverter> converter;
    hr = factory->CreateFormatConverter(converter.Put());
    if (FAILED(hr)) {
        if (error) *error = "CreateFormatConverter failed";
        return false;
    }
    hr = converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone,
                               nullptr, 0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) {
        if (error) *error = "converter Initialize failed";
        return false;
    }
    std::vector<unsigned char> buffer(static_cast<std::size_t>(width) * height * 4u);
    hr = converter->CopyPixels(nullptr, width * 4u, static_cast<UINT>(buffer.size()),
                               buffer.data());
    if (FAILED(hr)) {
        if (error) *error = "CopyPixels failed";
        return false;
    }
    if (outWidth) *outWidth = static_cast<int>(width);
    if (outHeight) *outHeight = static_cast<int>(height);
    if (pixels) *pixels = std::move(buffer);
    return true;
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

bool CountTempFiles(const std::wstring& directory) {
    WIN32_FIND_DATAW found{};
    HANDLE search = FindFirstFileW((directory + L"\\*.tmp-*").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return false;
    FindClose(search);
    return true;
}

unsigned char __cdecl Submit(int mode, const std::string& path, int* out) {
    int values[8] = {};
    const unsigned char status = ck2net::CaptureScreenshot(0, 0, mode, path.c_str(), values);
    if (out != nullptr) std::memcpy(out, values, sizeof(values));
    return status;
}

unsigned char PollUntilDone(int jobId, int* out, int timeoutMs = 5000) {
    int values[8] = {};
    const DWORD start = GetTickCount();
    for (;;) {
        const unsigned char status = ck2net::CaptureScreenshot(1, jobId, 0, nullptr, values);
        if (status != ck2net::kScreenshotPending) {
            if (out != nullptr) std::memcpy(out, values, sizeof(values));
            return status;
        }
        if (GetTickCount() - start > static_cast<DWORD>(timeoutMs)) {
            if (out != nullptr) std::memcpy(out, values, sizeof(values));
            return 0xFF;
        }
        Sleep(5);
    }
}

std::vector<unsigned char> QuadrantFrame(int width, int height) {
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4u, 0);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const bool right = x >= width / 2;
            const bool bottom = y >= height / 2;
            unsigned char* pixel = &pixels[(static_cast<std::size_t>(y) * width + x) * 4u];
            if (!right && !bottom) {  // red (BGRA), alpha 0 to prove alpha flattening
                pixel[0] = 0; pixel[1] = 0; pixel[2] = 255; pixel[3] = 0;
            } else if (right && !bottom) {  // green
                pixel[0] = 0; pixel[1] = 255; pixel[2] = 0; pixel[3] = 0;
            } else if (!right && bottom) {  // blue
                pixel[0] = 255; pixel[1] = 0; pixel[2] = 0; pixel[3] = 0;
            } else {  // white
                pixel[0] = 255; pixel[1] = 255; pixel[2] = 255; pixel[3] = 0;
            }
        }
    }
    return pixels;
}

bool CheckPngHeader(const std::wstring& path, int width, int height) {
    std::vector<unsigned char> bytes;
    if (!ReadFileBytes(path, bytes)) return false;
    static const unsigned char kSignature[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    if (bytes.size() < 8 + 25 + 12) return false;
    if (std::memcmp(bytes.data(), kSignature, 8) != 0) return false;
    if (std::memcmp(bytes.data() + 12, "IHDR", 4) != 0) return false;
    const unsigned int w = (static_cast<unsigned int>(bytes[16]) << 24) |
                           (static_cast<unsigned int>(bytes[17]) << 16) |
                           (static_cast<unsigned int>(bytes[18]) << 8) |
                           static_cast<unsigned int>(bytes[19]);
    const unsigned int h = (static_cast<unsigned int>(bytes[20]) << 24) |
                           (static_cast<unsigned int>(bytes[21]) << 16) |
                           (static_cast<unsigned int>(bytes[22]) << 8) |
                           static_cast<unsigned int>(bytes[23]);
    if (w != static_cast<unsigned int>(width) || h != static_cast<unsigned int>(height))
        return false;
    static const unsigned char kIend[12] = {0x00, 0x00, 0x00, 0x00, 0x49, 0x45,
                                            0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
    if (std::memcmp(bytes.data() + bytes.size() - 12, kIend, 12) != 0) return false;
    return true;
}

void ExpectResolved(const char* label, const std::string& path, int expectedStatus,
                    const std::wstring& expectedTarget = std::wstring()) {
    ck2net::ScreenshotPath resolved{};
    const int status = ck2net::ResolveScreenshotPath(path.c_str(), &resolved);
    Check(status == expectedStatus, label);
    if (status == 0 && !expectedTarget.empty()) {
        Check(_wcsicmp(resolved.target, expectedTarget.c_str()) == 0, label);
    }
}

}  // namespace

void RunScreenshotTests() {
    std::printf("\n[screenshot: path rules, resample, WIC PNG, state machine]\n");
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ck2net::SetScreenshotLogHandler(&ScreenshotTestLog);

    wchar_t tempBase[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, tempBase) == 0) {
        Check(false, "GetTempPathW succeeded");
        return;
    }
    wchar_t baseBuffer[MAX_PATH * 2] = {};
    swprintf_s(baseBuffer, L"%lsck2net-shot-test-%lu", tempBase,
               static_cast<unsigned long>(GetCurrentProcessId()));
    const std::wstring base = baseBuffer;
    DeleteTree(base);
    CreateDirectoryW(base.c_str(), nullptr);
    const std::wstring userDir = base + L"\\user";
    const std::wstring gameDir = base + L"\\game";
    const std::wstring absDir = base + L"\\abs";
    const std::wstring outsideDir = base + L"\\outside";
    const std::wstring juserDir = base + L"\\juser";
    CreateDirectoryW(userDir.c_str(), nullptr);
    CreateDirectoryW(gameDir.c_str(), nullptr);
    CreateDirectoryW((gameDir + L"\\sub").c_str(), nullptr);
    CreateDirectoryW(absDir.c_str(), nullptr);
    CreateDirectoryW(outsideDir.c_str(), nullptr);
    CreateDirectoryW(juserDir.c_str(), nullptr);
    const std::string userUtf8 = WideToUtf8(userDir);
    const std::string gameUtf8 = WideToUtf8(gameDir);
    const std::string absUtf8 = WideToUtf8(absDir);
    const std::string baseUtf8 = WideToUtf8(base);
    ck2net::ScreenshotTestSetUserDir(userUtf8.c_str());
    ck2net::ScreenshotTestSetGameDir(gameUtf8.c_str());

    // ---- path validation and resolution ----
    ExpectResolved("relative path resolves under <user dir>\\Screenshots",
                   "shot.png", 0, userDir + L"\\Screenshots\\shot.png");
    ExpectResolved("relative path with uppercase .PNG is accepted", "Shot.PNG", 0,
                   userDir + L"\\Screenshots\\Shot.PNG");
    ExpectResolved("relative subfolder resolves under Screenshots", "sub/shot.png", 0,
                   userDir + L"\\Screenshots\\sub\\shot.png");
    ExpectResolved("absolute local drive path is accepted verbatim", absUtf8 + "\\shot.png", 0,
                   Utf8ToWideTest(absUtf8 + "\\shot.png"));
    ExpectResolved("absolute path inside the game install is refused",
                   gameUtf8 + "\\refused.png", ck2net::kScreenshotPathRefused);
    ExpectResolved("absolute path inside a game install subfolder is refused",
                   gameUtf8 + "\\sub\\refused.png", ck2net::kScreenshotPathRefused);
    const char* refusedPaths[] = {
        "",
        "../shot.png",
        "..\\shot.png",
        "a/../shot.png",
        "a/./shot.png",
        ".\\shot.png",
        "./shot.png",
        "shot.jpg",
        "shot.png.exe",
        "shot",
        "shot.?ng",
        "a?.png",
        "a*.png",
        "a\"b.png",
        "a<b.png",
        "a>b.png",
        "a|b.png",
        "CON.png",
        "con",
        "CON.png/out.png",
        "nul.png",
        "COM1.png",
        "lpt9.png",
        "sub/PRN.png",
        "a\x01" "b.png",
        "C:shot.png",
        "C:\\abs\\a:b.png",
        "/shot.png",
        "\\shot.png",
        "\\\\server\\share\\shot.png",
        "\\\\?\\C:\\abs\\shot.png",
        "\\\\.\\C:\\abs\\shot.png",
        "a//b.png",
        "a/b/",
        "a\\b.png\\",
    };
    for (const char* path : refusedPaths) {
        ck2net::ScreenshotPath resolved{};
        const int status = ck2net::ResolveScreenshotPath(path, &resolved);
        if (status != ck2net::kScreenshotPathRefused) {
            std::printf("  unexpected status %d for '%s'\n", status, path);
        }
        Check(status == ck2net::kScreenshotPathRefused, "invalid path is refused");
    }
    std::string longPath(520, 'a');
    longPath += ".png";
    {
        ck2net::ScreenshotPath resolved{};
        Check(ck2net::ResolveScreenshotPath(longPath.c_str(), &resolved) ==
                  ck2net::kScreenshotPathRefused,
              "a path longer than 512 UTF-8 bytes is refused");
        const char invalidUtf8[] = {'a', static_cast<char>(0xFF), 'b', '.', 'p', 'n', 'g', '\0'};
        Check(ck2net::ResolveScreenshotPath(invalidUtf8, &resolved) ==
                  ck2net::kScreenshotPathRefused,
              "invalid UTF-8 is refused");
    }
    // Reparse points: a junction inside Screenshots and a junction above an absolute target.
    {
        const std::wstring screenshots = userDir + L"\\Screenshots";
        CreateDirectoryW(screenshots.c_str(), nullptr);
        const std::wstring junction = screenshots + L"\\Linked";
        const std::wstring command = L"cmd.exe /c mklink /J \"" + junction + L"\" \"" +
                                     outsideDir + L"\"";
        const bool linked = _wsystem(command.c_str()) == 0;
        Check(linked, "created the Screenshots junction fixture");
        if (linked) {
            ExpectResolved("relative path through a junction inside Screenshots is refused",
                           "Linked\\out.png", ck2net::kScreenshotPathRefused);
            RemoveDirectoryW(junction.c_str());
        }
        const std::wstring absJunction = base + L"\\jabs";
        const std::wstring absCommand = L"cmd.exe /c mklink /J \"" + absJunction + L"\" \"" +
                                        outsideDir + L"\"";
        const bool absLinked = _wsystem(absCommand.c_str()) == 0;
        Check(absLinked, "created the absolute junction fixture");
        if (absLinked) {
            ExpectResolved("absolute path through a junction is refused",
                           WideToUtf8(absJunction) + "\\out.png", ck2net::kScreenshotPathRefused);
            RemoveDirectoryW(absJunction.c_str());
        }
        const std::wstring jrootCommand = L"cmd.exe /c mklink /J \"" + juserDir +
                                          L"\\Screenshots\" \"" + outsideDir + L"\"";
        const bool jroot = _wsystem(jrootCommand.c_str()) == 0;
        Check(jroot, "created the Screenshots root junction fixture");
        if (jroot) {
            ck2net::ScreenshotTestSetUserDir(WideToUtf8(juserDir).c_str());
            ExpectResolved("a reparse-point Screenshots root is refused", "shot.png",
                           ck2net::kScreenshotPathRefused);
            ck2net::ScreenshotTestSetUserDir(userUtf8.c_str());
            RemoveDirectoryW((juserDir + L"\\Screenshots").c_str());
        }
    }
    {
        ck2net::ScreenshotTestSetUserDir("");
        ExpectResolved("relative path without an active user directory answers 6", "shot.png",
                       ck2net::kScreenshotUserDirUnavailable);
        ck2net::ScreenshotTestSetUserDir(userUtf8.c_str());
    }

    // ---- layout and resample math ----
    {
        ck2net::ScreenshotLayout layout{};
        ck2net::ScreenshotComputeLayout(ck2net::kScreenshotMode720p, 1280, 720, &layout);
        Check(layout.outWidth == 1280 && layout.outHeight == 720 &&
                  layout.destWidth == 1280 && layout.destHeight == 720 &&
                  layout.offsetX == 0 && layout.offsetY == 0,
              "16:9 source fills 720p with no bars");
        ck2net::ScreenshotComputeLayout(ck2net::kScreenshotMode720p, 1280, 800, &layout);
        Check(layout.outWidth == 1280 && layout.outHeight == 720 &&
                  layout.destWidth == 1152 && layout.destHeight == 720 &&
                  layout.offsetX == 64 && layout.offsetY == 0,
              "16:10 source into 720p is 1152x720 with 64 px side bars");
        ck2net::ScreenshotComputeLayout(ck2net::kScreenshotMode1080p, 1024, 768, &layout);
        Check(layout.outWidth == 1920 && layout.outHeight == 1080 &&
                  layout.destWidth == 1440 && layout.destHeight == 1080 &&
                  layout.offsetX == 240 && layout.offsetY == 0,
              "4:3 source into 1080p is 1440x1080 with 240 px side bars");
        ck2net::ScreenshotComputeLayout(ck2net::kScreenshotMode720p, 2560, 1080, &layout);
        Check(layout.outWidth == 1280 && layout.outHeight == 720 &&
                  layout.destWidth == 1280 && layout.destHeight == 540 &&
                  layout.offsetX == 0 && layout.offsetY == 90,
              "ultrawide source into 720p is 1280x540 with 90 px top/bottom bars");
        ck2net::ScreenshotComputeLayout(ck2net::kScreenshotModeNative, 1366, 768, &layout);
        Check(layout.outWidth == 1366 && layout.outHeight == 768 &&
                  layout.destWidth == 1366 && layout.destHeight == 768 &&
                  layout.offsetX == 0 && layout.offsetY == 0,
              "native output matches the source dimensions");
    }
    {
        // Box downscale: 4x4 quadrants into 2x2 averages each 2x2 block to its quadrant colour.
        const std::vector<unsigned char> source = QuadrantFrame(4, 4);
        unsigned char output[2 * 2 * 4] = {};
        ck2net::ScreenshotLayout layout{2, 2, 2, 2, 0, 0};
        Check(ck2net::ScreenshotResample(source.data(), 4, 4, output, layout),
              "box downscale resample succeeds");
        Check(output[3] == 255 && output[0] == 0 && output[1] == 0 && output[2] == 255,
              "box downscale top-left red and opaque alpha");
        Check(output[(1 * 2 + 1) * 4 + 0] == 255 && output[(1 * 2 + 1) * 4 + 1] == 255 &&
                  output[(1 * 2 + 1) * 4 + 2] == 255 && output[(1 * 2 + 1) * 4 + 3] == 255,
              "box downscale bottom-right white and opaque alpha");
    }
    {
        // Half-pixel bilinear upscale: 2x1 [black, white] into 4x1 gives 0, 64, 191, 255.
        const unsigned char source[2 * 4] = {0, 0, 0, 0, 255, 255, 255, 0};
        unsigned char output[4 * 4] = {};
        ck2net::ScreenshotLayout layout{4, 1, 4, 1, 0, 0};
        Check(ck2net::ScreenshotResample(source, 2, 1, output, layout),
              "bilinear upscale resample succeeds");
        Check(output[0 * 4] == 0 && output[1 * 4] >= 63 && output[1 * 4] <= 65 &&
                  output[2 * 4] >= 190 && output[2 * 4] <= 192 && output[3 * 4] == 255,
              "bilinear upscale uses half-pixel centres (0, 64, 191, 255)");
        Check(output[0 * 4 + 3] == 255 && output[3 * 4 + 3] == 255,
              "bilinear upscale output alpha is opaque");
    }

    // ---- WIC PNG output: native, 720p, 1080p, bars, overwrite ----
    int out[8] = {};
    {
        ck2net::ScreenshotTestSetFailNextEncode(0);
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        const std::vector<unsigned char> frame = QuadrantFrame(4, 4);
        ck2net::ScreenshotTestSetFrame(4, 4, frame.data());

        Check(Submit(ck2net::kScreenshotModeNative, "native.png", out) == 0,
              "native submit is accepted");
        const int nativeJob = out[0];
        ck2net::ScreenshotTestPresent(1, 1);
        const unsigned char nativeStatus = PollUntilDone(nativeJob, out);
        Check(nativeStatus == ck2net::kScreenshotDone, "native capture completes");
        Check(out[1] == 4 && out[2] == 4 && out[3] == 4 && out[4] == 4 && out[6] == 0 &&
                  out[5] > 0,
              "native poll reports 4x4 output/source dims and PNG bytes");
        const std::wstring nativePath = userDir + L"\\Screenshots\\native.png";
        Check(CheckPngHeader(nativePath, 4, 4),
              "native PNG has the signature, IHDR dimensions and IEND");
        int width = 0, height = 0;
        std::vector<unsigned char> decoded;
        std::string decodeError;
        Check(DecodePng(nativePath, &width, &height, &decoded, &decodeError),
              "native PNG decodes through WIC");
        Check(width == 4 && height == 4 && decoded.size() == 4u * 4u * 4u,
              "native decoded dimensions are the source dimensions");
        Check(decoded[0] == 0 && decoded[1] == 0 && decoded[2] == 255 && decoded[3] == 255,
              "native top-left pixel is red and alpha is forced opaque");
        const std::size_t last = (3u * 4u + 3u) * 4u;
        Check(decoded[last] == 255 && decoded[last + 1] == 255 && decoded[last + 2] == 255 &&
                  decoded[last + 3] == 255,
              "native bottom-right pixel is white with opaque alpha");

        Check(Submit(ck2net::kScreenshotMode720p, "h720.png", out) == 0, "720p submit is accepted");
        const int job720 = out[0];
        ck2net::ScreenshotTestPresent(1, 1);
        Check(PollUntilDone(job720, out) == ck2net::kScreenshotDone, "720p capture completes");
        Check(out[1] == 1280 && out[2] == 720 && out[3] == 4 && out[4] == 4,
              "720p poll reports 1280x720 output and 4x4 source");
        const std::wstring path720 = userDir + L"\\Screenshots\\h720.png";
        Check(CheckPngHeader(path720, 1280, 720), "720p PNG IHDR is exactly 1280x720");
        Check(DecodePng(path720, &width, &height, &decoded, &decodeError) && width == 1280 &&
                  height == 720,
              "720p PNG decodes at 1280x720");
        {
            const std::size_t bar = (static_cast<std::size_t>(360) * 1280 + 10) * 4;
            Check(decoded[bar] == 0 && decoded[bar + 1] == 0 && decoded[bar + 2] == 0 &&
                      decoded[bar + 3] == 255,
                  "720p 1:1 source has centered opaque black side bars");
            const std::size_t centre = (static_cast<std::size_t>(360) * 1280 + 640) * 4;
            Check(decoded[centre + 3] == 255, "720p image content alpha is opaque");
        }

        Check(Submit(ck2net::kScreenshotMode1080p, "h1080.png", out) == 0,
              "1080p submit is accepted");
        const int job1080 = out[0];
        ck2net::ScreenshotTestPresent(1, 1);
        Check(PollUntilDone(job1080, out) == ck2net::kScreenshotDone, "1080p capture completes");
        Check(out[1] == 1920 && out[2] == 1080, "1080p poll reports 1920x1080");
        const std::wstring path1080 = userDir + L"\\Screenshots\\h1080.png";
        Check(CheckPngHeader(path1080, 1920, 1080), "1080p PNG IHDR is exactly 1920x1080");
        Check(DecodePng(path1080, &width, &height, &decoded, &decodeError) && width == 1920 &&
                  height == 1080,
              "1080p PNG decodes at 1920x1080");
        {
            const std::size_t bar = (static_cast<std::size_t>(540) * 1920 + 10) * 4;
            Check(decoded[bar] == 0 && decoded[bar + 1] == 0 && decoded[bar + 2] == 0 &&
                      decoded[bar + 3] == 255,
                  "1080p 1:1 source has centered opaque black side bars");
        }
    }

    // ---- overwrite an existing file atomically ----
    {
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        const std::vector<unsigned char> frame = QuadrantFrame(4, 4);
        ck2net::ScreenshotTestSetFrame(4, 4, frame.data());
        const std::wstring target = absDir + L"\\overwrite.png";
        HANDLE file = CreateFileW(target.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            const char sentinel[] = "OLD SCREENSHOT SENTINEL";
            DWORD written = 0;
            WriteFile(file, sentinel, static_cast<DWORD>(sizeof(sentinel) - 1), &written, nullptr);
            CloseHandle(file);
        }
        Check(Submit(ck2net::kScreenshotModeNative, absUtf8 + "\\overwrite.png", out) == 0,
              "absolute target submit is accepted");
        const int job = out[0];
        ck2net::ScreenshotTestPresent(1, 1);
        Check(PollUntilDone(job, out) == ck2net::kScreenshotDone, "absolute target capture completes");
        Check(CheckPngHeader(target, 4, 4), "existing .png was overwritten with a valid PNG");
        Check(!CountTempFiles(absDir), "no temp file is left behind after the overwrite");
    }

    // ---- encode failure leaves the existing target untouched ----
    {
        ClearScreenshotLog();
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        const std::vector<unsigned char> frame = QuadrantFrame(4, 4);
        ck2net::ScreenshotTestSetFrame(4, 4, frame.data());
        const std::wstring target = absDir + L"\\keep.png";
        {
            HANDLE file = CreateFileW(target.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
            const char sentinel[] = "KEEP ME";
            DWORD written = 0;
            if (file != INVALID_HANDLE_VALUE) {
                WriteFile(file, sentinel, static_cast<DWORD>(sizeof(sentinel) - 1), &written,
                          nullptr);
                CloseHandle(file);
            }
        }
        ck2net::ScreenshotTestSetFailNextEncode(1);
        Check(Submit(ck2net::kScreenshotModeNative, absUtf8 + "\\keep.png", out) == 0,
              "target submit with injected encode failure is accepted");
        const int job = out[0];
        ck2net::ScreenshotTestPresent(1, 1);
        Check(PollUntilDone(job, out) == ck2net::kScreenshotWriteFailed,
              "encoder failure answers poll status 4 (write failed)");
        Check(!CheckPngHeader(target, 4, 4), "failed encode did not replace the old target");
        std::vector<unsigned char> bytes;
        Check(ReadFileBytes(target, bytes) && bytes.size() == 7 &&
                  std::memcmp(bytes.data(), "KEEP ME", 7) == 0,
              "failed encode preserved the existing file bytes");
        Check(!CountTempFiles(absDir), "failed encode deleted its temp file");
        Check(CountScreenshotLog("write failed") == 1,
              "encode failure wrote exactly one log line");
    }

    // ---- missing parent (absolute) and locked target are 500 write failures ----
    {
        ClearScreenshotLog();
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        const std::vector<unsigned char> frame = QuadrantFrame(4, 4);
        ck2net::ScreenshotTestSetFrame(4, 4, frame.data());
        const std::string missing = baseUtf8 + "\\missingdir\\shot.png";
        ck2net::ScreenshotPath resolvedCheck{};
        Check(ck2net::ResolveScreenshotPath(missing.c_str(), &resolvedCheck) == 0,
              "absolute path with a missing parent resolves syntactically");
        Check(Submit(ck2net::kScreenshotModeNative, missing, out) == 0,
              "submit with a missing parent is accepted");
        const int job = out[0];
        ck2net::ScreenshotTestPresent(1, 1);
        Check(PollUntilDone(job, out) == ck2net::kScreenshotWriteFailed,
              "missing parent answers poll status 4");
        Check(CountScreenshotLog("write failed") == 1,
              "missing parent write failure wrote exactly one log line");
    }
    {
        ClearScreenshotLog();
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        const std::vector<unsigned char> frame = QuadrantFrame(4, 4);
        ck2net::ScreenshotTestSetFrame(4, 4, frame.data());
        const std::wstring target = absDir + L"\\locked.png";
        HANDLE holder = CreateFileW(target.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                     CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        Check(holder != INVALID_HANDLE_VALUE, "created the locked target fixture");
        if (holder != INVALID_HANDLE_VALUE) {
            const char sentinel[] = "LOCKED";
            DWORD written = 0;
            WriteFile(holder, sentinel, static_cast<DWORD>(sizeof(sentinel) - 1), &written,
                      nullptr);
            Check(Submit(ck2net::kScreenshotModeNative, absUtf8 + "\\locked.png", out) == 0,
                  "locked target submit is accepted");
            const int job = out[0];
            ck2net::ScreenshotTestPresent(1, 1);
            Check(PollUntilDone(job, out) == ck2net::kScreenshotWriteFailed,
                  "locked target answers poll status 4");
            Check(CountScreenshotLog("write failed") == 1,
                  "locked target write failure wrote exactly one log line");
            CloseHandle(holder);
            Check(!CountTempFiles(absDir), "locked target failure deleted its temp file");
        }
    }

    // ---- state machine: no frame, busy, cancel, device lost, capture failure ----
    {
        ck2net::ScreenshotTestReset();
        Check(Submit(ck2net::kScreenshotModeNative, "state.png", out) ==
                  ck2net::kScreenshotRendererUnavailable,
              "before any Present a submit answers 4 (renderer not ready)");
        ck2net::ScreenshotTestPresent(0, 0);
        Check(Submit(ck2net::kScreenshotModeNative, "state.png", out) ==
                  ck2net::kScreenshotRendererUnavailable,
              "a Present with no valid Graphics still answers 4");
        ck2net::ScreenshotTestPresent(1, 0);
        Check(Submit(ck2net::kScreenshotModeNative, "state.png", out) ==
                  ck2net::kScreenshotDeviceLost,
              "a Present with Graphics+0x638 == 0 answers 5 (device lost)");
        ck2net::ScreenshotTestPresent(1, 1);
        Check(Submit(ck2net::kScreenshotModeNative, "state.png", out) == 0,
              "submit after a cooperative Present is accepted");
        const int job = out[0];
        Check(job > 0, "submit returns a positive monotonic job id");
        int pending[8] = {};
        Check(ck2net::CaptureScreenshot(1, job, 0, nullptr, pending) == ck2net::kScreenshotPending,
              "poll before the Present answers pending");
        Check(Submit(ck2net::kScreenshotModeNative, "state.png", out) == ck2net::kScreenshotBusy,
              "a second submit while armed answers 1 (busy)");
        Check(ck2net::CaptureScreenshot(2, job, 0, nullptr, nullptr) == 0, "cancel armed job is accepted");
        Check(ck2net::CaptureScreenshot(2, job, 0, nullptr, nullptr) == 1,
              "cancel of an unknown job answers 1");
        Check(ck2net::CaptureScreenshot(1, job, 0, nullptr, pending) == ck2net::kScreenshotUnknownJob,
              "poll after cancel answers 2 (unknown job)");
        Check(ck2net::CaptureScreenshot(9, 0, 0, nullptr, pending) == ck2net::kScreenshotInvalid,
              "unknown op answers 2");
        Check(ck2net::CaptureScreenshot(0, 0, 7, "state.png", pending) == ck2net::kScreenshotInvalid,
              "unknown mode answers 2");
        Check(ck2net::CaptureScreenshot(0, 0, 0, "state.png", nullptr) ==
                  ck2net::kScreenshotInvalid,
              "null out on submit answers 2");
        Check(ck2net::CaptureScreenshot(1, 0, 0, nullptr, nullptr) == ck2net::kScreenshotInvalid,
              "null out on poll answers 2");
    }
    {
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        Check(Submit(ck2net::kScreenshotModeNative, "lost.png", out) == 0,
              "armed job submit is accepted before device loss");
        const int job = out[0];
        ck2net::ScreenshotTestPresent(1, 0);
        Check(PollUntilDone(job, out) == ck2net::kScreenshotPollDeviceLost,
              "an armed job whose Present sees a lost device answers poll status 6");
    }
    {
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        ck2net::ScreenshotTestSetCaptureFailure(ck2net::kScreenshotCaptureFailed);
        Check(Submit(ck2net::kScreenshotModeNative, "capfail.png", out) == 0,
              "capture failure submit is accepted");
        const int job = out[0];
        ck2net::ScreenshotTestPresent(1, 1);
        Check(PollUntilDone(job, out) == ck2net::kScreenshotCaptureFailed,
              "backend capture failure answers poll status 3");
        ck2net::ScreenshotTestSetCaptureFailure(0);
    }
    {
        // Cancel of an Armed job frees the slot at once; the next submit succeeds.
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        Check(Submit(ck2net::kScreenshotModeNative, "armed1.png", out) == 0,
              "armed cancel test job is accepted");
        const int job1 = out[0];
        Check(ck2net::CaptureScreenshot(2, job1, 0, nullptr, nullptr) == 0,
              "cancel of an armed job answers 0");
        Check(Submit(ck2net::kScreenshotModeNative, "armed2.png", out) == 0,
              "a new submit succeeds immediately after cancelling an armed job");
        const int job2 = out[0];
        Check(job2 != job1, "the new job id differs from the cancelled one");
        int stale[8] = {};
        Check(ck2net::CaptureScreenshot(1, job1, 0, nullptr, stale) ==
                  ck2net::kScreenshotUnknownJob,
              "the cancelled job id answers unknown job while a new job is armed");
        Check(ck2net::CaptureScreenshot(2, job2, 0, nullptr, nullptr) == 0,
              "the replacement armed job cancels cleanly");
    }
    {
        // Deadline landing while Encoding (also the client-abort cancel path): cancel returns 2
        // but frees the slot immediately; a new job is accepted at once, stale polls of the old
        // id are unknown, and the old worker's late completion cannot clobber the new job.
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        const std::vector<unsigned char> bigFrame = QuadrantFrame(1920, 1080);
        ck2net::ScreenshotTestSetFrame(1920, 1080, bigFrame.data());
        Check(Submit(ck2net::kScreenshotModeNative, absUtf8 + "\\abandoned.png", out) == 0,
              "abandon test job 1 is accepted");
        const int job1 = out[0];
        ck2net::ScreenshotTestPresent(1, 1);
        const int phaseAfterPresent = ck2net::ScreenshotTestPhase();
        Check(phaseAfterPresent == 2 || phaseAfterPresent == 3,
              "job 1 is encoding (or already done) after Present");
        Check(ck2net::CaptureScreenshot(2, job1, 0, nullptr, nullptr) == 2,
              "cancel while encoding/done answers 2");
        Check(ck2net::ScreenshotTestPhase() == 0,
              "cancel of an encoding/done job frees the slot immediately");
        const std::vector<unsigned char> smallFrame = QuadrantFrame(4, 4);
        ck2net::ScreenshotTestSetFrame(4, 4, smallFrame.data());
        Check(Submit(ck2net::kScreenshotModeNative, "after-abandon.png", out) == 0,
              "a new submit succeeds immediately after cancelling an encoding/done job");
        const int job2 = out[0];
        Check(job2 != job1, "the replacement job id is monotonic and never reused");
        int stale[8] = {};
        Check(ck2net::CaptureScreenshot(1, job1, 0, nullptr, stale) ==
                  ck2net::kScreenshotUnknownJob,
              "a stale poll of the abandoned job answers unknown job, not the new job");
        ck2net::ScreenshotTestPresent(1, 1);
        Check(PollUntilDone(job2, out) == ck2net::kScreenshotDone,
              "the new job completes after the abandoned worker finishes");
        Check(out[0] == job2 && out[1] == 4 && out[2] == 4,
              "the new job poll returns its own 4x4 result");
        Check(ck2net::CaptureScreenshot(1, job1, 0, nullptr, stale) ==
                  ck2net::kScreenshotUnknownJob,
              "the stale poll stays unknown after the new job is done");
    }
    {
        // Submit reaps an unclaimed Done slot; the stale job id answers unknown job.
        ck2net::ScreenshotTestReset();
        ck2net::ScreenshotTestPresent(1, 1);
        const std::vector<unsigned char> frame = QuadrantFrame(4, 4);
        ck2net::ScreenshotTestSetFrame(4, 4, frame.data());
        Check(Submit(ck2net::kScreenshotModeNative, "reap-old.png", out) == 0,
              "done-reap test job 1 is accepted");
        const int job1 = out[0];
        ck2net::ScreenshotTestPresent(1, 1);
        for (int attempt = 0; attempt < 2000 && ck2net::ScreenshotTestPhase() != 3; ++attempt)
            Sleep(1);
        Check(ck2net::ScreenshotTestPhase() == 3, "job 1 reaches Done without being polled");
        Check(Submit(ck2net::kScreenshotModeNative, "reap-new.png", out) == 0,
              "submit reaps an unclaimed Done slot instead of answering busy");
        const int job2 = out[0];
        Check(job2 != job1, "the reaping job gets a new id");
        int stale[8] = {};
        Check(ck2net::CaptureScreenshot(1, job1, 0, nullptr, stale) ==
                  ck2net::kScreenshotUnknownJob,
              "a stale poll of the reaped Done job answers unknown job");
        ck2net::ScreenshotTestPresent(1, 1);
        Check(PollUntilDone(job2, out) == ck2net::kScreenshotDone,
              "the reaping job completes normally");
        Check(out[0] == job2 && out[1] == 4 && out[2] == 4,
              "the reaping job poll returns its own result");
        Check(ck2net::CaptureScreenshot(1, job1, 0, nullptr, stale) ==
                  ck2net::kScreenshotUnknownJob,
              "the reaped job id stays unknown after the new job is done");
    }

    ck2net::ScreenshotTestReset();
    ck2net::ScreenshotTestSetUserDir("");
    ck2net::ScreenshotTestSetGameDir("");
    ck2net::SetScreenshotLogHandler(nullptr);
    DeleteTree(base);
    CoUninitialize();
}

}  // namespace ck2net_test
