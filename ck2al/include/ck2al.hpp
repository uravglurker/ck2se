#pragma once
// CK2AL v2 resolver: header and host checks, id bands and lookup.
// v2 records: ascending uleb128 id delta, then an ascending uleb128 rva delta for function ids
// (id < 200000) or an absolute little-endian u32 rva for data ids (id >= 200000, which may descend).

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

namespace CK2AL {

inline constexpr uint32_t kFormatVersion = 2;
inline constexpr size_t kHeaderSize = 102;
inline constexpr size_t kSha256Size = 32;
inline constexpr char kMagic[6] = {'C', 'K', '2', 'A', 'L', '\0'};

inline constexpr uint64_t kFirstDataId = 200000;

inline constexpr bool IsFunctionId(uint64_t id) { return id >= 1 && id < kFirstDataId; }
inline constexpr bool IsDataId(uint64_t id) { return id >= kFirstDataId; }

enum class Status {
    NotLoaded = 0,
    Ok,
    FileOpenFailed,
    FileTooSmall,
    BadMagic,
    BadFormatVersion,
    BadPointerSize,
    BadImageBase,
    BadAddressCount,
    BadModuleBase,
    HostOpenFailed,
    HostSizeMismatch,
    HostHashMismatch,
    CorruptRecords,
};

inline const char* StatusName(Status status) {
    switch (status) {
    case Status::NotLoaded: return "NotLoaded";
    case Status::Ok: return "Ok";
    case Status::FileOpenFailed: return "FileOpenFailed";
    case Status::FileTooSmall: return "FileTooSmall";
    case Status::BadMagic: return "BadMagic";
    case Status::BadFormatVersion: return "BadFormatVersion";
    case Status::BadPointerSize: return "BadPointerSize";
    case Status::BadImageBase: return "BadImageBase";
    case Status::BadAddressCount: return "BadAddressCount";
    case Status::BadModuleBase: return "BadModuleBase";
    case Status::HostOpenFailed: return "HostOpenFailed";
    case Status::HostSizeMismatch: return "HostSizeMismatch";
    case Status::HostHashMismatch: return "HostHashMismatch";
    case Status::CorruptRecords: return "CorruptRecords";
    }
    return "Unknown";
}

struct BuildStamp {
    uint32_t host_size = 0;
    std::array<uint8_t, kSha256Size> sha256{};
    // Six PE fields, in file order: machine, link timestamp, size of image, checksum, entry RVA, section count.
    std::array<uint32_t, 6> pe{};
};

namespace detail {

inline uint32_t ReadU32(const uint8_t* p) {
    uint32_t value = 0;
    std::memcpy(&value, p, sizeof(value));
    return value;
}

inline uint64_t ReadU64(const uint8_t* p) {
    uint64_t value = 0;
    std::memcpy(&value, p, sizeof(value));
    return value;
}

class Sha256 {
public:
    void Update(const uint8_t* data, size_t length) {
        total_ += static_cast<uint64_t>(length);
        while (length > 0) {
            const size_t take = (length < (64 - buffer_length_)) ? length : (64 - buffer_length_);
            std::memcpy(buffer_.data() + buffer_length_, data, take);
            buffer_length_ += take;
            data += take;
            length -= take;
            if (buffer_length_ == 64) {
                Block(buffer_.data());
                buffer_length_ = 0;
            }
        }
    }

    void Final(uint8_t out[kSha256Size]) {
        const uint64_t bit_length = total_ * 8;
        const uint8_t one = 0x80;
        const uint8_t zero = 0x00;
        Update(&one, 1);
        while (buffer_length_ != 56) Update(&zero, 1);
        uint8_t length_bytes[8];
        for (int i = 0; i < 8; i++) length_bytes[7 - i] = static_cast<uint8_t>(bit_length >> (8 * i));
        Update(length_bytes, 8);
        for (int i = 0; i < 8; i++) {
            out[i * 4 + 0] = static_cast<uint8_t>(state_[i] >> 24);
            out[i * 4 + 1] = static_cast<uint8_t>(state_[i] >> 16);
            out[i * 4 + 2] = static_cast<uint8_t>(state_[i] >> 8);
            out[i * 4 + 3] = static_cast<uint8_t>(state_[i]);
        }
    }

private:
    static uint32_t Rotr(uint32_t value, int bits) {
        return (value >> bits) | (value << (32 - bits));
    }

