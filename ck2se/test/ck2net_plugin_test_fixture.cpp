// The harness core: the check, the manifest, the gated image and the token helpers.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const char* what) {
    ++g_checks;
    if (condition) {
        std::printf("  ok    %s\n", what);
    } else {
        ++g_failures;
        std::printf("  FAIL  %s\n", what);
    }
}



std::vector<ManifestRow> g_manifest;
std::unordered_map<std::uint64_t, std::uintptr_t> g_idToAddress;
std::unordered_map<std::uintptr_t, std::uint64_t> g_addressToId;
std::unordered_map<std::string, std::uintptr_t> g_nameToAddress;

bool LoadManifest(const wchar_t* path) {
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"rb") != 0 || file == nullptr) return false;

    char line[1024];
    bool header = true;
    while (std::fgets(line, sizeof(line), file) != nullptr) {
        if (header) {
            header = false;
            continue;
        }
        char* cursor = line;
        char* comma = std::strchr(cursor, ',');
        if (comma == nullptr) continue;
        *comma = '\0';
        const std::uint64_t id = std::strtoull(cursor, nullptr, 10);
        cursor = comma + 1;

        comma = std::strchr(cursor, ',');
        if (comma == nullptr) continue;
        *comma = '\0';
        const std::uintptr_t address = static_cast<std::uintptr_t>(std::strtoull(cursor, nullptr, 0));
        cursor = comma + 1;

        comma = std::strchr(cursor, ',');  // rva
        if (comma == nullptr) continue;
        cursor = comma + 1;

        comma = std::strchr(cursor, ',');  // end of best_name
        if (comma != nullptr) *comma = '\0';
        std::string name(cursor);
        while (!name.empty() && (name.back() == '\r' || name.back() == '\n')) name.pop_back();

        if (id == 0 || address == 0) continue;
        g_manifest.push_back(ManifestRow{id, address, name});
        g_idToAddress[id] = address;
        g_addressToId[address] = id;
        g_nameToAddress.emplace(name, address);
    }
    std::fclose(file);
    return !g_manifest.empty();
}

std::uintptr_t ManifestAddress(std::uint64_t id) {
    const auto found = g_idToAddress.find(id);
    return found == g_idToAddress.end() ? 0 : found->second;
}

std::uintptr_t ManifestAddressNamed(const char* name) {
    if (name == nullptr) return 0;
    const auto found = g_nameToAddress.find(name);
    return found == g_nameToAddress.end() ? 0 : found->second;
}

// The image is read-only and gated (size, sha256, PE image base) before any byte is copied; a mismatch fails, never skips.

std::vector<std::uint8_t> g_gameImage;
const wchar_t* g_gameExePath = nullptr;
bool g_skipImage = false;
std::string g_imageGateFailure;

bool LoadGameImage(const wchar_t* path, std::string& reason) {
    reason.clear();
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        reason = "cannot open the image";
        return false;
    }
    const std::streamoff size = file.tellg();
    if (size != static_cast<std::streamoff>(kExpectedHostSize)) {
        reason = "size " + std::to_string(static_cast<long long>(size)) + " != " +
                 std::to_string(kExpectedHostSize);
        return false;
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), size).good()) {
        reason = "short read";
        return false;
    }
    if (bytes.size() < 0x40 || bytes[0] != 'M' || bytes[1] != 'Z') {
        reason = "not a PE image";
        return false;
    }
    const std::uint32_t pe = *reinterpret_cast<const std::uint32_t*>(bytes.data() + 0x3c);
    if (static_cast<std::size_t>(pe) + 24 + 24 + 8 > bytes.size()) {
        reason = "PE header truncated";
        return false;
    }
    const std::uint64_t imageBase =
        *reinterpret_cast<const std::uint64_t*>(bytes.data() + pe + 24 + 24);
    if (imageBase != kExpectedImageBase) {
        char text[64];
        std::snprintf(text, sizeof(text), "image base 0x%llX != 0x140000000",
                      static_cast<unsigned long long>(imageBase));
        reason = text;
        return false;
    }
    CK2AL::detail::Sha256 hash;
    hash.Update(bytes.data(), bytes.size());
    std::array<std::uint8_t, CK2AL::kSha256Size> digest{};
    hash.Final(digest.data());
    char hex[CK2AL::kSha256Size * 2 + 1] = {};
    for (std::size_t i = 0; i < CK2AL::kSha256Size; ++i) {
        std::snprintf(hex + i * 2, 3, "%02x", digest[i]);
    }
    if (std::strcmp(hex, kExpectedHostSha) != 0) {
        reason = std::string("sha256 ") + hex + " != " + kExpectedHostSha;
        return false;
    }
    g_gameImage = std::move(bytes);
    return true;
}

