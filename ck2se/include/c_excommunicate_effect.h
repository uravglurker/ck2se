// CExcommunicateEffect: documented prefix 0x60, vtable 0x14104C1B0, derives from CEffect.
#pragma once

#include "c_generic_no_arg_effect.h"

namespace ck2se {

inline constexpr std::size_t kExcommunicateEffectPrefixSize = 0x60;
inline constexpr std::size_t kExcommunicateEffectVtableSlotCount = 15;

struct CExcommunicateEffect : CGenericNoArgEffect {};

static_assert(sizeof(CExcommunicateEffect) == kExcommunicateEffectPrefixSize,
              "CExcommunicateEffect documented prefix must be 0x60 bytes");
static_assert(std::is_base_of_v<CGenericNoArgEffect, CExcommunicateEffect>,
              "CExcommunicateEffect derives from CGenericNoArgEffect (CEffect)");
static_assert(std::is_standard_layout_v<CExcommunicateEffect>,
              "CExcommunicateEffect must be standard-layout");
static_assert(std::is_trivially_copyable_v<CExcommunicateEffect>,
              "CExcommunicateEffect must be trivially copyable");

}  // namespace ck2se
