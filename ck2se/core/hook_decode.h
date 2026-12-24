#pragma once

#include <cstddef>
#include <cstdint>

namespace ck2se {
namespace hook_internal {

inline constexpr std::uint8_t kNoOffset = 0xFF;
inline constexpr std::uint8_t kMaxInstructionLength = 15;

enum class DecodeStatus : std::uint8_t {
    Ok = 0,
    UnknownEncoding = 1,
    Truncated = 2,
};

struct DecodedInstruction {
    std::uint8_t length;
    std::uint8_t rip_disp_offset;  // kNoOffset when absent
    std::uint8_t rel_offset;       // kNoOffset when absent
    std::uint8_t rel_size;         // 0, 1 or 4
    bool unrelocatable_rel8;
    bool no_fallthrough;
};

DecodeStatus decode_instruction(const std::uint8_t* code,
                                std::size_t available,
                                DecodedInstruction* out) noexcept;

}  // namespace hook_internal
}  // namespace ck2se
