// CCompoundTrigger: documented prefix 0x60, vtable 0x1410B89F0, derives from CClause.
#pragma once

#include "c_clause.h"

namespace ck2se {

inline constexpr std::size_t kCompoundTriggerPrefixSize = 0x60;
inline constexpr std::size_t kCompoundTriggerVtableSlotCount = 17;

struct CCompoundTrigger : CClause {};

static_assert(sizeof(CCompoundTrigger) == kCompoundTriggerPrefixSize,
              "CCompoundTrigger documented prefix must be 0x60 bytes");
static_assert(std::is_base_of_v<CClause, CCompoundTrigger>,
              "CCompoundTrigger derives from CClause");
static_assert(std::is_standard_layout_v<CCompoundTrigger>,
              "CCompoundTrigger must be standard-layout");
static_assert(std::is_trivially_copyable_v<CCompoundTrigger>,
              "CCompoundTrigger must be trivially copyable");

}  // namespace ck2se
