#include "hook_internal.h"

namespace ck2se {
namespace hook_detail {

void gate_begin_write(volatile LONG* gate) {
    InterlockedOr(gate, static_cast<LONG>(kGateWriter));
    std::uint32_t spins = 0;
    for (;;) {
        const LONG state = InterlockedCompareExchange(
            gate, static_cast<LONG>(kGateWriter), static_cast<LONG>(kGateWriter));
        if ((state & static_cast<LONG>(~kGateWriter)) == 0) {
            return;
        }
        if (++spins >= 1024) {
            SwitchToThread();
            spins = 0;
        } else {
            YieldProcessor();
        }
    }
}

void gate_end_write(volatile LONG* gate) {
    InterlockedAnd(gate, static_cast<LONG>(~kGateWriter));
}

void gate_leave(void* gate) {
    InterlockedDecrement(static_cast<volatile LONG*>(gate));
}

__declspec(noinline) DispatchGuard* acquire_guard(void* gate,
                                                  std::uint64_t marker) noexcept {
    void* call_gate = (marker == kGateMarker) ? gate : nullptr;
    const std::uint32_t depth = g_guard_depth;
    if (depth >= kMaxGuardDepth) {
        if (call_gate != nullptr) {
            gate_leave(call_gate);
        }
        if (depth > 0) {
            g_guards[depth - 1].unguarded_below = 1;
        }
        if (InterlockedCompareExchange(&g_depth_overflow_reported, 1, 0) == 0) {
            OutputDebugStringA(
                "ck2se: hook guard budget exhausted (512 nested guarded hops); "
                "deeper hops run unguarded and their faults are not contained");
        }
        return nullptr;
    }
    DispatchGuard* guard = &g_guards[depth];
    guard->depth = depth;
    guard->armed = 0;
    guard->unguarded_below = 0;
    guard->call_gate = call_gate;
    guard->reserved = 0;
    ++g_guard_depth;
    return guard;
}

__declspec(noinline) void release_guard(DispatchGuard* guard) noexcept {
    if (guard == nullptr) {
        return;
    }
    if (guard->call_gate != nullptr) {
        void* gate = guard->call_gate;
        guard->call_gate = nullptr;
        gate_leave(gate);
    }
    if (guard->depth < kMaxGuardDepth) {
        g_guard_depth = guard->depth;
    }
}

__declspec(noinline) void disarm_guard() noexcept {
    if (g_guard_depth == 0) {
        return;
    }
    DispatchGuard* guard = &g_guards[g_guard_depth - 1];
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&guard->armed), 0);
}

__declspec(noinline) std::uint32_t suspend_guard() noexcept {
    if (g_guard_depth == 0) {
        return 0;
    }
    DispatchGuard* guard = &g_guards[g_guard_depth - 1];
    return static_cast<std::uint32_t>(
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&guard->armed), 0));
}

__declspec(noinline) void restore_guard(std::uint32_t armed) noexcept {
    if (armed == 0 || g_guard_depth == 0) {
        return;
    }
    DispatchGuard* guard = &g_guards[g_guard_depth - 1];
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&guard->armed),
                        static_cast<LONG>(armed));
}

bool containable_code(DWORD code) noexcept {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        case EXCEPTION_DATATYPE_MISALIGNMENT:
        case EXCEPTION_FLT_DIVIDE_BY_ZERO:
        case EXCEPTION_FLT_INVALID_OPERATION:
        case EXCEPTION_FLT_OVERFLOW:
        case EXCEPTION_ILLEGAL_INSTRUCTION:
        case EXCEPTION_IN_PAGE_ERROR:
        case EXCEPTION_INT_DIVIDE_BY_ZERO:
        case EXCEPTION_INT_OVERFLOW:
        case EXCEPTION_PRIV_INSTRUCTION:
        case 0xE06D7363ul:  // MSVC C++ throw (a native one; the CLR's dispatch is filtered first)
            return true;
        default:
            return false;
    }
}

constexpr DWORD kClrExceptionCode = 0xE0434352ul;       // "CLR"
constexpr DWORD kComPlusExceptionCode = 0xE0434F4Dul;   // "COM+", the legacy managed code

bool managed_exception_code(DWORD code) noexcept {
    return code == kClrExceptionCode || code == kComPlusExceptionCode;
}

constexpr ULONG_PTR kEhMagicNumber = 0x19930520ull;
constexpr std::uint32_t kThrowInfoCatchable = 12;   // _ThrowInfo.pCatchableTypeArray (RVA)
constexpr std::uint32_t kCatchableTypeType = 4;     // _CatchableType.pType (RVA)
constexpr std::uint32_t kTypeDescriptorName = 16;   // _TypeDescriptor.name
constexpr char kManagedExceptionType[] = ".PEAVException@@";
constexpr char kClrExceptionType[] = ".PEAVCLRException@@";

