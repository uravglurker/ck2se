#include "hook_test_fixture.h"

int g_failures = 0;
int g_checks = 0;

void check(bool condition, const char* what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL  %s\n", what);
    } else {
        std::printf("  ok    %s\n", what);
    }
}

void check_result(HookResult got, HookResult want, const char* what) {
    ++g_checks;
    if (got != want) {
        ++g_failures;
        std::printf("  FAIL  %s (got %s, want %s)\n", what,
                    ck2se::hook_result_text(got),
                    ck2se::hook_result_text(want));
    } else {
        std::printf("  ok    %s\n", what);
    }
}

std::uint64_t fnv1a(const void* data, std::size_t size) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint64_t hash = 1469598103934665603ull;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

struct DecodeExpect {
    std::uint8_t length;
    std::uint8_t rip_offset;
    std::uint8_t rel_offset;
    std::uint8_t rel_size;
    bool unrelocatable;
    bool no_fallthrough;
};

void expect_decode(const char* name, const std::uint8_t* bytes,
                   std::size_t size, DecodeExpect want) {
    DecodedInstruction got{};
    const DecodeStatus status =
        ck2se::hook_internal::decode_instruction(bytes, size, &got);
    ++g_checks;
    const bool ok = status == DecodeStatus::Ok &&
                    got.length == want.length &&
                    got.rip_disp_offset == want.rip_offset &&
                    got.rel_offset == want.rel_offset &&
                    got.rel_size == want.rel_size &&
                    got.unrelocatable_rel8 == want.unrelocatable &&
                    got.no_fallthrough == want.no_fallthrough;
    if (!ok) {
        ++g_failures;
        std::printf(
            "  FAIL  decode %s (status=%d len=%u rip=%u rel=%u/%u unreloc=%d stop=%d)\n",
            name, static_cast<int>(status), static_cast<unsigned>(got.length),
            static_cast<unsigned>(got.rip_disp_offset),
            static_cast<unsigned>(got.rel_offset),
            static_cast<unsigned>(got.rel_size),
            static_cast<int>(got.unrelocatable_rel8),
            static_cast<int>(got.no_fallthrough));
    } else {
        std::printf("  ok    decode %s\n", name);
    }
}

void expect_refused(const char* name, const std::uint8_t* bytes,
                    std::size_t size) {
    DecodedInstruction got{};
    const DecodeStatus status =
        ck2se::hook_internal::decode_instruction(bytes, size, &got);
    ++g_checks;
    if (status != DecodeStatus::UnknownEncoding) {
        ++g_failures;
        std::printf("  FAIL  decode refuses %s (status=%d len=%u)\n", name,
                    static_cast<int>(status), static_cast<unsigned>(got.length));
    } else {
        std::printf("  ok    decode refuses %s\n", name);
    }
}

