#pragma once

#include <cstdint>

namespace ck2se {

inline constexpr std::uint32_t kTitleIdMask = 0x00ffffffu;

// The width, pinned: 24 bits, not 8 and not 16, and bit 24 outside the mask.
static_assert(kTitleIdMask == 0xffffffu, "the title id mask is the 24-bit record id");
static_assert((kTitleIdMask & 0x00ff0000u) == 0x00ff0000u,
              "the mask must include bits 16..23, not just the low byte");
static_assert((kTitleIdMask & 0x01000000u) == 0u, "bit 24 stays outside the mask");

}  // namespace ck2se