// Read-only and allocation-free: this runs in the VEH, on the faulting thread's stack.
bool readable_range(const void* address, std::size_t bytes) noexcept {
    MEMORY_BASIC_INFORMATION region{};
    if (VirtualQuery(address, &region, sizeof(region)) == 0) {
        return false;
    }
    if (region.State != MEM_COMMIT || (region.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
        return false;
    }
    const auto begin = reinterpret_cast<std::uintptr_t>(address);
    const auto end = reinterpret_cast<std::uintptr_t>(region.BaseAddress) + region.RegionSize;
    return begin <= end && bytes <= end - begin;
}

bool read_u32(const void* address, std::uint32_t& out) noexcept {
    if (!readable_range(address, sizeof(out))) {
        return false;
    }
    std::memcpy(&out, address, sizeof(out));
    return true;
}

bool native_cpp_throw(const EXCEPTION_RECORD* record) noexcept {
    if (record->NumberParameters < 4 || record->ExceptionInformation[0] != kEhMagicNumber) {
        return false;
    }
    const std::uintptr_t image = record->ExceptionInformation[3];
    const std::uintptr_t info = record->ExceptionInformation[2];
    if (image == 0 || info == 0) {
        return false;
    }
    const auto* base = reinterpret_cast<const std::uint8_t*>(image);
    std::uint32_t catchable = 0;
    if (!read_u32(reinterpret_cast<const std::uint8_t*>(info) + kThrowInfoCatchable, catchable) ||
        catchable == 0) {
        return false;
    }
    std::uint32_t count = 0;
    if (!read_u32(base + catchable, count) || count == 0 || count > 64) {
        return false;
    }
    for (std::uint32_t index = 0; index < count; ++index) {
        std::uint32_t type_entry = 0;
        if (!read_u32(base + catchable + 4 + index * 4, type_entry)) {
            return false;
        }
        std::uint32_t type_rva = 0;
        if (!read_u32(base + type_entry + kCatchableTypeType, type_rva)) {
            return false;
        }
        const auto* name = reinterpret_cast<const char*>(base + type_rva + kTypeDescriptorName);
        if (!readable_range(name, sizeof(kManagedExceptionType))) {
            return false;
        }
        if (std::memcmp(name, kManagedExceptionType, sizeof(kManagedExceptionType) - 1) == 0 ||
            std::memcmp(name, kClrExceptionType, sizeof(kClrExceptionType) - 1) == 0) {
            return false;  // the CLR's own dispatch
        }
    }
    return true;
}


void copy_module_file_name(HMODULE module, char* out, std::uint32_t capacity) noexcept {
    if (out == nullptr || capacity == 0) {
        return;
    }
    out[0] = '\0';
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(module, path, MAX_PATH);
    if (length >= MAX_PATH) {
        length = MAX_PATH - 1;
    }
    std::uint32_t leaf = 0;
    for (std::uint32_t i = 0; i < length; ++i) {
        if (path[i] == L'\\' || path[i] == L'/') {
            leaf = i + 1;
        }
    }
    std::uint32_t written = 0;
    while (leaf + written < length && written + 1 < capacity) {
        const wchar_t c = path[leaf + written];
        out[written] = (c > 0x20 && c < 0x7F) ? static_cast<char>(c) : '?';
        ++written;
    }
    out[written] = '\0';
}

bool inside_engine_code(std::uintptr_t address) noexcept {
    for (std::uint32_t chunk = 0; chunk < g_chunk_count; ++chunk) {
        const auto base = reinterpret_cast<std::uintptr_t>(g_chunks[chunk].base);
        if (base != 0 && address >= base && address < base + kChunkSize) {
            return true;
        }
    }
    for (std::uint32_t page = 0; page < g_stub_page_count; ++page) {
        const auto base = reinterpret_cast<std::uintptr_t>(g_stub_pages[page].base);
        if (base != 0 && address >= base && address < base + kStubPageSize) {
            return true;
        }
    }
    return false;
}

std::uint32_t target_window_length(const void* target) noexcept {
    for (std::uint32_t i = 0; i < kMaxTargets; ++i) {
        if (g_targets[i].active && g_targets[i].target == target) {
            return g_targets[i].saved_length;
        }
    }
    return 0;
}

FaultSite locate_fault_site(const void* instruction_pointer, const void* target) noexcept {
    FaultSite found{nullptr, 0, HookFaultSite::Unknown};
    const auto instruction = reinterpret_cast<std::uintptr_t>(instruction_pointer);
    if (instruction == 0) {
        return found;  // no address; nothing honest to classify
    }

    HMODULE module = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(instruction), &module) != FALSE &&
        module != nullptr) {
        found.module = module;
        found.module_offset = instruction - reinterpret_cast<std::uintptr_t>(module);

        const auto target_address = reinterpret_cast<std::uintptr_t>(target);
        const std::uint32_t window = (target != nullptr) ? target_window_length(target) : 0;
        if (window != 0 && instruction >= target_address &&
            instruction < target_address + window) {
            found.site = HookFaultSite::TargetWindow;
        } else if (module == GetModuleHandleW(nullptr)) {
            found.site = HookFaultSite::HostModule;
        } else {
            found.site = HookFaultSite::OtherModule;
        }
        return found;
    }

    found.site = inside_engine_code(instruction) ? HookFaultSite::EngineStub
                                                 : HookFaultSite::Unmapped;
    return found;
}

