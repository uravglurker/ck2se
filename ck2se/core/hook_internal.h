// The hook engine's shared seam: the record types, the pool/stub/guard state and the helpers
// the three translation units call across. hook.cpp keeps the install sequence and the public
// API; hook_pool.cpp owns the chunk pool, the stub pages, the protection and the thread freeze;
// hook_guard.cpp owns the dispatch guard, the fault classification and the stub splicing.
#pragma once

#include "ck2se_hook.h"

#include "hook_decode.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <tlhelp32.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ck2se {
namespace hook_detail {

using hook_internal::DecodeStatus;
using hook_internal::DecodedInstruction;
using hook_internal::kNoOffset;

constexpr std::uint32_t kMinDisplace = 5;
constexpr std::uint32_t kMaxDisplace = 24;
constexpr std::uint32_t kMaxPieces = 12;

constexpr std::uint32_t kMaxHooks = 256;   // listener handles
constexpr std::uint32_t kMaxTargets = 64;  // patched addresses
constexpr std::uint32_t kMaxListenersPerTarget = 32;
constexpr std::uint32_t kMaxGuardDepth = 512;

constexpr std::uint32_t kSlotSize = 256;
constexpr std::uint32_t kSlotsPerChunk = 256;  // 64 KiB, one allocation granule
constexpr std::uint32_t kChunkSize = kSlotSize * kSlotsPerChunk;
constexpr std::uint32_t kMaxChunks = 16;
constexpr std::uint32_t kBitmapWords = kSlotsPerChunk / 64;

constexpr std::uint32_t kRelayOffset = 0;
constexpr std::uint32_t kRelayDisabledOffset = 64;
constexpr std::uint32_t kRelayHeadOffset = 128;
constexpr std::uint32_t kRelayTargetOffset = 136;
constexpr std::uint32_t kRelayGateOffset = 144;
constexpr std::uint32_t kTrampolineOffset = 160;

constexpr std::uint32_t kTrampolineStubSize = 32;
constexpr std::uint32_t kTrampolineSlotOffset = 16;
constexpr std::uint32_t kLinkStubSize = 0x500;
constexpr std::uint32_t kLinkStubDataOffset = 0x400;
constexpr std::uint32_t kLinkDataNext = 0;     // void*
constexpr std::uint32_t kLinkDataRecover = 8;  // void*
constexpr std::uint32_t kLinkDataTarget = 16;  // void*
constexpr std::uint32_t kLinkDataToken = 24;   // uint32_t (8-byte aligned slot)
constexpr std::uint32_t kLinkDataFaultContext = 32;  // void* - the listener's own
constexpr std::uint32_t kGateWriter = 0x80000000u;
constexpr std::uint64_t kGateMarker = 0x9E3779B97F4A7C15ull;

constexpr std::uint32_t kStubKindTrampoline = 1;
constexpr std::uint32_t kStubKindLink = 2;
constexpr std::uint32_t kStubKindTail = 3;   // last listener's disarm-then-original stub
constexpr std::uint32_t kStubGranule = 16;
constexpr std::uint32_t kStubPageSize = 4096;
constexpr std::uint32_t kStubUnits = kStubPageSize / kStubGranule;
constexpr std::uint32_t kMaxStubPages = 512;

constexpr std::uint64_t kReach = 0x7FFF0000ull;

constexpr std::uint32_t kMaxSuspendedThreads = 512;

struct Piece {
    std::uint32_t offset;
    DecodedInstruction decoded;
};

struct PoolChunk {
    std::uint8_t* base;
    std::uint64_t used[kBitmapWords];
// A free slot is reusable only for the same target: the trampoline is byte-identical then.
    const void* last_target[kSlotsPerChunk];
    bool alive;
};

struct StubPage {
    std::uint8_t* base;
    std::uint64_t used[kStubUnits / 64];
    std::uint32_t kind;  // kStubKindTrampoline or kStubKindLink
    bool alive;
};

struct ListenerRecord {
    void* detour;
    std::uint8_t* trampoline_stub;  // the value handed to the plugin as `trampoline`
    std::uint8_t* link_stub;        // this listener's guarded hop (calls its detour)
    std::uint64_t id;
    std::uint32_t token;
    void* fault_context;
    std::uint32_t target;           // index into g_targets
    bool active;
};

struct TargetRecord {
    void* target;
    std::uint8_t* relay;
    std::uint8_t* trampoline;  // the real trampoline (displaced instructions + jmp back)
    std::uint8_t* tail_stub;
    std::uint32_t chunk;
    std::uint32_t slot;
    std::uint8_t saved_length;
    std::uint8_t saved[kMaxDisplace];
    std::uint32_t count;
    std::uint32_t listeners[kMaxListenersPerTarget];
    bool active;
};

// Filled by the link stub before a guarded call; the VEH rewrites the faulting context from it.
struct alignas(16) DispatchGuard {
    std::uintptr_t saved_rcx;
    std::uintptr_t saved_rdx;
    std::uintptr_t saved_r8;
    std::uintptr_t saved_r9;
    std::uintptr_t saved_rax;  // AL carries the vector-argument count
    std::uint8_t saved_xmm0[16];
    std::uint8_t saved_xmm1[16];
    std::uint8_t saved_xmm2[16];
    std::uint8_t saved_xmm3[16];
    std::uintptr_t saved_ret;
    std::uintptr_t saved_rbx;
    std::uintptr_t saved_rsi;
    std::uintptr_t saved_rdi;
    std::uintptr_t saved_rbp;
    std::uintptr_t saved_r12;
    std::uintptr_t saved_r13;
    std::uintptr_t saved_r14;
    std::uintptr_t saved_r15;
    std::uint8_t saved_xmm6[16];
    std::uint8_t saved_xmm7[16];
    std::uint8_t saved_xmm8[16];
    std::uint8_t saved_xmm9[16];
    std::uint8_t saved_xmm10[16];
    std::uint8_t saved_xmm11[16];
    std::uint8_t saved_xmm12[16];
    std::uint8_t saved_xmm13[16];
    std::uint8_t saved_xmm14[16];
    std::uint8_t saved_xmm15[16];
    std::uintptr_t result_rax;
    std::uint8_t result_xmm0[16];
    void* recover_rip;
    std::uintptr_t recover_rsp;
    void* recover_call;
    void* target;
    void* fault_context;
    std::uint32_t token;
    std::uint32_t armed;  // 0 off, 1 contain and resume, 2 watching (do not contain)
    std::uint32_t depth;
// Set when a deeper hop ran unguarded; the VEH must not contain a fault under this guard.
    std::uint32_t unguarded_below;
// Non-null on the hop that entered through the relay: its release opens the call gate.
    void* call_gate;
    std::uint64_t reserved;
};

static_assert(sizeof(DispatchGuard) % 16 == 0,
              "DispatchGuard must keep its 16-byte size");

// The guard's contract: a fault inside a listener is contained and the chain resumes after it.

struct SuspendedSet {
    HANDLE handles[kMaxSuspendedThreads];
    std::uint32_t count;
    bool overflow;
};

struct PageProtection {
    void* page[2];
    DWORD old_protect[2];
    std::uint32_t count;
};

inline SRWLOCK g_lock = SRWLOCK_INIT;
inline PoolChunk g_chunks[kMaxChunks];
inline StubPage g_stub_pages[kMaxStubPages];
inline const void* g_stub_owner[kMaxStubPages][kStubUnits];
inline TargetRecord g_targets[kMaxTargets];
inline ListenerRecord g_listeners[kMaxHooks];
inline std::uint32_t g_chunk_count = 0;
inline std::uint32_t g_stub_page_count = 0;
inline std::uint32_t g_slots_in_use = 0;
inline std::uint32_t g_active_hooks = 0;
inline std::uint32_t g_next_token = 1;
inline HookAddressResolver g_resolver = nullptr;
inline void* g_resolver_context = nullptr;
inline HookFaultReporter g_fault_reporter = nullptr;
inline void* g_fault_context = nullptr;
inline bool g_vectored_handler_installed = false;

inline thread_local DispatchGuard g_guards[kMaxGuardDepth];
inline thread_local std::uint32_t g_guard_depth = 0;

inline volatile LONG g_depth_overflow_reported = 0;

struct FaultSite {
    HMODULE module;
    std::uint64_t module_offset;
    HookFaultSite site;
};

bool fits_rel32(std::int64_t value) noexcept;
std::int32_t load_i32(const std::uint8_t* address) noexcept;
void store_i32(std::uint8_t* address, std::int32_t value) noexcept;
std::uint64_t distance(std::uint64_t a, std::uint64_t b) noexcept;
bool within_reach(const void* target, const void* trampoline) noexcept;
std::uint8_t* chunk_slot_address(std::uint32_t chunk, std::uint32_t slot);
bool pool_slot_used(std::uint32_t chunk, std::uint32_t slot) noexcept;
void pool_mark_used(std::uint32_t chunk, std::uint32_t slot) noexcept;
void pool_mark_free(std::uint32_t chunk, std::uint32_t slot) noexcept;
std::uint8_t* allocate_chunk_near(const void* target);
bool pool_acquire(const void* target, std::uint32_t* out_chunk,
                  std::uint32_t* out_slot);
void pool_release(std::uint32_t chunk, std::uint32_t slot);
void pool_retire(std::uint32_t chunk, std::uint32_t slot);
std::uint32_t stub_slot_count(std::uint32_t kind) noexcept;
std::uint32_t stub_slot_size(std::uint32_t kind) noexcept;
bool stub_slot_used(std::uint32_t page, std::uint32_t slot) noexcept;
void stub_slot_mark(std::uint32_t page, std::uint32_t slot, bool used) noexcept;
std::uint8_t* stub_alloc(std::uint32_t kind, const void* owner);
void stub_free(std::uint8_t* address, std::uint32_t kind);
bool freeze_other_threads(SuspendedSet* set);
void thaw_threads(SuspendedSet* set);
bool make_writable(void* address, std::size_t size, PageProtection* saved);
void restore_protection(const PageProtection* saved);
__declspec(noinline) DispatchGuard* acquire_guard(void* gate,
                                                  std::uint64_t marker) noexcept;
__declspec(noinline) void release_guard(DispatchGuard* guard) noexcept;
__declspec(noinline) void disarm_guard() noexcept;
// Disarms the current thread's top guard and returns its previous armed state (0 when no
// guard is active). A visitor that contains its own callbacks pairs this with restore_guard
// so the first-chance VEH lets the callback's own handler see the fault.
__declspec(noinline) std::uint32_t suspend_guard() noexcept;
__declspec(noinline) void restore_guard(std::uint32_t armed) noexcept;
bool containable_code(DWORD code) noexcept;
bool managed_exception_code(DWORD code) noexcept;
bool readable_range(const void* address, std::size_t bytes) noexcept;
bool read_u32(const void* address, std::uint32_t& out) noexcept;
bool native_cpp_throw(const EXCEPTION_RECORD* record) noexcept;
void copy_module_file_name(HMODULE module, char* out, std::uint32_t capacity) noexcept;
bool inside_engine_code(std::uintptr_t address) noexcept;
std::uint32_t target_window_length(const void* target) noexcept;
FaultSite locate_fault_site(const void* instruction_pointer, const void* target) noexcept;
void fill_fault_details(const EXCEPTION_POINTERS* info, const DispatchGuard* guard,
                        HookFaultDetails& out) noexcept;
LONG CALLBACK dispatch_vectored_handler(EXCEPTION_POINTERS* info);
void install_vectored_handler_once();
bool publish_body(std::uint8_t* destination, const std::uint8_t* body,
                  std::uint32_t size);
void write_destination_stub(std::uint8_t* stub, void* destination);
void set_destination(std::uint8_t* stub, void* destination);
void set_relay_head(std::uint8_t* relay, void* head);
void set_relay_target(std::uint8_t* relay, void* target);
bool build_relay_stub(std::uint8_t* destination);
void set_link_data(std::uint8_t* stub, void* next, void* recover_call,
                   void* target, std::uint32_t token, void* fault_context);
bool build_link_stub(std::uint8_t* destination);
inline volatile LONG* relay_gate_ptr(std::uint8_t* relay) noexcept {
    return reinterpret_cast<volatile LONG*>(relay + kRelayGateOffset);
}
void gate_begin_write(volatile LONG* gate);
void gate_end_write(volatile LONG* gate);
void gate_leave(void* gate);

struct StubWriter {
    std::uint8_t* code;
    std::uint32_t size;
    std::uint32_t capacity;