void run_decoder_tests() {
    std::printf("\n[decoder]\n");

    const std::uint8_t sub_rsp_28[] = {0x48, 0x83, 0xEC, 0x28};
    expect_decode("sub rsp,0x28", sub_rsp_28, sizeof(sub_rsp_28),
                  {4, 0xFF, 0xFF, 0, false, false});
    const std::uint8_t lea_rip[] = {0x48, 0x8D, 0x0D, 0x5D, 0x70,
                                    0x75, 0x01};
    expect_decode("lea rcx,[rip+disp32]", lea_rip, sizeof(lea_rip),
                  {7, 3, 0xFF, 0, false, false});

    const std::uint8_t mov_home[] = {0x48, 0x89, 0x4C, 0x24, 0x08};
    expect_decode("mov [rsp+8],rcx", mov_home, sizeof(mov_home),
                  {5, 0xFF, 0xFF, 0, false, false});

    const std::uint8_t rex_push_rbp[] = {0x40, 0x55};
    expect_decode("push rbp", rex_push_rbp, sizeof(rex_push_rbp),
                  {2, 0xFF, 0xFF, 0, false, false});

    const std::uint8_t mov_rip[] = {0x48, 0x8B, 0x05, 0x10, 0x20,
                                    0x30, 0x40};
    expect_decode("mov rax,[rip+disp32]", mov_rip, sizeof(mov_rip),
                  {7, 3, 0xFF, 0, false, false});

    const std::uint8_t call_rel32[] = {0xE8, 0xD7, 0xD9, 0x6B, 0x00};
    expect_decode("call rel32", call_rel32, sizeof(call_rel32),
                  {5, 0xFF, 1, 4, false, false});

    const std::uint8_t sub_rsp_imm32[] = {0x48, 0x81, 0xEC, 0x88,
                                          0x00, 0x00, 0x00};
    expect_decode("sub rsp,0x88", sub_rsp_imm32, sizeof(sub_rsp_imm32),
                  {7, 0xFF, 0xFF, 0, false, false});

    const std::uint8_t mov_rsp_rcx[] = {0x48, 0x8B, 0x41, 0x28};
    expect_decode("mov rax,[rcx+0x28]", mov_rsp_rcx, sizeof(mov_rsp_rcx),
                  {4, 0xFF, 0xFF, 0, false, false});
    const std::uint8_t lea_sib[] = {0x48, 0x8D, 0x04, 0x49};
    expect_decode("lea rax,[rcx+rcx*2]", lea_sib, sizeof(lea_sib),
                  {4, 0xFF, 0xFF, 0, false, false});
    const std::uint8_t xor_eax[] = {0x33, 0xC0};
    expect_decode("xor eax,eax", xor_eax, sizeof(xor_eax),
                  {2, 0xFF, 0xFF, 0, false, false});
    const std::uint8_t mov_eax_imm[] = {0xB8, 0x01, 0x00, 0x00, 0x00};
    expect_decode("mov eax,1", mov_eax_imm, sizeof(mov_eax_imm),
                  {5, 0xFF, 0xFF, 0, false, false});
    const std::uint8_t mov_mem_imm[] = {0xC7, 0x44, 0x24, 0x08, 0x01,
                                        0x00, 0x00, 0x00};
    expect_decode("mov dword [rsp+8],1", mov_mem_imm, sizeof(mov_mem_imm),
                  {8, 0xFF, 0xFF, 0, false, false});
    const std::uint8_t movzx[] = {0x0F, 0xB6, 0xC1};
    expect_decode("movzx eax,cl", movzx, sizeof(movzx),
                  {3, 0xFF, 0xFF, 0, false, false});

    const std::uint8_t bt_imm[] = {0x0F, 0xBA, 0xE9, 0x16};
    expect_decode("bt ecx,0x16", bt_imm, sizeof(bt_imm),
                  {4, 0xFF, 0xFF, 0, false, false});
    const std::uint8_t stmxcsr[] = {0x0F, 0xAE, 0x1C, 0x24};
    expect_decode("stmxcsr [rsp]", stmxcsr, sizeof(stmxcsr),
                  {4, 0xFF, 0xFF, 0, false, false});
    const std::uint8_t movss[] = {0xF3, 0x0F, 0x10, 0x44, 0x24, 0x08};
    expect_decode("movss xmm0,[rsp+8]", movss, sizeof(movss),
                  {6, 0xFF, 0xFF, 0, false, false});

    const std::uint8_t ret[] = {0xC3};
    expect_decode("ret", ret, sizeof(ret), {1, 0xFF, 0xFF, 0, false, true});
    const std::uint8_t jmp_rel8[] = {0xEB, 0x05};
    expect_decode("jmp rel8", jmp_rel8, sizeof(jmp_rel8),
                  {2, 0xFF, 1, 1, true, true});
    const std::uint8_t je_rel8[] = {0x74, 0x05};
    expect_decode("je rel8", je_rel8, sizeof(je_rel8),
                  {2, 0xFF, 1, 1, true, false});
    const std::uint8_t loop_rel8[] = {0xE2, 0x05};
    expect_decode("loop rel8", loop_rel8, sizeof(loop_rel8),
                  {2, 0xFF, 1, 1, true, false});
    const std::uint8_t jmp_rel32[] = {0xE9, 0x10, 0x00, 0x00, 0x00};
    expect_decode("jmp rel32", jmp_rel32, sizeof(jmp_rel32),
                  {5, 0xFF, 1, 4, false, true});
    const std::uint8_t jmp_rip_indirect[] = {0xFF, 0x25, 0x10, 0x00,
                                             0x00, 0x00};
    expect_decode("jmp [rip+disp32]", jmp_rip_indirect,
                  sizeof(jmp_rip_indirect),
                  {6, 2, 0xFF, 0, false, true});
    const std::uint8_t endbr64[] = {0xF3, 0x0F, 0x1E, 0xFA};
    expect_decode("endbr64", endbr64, sizeof(endbr64),
                  {4, 0xFF, 0xFF, 0, false, false});

    const std::uint8_t evex[] = {0x62, 0xF1, 0x7C, 0x48, 0x28, 0xC8};
    expect_refused("EVEX", evex, sizeof(evex));
    const std::uint8_t vex[] = {0xC5, 0xF9, 0x28, 0xC8};
    expect_refused("VEX", vex, sizeof(vex));
    const std::uint8_t map38[] = {0x0F, 0x38, 0xF0, 0xC1};
    expect_refused("0F 38", map38, sizeof(map38));
    const std::uint8_t x87[] = {0xD9, 0xE8};
    expect_refused("x87", x87, sizeof(x87));
    const std::uint8_t invalid[] = {0x06};
    expect_refused("invalid opcode 06", invalid, sizeof(invalid));

    DecodedInstruction truncated{};
    const std::uint8_t short_lea[] = {0x48, 0x8D};
    const DecodeStatus status =
        ck2se::hook_internal::decode_instruction(short_lea, sizeof(short_lea),
                                                 &truncated);
    check(status == DecodeStatus::Truncated, "truncated instruction reports Truncated");
}

