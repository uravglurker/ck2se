#include "host_image.h"

#include <windows.h>
#include <bcrypt.h>

#include <cstdio>
#include <vector>

namespace ck2se {
namespace {

constexpr DWORD kChunk = 1u << 20;  // 1 MiB

std::string Win32Error(const char* what, DWORD code) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), "%s failed (win32 %lu)", what, code);
    return std::string(buf);
}

}  // namespace

std::string BytesToHex(const uint8_t* bytes, size_t count) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(count * 2);
    for (size_t i = 0; i < count; ++i) {
        out.push_back(digits[bytes[i] >> 4]);
        out.push_back(digits[bytes[i] & 0x0F]);
    }
    return out;
}

std::string ToUtf8(const wchar_t* text) {
    if (!text) return std::string();
    const int needed = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return std::string();
    std::string out(static_cast<size_t>(needed - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), needed, nullptr, nullptr);
    return out;
}

std::string ToUtf8(const std::wstring& text) { return ToUtf8(text.c_str()); }

bool HexToBytes(const std::string& hex, uint8_t* out, size_t outCount) {
    if (hex.size() != outCount * 2) return false;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < outCount; ++i) {
        const int hi = nibble(hex[i * 2]);
        const int lo = nibble(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return true;
}

bool HashFileSha256(const std::wstring& path, uint64_t& sizeOut, std::string& hexOut,
                    std::string& error) {
    sizeOut = 0;
    hexOut.clear();
    error.clear();

    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = Win32Error("CreateFileW", GetLastError());
        return false;
    }

    LARGE_INTEGER size = {};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0) {
        error = Win32Error("GetFileSizeEx", GetLastError());
        CloseHandle(file);
        return false;
    }

    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    DWORD objectLen = 0;
    DWORD hashLen = 0;
    DWORD returned = 0;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    if (status < 0) {
        error = "BCryptOpenAlgorithmProvider(SHA256) failed";
        CloseHandle(file);
        return false;
    }

    bool ok = false;
    do {
        status = BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH,
                                   reinterpret_cast<PUCHAR>(&objectLen), sizeof(objectLen),
                                   &returned, 0);
        if (status < 0 || objectLen == 0) {
            error = "BCryptGetProperty(OBJECT_LENGTH) failed";
            break;
        }
        status = BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashLen),
                                   sizeof(hashLen), &returned, 0);
        if (status < 0 || hashLen != 32) {
            error = "BCryptGetProperty(HASH_LENGTH) failed";
            break;
        }

        std::vector<UCHAR> object(objectLen);
        status = BCryptCreateHash(alg, &hash, object.data(), objectLen, nullptr, 0, 0);
        if (status < 0) {
            error = "BCryptCreateHash failed";
            break;
        }

        std::vector<UCHAR> buffer(kChunk);
        bool readFailed = false;
        for (;;) {
            DWORD read = 0;
            if (!ReadFile(file, buffer.data(), kChunk, &read, nullptr)) {
                error = Win32Error("ReadFile", GetLastError());
                readFailed = true;
                break;
            }
            if (read == 0) break;
            status = BCryptHashData(hash, buffer.data(), read, 0);
            if (status < 0) {
                error = "BCryptHashData failed";
                readFailed = true;
                break;
            }
            sizeOut += read;
        }
        if (readFailed) break;

        std::vector<UCHAR> digest(hashLen);
        status = BCryptFinishHash(hash, digest.data(), hashLen, 0);
        if (status < 0) {
            error = "BCryptFinishHash failed";
            break;
        }
        hexOut = BytesToHex(digest.data(), digest.size());
        ok = true;
    } while (false);

    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(file);
    return ok;
}

bool ReadPeFingerprint(const std::wstring& path, PeFingerprint& out, std::string& error) {
    error.clear();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = Win32Error("CreateFileW", GetLastError());
        return false;
    }
    std::vector<uint8_t> head(0x1000);
    DWORD read = 0;
    const bool readOk =
        ReadFile(file, head.data(), static_cast<DWORD>(head.size()), &read, nullptr) != FALSE;
    CloseHandle(file);
    if (!readOk || read < 0x40) {
        error = "file too small to be a PE image";
        return false;
    }
    const uint8_t* p = head.data();
    if (p[0] != 'M' || p[1] != 'Z') {
        error = "no MZ signature";
        return false;
    }
    const uint32_t lfanew = *reinterpret_cast<const uint32_t*>(p + 0x3C);
    const size_t optional = static_cast<size_t>(lfanew) + 0x18;
    if (lfanew == 0 || optional + 0x48 > read) {
        error = "PE header outside the first 4 KiB";
        return false;
    }
    if (memcmp(p + lfanew, "PE\0\0", 4) != 0) {
        error = "no PE signature";
        return false;
    }
    const uint16_t optMagic = *reinterpret_cast<const uint16_t*>(p + optional);
    out.machine = *reinterpret_cast<const uint16_t*>(p + lfanew + 4);
    out.sectionCount = *reinterpret_cast<const uint16_t*>(p + lfanew + 6);
    out.linkTimestamp = *reinterpret_cast<const DWORD*>(p + lfanew + 8);
    out.entryRva = *reinterpret_cast<const uint32_t*>(p + optional + 0x10);
    out.sizeOfImage = *reinterpret_cast<const uint32_t*>(p + optional + 0x38);
    out.checksum = *reinterpret_cast<const uint32_t*>(p + optional + 0x40);
    if (optMagic == 0x20B) {
        out.imageBase = *reinterpret_cast<const uint64_t*>(p + optional + 0x18);
    } else if (optMagic == 0x10B) {
        out.imageBase = *reinterpret_cast<const uint32_t*>(p + optional + 0x1C);
    } else {
        error = "unknown optional header magic";
        return false;
    }
    return true;
}

HostImage ReadHostImage() {
    HostImage image;

    std::wstring path;
    DWORD capacity = MAX_PATH;
    for (int attempt = 0; attempt < 6; ++attempt) {
        std::vector<wchar_t> buffer(capacity);
        DWORD size = capacity;
        if (QueryFullProcessImageNameW(GetCurrentProcess(), 0, buffer.data(), &size)) {
            path.assign(buffer.data(), size);
            break;
        }
        capacity *= 2;
    }
    if (path.empty()) {
        image.error = Win32Error("QueryFullProcessImageNameW", GetLastError());
        return image;
    }
    image.path = path;

    std::string error;
    uint64_t size = 0;
    std::string hex;
    if (!HashFileSha256(image.path, size, hex, error)) {
        image.error = error;
        return image;
    }
    image.size = size;
    image.sha256Hex = hex;
    image.ok = true;
    return image;
}

}  // namespace ck2se