void fill_fault_details(const EXCEPTION_POINTERS* info, const DispatchGuard* guard,
                        HookFaultDetails& out) noexcept {
    out = HookFaultDetails{};
    out.target = guard->target;
    out.token = guard->token;
    out.access = HookFaultAccess::Unknown;
    out.site = HookFaultSite::Unknown;

    const EXCEPTION_RECORD* record = info->ExceptionRecord;
    out.exceptionCode = record->ExceptionCode;
    out.instruction = record->ExceptionAddress;

    if ((record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION ||
         record->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) &&
        record->NumberParameters >= 2) {
        const ULONG_PTR kind = record->ExceptionInformation[0];
        out.accessed = reinterpret_cast<void*>(record->ExceptionInformation[1]);
        switch (kind) {
            case 0: out.access = HookFaultAccess::Read; break;
            case 1: out.access = HookFaultAccess::Write; break;
            case 8: out.access = HookFaultAccess::Execute; break;
            default: out.access = HookFaultAccess::Unknown; break;
        }
    }

    const FaultSite site = locate_fault_site(record->ExceptionAddress, guard->target);
    out.site = site.site;
    out.moduleOffset = site.module_offset;
    if (site.module != nullptr) {
        copy_module_file_name(site.module, out.module, kHookFaultModuleNameMax);
    }
}

LONG CALLBACK dispatch_vectored_handler(EXCEPTION_POINTERS* info) {
    if (info == nullptr || info->ExceptionRecord == nullptr ||
        info->ContextRecord == nullptr) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    const DWORD code = info->ExceptionRecord->ExceptionCode;
    if (managed_exception_code(code)) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (!containable_code(code)) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (g_guard_depth == 0) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    DispatchGuard* guard = &g_guards[g_guard_depth - 1];
    if (guard->unguarded_below || guard->armed != 1 ||
        guard->recover_rip == nullptr) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (code == 0xE06D7363ul && !native_cpp_throw(info->ExceptionRecord)) {
        return EXCEPTION_CONTINUE_SEARCH;
    }

    const bool chain_continues =
        (info->ExceptionRecord->ExceptionFlags & EXCEPTION_NONCONTINUABLE) == 0;
    if (g_fault_reporter != nullptr) {
        HookFaultDetails fault{};
        fill_fault_details(info, guard, fault);
        void* context = (guard->fault_context != nullptr) ? guard->fault_context
                                                          : g_fault_context;
        g_fault_reporter(context, fault, chain_continues);
    }
    if (!chain_continues) {
        guard->armed = 0;
        release_guard(guard);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    guard->armed = 0;
    info->ContextRecord->Rip =
        static_cast<DWORD64>(reinterpret_cast<std::uintptr_t>(guard->recover_rip));
    info->ContextRecord->Rsp = static_cast<DWORD64>(guard->recover_rsp);
    info->ContextRecord->Rax = 0;
    info->ContextRecord->Rbx =
        static_cast<DWORD64>(reinterpret_cast<std::uintptr_t>(guard));
    return EXCEPTION_CONTINUE_EXECUTION;
}
void install_vectored_handler_once() {
    if (g_vectored_handler_installed) {
        return;
    }
// Never removed: removing a live VEH turns containment into a crash.
    if (AddVectoredExceptionHandler(1, &dispatch_vectored_handler) != nullptr) {
        g_vectored_handler_installed = true;
    }
}

bool publish_body(std::uint8_t* destination, const std::uint8_t* body,
                  std::uint32_t size) {
    bool fresh = true;
    for (std::uint32_t i = 0; i < size; ++i) {
        if (destination[i] != 0) {
            fresh = false;
            break;
        }
    }
    if (fresh) {
        std::memcpy(destination, body, size);
        FlushInstructionCache(GetCurrentProcess(), destination, size);
    } else if (std::memcmp(destination, body, size) != 0) {
        return false;
    }
    return true;
}

void write_destination_stub(std::uint8_t* stub, void* destination) {
    constexpr std::uint8_t kShape[16] = {
        0x45, 0x31, 0xD2,                          // xor r10d, r10d
        0x45, 0x31, 0xDB,                          // xor r11d, r11d
        0xFF, 0x25, 0x04, 0x00, 0x00, 0x00,        // jmp qword [rip+4]
        0xCC, 0xCC, 0xCC, 0xCC,
    };
    constexpr std::uint32_t kShapeSize = sizeof(kShape);
    bool fresh = true;
    for (std::uint32_t i = 0; i < kShapeSize; ++i) {
        if (stub[i] != 0) {
            fresh = false;
            break;
        }
    }
    if (fresh) {
        std::memcpy(stub, kShape, kShapeSize);
        FlushInstructionCache(GetCurrentProcess(), stub, kShapeSize);
    } else {
        for (std::uint32_t i = 0; i < kShapeSize; ++i) {
            if (stub[i] != kShape[i]) {
                return;
            }
        }
    }
    InterlockedExchange64(
        reinterpret_cast<volatile LONG64*>(stub + kTrampolineSlotOffset),
        static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(destination)));
}