volatile int g_calculate_calls = 0;
volatile int g_detour_calls = 0;
HookHandle g_calculate_hook{};

typedef int (*IntFn)(int);
typedef void* (*PointerFn)();
typedef int (*ZeroArgFn)();

__declspec(noinline) int calculate(int x) {
    ++g_calculate_calls;
    return x * 3 + 7;
}

__declspec(noinline) int calculate_detour(int x) {
    ++g_detour_calls;
    const IntFn original = ck2se::hook_original<IntFn>(g_calculate_hook);
    return original(x) + 1000;
}

volatile int g_replace_calls = 0;

__declspec(noinline) int calculate_replace_detour(int) {
    ++g_replace_calls;
    return 555;
}

int call_calculate(int x) {
    volatile IntFn fn = &calculate;
    return fn(x);
}

void* g_rip_result = nullptr;
HookHandle g_rip_hook{};

__declspec(noinline) void* rip_detour() {
    g_rip_result = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1234));
    return g_rip_result;
}

int g_rel_result = 0;
HookHandle g_rel_hook{};

__declspec(noinline) int rel_detour() {
    g_rel_result = 999;
    return g_rel_result;
}

std::uint8_t* allocate_executable_page() {
    return static_cast<std::uint8_t*>(
        VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE,
                     PAGE_EXECUTE_READWRITE));
}

