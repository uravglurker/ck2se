// CTrigger: trigger-clause base, 0x60 bytes, proved by the ctor FUN_140AB6390's last store.
#pragma once

#include "ck2se_abi.h"

namespace ck2se {

inline constexpr std::size_t kTriggerSize = 0x60;
inline constexpr std::size_t kTriggerVtableSlotCount = 17;

struct CTrigger {
    const void* vtable;             // +0x00  vtable pointer (0x141061828 on 3.3.3)
    std::int32_t token_id;          // +0x08  token id, initialised to 0x18e (none)
    std::uint8_t unknown_0x0c[4];   // +0x0c  UNKNOWN: no writer, no reader
    ClauseVector children;          // +0x10  child vector begin/end/capacity
    std::int32_t key_id;            // +0x28  id/arg slot; -1 sentinel; real key id in the factory default
    std::uint8_t flag_0x2c;         // +0x2c  1-byte flag, zeroed by the ctor, no reader
    std::uint8_t unknown_0x2d[3];   // +0x2d  UNKNOWN: alignment padding after the flag
    EngineString key_name;          // +0x30  clause key name (std::string mirror)
    std::int32_t field_0x50;        // +0x50  int from the token record's +0xc; meaning not established
    std::uint8_t unknown_0x54[4];   // +0x54  UNKNOWN: padding after field_0x50
    std::int64_t field_0x58;        // +0x58  8-byte handle, -1 sentinel; meaning not established
};

inline Span<void*> clause_children(const CTrigger& clause) noexcept {
    return clause_vector_span(clause.children);
}

inline StringView clause_key_name(const CTrigger& clause) noexcept {
    return engine_string_view(clause.key_name);
}

inline std::int32_t clause_key_id(const CTrigger& clause) noexcept {
    return clause.key_id;
}

static_assert(sizeof(CTrigger) == kTriggerSize, "CTrigger must be 0x60 bytes");
static_assert(offsetof(CTrigger, vtable) == 0x00, "CTrigger::vtable offset");
static_assert(offsetof(CTrigger, token_id) == 0x08, "CTrigger::token_id offset");
static_assert(offsetof(CTrigger, unknown_0x0c) == 0x0c, "CTrigger::unknown_0x0c offset");
static_assert(offsetof(CTrigger, children) == 0x10, "CTrigger::children offset");
static_assert(offsetof(CTrigger, key_id) == 0x28, "CTrigger::key_id offset");
static_assert(offsetof(CTrigger, flag_0x2c) == 0x2c, "CTrigger::flag_0x2c offset");
static_assert(offsetof(CTrigger, unknown_0x2d) == 0x2d, "CTrigger::unknown_0x2d offset");
static_assert(offsetof(CTrigger, key_name) == 0x30, "CTrigger::key_name offset");
static_assert(offsetof(CTrigger, field_0x50) == 0x50, "CTrigger::field_0x50 offset");
static_assert(offsetof(CTrigger, unknown_0x54) == 0x54, "CTrigger::unknown_0x54 offset");
static_assert(offsetof(CTrigger, field_0x58) == 0x58, "CTrigger::field_0x58 offset");
static_assert(std::is_standard_layout_v<CTrigger>, "CTrigger must be standard-layout");
static_assert(std::is_trivially_copyable_v<CTrigger>, "CTrigger must be trivially copyable");

}  // namespace ck2se