    void put(std::uint8_t value) {
        if (size < capacity) {
            code[size] = value;
        }
        ++size;
    }
    void put32(std::uint32_t value) {
        for (std::uint32_t i = 0; i < 4; ++i) {
            put(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
        }
    }
    void put64(std::uint64_t value) {
        for (std::uint32_t i = 0; i < 8; ++i) {
            put(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
        }
    }
    std::uint32_t mark() const { return size; }
    void patch32(std::uint32_t at, std::int32_t value) {
        if (at + 4 > capacity) {
            return;
        }
        for (std::uint32_t i = 0; i < 4; ++i) {
            code[at + i] = static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF);
        }
    }
    void patch64(std::uint32_t at, std::uint64_t value) {
        if (at + 8 > capacity) {
            return;
        }
        for (std::uint32_t i = 0; i < 8; ++i) {
            code[at + i] = static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF);
        }
    }
};

struct ThreadFreeze {
    SuspendedSet set{};
    bool frozen = false;

    bool begin() {
        frozen = freeze_other_threads(&set);
        return frozen;
    }
    void end() {
        if (frozen) {
            thaw_threads(&set);
            frozen = false;
        }
    }
    ~ThreadFreeze() { end(); }

    ThreadFreeze() = default;
    ThreadFreeze(const ThreadFreeze&) = delete;
    ThreadFreeze& operator=(const ThreadFreeze&) = delete;
};

}  // namespace hook_detail
}  // namespace ck2se