void run_local_function_test() {
    std::printf("\n[detour on a local function]\n");

    std::uint8_t saved[32];
    std::memcpy(saved, reinterpret_cast<const void*>(&calculate), sizeof(saved));
    const std::uint64_t saved_hash =
        fnv1a(reinterpret_cast<const void*>(&calculate), sizeof(saved));

    HookStats before{};
    check_result(ck2se::hook_query_stats(&before), HookResult::Ok,
                 "stats before install");
    check(before.active_hooks == 0, "no active hooks before install");

    check(call_calculate(10) == 37, "original returns 37 before the hook");

    HookHandle handle{};
    const HookResult installed =
        ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                            reinterpret_cast<void*>(&calculate_detour),
                            &handle);
    check_result(installed, HookResult::Ok, "install detour");
    if (installed != HookResult::Ok) {
        return;
    }
    g_calculate_hook = handle;

    check(handle.target == reinterpret_cast<void*>(&calculate),
          "handle.target is the target");
    check(handle.trampoline != nullptr, "handle.trampoline is set");
    check(reinterpret_cast<const std::uint8_t*>(&calculate)[0] == 0xE9,
          "target entry now starts with a jmp");

    g_detour_calls = 0;
    g_calculate_calls = 0;
    check(call_calculate(10) == 1037, "detour runs and returns detour value");
    check(g_detour_calls == 1, "detour called exactly once");
    check(g_calculate_calls == 1,
          "original body ran once, through the detour's trampoline call");

    // A detour calls the trampoline, never the target: re-entry overflows the stack (0xC00000FD).
    const IntFn original = ck2se::hook_original<IntFn>(handle);
    check(original != nullptr, "trampoline is callable");
    g_calculate_calls = 0;
    check(original(10) == 37, "trampoline returns the original value");
    check(g_calculate_calls == 1, "trampoline runs the original body");

    HookHandle duplicate{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&calculate_detour),
                                     &duplicate),
                 HookResult::RefusedAlreadyHooked,
                 "the same detour twice on one target is refused");

    HookStats during{};
    check_result(ck2se::hook_query_stats(&during), HookResult::Ok,
                 "stats while installed");
    check(during.active_hooks == 1, "one active hook while installed");
    check(during.trampolines_in_use == 1, "one trampoline while installed");

    check_result(ck2se::hook_uninstall(&handle), HookResult::Ok, "uninstall");
    check(std::memcmp(saved, reinterpret_cast<const void*>(&calculate),
                      sizeof(saved)) == 0,
          "patched region restored byte for byte (32 bytes)");
    check(saved_hash ==
              fnv1a(reinterpret_cast<const void*>(&calculate), sizeof(saved)),
          "region hash is identical after uninstall (32 bytes)");

    g_detour_calls = 0;
    g_calculate_calls = 0;
    check(call_calculate(10) == 37, "original returns 37 after uninstall");
    check(g_detour_calls == 0, "detour not called after uninstall");
    check(g_calculate_calls == 1, "original body called after uninstall");

    check_result(ck2se::hook_uninstall(&handle), HookResult::NotHooked,
                 "second uninstall reports NotHooked");

    HookHandle replace_handle{};
    const HookResult replaced =
        ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                            reinterpret_cast<void*>(&calculate_replace_detour),
                            &replace_handle);
    check_result(replaced, HookResult::Ok, "install replacement-only detour");
    if (replaced == HookResult::Ok) {
        g_replace_calls = 0;
        g_calculate_calls = 0;
        check(call_calculate(10) == 555,
              "replacement detour returns its own value");
        check(g_replace_calls == 1, "replacement detour called once");
        check(g_calculate_calls == 0,
              "replaced original body is not executed");
        check_result(ck2se::hook_uninstall(&replace_handle), HookResult::Ok,
                     "uninstall replacement-only detour");
        check(std::memcmp(saved, reinterpret_cast<const void*>(&calculate),
                          sizeof(saved)) == 0,
              "replacement uninstall restored the bytes");
    }

    HookStats after{};
    check_result(ck2se::hook_query_stats(&after), HookResult::Ok,
                 "stats after uninstall");
    check(after.active_hooks == 0, "no active hooks after uninstall");
    check(after.trampolines_in_use == 0, "trampoline slot released");
    check(after.trampoline_bytes_in_use == 0, "no trampoline bytes in use");
    check(after.pool_chunks >= 1, "branch pool retained for reuse");
}

void run_rip_relative_test() {
    std::printf("\n[rip-relative relocation in the trampoline]\n");
    std::uint8_t* page = allocate_executable_page();
    check(page != nullptr, "executable page allocated");
    if (page == nullptr) {
        return;
    }

    const std::uint8_t code[] = {0x48, 0x8D, 0x05, 0x00, 0x00, 0x00, 0x00,
                                 0xC3};
    std::memcpy(page, code, sizeof(code));
    std::uint8_t saved[32];
    std::memcpy(saved, page, sizeof(saved));
    FlushInstructionCache(GetCurrentProcess(), page, sizeof(code));

    PointerFn original = reinterpret_cast<PointerFn>(page);
    check(original() == page + 7, "synthetic lea returns page+7 before hook");

    HookHandle handle{};
    check_result(ck2se::hook_install(page, reinterpret_cast<void*>(&rip_detour),
                                     &handle),
                 HookResult::Ok, "install on a rip-relative entry");
    if (handle.trampoline != nullptr) {
        g_rip_hook = handle;
        check(original() == g_rip_result,
              "detour runs for the rip-relative function");
        const PointerFn trampoline = ck2se::hook_original<PointerFn>(handle);
        check(trampoline() == page + 7,
              "trampoline fixes up the rip-relative displacement");
        check_result(ck2se::hook_uninstall(&handle), HookResult::Ok,
                     "uninstall the rip-relative hook");
        check(std::memcmp(saved, page, sizeof(saved)) == 0,
              "rip-relative page restored byte for byte");
    }
    VirtualFree(page, 0, MEM_RELEASE);
}