void set_destination(std::uint8_t* stub, void* destination) {
    InterlockedExchange64(
        reinterpret_cast<volatile LONG64*>(stub + kTrampolineSlotOffset),
        static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(destination)));
}

void set_relay_head(std::uint8_t* relay, void* head) {
    InterlockedExchange64(
        reinterpret_cast<volatile LONG64*>(relay + kRelayHeadOffset),
        static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(head)));
}

void set_relay_target(std::uint8_t* relay, void* target) {
    InterlockedExchange64(
        reinterpret_cast<volatile LONG64*>(relay + kRelayTargetOffset),
        static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(target)));
}

bool build_relay_stub(std::uint8_t* destination) {
    std::uint8_t body[kRelayHeadOffset];
    std::memset(body, 0, sizeof(body));
    StubWriter w{body, 0, kRelayHeadOffset};

    auto rel8 = [&w, &body](std::uint32_t at, std::uint32_t target) {
        if (at + 1 < w.size) {
            body[at + 1] = static_cast<std::uint8_t>(
                static_cast<std::int64_t>(target) -
                static_cast<std::int64_t>(at + 2));
        }
    };

    w.put(0x4C); w.put(0x8B); w.put(0xD8);  // mov r11, rax
    w.put(0x48); w.put(0x8D); w.put(0x05);  // lea rax, [rip+gate]
    {
        const std::uint32_t at = w.mark();
        w.put32(0);
        w.patch32(at, static_cast<std::int32_t>(
                          static_cast<std::int64_t>(kRelayGateOffset) -
                          static_cast<std::int64_t>(at + 4)));
    }
    const std::uint32_t retry = w.mark();
    w.put(0x83); w.put(0x38); w.put(0x00);  // cmp dword [rax], 0
    const std::uint32_t js_pause = w.mark();
    w.put(0x78); w.put(0x00);               // js .pause
    w.put(0xF0); w.put(0xFF); w.put(0x00);  // lock inc dword [rax]
    const std::uint32_t js_undo = w.mark();
    w.put(0x78); w.put(0x00);               // js .undo
    w.put(0x4C); w.put(0x8B); w.put(0xD0);  // mov r10, rax
    w.put(0x4C); w.put(0x89); w.put(0xD8);  // mov rax, r11
    w.put(0x49); w.put(0xBB); w.put64(kGateMarker);  // mov r11, imm64
    w.put(0xFF); w.put(0x25);               // jmp qword [rip+head]
    {
        const std::uint32_t at = w.mark();
        w.put32(0);
        w.patch32(at, static_cast<std::int32_t>(
                          static_cast<std::int64_t>(kRelayHeadOffset) -
                          static_cast<std::int64_t>(at + 4)));
    }
    const std::uint32_t undo = w.mark();
    w.put(0xF0); w.put(0xFF); w.put(0x08);  // lock dec dword [rax]
    const std::uint32_t pause = w.mark();
    w.put(0xF3); w.put(0x90);               // pause
    const std::uint32_t jump_retry = w.mark();
    w.put(0xEB); w.put(0x00);               // jmp .retry
    rel8(js_pause, pause);
    rel8(js_undo, undo);
    rel8(jump_retry, retry);

    w.size = kRelayDisabledOffset;
    w.put(0xF0); w.put(0x41); w.put(0xFF); w.put(0x0A);  // lock dec dword [r10]
    w.put(0xFF); w.put(0x25);                             // jmp qword [rip+target]
    {
        const std::uint32_t at = w.mark();
        w.put32(0);
        w.patch32(at, static_cast<std::int32_t>(
                          static_cast<std::int64_t>(kRelayTargetOffset) -
                          static_cast<std::int64_t>(at + 4)));
    }

    return publish_body(destination, body, kRelayHeadOffset);
}

void set_link_data(std::uint8_t* stub, void* next, void* recover_call,
                   void* target, std::uint32_t token, void* fault_context) {
    std::uint8_t* data = stub + kLinkStubDataOffset;
    InterlockedExchange64(
        reinterpret_cast<volatile LONG64*>(data + kLinkDataTarget),
        static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(target)));
    InterlockedExchange(reinterpret_cast<volatile LONG*>(data + kLinkDataToken),
                        static_cast<LONG>(token));
    InterlockedExchange64(
        reinterpret_cast<volatile LONG64*>(data + kLinkDataFaultContext),
        static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(fault_context)));
    InterlockedExchange64(
        reinterpret_cast<volatile LONG64*>(data + kLinkDataRecover),
        static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(recover_call)));
    InterlockedExchange64(
        reinterpret_cast<volatile LONG64*>(data + kLinkDataNext),
        static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(next)));
}