    void Block(const uint8_t* p) {
        static constexpr uint32_t kRound[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
            0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
            0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
            0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
            0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
            0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
            0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
            0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
            0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
        };

        uint32_t w[64];
        for (int i = 0; i < 16; i++) {
            w[i] = (static_cast<uint32_t>(p[i * 4 + 0]) << 24) |
                   (static_cast<uint32_t>(p[i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(p[i * 4 + 2]) << 8) |
                   static_cast<uint32_t>(p[i * 4 + 3]);
        }
        for (int i = 16; i < 64; i++) {
            const uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = state_[0];
        uint32_t b = state_[1];
        uint32_t c = state_[2];
        uint32_t d = state_[3];
        uint32_t e = state_[4];
        uint32_t f = state_[5];
        uint32_t g = state_[6];
        uint32_t h = state_[7];
        for (int i = 0; i < 64; i++) {
            const uint32_t s1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
            const uint32_t ch = (e & f) ^ (~e & g);
            const uint32_t t1 = h + s1 + ch + kRound[i] + w[i];
            const uint32_t s0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = s0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        state_[0] += a;
        state_[1] += b;
        state_[2] += c;
        state_[3] += d;
        state_[4] += e;
        state_[5] += f;
        state_[6] += g;
        state_[7] += h;
    }

    std::array<uint32_t, 8> state_ = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                      0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    std::array<uint8_t, 64> buffer_{};
    size_t buffer_length_ = 0;
    uint64_t total_ = 0;
};

inline bool ReadWholeFile(const char* path, std::vector<uint8_t>& out, std::string& error) {
    out.clear();
    if (path == nullptr || path[0] == '\0') {
        error = "empty host path";
        return false;
    }
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        error = "cannot open host executable";
        return false;
    }
    const std::streamoff size = file.tellg();
    if (size < 0) {
        error = "cannot size host executable";
        return false;
    }
    out.resize(static_cast<size_t>(size));
    file.seekg(0, std::ios::beg);
    if (size > 0 && !file.read(reinterpret_cast<char*>(out.data()), size)) {
        error = "cannot read host executable";
        out.clear();
        return false;
    }
    return true;
}

inline bool ReadUleb128(const uint8_t* data, size_t size, size_t& offset, uint64_t& out) {
    uint64_t value = 0;
    int shift = 0;
    while (offset < size) {
        const uint8_t byte = data[offset++];
        if (shift > 63) return false;
        value |= static_cast<uint64_t>(byte & 0x7fu) << shift;
        if ((byte & 0x80u) == 0) {
            out = value;
            return true;
        }
        shift += 7;
    }
    return false;
}

} // namespace detail

class Library {
public:
    bool LoadFromFile(const char* al_path, uintptr_t module_base, const char* host_path) {
        Reset();
        std::vector<uint8_t> bytes;
        std::string read_error;
        if (al_path == nullptr || al_path[0] == '\0') {
            Fail(Status::FileOpenFailed, "empty address library path");
            return false;
        }
        std::ifstream file(al_path, std::ios::binary | std::ios::ate);
        if (!file) {
            Fail(Status::FileOpenFailed, "cannot open address library");
            return false;
        }
        const std::streamoff size = file.tellg();
        if (size < 0 || static_cast<uint64_t>(size) < kHeaderSize) {
            Fail(Status::FileTooSmall, "address library is shorter than the 102-byte header");
            return false;
        }
        bytes.resize(static_cast<size_t>(size));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), size)) {
            Fail(Status::FileOpenFailed, "cannot read address library");
            return false;
        }
        return LoadFromBytes(bytes.data(), bytes.size(), module_base, host_path);
    }

    bool LoadFromMemory(const void* data, size_t size, uintptr_t module_base, const char* host_path) {
        Reset();
        return LoadFromBytes(static_cast<const uint8_t*>(data), size, module_base, host_path);
    }

    uintptr_t GetAddress(uint64_t id) const {
        uint32_t rva = 0;
        return TryGetRva(id, rva) ? module_base_ + static_cast<uintptr_t>(rva) : 0;
    }

    bool TryGetRva(uint64_t id, uint32_t& rva) const {
        rva = 0;
        if (status_ != Status::Ok) return false;
        size_t lo = 0;
        size_t hi = ids_.size();
        while (lo < hi) {
            const size_t mid = lo + (hi - lo) / 2;
            if (ids_[mid] < id) lo = mid + 1;
            else hi = mid;
        }
        if (lo >= ids_.size() || ids_[lo] != id) return false;
        rva = rvas_[lo];
        return true;
    }

    bool IsReady() const { return status_ == Status::Ok; }
    Status status() const { return status_; }
    const char* error() const { return error_.c_str(); }

    uint32_t count() const { return static_cast<uint32_t>(ids_.size()); }
    uint64_t image_base() const { return image_base_; }
    uintptr_t module_base() const { return module_base_; }
    const BuildStamp& build() const { return build_; }
    const std::array<uint32_t, 4>& game_version() const { return game_version_; }
    const std::array<uint32_t, 6>& pe_fingerprint() const { return build_.pe; }

private:
    void Reset() {
        ids_.clear();
        rvas_.clear();
        module_base_ = 0;
        image_base_ = 0;
        build_ = BuildStamp{};
        game_version_ = {0, 0, 0, 0};
        error_.clear();
        status_ = Status::NotLoaded;
    }

    bool Fail(Status status, const char* message) {
        status_ = status;
        error_ = message;
        return false;
    }

