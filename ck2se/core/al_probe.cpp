#include "al_probe.h"

#include "host_image.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

#include <atomic>

#include "ck2al.hpp"

namespace ck2se {
namespace {

constexpr wchar_t kAlFileName[] = L"ck2al-3-3-3-0.bin";

CK2AL::Library g_library;
std::atomic<bool> g_libraryReady{false};

std::wstring DirName(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    return path.substr(0, slash);
}

bool FileExists(const std::wstring& path) {
    const DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::string ToAnsi(const std::wstring& text) {
    if (text.empty()) return std::string();
    const int needed = WideCharToMultiByte(CP_ACP, 0, text.c_str(),
                                           static_cast<int>(text.size()), nullptr, 0, nullptr,
                                           nullptr);
    if (needed <= 0) return std::string();
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_ACP, 0, text.c_str(), static_cast<int>(text.size()), out.data(), needed,
                        nullptr, nullptr);
    return out;
}

std::string DescribeFingerprint(const uint32_t pe[6]) {
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "machine 0x%04x, timestamp %u, sizeOfImage 0x%x, checksum 0x%x, entry RVA 0x%x, "
                  "sections %u",
                  pe[0], pe[1], pe[2], pe[3], pe[4], pe[5]);
    return std::string(buf);
}

std::string VersionString(const uint32_t v[4]) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u", v[0], v[1], v[2], v[3]);
    return std::string(buf);
}

}  // namespace

AlResult ProbeAddressLibrary(const std::wstring& hostPath, const std::wstring& dllPath,
                             uintptr_t moduleBase) {
    AlResult result;

    std::vector<std::wstring> candidates;
    const std::wstring hostDir = DirName(hostPath);
    if (!hostDir.empty()) candidates.push_back(hostDir + L"\\" + kAlFileName);
    const std::wstring dllDir = DirName(dllPath);
    if (!dllDir.empty()) {
        const std::wstring candidate = dllDir + L"\\" + kAlFileName;
        bool duplicate = false;
        for (const auto& existing : candidates) {
            if (_wcsicmp(existing.c_str(), candidate.c_str()) == 0) duplicate = true;
        }
        if (!duplicate) candidates.push_back(candidate);
    }

    std::wstring filePath;
    for (const auto& candidate : candidates) {
        if (FileExists(candidate)) {
            filePath = candidate;
            break;
        }
    }
    if (filePath.empty()) {
        std::string looked;
        for (const auto& candidate : candidates) {
            if (!looked.empty()) looked += ", ";
            looked += ToUtf8(candidate);
        }
        result.status = AlStatus::NotFound;
        result.detail = "looked in: " + looked;
        return result;
    }
    result.path = filePath;

    CK2AL::Library& library = g_library;
    g_libraryReady.store(false);
    const std::string alPath = ToAnsi(filePath);
    const std::string host = ToAnsi(hostPath);
    const bool ok = library.LoadFromFile(alPath.c_str(), moduleBase, host.c_str());

    const CK2AL::BuildStamp& stamp = library.build();
    if (stamp.host_size != 0) result.expectedSize = stamp.host_size;
    bool anyStampByte = false;
    for (uint8_t byte : stamp.sha256) {
        if (byte != 0) anyStampByte = true;
    }
    if (anyStampByte) result.expectedSha256Hex = BytesToHex(stamp.sha256.data(), stamp.sha256.size());

    if (!ok) {
        result.status = AlStatus::Invalid;
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s: %s", CK2AL::StatusName(library.status()),
                      library.error());
        result.detail = buf;
        return result;
    }

    result.status = AlStatus::Loaded;
    g_libraryReady.store(true);
    result.idCount = library.count();
    result.imageBase = library.image_base();
    for (int i = 0; i < 4; ++i) result.gameVersion[i] = library.game_version()[i];

    PeFingerprint hostPe;
    std::string peError;
    if (ReadPeFingerprint(hostPath, hostPe, peError)) {
        const uint32_t mine[6] = {hostPe.machine, hostPe.linkTimestamp, hostPe.sizeOfImage,
                                  hostPe.checksum,  hostPe.entryRva,      hostPe.sectionCount};
        const std::array<uint32_t, 6>& theirs = library.pe_fingerprint();
        bool same = true;
        for (int i = 0; i < 6; ++i) {
            if (mine[i] != theirs[i]) same = false;
        }
        result.fingerprintChecked = true;
        result.fingerprintMatch = same;
        result.fingerprintLibrary = DescribeFingerprint(theirs.data());
        result.fingerprintHost = DescribeFingerprint(mine);
    } else {
        result.fingerprintHost = "cannot read host PE: " + peError;
    }

    char buf[256];
    std::snprintf(buf, sizeof(buf), "%u ids, game version %s, image base 0x%llx", result.idCount,
                  VersionString(result.gameVersion).c_str(),
                  static_cast<unsigned long long>(result.imageBase));
    result.detail = buf;
    return result;
}

bool LookupAlAddress(uint64_t id, uintptr_t& address) {
    if (!g_libraryReady.load()) return false;
    const uintptr_t resolved = g_library.GetAddress(id);
    if (resolved == 0) return false;
    address = resolved;
    return true;
}

}  // namespace ck2se
