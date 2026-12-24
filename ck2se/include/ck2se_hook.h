// The hook engine's public API: only PODs cross the DLL boundary.
#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ck2se {

// Every failure says why; Ok is the only success value.
enum class HookResult : std::int32_t {
    Ok = 0,
    RefusedInvalidArgument = 1,
    RefusedUnknownEncoding = 2,
    RefusedUnrelocatable = 3,
    RefusedTooShort = 4,
    RefusedTooLong = 5,
    RefusedOutOfRange = 6,
    RefusedAlreadyHooked = 7,
    RefusedNoFreeSlot = 8,
    RefusedPoolExhausted = 9,
    RefusedProtection = 10,
    RefusedUnresolvedId = 11,
    RefusedNoResolver = 12,
    NotHooked = 13,
    RefusedThreadFreeze = 14,
};

// Pass the whole struct back to hook_uninstall; a stale token is refused.
struct HookHandle {
    void* target;        // the patched address
    void* detour;        // the replacement
    void* trampoline;    // call through this to run the rest of the chain
    std::uint64_t id;    // CK2AL id, or 0 for install-by-address
    std::uint32_t token; // identity check for uninstall
    std::uint32_t reserved;
};

struct HookStats {
    std::uint32_t active_hooks;           // listeners installed and not removed
    std::uint32_t trampolines_in_use;     // patched targets (one slot each)
    std::uint64_t trampoline_bytes_in_use;
    std::uint32_t pool_chunks;            // executable chunks committed
    std::uint32_t max_active_hooks;       // fixed capacity
};

enum class HookFaultSite : std::int32_t {
    Unknown = 0,       // no instruction address in the exception record
    TargetWindow = 1,  // the hooked target's own displaced instructions
    HostModule = 2,    // the host image (the game), outside the target window
    EngineStub = 3,    // a generated stub, trampoline or relay - an engine bug
    OtherModule = 4,   // another module: the plugin DLL, the CRT, the OS
    Unmapped = 5,      // stack, heap, a freed page - no module owns it
};

// Classifies a contained fault's instruction; allocation-free and side-effect free.
HookFaultSite hook_fault_site_of(const void* instruction, const void* target) noexcept;

enum class HookFaultAccess : std::int32_t {
    Unknown = -1,
    Read = 0,
    Write = 1,
    Execute = 8,
};

constexpr std::uint32_t kHookFaultModuleNameMax = 40;

struct HookFaultDetails {
    void* target;     // the hop target that was called
    void* instruction;
    void* accessed;
    std::uint64_t moduleOffset;
    std::uint32_t token;
    std::uint32_t exceptionCode;
    HookFaultAccess access;
    HookFaultSite site;
    char module[kHookFaultModuleNameMax];
};

// Returns 0 for an unknown id; the engine turns that into RefusedUnresolvedId.
using HookAddressResolver =
    std::uintptr_t (*)(std::uint64_t id, void* context) noexcept;

HookResult hook_set_address_resolver(HookAddressResolver resolver,
                                     void* context) noexcept;

using HookFaultReporter = void (*)(void* context, const HookFaultDetails& fault,
                                   bool chain_continues) noexcept;

HookResult hook_set_fault_reporter(HookFaultReporter reporter,
                                   void* context) noexcept;

// Patches target and adds a listener; on failure the target is untouched.
HookResult hook_install(void* target, void* detour,
                        HookHandle* out_handle) noexcept;

HookResult hook_install_with_fault_context(void* target, void* detour,
                                           void* fault_context,
                                           HookHandle* out_handle) noexcept;

HookResult hook_install_by_id(std::uint64_t id, void* detour,
                              HookHandle* out_handle) noexcept;

HookResult hook_install_by_id_with_fault_context(std::uint64_t id, void* detour,
                                                 void* fault_context,
                                                 HookHandle* out_handle) noexcept;