    bool LoadFromBytes(const uint8_t* data, size_t size, uintptr_t module_base, const char* host_path) {
        if (data == nullptr || size < kHeaderSize) {
            return Fail(Status::FileTooSmall, "address library is shorter than the 102-byte header");
        }
        if (module_base == 0) {
            return Fail(Status::BadModuleBase, "runtime module base is null");
        }
        if (std::memcmp(data, kMagic, sizeof(kMagic)) != 0) {
            return Fail(Status::BadMagic, "magic is not CK2AL");
        }
        const uint32_t format_version = detail::ReadU32(data + 6);
        if (format_version != kFormatVersion) {
            return Fail(Status::BadFormatVersion, "unsupported CK2AL format version");
        }
        for (int i = 0; i < 4; i++) game_version_[i] = detail::ReadU32(data + 10 + i * 4);
        const uint32_t pointer_size = detail::ReadU32(data + 26);
        if (pointer_size != sizeof(void*)) {
            return Fail(Status::BadPointerSize, "pointer size in library does not match this build");
        }
        image_base_ = detail::ReadU64(data + 30);
        if (image_base_ == 0) {
            return Fail(Status::BadImageBase, "image base in library is zero");
        }
        const uint32_t count = detail::ReadU32(data + 38);
        if (count == 0) {
            return Fail(Status::BadAddressCount, "library declares zero addresses");
        }
        build_.host_size = detail::ReadU32(data + 74);
        std::memcpy(build_.sha256.data(), data + 42, kSha256Size);
        for (int i = 0; i < 6; i++) build_.pe[i] = detail::ReadU32(data + 78 + i * 4);

        std::vector<uint8_t> host;
        std::string read_error;
        if (!detail::ReadWholeFile(host_path, host, read_error)) {
            error_ = read_error;
            status_ = Status::HostOpenFailed;
            return false;
        }
        if (host.size() != build_.host_size) {
            return Fail(Status::HostSizeMismatch, "host executable size does not match the library stamp");
        }
        detail::Sha256 hash;
        hash.Update(host.data(), host.size());
        std::array<uint8_t, kSha256Size> actual{};
        hash.Final(actual.data());
        if (std::memcmp(actual.data(), build_.sha256.data(), kSha256Size) != 0) {
            return Fail(Status::HostHashMismatch, "host executable sha256 does not match the library stamp");
        }

        std::vector<uint64_t> ids;
        std::vector<uint32_t> rvas;
        ids.reserve(count);
        rvas.reserve(count);
        size_t offset = kHeaderSize;
        uint64_t id = 0;
        uint64_t function_rva = 0;
        for (uint32_t i = 0; i < count; i++) {
            uint64_t id_delta = 0;
            if (!detail::ReadUleb128(data, size, offset, id_delta)) {
                return Fail(Status::CorruptRecords, "record stream is truncated");
            }
            if (id_delta == 0) {
                return Fail(Status::CorruptRecords, "id delta is zero; ids must strictly ascend");
            }
            if (id_delta > 0xffffffffull) {
                return Fail(Status::CorruptRecords, "id delta exceeds uint32");
            }
            id += id_delta;
            if (id > 0xffffffffull) return Fail(Status::CorruptRecords, "id exceeds uint32");

            uint32_t rva = 0;
            if (id < kFirstDataId) {
                uint64_t rva_delta = 0;
                if (!detail::ReadUleb128(data, size, offset, rva_delta)) {
                    return Fail(Status::CorruptRecords, "function rva delta is truncated");
                }
                if (rva_delta > 0xffffffffull) {
                    return Fail(Status::CorruptRecords, "rva delta exceeds uint32");
                }
                function_rva += rva_delta;
                if (function_rva > 0xffffffffull) return Fail(Status::CorruptRecords, "rva exceeds uint32");
                rva = static_cast<uint32_t>(function_rva);
            } else {
                if (offset + sizeof(uint32_t) > size) {
                    return Fail(Status::CorruptRecords, "data rva is truncated");
                }
                rva = detail::ReadU32(data + offset);
                offset += sizeof(uint32_t);
            }
            ids.push_back(id);
            rvas.push_back(rva);
        }
        if (offset != size) {
            return Fail(Status::CorruptRecords, "trailing bytes after the declared record count");
        }

        ids_.swap(ids);
        rvas_.swap(rvas);
        module_base_ = module_base;
        status_ = Status::Ok;
        return true;
    }

    std::vector<uint64_t> ids_;
    std::vector<uint32_t> rvas_;
    uintptr_t module_base_ = 0;
    uint64_t image_base_ = 0;
    BuildStamp build_{};
    std::array<uint32_t, 4> game_version_{0, 0, 0, 0};
    Status status_ = Status::NotLoaded;
    std::string error_;
};

inline Library& Global() {
    static Library library;
    return library;
}

inline bool Initialise(const char* al_path, uintptr_t module_base, const char* host_path) {
    return Global().LoadFromFile(al_path, module_base, host_path);
}

inline uintptr_t GetAddress(uint64_t id) {
    return Global().GetAddress(id);
}

// ID(n).address() reads Global(): load it once before any thread uses it.
struct ID {
    uint64_t value;
    constexpr explicit ID(uint64_t id) : value(id) {}
    uintptr_t address() const { return Global().GetAddress(value); }
    bool TryGetRva(uint32_t& rva) const { return Global().TryGetRva(value, rva); }
};

} // namespace CK2AL