void run_rel32_test() {
    std::printf("\n[rel32 call relocation in the trampoline]\n");
    std::uint8_t* page = allocate_executable_page();
    check(page != nullptr, "executable page allocated");
    if (page == nullptr) {
        return;
    }

    const std::uint8_t code[] = {
        0xE8, 0x03, 0x00, 0x00, 0x00, 0xC3, 0xCC, 0xCC,
        0xB8, 0x7B, 0x00, 0x00, 0x00, 0xC3,
    };
    std::memcpy(page, code, sizeof(code));
    std::uint8_t saved[32];
    std::memcpy(saved, page, sizeof(saved));
    FlushInstructionCache(GetCurrentProcess(), page, sizeof(code));

    ZeroArgFn original = reinterpret_cast<ZeroArgFn>(page);
    check(original() == 123, "synthetic call returns 123 before hook");

    HookHandle handle{};
    check_result(ck2se::hook_install(page, reinterpret_cast<void*>(&rel_detour),
                                     &handle),
                 HookResult::Ok, "install on a rel32-call entry");
    if (handle.trampoline != nullptr) {
        g_rel_hook = handle;
        check(original() == 999, "detour runs for the rel32-call function");
        const ZeroArgFn trampoline = ck2se::hook_original<ZeroArgFn>(handle);
        check(trampoline() == 123,
              "trampoline fixes up the rel32 call target");
        check_result(ck2se::hook_uninstall(&handle), HookResult::Ok,
                     "uninstall the rel32-call hook");
        check(std::memcmp(saved, page, sizeof(saved)) == 0,
              "rel32-call page restored byte for byte");
    }
    VirtualFree(page, 0, MEM_RELEASE);
}

void run_cycle_test() {
    std::printf("\n[100 install/uninstall cycles]\n");

    std::uint8_t saved[32];
    std::memcpy(saved, reinterpret_cast<const void*>(&calculate), sizeof(saved));

    std::uint32_t chunks_after_first = 0;
    void* trampoline_after_first = nullptr;
    bool all_installed = true;
    bool all_restored = true;
    bool all_released = true;
    bool all_reused = true;

    for (int cycle = 1; cycle <= 100; ++cycle) {
        HookHandle handle{};
        const HookResult installed =
            ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                reinterpret_cast<void*>(&calculate_detour),
                                &handle);
        if (installed != HookResult::Ok) {
            all_installed = false;
            std::printf("  cycle %d: install failed (%s)\n", cycle,
                        ck2se::hook_result_text(installed));
            break;
        }
        g_calculate_hook = handle;
        if (call_calculate(4) != 1019) {
            all_installed = false;
            break;
        }
        if (ck2se::hook_uninstall(&handle) != HookResult::Ok) {
            all_released = false;
            break;
        }
        if (std::memcmp(saved, reinterpret_cast<const void*>(&calculate),
                        sizeof(saved)) != 0) {
            all_restored = false;
            break;
        }
        HookStats stats{};
        ck2se::hook_query_stats(&stats);
        if (stats.active_hooks != 0 || stats.trampolines_in_use != 0 ||
            stats.trampoline_bytes_in_use != 0) {
            all_released = false;
            break;
        }
        if (cycle == 1) {
            chunks_after_first = stats.pool_chunks;
            trampoline_after_first = handle.trampoline;
        } else if (stats.pool_chunks != chunks_after_first) {
            all_released = false;
            break;
        } else if (handle.trampoline != trampoline_after_first) {
            all_reused = false;
            break;
        }
    }

    check(all_installed, "100 cycles installed and detoured");
    check(all_restored, "100 cycles restored the bytes");
    check(all_released, "100 cycles released slot and kept pool chunks constant");
    check(all_reused,
          "100 cycles reused the same trampoline slot (no pool advance)");
    check(chunks_after_first >= 1, "pool chunk exists after the first cycle");

    HookStats final_stats{};
    ck2se::hook_query_stats(&final_stats);
    check(final_stats.active_hooks == 0, "no active hooks after 100 cycles");
    check(final_stats.trampolines_in_use == 0,
          "no trampoline slots in use after 100 cycles");
}