bool build_link_stub(std::uint8_t* destination) {
    std::uint8_t body[kLinkStubSize];
    StubWriter w{body, 0, kLinkStubSize};
    constexpr std::uint32_t rcx = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_rcx));
    constexpr std::uint32_t rdx = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_rdx));
    constexpr std::uint32_t r8 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_r8));
    constexpr std::uint32_t r9 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_r9));
    constexpr std::uint32_t rax = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_rax));
    constexpr std::uint32_t xmm0 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm0));
    constexpr std::uint32_t xmm1 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm1));
    constexpr std::uint32_t xmm2 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm2));
    constexpr std::uint32_t xmm3 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm3));
    constexpr std::uint32_t saved_ret = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_ret));
    constexpr std::uint32_t saved_rbx = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_rbx));
    constexpr std::uint32_t saved_rsi = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_rsi));
    constexpr std::uint32_t saved_rdi = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_rdi));
    constexpr std::uint32_t saved_rbp = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_rbp));
    constexpr std::uint32_t saved_r12 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_r12));
    constexpr std::uint32_t saved_r13 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_r13));
    constexpr std::uint32_t saved_r14 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_r14));
    constexpr std::uint32_t saved_r15 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_r15));
    constexpr std::uint32_t saved_xmm6 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm6));
    constexpr std::uint32_t saved_xmm7 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm7));
    constexpr std::uint32_t saved_xmm8 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm8));
    constexpr std::uint32_t saved_xmm9 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm9));
    constexpr std::uint32_t saved_xmm10 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm10));
    constexpr std::uint32_t saved_xmm11 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm11));
    constexpr std::uint32_t saved_xmm12 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm12));
    constexpr std::uint32_t saved_xmm13 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm13));
    constexpr std::uint32_t saved_xmm14 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm14));
    constexpr std::uint32_t saved_xmm15 = static_cast<std::uint32_t>(offsetof(DispatchGuard, saved_xmm15));
    constexpr std::uint32_t result_rax = static_cast<std::uint32_t>(offsetof(DispatchGuard, result_rax));
    constexpr std::uint32_t result_xmm0 = static_cast<std::uint32_t>(offsetof(DispatchGuard, result_xmm0));
    constexpr std::uint32_t recover_rip = static_cast<std::uint32_t>(offsetof(DispatchGuard, recover_rip));
    constexpr std::uint32_t recover_rsp = static_cast<std::uint32_t>(offsetof(DispatchGuard, recover_rsp));
    constexpr std::uint32_t recover_call = static_cast<std::uint32_t>(offsetof(DispatchGuard, recover_call));
    constexpr std::uint32_t target = static_cast<std::uint32_t>(offsetof(DispatchGuard, target));
    constexpr std::uint32_t fault_context =
        static_cast<std::uint32_t>(offsetof(DispatchGuard, fault_context));
    constexpr std::uint32_t token = static_cast<std::uint32_t>(offsetof(DispatchGuard, token));
    constexpr std::uint32_t armed = static_cast<std::uint32_t>(offsetof(DispatchGuard, armed));

    auto put_rip_disp = [&w](std::uint32_t data_offset) {
        const std::uint32_t at = w.mark();
        w.put32(0);
        const std::int64_t disp =
            static_cast<std::int64_t>(data_offset) -
            static_cast<std::int64_t>(at + 4);
        w.patch32(at, static_cast<std::int32_t>(disp));
    };

    w.put(0x53);
    w.put(0x48); w.put(0x83); w.put(0xEC); w.put(0x70);

    w.put(0x48); w.put(0x89); w.put(0x4C); w.put(0x24); w.put(0x00);  // mov [rsp+00], rcx
    w.put(0x48); w.put(0x89); w.put(0x54); w.put(0x24); w.put(0x08);  // mov [rsp+08], rdx
    w.put(0x4C); w.put(0x89); w.put(0x44); w.put(0x24); w.put(0x10);  // mov [rsp+10], r8
    w.put(0x4C); w.put(0x89); w.put(0x4C); w.put(0x24); w.put(0x18);  // mov [rsp+18], r9
    w.put(0x48); w.put(0x89); w.put(0x44); w.put(0x24); w.put(0x68);  // mov [rsp+68], rax
    w.put(0x0F); w.put(0x11); w.put(0x44); w.put(0x24); w.put(0x20);
    w.put(0x0F); w.put(0x11); w.put(0x4C); w.put(0x24); w.put(0x30);
    w.put(0x0F); w.put(0x11); w.put(0x54); w.put(0x24); w.put(0x40);
    w.put(0x0F); w.put(0x11); w.put(0x5C); w.put(0x24); w.put(0x50);
    w.put(0x48); w.put(0x8B); w.put(0x44); w.put(0x24); w.put(0x78);
    w.put(0x48); w.put(0x89); w.put(0x44); w.put(0x24); w.put(0x60);  // mov [rsp+60], rax

