#pragma once

#include <cstdint>
#include <string>

namespace ck2se {

struct HostImage {
    std::wstring path;
    uint64_t size = 0;
    std::string sha256Hex;  // lowercase, 64 chars
    bool ok = false;
    std::string error;
};

HostImage ReadHostImage();

bool HashFileSha256(const std::wstring& path, uint64_t& sizeOut, std::string& hexOut,
                    std::string& error);

std::string BytesToHex(const uint8_t* bytes, size_t count);
bool HexToBytes(const std::string& hex, uint8_t* out, size_t outCount);

struct PeFingerprint {
    uint32_t machine = 0;
    uint32_t linkTimestamp = 0;
    uint32_t sizeOfImage = 0;
    uint32_t checksum = 0;
    uint32_t entryRva = 0;
    uint32_t sectionCount = 0;
    uint64_t imageBase = 0;
};

bool ReadPeFingerprint(const std::wstring& path, PeFingerprint& out, std::string& error);

std::string ToUtf8(const wchar_t* text);
std::string ToUtf8(const std::wstring& text);

}  // namespace ck2se