void run_rehook_test() {
    std::printf("\n[re-hook after full release]\n");

    std::uint8_t saved[32];
    std::memcpy(saved, reinterpret_cast<const void*>(&calculate), sizeof(saved));

    HookHandle first{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&calculate_detour),
                                     &first),
                 HookResult::Ok, "first install for the patch snapshot");
    std::uint8_t first_patch[5];
    std::memcpy(first_patch, reinterpret_cast<const void*>(&calculate),
                sizeof(first_patch));
    std::uint8_t first_stub[16];
    std::memcpy(first_stub, first.trampoline, sizeof(first_stub));
    check(first_patch[0] == 0xE9, "first install wrote a jmp");
    g_calculate_hook = first;
    check_result(ck2se::hook_uninstall(&first), HookResult::Ok,
                 "first install fully released");
    check(std::memcmp(saved, reinterpret_cast<const void*>(&calculate),
                      sizeof(saved)) == 0,
          "the target is back to its original bytes before the re-hook");

    HookHandle second{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&calculate_detour),
                                     &second),
                 HookResult::Ok, "re-hook after full release");
    std::uint8_t second_patch[5];
    std::memcpy(second_patch, reinterpret_cast<const void*>(&calculate),
                sizeof(second_patch));
    check(std::memcmp(first_patch, second_patch, sizeof(first_patch)) == 0,
          "the re-hook patch bytes are identical to the first patch bytes");
    check(second.trampoline == first.trampoline,
          "the re-hook reused the same engine trampoline stub");
    std::uint8_t second_stub[16];
    std::memcpy(second_stub, second.trampoline, sizeof(second_stub));
    check(std::memcmp(first_stub, second_stub, sizeof(first_stub)) == 0,
          "the reused trampoline stub's bytes are identical");
    g_calculate_hook = second;
    check(call_calculate(10) == 1037, "the re-hook detours the target");
    check_result(ck2se::hook_uninstall(&second), HookResult::Ok,
                 "the re-hook uninstalls");
    check(std::memcmp(saved, reinterpret_cast<const void*>(&calculate),
                      sizeof(saved)) == 0,
          "the re-hook also restored the target byte for byte");
}

void run_refusal_tests() {
    std::printf("\n[refusal path]\n");

    HookStats baseline{};
    ck2se::hook_query_stats(&baseline);

    std::uint8_t* page = allocate_executable_page();
    check(page != nullptr, "executable page allocated for refusals");
    if (page == nullptr) {
        return;
    }

    std::memset(page, 0xCC, 256);
    page[0] = 0x62;
    page[1] = 0xF1;
    page[2] = 0x7C;
    page[3] = 0x48;
    page[4] = 0x28;
    page[5] = 0xC8;
    std::uint8_t saved[32];
    std::memcpy(saved, page, sizeof(saved));
    const std::uint64_t hash = fnv1a(page, sizeof(saved));

    HookHandle handle{};
    check_result(ck2se::hook_install(page, reinterpret_cast<void*>(&rel_detour),
                                     &handle),
                 HookResult::RefusedUnknownEncoding,
                 "EVEX entry refused with RefusedUnknownEncoding");
    check(std::memcmp(saved, page, sizeof(saved)) == 0,
          "refused entry: region unchanged byte for byte");
    check(fnv1a(page, sizeof(saved)) == hash,
          "refused entry: region hash unchanged");

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == baseline.active_hooks,
          "refused entry: no hook record consumed");
    check(after.trampolines_in_use == baseline.trampolines_in_use,
          "refused entry: no trampoline slot consumed");

    std::memset(page, 0xCC, 256);
    page[0] = 0xEB;
    page[1] = 0x05;
    std::memcpy(saved, page, sizeof(saved));
    check_result(ck2se::hook_install(page, reinterpret_cast<void*>(&rel_detour),
                                     &handle),
                 HookResult::RefusedUnrelocatable,
                 "jmp rel8 entry refused as unrelocatable");
    check(std::memcmp(saved, page, sizeof(saved)) == 0,
          "unrelocatable entry: region unchanged");

    std::memset(page, 0xCC, 256);
    page[0] = 0xC3;
    std::memcpy(saved, page, sizeof(saved));
    check_result(ck2se::hook_install(page, reinterpret_cast<void*>(&rel_detour),
                                     &handle),
                 HookResult::RefusedTooShort,
                 "ret at entry refused as too short");
    check(std::memcmp(saved, page, sizeof(saved)) == 0,
          "too-short entry: region unchanged");

    check_result(ck2se::hook_install(nullptr, reinterpret_cast<void*>(&rel_detour),
                                     &handle),
                 HookResult::RefusedInvalidArgument,
                 "null target refused");
    check_result(ck2se::hook_install(page, nullptr, &handle),
                 HookResult::RefusedInvalidArgument, "null detour refused");
    check_result(ck2se::hook_query_stats(nullptr),
                 HookResult::RefusedInvalidArgument, "null stats refused");

    VirtualFree(page, 0, MEM_RELEASE);
}