// 0x20 shadow space per call: without it the callee's home slots land on the saved arguments.
    w.put(0x48); w.put(0x83); w.put(0xEC); w.put(0x20);  // sub rsp,0x20
    w.put(0x4C); w.put(0x89); w.put(0xD1);  // mov rcx, r10 (gate)
    w.put(0x4C); w.put(0x89); w.put(0xDA);  // mov rdx, r11 (marker)
    w.put(0x48); w.put(0xB8);
    w.put64(reinterpret_cast<std::uint64_t>(&acquire_guard));
    w.put(0xFF); w.put(0xD0);
    w.put(0x48); w.put(0x83); w.put(0xC4); w.put(0x20);  // add rsp,0x20
    w.put(0x45); w.put(0x31); w.put(0xD2);  // xor r10d, r10d
    w.put(0x45); w.put(0x31); w.put(0xDB);  // xor r11d, r11d
    w.put(0x48); w.put(0x89); w.put(0xC3);  // mov rbx, rax   (the guard)
    w.put(0x48); w.put(0x85); w.put(0xDB);  // test rbx, rbx
    const std::uint32_t jump_to_unguarded = w.mark();
    w.put(0x0F); w.put(0x84); w.put32(0);   // jz .unguarded

    w.put(0x48); w.put(0x89); w.put(0xB3); w.put32(saved_rsi);
    w.put(0x48); w.put(0x89); w.put(0xBB); w.put32(saved_rdi);
    w.put(0x48); w.put(0x89); w.put(0xAB); w.put32(saved_rbp);
    w.put(0x4C); w.put(0x89); w.put(0xA3); w.put32(saved_r12);
    w.put(0x4C); w.put(0x89); w.put(0xAB); w.put32(saved_r13);
    w.put(0x4C); w.put(0x89); w.put(0xB3); w.put32(saved_r14);
    w.put(0x4C); w.put(0x89); w.put(0xBB); w.put32(saved_r15);
    w.put(0x0F); w.put(0x11); w.put(0xB3); w.put32(saved_xmm6);
    w.put(0x0F); w.put(0x11); w.put(0xBB); w.put32(saved_xmm7);
    w.put(0x44); w.put(0x0F); w.put(0x11); w.put(0x83); w.put32(saved_xmm8);
    w.put(0x44); w.put(0x0F); w.put(0x11); w.put(0x8B); w.put32(saved_xmm9);
    w.put(0x44); w.put(0x0F); w.put(0x11); w.put(0x93); w.put32(saved_xmm10);
    w.put(0x44); w.put(0x0F); w.put(0x11); w.put(0x9B); w.put32(saved_xmm11);
    w.put(0x44); w.put(0x0F); w.put(0x11); w.put(0xA3); w.put32(saved_xmm12);
    w.put(0x44); w.put(0x0F); w.put(0x11); w.put(0xAB); w.put32(saved_xmm13);
    w.put(0x44); w.put(0x0F); w.put(0x11); w.put(0xB3); w.put32(saved_xmm14);
    w.put(0x44); w.put(0x0F); w.put(0x11); w.put(0xBB); w.put32(saved_xmm15);

    w.put(0x48); w.put(0x8B); w.put(0x54); w.put(0x24); w.put(0x00);
    w.put(0x48); w.put(0x89); w.put(0x93); w.put32(rcx);
    w.put(0x48); w.put(0x8B); w.put(0x54); w.put(0x24); w.put(0x08);
    w.put(0x48); w.put(0x89); w.put(0x93); w.put32(rdx);
    w.put(0x48); w.put(0x8B); w.put(0x54); w.put(0x24); w.put(0x10);
    w.put(0x48); w.put(0x89); w.put(0x93); w.put32(r8);
    w.put(0x48); w.put(0x8B); w.put(0x54); w.put(0x24); w.put(0x18);
    w.put(0x48); w.put(0x89); w.put(0x93); w.put32(r9);
    w.put(0x48); w.put(0x8B); w.put(0x54); w.put(0x24); w.put(0x68);
    w.put(0x48); w.put(0x89); w.put(0x93); w.put32(rax);
    w.put(0x0F); w.put(0x10); w.put(0x44); w.put(0x24); w.put(0x20);
    w.put(0x0F); w.put(0x11); w.put(0x83); w.put32(xmm0);
    w.put(0x0F); w.put(0x10); w.put(0x4C); w.put(0x24); w.put(0x30);
    w.put(0x0F); w.put(0x11); w.put(0x8B); w.put32(xmm1);
    w.put(0x0F); w.put(0x10); w.put(0x54); w.put(0x24); w.put(0x40);
    w.put(0x0F); w.put(0x11); w.put(0x93); w.put32(xmm2);
    w.put(0x0F); w.put(0x10); w.put(0x5C); w.put(0x24); w.put(0x50);
    w.put(0x0F); w.put(0x11); w.put(0x9B); w.put32(xmm3);
    w.put(0x48); w.put(0x8B); w.put(0x54); w.put(0x24); w.put(0x60);
    w.put(0x48); w.put(0x89); w.put(0x93); w.put32(saved_ret);
    w.put(0x48); w.put(0x8B); w.put(0x54); w.put(0x24); w.put(0x70);
    w.put(0x48); w.put(0x89); w.put(0x93); w.put32(saved_rbx);
    w.put(0x48); w.put(0x8B); w.put(0x05);
    put_rip_disp(kLinkStubDataOffset + kLinkDataTarget);
    w.put(0x48); w.put(0x89); w.put(0x83); w.put32(target);
    w.put(0x8B); w.put(0x05);
    put_rip_disp(kLinkStubDataOffset + kLinkDataToken);
    w.put(0x89); w.put(0x83); w.put32(token);
    w.put(0x48); w.put(0x8B); w.put(0x05);
    put_rip_disp(kLinkStubDataOffset + kLinkDataFaultContext);
    w.put(0x48); w.put(0x89); w.put(0x83); w.put32(fault_context);
    w.put(0x48); w.put(0x8B); w.put(0x05);
    put_rip_disp(kLinkStubDataOffset + kLinkDataRecover);
    w.put(0x48); w.put(0x89); w.put(0x83); w.put32(recover_call);
    w.put(0xC7); w.put(0x83); w.put32(armed); w.put32(1);

    w.put(0x48); w.put(0x8B); w.put(0x8B); w.put32(rcx);
    w.put(0x48); w.put(0x8B); w.put(0x93); w.put32(rdx);
    w.put(0x4C); w.put(0x8B); w.put(0x83); w.put32(r8);
    w.put(0x4C); w.put(0x8B); w.put(0x8B); w.put32(r9);
    w.put(0x48); w.put(0x8B); w.put(0x83); w.put32(rax);
    w.put(0x0F); w.put(0x10); w.put(0x83); w.put32(xmm0);
    w.put(0x0F); w.put(0x10); w.put(0x8B); w.put32(xmm1);
    w.put(0x0F); w.put(0x10); w.put(0x93); w.put32(xmm2);
    w.put(0x0F); w.put(0x10); w.put(0x9B); w.put32(xmm3);
    w.put(0x48); w.put(0x8D); w.put(0x64); w.put(0x24); w.put(0x78);
    w.put(0x48); w.put(0x83); w.put(0xC4); w.put(0x08);
    w.put(0x4C); w.put(0x8D); w.put(0x15);
    const std::uint32_t recover_lea = w.mark();
    w.put32(0);
    w.put(0x4C); w.put(0x89); w.put(0x93); w.put32(recover_rip);
    w.put(0x48); w.put(0x89); w.put(0xA3); w.put32(recover_rsp);  // mov [rbx+recover_rsp], rsp
    w.put(0xFF); w.put(0x15);
    put_rip_disp(kLinkStubDataOffset + kLinkDataNext);

    const std::uint32_t after = w.mark();
    w.put(0xC7); w.put(0x83); w.put32(armed); w.put32(0);
    w.put(0x48); w.put(0x83); w.put(0xEC); w.put(0x08);
    w.put(0x48); w.put(0x8B); w.put(0x93); w.put32(saved_ret);
    w.put(0x48); w.put(0x89); w.put(0x14); w.put(0x24);
    w.put(0x48); w.put(0x89); w.put(0x83); w.put32(result_rax);
    w.put(0x0F); w.put(0x11); w.put(0x83); w.put32(result_xmm0);
    w.put(0x48); w.put(0x83); w.put(0xEC); w.put(0x28);
    w.put(0x48); w.put(0x89); w.put(0xD9);
    w.put(0x49); w.put(0xBA);
    w.put64(reinterpret_cast<std::uint64_t>(&release_guard));
    w.put(0x41); w.put(0xFF); w.put(0xD2);
    w.put(0x48); w.put(0x83); w.put(0xC4); w.put(0x28);
    w.put(0x48); w.put(0x8B); w.put(0x83); w.put32(result_rax);
    w.put(0x0F); w.put(0x10); w.put(0x83); w.put32(result_xmm0);
    w.put(0x48); w.put(0x8B); w.put(0x9B); w.put32(saved_rbx);
    w.put(0xC3);

    const std::uint32_t recover = w.mark();
    w.put(0xC7); w.put(0x83); w.put32(armed); w.put32(2);  // watching, not containing
    w.put(0x48); w.put(0x8B); w.put(0xB3); w.put32(saved_rsi);
    w.put(0x48); w.put(0x8B); w.put(0xBB); w.put32(saved_rdi);
    w.put(0x48); w.put(0x8B); w.put(0xAB); w.put32(saved_rbp);
    w.put(0x4C); w.put(0x8B); w.put(0xA3); w.put32(saved_r12);
    w.put(0x4C); w.put(0x8B); w.put(0xAB); w.put32(saved_r13);
    w.put(0x4C); w.put(0x8B); w.put(0xB3); w.put32(saved_r14);
    w.put(0x4C); w.put(0x8B); w.put(0xBB); w.put32(saved_r15);
    w.put(0x0F); w.put(0x10); w.put(0xB3); w.put32(saved_xmm6);
    w.put(0x0F); w.put(0x10); w.put(0xBB); w.put32(saved_xmm7);
    w.put(0x44); w.put(0x0F); w.put(0x10); w.put(0x83); w.put32(saved_xmm8);
    w.put(0x44); w.put(0x0F); w.put(0x10); w.put(0x8B); w.put32(saved_xmm9);
    w.put(0x44); w.put(0x0F); w.put(0x10); w.put(0x93); w.put32(saved_xmm10);
    w.put(0x44); w.put(0x0F); w.put(0x10); w.put(0x9B); w.put32(saved_xmm11);
    w.put(0x44); w.put(0x0F); w.put(0x10); w.put(0xA3); w.put32(saved_xmm12);
    w.put(0x44); w.put(0x0F); w.put(0x10); w.put(0xAB); w.put32(saved_xmm13);
    w.put(0x44); w.put(0x0F); w.put(0x10); w.put(0xB3); w.put32(saved_xmm14);
    w.put(0x44); w.put(0x0F); w.put(0x10); w.put(0xBB); w.put32(saved_xmm15);
    w.put(0x48); w.put(0x8B); w.put(0x83); w.put32(recover_call);
    w.put(0x48); w.put(0x85); w.put(0xC0);  // test rax, rax
    const std::uint32_t jump_to_give_up = w.mark();
    w.put(0x0F); w.put(0x84); w.put32(0);   // jz .give_up
    w.put(0x48); w.put(0x8B); w.put(0x8B); w.put32(rcx);
    w.put(0x48); w.put(0x8B); w.put(0x93); w.put32(rdx);
    w.put(0x4C); w.put(0x8B); w.put(0x83); w.put32(r8);
    w.put(0x4C); w.put(0x8B); w.put(0x8B); w.put32(r9);
    w.put(0x48); w.put(0x8B); w.put(0x83); w.put32(rax);
    w.put(0x0F); w.put(0x10); w.put(0x83); w.put32(xmm0);
    w.put(0x0F); w.put(0x10); w.put(0x8B); w.put32(xmm1);
    w.put(0x0F); w.put(0x10); w.put(0x93); w.put32(xmm2);
    w.put(0x0F); w.put(0x10); w.put(0x9B); w.put32(xmm3);
    w.put(0x48); w.put(0x8B); w.put(0x83); w.put32(recover_call);
    w.put(0xFF); w.put(0xD0);               // call rax
    const std::uint32_t jump_to_after = w.mark();
    w.put(0xE9); w.put32(0);                // jmp .after

    const std::uint32_t give_up = w.mark();
    w.put(0x31); w.put(0xC0);               // xor eax, eax
    const std::uint32_t jump_to_after2 = w.mark();
    w.put(0xE9); w.put32(0);                // jmp .after

    const std::uint32_t unguarded = w.mark();
    w.put(0x48); w.put(0x8B); w.put(0x4C); w.put(0x24); w.put(0x00);  // mov rcx,[rsp+00]
    w.put(0x48); w.put(0x8B); w.put(0x54); w.put(0x24); w.put(0x08);  // mov rdx,[rsp+08]
    w.put(0x4C); w.put(0x8B); w.put(0x44); w.put(0x24); w.put(0x10);  // mov r8,[rsp+10]
    w.put(0x4C); w.put(0x8B); w.put(0x4C); w.put(0x24); w.put(0x18);  // mov r9,[rsp+18]
    w.put(0x48); w.put(0x8B); w.put(0x44); w.put(0x24); w.put(0x68);  // mov rax,[rsp+68]
    w.put(0x0F); w.put(0x10); w.put(0x44); w.put(0x24); w.put(0x20);  // movups xmm0,[rsp+20]
    w.put(0x0F); w.put(0x10); w.put(0x4C); w.put(0x24); w.put(0x30);
    w.put(0x0F); w.put(0x10); w.put(0x54); w.put(0x24); w.put(0x40);
    w.put(0x0F); w.put(0x10); w.put(0x5C); w.put(0x24); w.put(0x50);
    w.put(0x48); w.put(0x83); w.put(0xC4); w.put(0x78);  // add rsp,0x78 -> rsp = X
    w.put(0x48); w.put(0x8B); w.put(0x5C); w.put(0x24); w.put(0xF8);  // mov rbx,[rsp-8]
    w.put(0xFF); w.put(0x25);                            // jmp qword ptr [rip+disp]
    put_rip_disp(kLinkStubDataOffset + kLinkDataNext);

    w.patch32(jump_to_unguarded + 2, static_cast<std::int32_t>(
                                        static_cast<std::int64_t>(unguarded) -
                                        static_cast<std::int64_t>(jump_to_unguarded + 6)));
    w.patch32(recover_lea, static_cast<std::int32_t>(
                               static_cast<std::int64_t>(recover) -
                               static_cast<std::int64_t>(recover_lea + 4)));
    w.patch32(jump_to_give_up + 2, static_cast<std::int32_t>(
                                       static_cast<std::int64_t>(give_up) -
                                       static_cast<std::int64_t>(jump_to_give_up + 6)));
    w.patch32(jump_to_after + 1, static_cast<std::int32_t>(
                                     static_cast<std::int64_t>(after) -
                                     static_cast<std::int64_t>(jump_to_after + 5)));
    w.patch32(jump_to_after2 + 1, static_cast<std::int32_t>(
                                      static_cast<std::int64_t>(after) -
                                      static_cast<std::int64_t>(jump_to_after2 + 5)));

    if (w.size > kLinkStubDataOffset || w.size > kLinkStubSize) {
        return false;
    }

    return publish_body(destination, body, w.size);
}

}  // namespace hook_detail
}  // namespace ck2se