// Removes one listener; the patch is restored only when the last listener leaves.
HookResult hook_uninstall(const HookHandle* handle) noexcept;

HookResult hook_query_stats(HookStats* out_stats) noexcept;

const char* hook_result_text(HookResult result) noexcept;

// Calls the rest of the chain - later listeners, then the original - never this detour.
template <typename Fn>
Fn hook_original(const HookHandle& handle) noexcept {
    static_assert(std::is_pointer_v<Fn>,
                  "hook_original<Fn> needs a function pointer type");
    return reinterpret_cast<Fn>(handle.trampoline);
}

static_assert(sizeof(HookResult) == 4, "HookResult must stay a 4-byte enum");
static_assert(std::is_standard_layout_v<HookResult>,
              "HookResult must be standard-layout");
static_assert(std::is_trivially_copyable_v<HookResult>,
              "HookResult must be trivially copyable");

static_assert(sizeof(HookHandle) == 0x28, "HookHandle must stay 40 bytes");
static_assert(offsetof(HookHandle, target) == 0x00, "HookHandle::target offset");
static_assert(offsetof(HookHandle, detour) == 0x08, "HookHandle::detour offset");
static_assert(offsetof(HookHandle, trampoline) == 0x10,
              "HookHandle::trampoline offset");
static_assert(offsetof(HookHandle, id) == 0x18, "HookHandle::id offset");
static_assert(offsetof(HookHandle, token) == 0x20, "HookHandle::token offset");
static_assert(std::is_standard_layout_v<HookHandle>,
              "HookHandle must be standard-layout");
static_assert(std::is_trivially_copyable_v<HookHandle>,
              "HookHandle must be trivially copyable");

static_assert(sizeof(HookStats) == 0x18, "HookStats must stay 24 bytes");
static_assert(offsetof(HookStats, active_hooks) == 0x00,
              "HookStats::active_hooks offset");
static_assert(offsetof(HookStats, trampolines_in_use) == 0x04,
              "HookStats::trampolines_in_use offset");
static_assert(offsetof(HookStats, trampoline_bytes_in_use) == 0x08,
              "HookStats::trampoline_bytes_in_use offset");
static_assert(offsetof(HookStats, pool_chunks) == 0x10,
              "HookStats::pool_chunks offset");
static_assert(std::is_standard_layout_v<HookStats>,
              "HookStats must be standard-layout");
static_assert(std::is_trivially_copyable_v<HookStats>,
              "HookStats must be trivially copyable");

static_assert(sizeof(HookFaultDetails) == 0x58,
              "HookFaultDetails must stay 88 bytes");
static_assert(offsetof(HookFaultDetails, target) == 0x00,
              "HookFaultDetails::target offset");
static_assert(offsetof(HookFaultDetails, instruction) == 0x08,
              "HookFaultDetails::instruction offset");
static_assert(offsetof(HookFaultDetails, accessed) == 0x10,
              "HookFaultDetails::accessed offset");
static_assert(offsetof(HookFaultDetails, moduleOffset) == 0x18,
              "HookFaultDetails::moduleOffset offset");
static_assert(offsetof(HookFaultDetails, token) == 0x20,
              "HookFaultDetails::token offset");
static_assert(offsetof(HookFaultDetails, exceptionCode) == 0x24,
              "HookFaultDetails::exceptionCode offset");
static_assert(offsetof(HookFaultDetails, access) == 0x28,
              "HookFaultDetails::access offset");
static_assert(offsetof(HookFaultDetails, site) == 0x2C,
              "HookFaultDetails::site offset");
static_assert(offsetof(HookFaultDetails, module) == 0x30,
              "HookFaultDetails::module offset");
static_assert(std::is_standard_layout_v<HookFaultDetails>,
              "HookFaultDetails must be standard-layout");
static_assert(std::is_trivially_copyable_v<HookFaultDetails>,
              "HookFaultDetails must be trivially copyable");

}  // namespace ck2se