std::uintptr_t g_id_address = 0;

std::uintptr_t test_resolver(std::uint64_t id, void* context) noexcept {
    (void)context;
    return id == 42 ? g_id_address : 0;
}

void run_id_tests() {
    std::printf("\n[install by CK2AL id]\n");

    HookHandle handle{};
    check_result(ck2se::hook_install_by_id(42,
                                           reinterpret_cast<void*>(&calculate_detour),
                                           &handle),
                 HookResult::RefusedNoResolver,
                 "install_by_id without a resolver is refused");

    g_id_address = reinterpret_cast<std::uintptr_t>(&calculate);
    check_result(ck2se::hook_set_address_resolver(&test_resolver, nullptr),
                 HookResult::Ok, "resolver registered");

    check_result(ck2se::hook_install_by_id(999,
                                           reinterpret_cast<void*>(&calculate_detour),
                                           &handle),
                 HookResult::RefusedUnresolvedId,
                 "unknown id is refused");

    const HookResult installed = ck2se::hook_install_by_id(
        42, reinterpret_cast<void*>(&calculate_detour), &handle);
    check_result(installed, HookResult::Ok, "install_by_id resolves and hooks");
    if (installed == HookResult::Ok) {
        check(handle.id == 42, "handle records the CK2AL id");
        g_calculate_hook = handle;
        check(call_calculate(10) == 1037, "id hook detours the function");
        check_result(ck2se::hook_uninstall(&handle), HookResult::Ok,
                     "uninstall the id hook");
    }

    check_result(ck2se::hook_set_address_resolver(nullptr, nullptr),
                 HookResult::Ok, "resolver removed");
    check_result(ck2se::hook_install_by_id(42,
                                           reinterpret_cast<void*>(&calculate_detour),
                                           &handle),
                 HookResult::RefusedNoResolver,
                 "resolver removal takes effect");
}


int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static_assert(std::is_standard_layout_v<HookHandle>);
    static_assert(std::is_trivially_copyable_v<HookHandle>);
    static_assert(std::is_standard_layout_v<HookStats>);
    static_assert(std::is_trivially_copyable_v<HookStats>);
    static_assert(std::is_standard_layout_v<HookResult>);
    static_assert(std::is_trivially_copyable_v<HookResult>);

    std::printf("CK2SE hook engine test\n");
    run_decoder_tests();
    run_local_function_test();
    run_rip_relative_test();
    run_rel32_test();
    run_cycle_test();
    run_rehook_test();
    run_refusal_tests();
    run_id_tests();
    run_sharing_tests();
    run_live_second_listener_test();
    run_fault_attribution_test();
    run_managed_exception_test();
    run_fault_context_test();
    run_fault_site_classification_test();
    run_original_fault_test();
    run_single_listener_fault_test();
    run_lone_deep_guard_test();
    run_guard_budget_test();
    run_gate_drain_test();
    run_concurrency_test();
    run_concurrency_fault_test();
    run_dispatch_cost_benchmark();

    std::printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