bool ImageBytes(std::uintptr_t va, void* out, std::size_t size) {
    if (g_gameImage.size() < 0x40) return false;
    const std::uint8_t* bytes = g_gameImage.data();
    if (bytes[0] != 'M' || bytes[1] != 'Z') return false;
    const std::uint32_t pe = *reinterpret_cast<const std::uint32_t*>(bytes + 0x3c);
    if (static_cast<std::size_t>(pe) + 24 > g_gameImage.size()) return false;
    const std::uint16_t sections = *reinterpret_cast<const std::uint16_t*>(bytes + pe + 6);
    const std::uint16_t optionalSize = *reinterpret_cast<const std::uint16_t*>(bytes + pe + 20);
    const std::uint64_t imageBase =
        *reinterpret_cast<const std::uint64_t*>(bytes + pe + 24 + 24);
    if (imageBase != kExpectedImageBase) return false;
    const std::uintptr_t rva = va - static_cast<std::uintptr_t>(imageBase);
    const std::size_t table = pe + 24 + optionalSize;
    for (std::uint16_t i = 0; i < sections; ++i) {
        const std::size_t entry = table + i * 40;
        if (entry + 40 > g_gameImage.size()) return false;
        const std::uint32_t virtualSize =
            *reinterpret_cast<const std::uint32_t*>(bytes + entry + 8);
        const std::uint32_t virtualAddress =
            *reinterpret_cast<const std::uint32_t*>(bytes + entry + 12);
        const std::uint32_t rawSize = *reinterpret_cast<const std::uint32_t*>(bytes + entry + 16);
        const std::uint32_t rawPointer =
            *reinterpret_cast<const std::uint32_t*>(bytes + entry + 20);
        const std::uint32_t span = virtualSize > rawSize ? virtualSize : rawSize;
        if (rva >= virtualAddress && rva < virtualAddress + span) {
            const std::size_t offset = rawPointer + (rva - virtualAddress);
            if (offset + size > g_gameImage.size()) return false;
            std::memcpy(out, bytes + offset, size);
            return true;
        }
    }
    return false;
}

void* g_realMtthCode = nullptr;

void* RealMtthCodePage() {
    if (g_realMtthCode == nullptr) {
        g_realMtthCode = VirtualAlloc(nullptr, kRealMtthCodeSize, MEM_COMMIT | MEM_RESERVE,
                                      PAGE_EXECUTE_READWRITE);
    }
    return g_realMtthCode;
}

void* CopyImageFunction(std::uintptr_t address, std::size_t size, std::size_t slot,
                        std::string& reason) {
    reason.clear();
    if (slot > kRealMtthCodeSize || size > kRealMtthCodeSize - slot) {
        char text[96];
        std::snprintf(text, sizeof(text),
                      "copy of %zu bytes at slot 0x%zX does not fit the 0x%zX page", size, slot,
                      kRealMtthCodeSize);
        reason = text;
        return nullptr;
    }
    if (address == 0 || g_gameImage.empty()) {
        reason = "no image bytes";
        return nullptr;
    }
    void* page = RealMtthCodePage();
    if (page == nullptr) {
        reason = "the RWX page could not be allocated";
        return nullptr;
    }
    auto* destination = static_cast<std::uint8_t*>(page) + slot;
    if (!ImageBytes(address, destination, size)) {
        reason = "the image bytes could not be mapped";
        return nullptr;
    }
    FlushInstructionCache(GetCurrentProcess(), destination, size);
    return destination;
}

std::uint64_t Fnv1a(const void* data, std::size_t size) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint64_t hash = 1469598103934665603ull;
    for (std::size_t index = 0; index < size; ++index) {
        hash ^= bytes[index];
        hash *= 1099511628211ull;
    }
    return hash;
}


void SetToken(FakeContext& context, std::int32_t kind, const char* text) {
    std::memset(context.bytes, 0, sizeof(context.bytes));
    std::memcpy(context.bytes + 0x30, &kind, sizeof(kind));
    char* destination = reinterpret_cast<char*>(context.bytes + 0x34);
    const std::size_t length = std::strlen(text);
    const std::size_t copy = length < 0x1FF ? length : 0x1FF;
    std::memcpy(destination, text, copy);
    destination[copy] = '\0';
}


void SetEffectToken(FakeEffectContext& context, std::int32_t keyKind, const char* key,
                    std::int32_t valueKind, const char* value) {
    std::memset(context.bytes, 0, sizeof(context.bytes));
    std::memcpy(context.bytes + ck2net::kTokenOffset, &keyKind, sizeof(keyKind));
    std::snprintf(reinterpret_cast<char*>(context.bytes + ck2net::kTokenTextOffset),
                  ck2net::kTokenTextMax, "%s", key);
    std::memcpy(context.bytes + ck2net::kValueTokenOffset, &valueKind, sizeof(valueKind));
    std::snprintf(reinterpret_cast<char*>(context.bytes + ck2net::kValueTokenOffset + 4),
                  ck2net::kTokenTextMax, "%s", value);
}




void SetRecord(unsigned char* record, std::int32_t kind, const char* text) {
    std::memcpy(record, &kind, sizeof(kind));
    std::snprintf(reinterpret_cast<char*>(record) + 4, ck2net::kTokenTextMax, "%s", text);
}

void SetStatement(FakeStatement& statement, const char* key, std::int32_t operatorKind,
                  std::int32_t valueKind, const char* value) {
    std::memset(statement.bytes, 0, sizeof(statement.bytes));
    SetRecord(statement.bytes + ck2net::kTokenOffset, ck2net::kUnknownWordKind, key);
    SetRecord(statement.bytes + kOperatorOffset, operatorKind, "=");
    SetRecord(statement.bytes + ck2net::kValueTokenOffset, valueKind, value);
}

}  // namespace ck2net_test
