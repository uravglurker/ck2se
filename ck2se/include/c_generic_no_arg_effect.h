// CGenericNoArgEffect: the effect base at vtable 0x14103E330 (CEffect is its prefix).
#pragma once

#include "ck2se_abi.h"

namespace ck2se {

inline constexpr std::size_t kEffectSize = 0x60;
inline constexpr std::size_t kEffectVtableSlotCount = 15;

struct CGenericNoArgEffect {
    const void* vtable;              // +0x00  vtable pointer (0x14103E330 on 3.3.3)
    std::int32_t token_id;           // +0x08  token id, initialised to 0x18e (none); no effect readers
    std::uint8_t unknown_0x0c[4];    // +0x0c  UNKNOWN: no writer, no reader
    ClauseVector children;           // +0x10  child vector begin/end/capacity
    std::int32_t key_id;             // +0x28  script-key token id; parser writes it; 0x363f fallback
    std::uint8_t unknown_0x2c[4];    // +0x2c  UNKNOWN: padding; CGenericNoArgEffect has no flag byte here
    EngineString location_file;      // +0x30  "file:" component of the assert location (std::string mirror)
    std::int32_t line;               // +0x50  line number of the assert location; -1 unset
    std::uint8_t unknown_0x54[4];    // +0x54  UNKNOWN: padding after line
    std::int64_t registry_index;     // +0x58  index in a global tbb::concurrent_vector; -1 unset
};

using CEffect = CGenericNoArgEffect;

inline Span<void*> effect_children(const CGenericNoArgEffect& effect) noexcept {
    return clause_vector_span(effect.children);
}

inline StringView effect_location_file(const CGenericNoArgEffect& effect) noexcept {
    return engine_string_view(effect.location_file);
}

inline std::int32_t effect_key_id(const CGenericNoArgEffect& effect) noexcept {
    return effect.key_id;
}

static_assert(sizeof(CGenericNoArgEffect) == kEffectSize,
              "CGenericNoArgEffect must be 0x60 bytes");
static_assert(offsetof(CGenericNoArgEffect, vtable) == 0x00, "CGenericNoArgEffect::vtable offset");
static_assert(offsetof(CGenericNoArgEffect, token_id) == 0x08, "CGenericNoArgEffect::token_id offset");
static_assert(offsetof(CGenericNoArgEffect, unknown_0x0c) == 0x0c, "CGenericNoArgEffect::unknown_0x0c offset");
static_assert(offsetof(CGenericNoArgEffect, children) == 0x10, "CGenericNoArgEffect::children offset");
static_assert(offsetof(CGenericNoArgEffect, key_id) == 0x28, "CGenericNoArgEffect::key_id offset");
static_assert(offsetof(CGenericNoArgEffect, unknown_0x2c) == 0x2c, "CGenericNoArgEffect::unknown_0x2c offset");
static_assert(offsetof(CGenericNoArgEffect, location_file) == 0x30, "CGenericNoArgEffect::location_file offset");
static_assert(offsetof(CGenericNoArgEffect, line) == 0x50, "CGenericNoArgEffect::line offset");
static_assert(offsetof(CGenericNoArgEffect, unknown_0x54) == 0x54, "CGenericNoArgEffect::unknown_0x54 offset");
static_assert(offsetof(CGenericNoArgEffect, registry_index) == 0x58, "CGenericNoArgEffect::registry_index offset");
static_assert(std::is_standard_layout_v<CGenericNoArgEffect>,
              "CGenericNoArgEffect must be standard-layout");
static_assert(std::is_trivially_copyable_v<CGenericNoArgEffect>,
              "CGenericNoArgEffect must be trivially copyable");

static_assert(std::is_same_v<CEffect, CGenericNoArgEffect>,
              "CEffect is a prose synonym for CGenericNoArgEffect");

}  // namespace ck2se
