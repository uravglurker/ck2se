#pragma once

#include <cstdint>
#include <string>

namespace ck2se {

enum class AlStatus {
    NotFound,  // no file anywhere - log-only mode, core stays enabled
    Invalid,   // file present but CK2AL refused it - core disables
    Loaded,    // CK2AL accepted it for this host
};

struct AlResult {
    AlStatus status = AlStatus::NotFound;
    std::wstring path;  // the file examined, if any
    uint32_t idCount = 0;
    uint32_t gameVersion[4] = {0, 0, 0, 0};
    uint64_t imageBase = 0;

    std::string expectedSha256Hex;
    uint64_t expectedSize = 0;

    bool fingerprintChecked = false;
    bool fingerprintMatch = false;
    std::string fingerprintLibrary;
    std::string fingerprintHost;

    std::string detail;  // human-readable reason or summary
};

AlResult ProbeAddressLibrary(const std::wstring& hostPath, const std::wstring& dllPath,
                             uintptr_t moduleBase);

bool LookupAlAddress(uint64_t id, uintptr_t& address);

}  // namespace ck2se
