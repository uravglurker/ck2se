// CClause: trigger-side clause, 0x60 bytes, vtable 0x140FF2D40; same layout as CTrigger.
#pragma once

#include "c_trigger.h"

namespace ck2se {

struct CClause : CTrigger {};

struct CTriggerIf {
    CTrigger trigger;               // +0x00  0x60 base, vtable overwritten to 0x1410B7010
    CClause clause;                 // +0x60  the embedded CClause, vtable 0x140FF2D40
    CTriggerIf* else_chain;         // +0xC0  next else/else_if clause; 0 when none
    std::uint8_t flag_0xC8;         // +0xC8  init 1; the if result when else_chain is 0
    std::uint8_t unknown_0xC9[7];   // +0xC9  UNKNOWN: tail padding; allocation is 0xD0
};

inline constexpr std::size_t kClauseSize = 0x60;
inline constexpr std::size_t kClauseVtableSlotCount = 17;
inline constexpr std::size_t kTriggerIfSize = 0xD0;

inline const CTriggerIf* trigger_if_else_chain(const CTriggerIf& clause) noexcept {
    return clause.else_chain;
}

static_assert(sizeof(CClause) == kClauseSize, "CClause must keep the 0x60-byte prefix");
static_assert(std::is_base_of_v<CTrigger, CClause>, "CClause derives from CTrigger");
static_assert(std::is_standard_layout_v<CClause>, "CClause must be standard-layout");
static_assert(std::is_trivially_copyable_v<CClause>, "CClause must be trivially copyable");

static_assert(sizeof(CTriggerIf) == kTriggerIfSize, "CTriggerIf must be 0xD0 bytes");
static_assert(offsetof(CTriggerIf, trigger) == 0x00, "CTriggerIf::trigger offset");
static_assert(offsetof(CTriggerIf, clause) == 0x60, "CTriggerIf::clause offset");
static_assert(offsetof(CTriggerIf, else_chain) == 0xC0, "CTriggerIf::else_chain offset");
static_assert(offsetof(CTriggerIf, flag_0xC8) == 0xC8, "CTriggerIf::flag_0xC8 offset");
static_assert(offsetof(CTriggerIf, unknown_0xC9) == 0xC9, "CTriggerIf::unknown_0xC9 offset");
static_assert(std::is_standard_layout_v<CTriggerIf>, "CTriggerIf must be standard-layout");
static_assert(std::is_trivially_copyable_v<CTriggerIf>, "CTriggerIf must be trivially copyable");

}  // namespace ck2se
