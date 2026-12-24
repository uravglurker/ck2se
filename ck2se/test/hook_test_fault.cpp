#include "hook_test_fixture.h"

volatile int g_share_a_calls = 0;
volatile int g_share_b_calls = 0;
volatile int g_share_fault_input = 0;
volatile int g_fault_reports = 0;
volatile unsigned long g_last_fault_code = 0;
volatile unsigned long g_last_fault_token = 0;
volatile int g_last_fault_continued = -1;
volatile void* g_last_fault_context = nullptr;
ck2se::HookFaultDetails g_last_fault{};

HookHandle g_share_a_hook{};
HookHandle g_share_b_hook{};


constexpr std::uintptr_t kFaultFunctionWindow = 0x200;

bool instruction_inside(const ck2se::HookFaultDetails& fault,
                        const void* function) noexcept {
    const auto instruction = reinterpret_cast<std::uintptr_t>(fault.instruction);
    const auto entry = reinterpret_cast<std::uintptr_t>(function);
    return instruction >= entry && instruction < entry + kFaultFunctionWindow;
}

void fault_reporter(void* context, const ck2se::HookFaultDetails& fault,
                    bool chain_continues) noexcept {
    ++g_fault_reports;
    g_last_fault = fault;
    g_last_fault_token = fault.token;
    g_last_fault_code = fault.exceptionCode;
    g_last_fault_continued = chain_continues ? 1 : 0;
    g_last_fault_context = context;
}

__declspec(noinline) int share_a_detour(int x) {
    ++g_share_a_calls;

    if (x == g_share_fault_input) {
        volatile int* nowhere = nullptr;
        *nowhere = 1;
    }
    const IntFn next = ck2se::hook_original<IntFn>(g_share_a_hook);
    return next(x) + 1000;
}

__declspec(noinline) int share_b_detour(int x) {
    ++g_share_b_calls;
    const IntFn next = ck2se::hook_original<IntFn>(g_share_b_hook);
    return next(x) * 2;
}

volatile int g_fault_l1_calls = 0;
volatile int g_fault_l2_calls = 0;
volatile int g_fault_l3_calls = 0;
volatile int g_fault_input = -1;

HookHandle g_fault_l1_hook{};
HookHandle g_fault_l2_hook{};
HookHandle g_fault_l3_hook{};

__declspec(noinline) int fault_l1_detour(int x) {
    ++g_fault_l1_calls;
    return ck2se::hook_original<IntFn>(g_fault_l1_hook)(x);
}

__declspec(noinline) int fault_l2_detour(int x) {
    ++g_fault_l2_calls;
    if (x == g_fault_input) {
        volatile int* nowhere = nullptr;
        *nowhere = 1;
    }
    return ck2se::hook_original<IntFn>(g_fault_l2_hook)(x);
}

__declspec(noinline) int fault_l3_detour(int x) {
    ++g_fault_l3_calls;
    return ck2se::hook_original<IntFn>(g_fault_l3_hook)(x);
}

volatile LONG g_conc_stop = 0;
volatile LONG g_conc_faults = 0;
volatile LONG64 g_conc_calls = 0;
volatile LONG64 g_conc_wrong = 0;
volatile LONG64 g_conc_a_calls = 0;
volatile LONG64 g_conc_b_calls = 0;
volatile LONG64 g_conc_c_calls = 0;
volatile LONG64 g_conc_target_calls = 0;
volatile LONG64 g_conc_expected = 0;
void* volatile g_conc_a_next = nullptr;
void* volatile g_conc_b_next = nullptr;
void* volatile g_conc_c_next = nullptr;

void conc_fault_reporter(void*, const ck2se::HookFaultDetails&, bool) noexcept {
    InterlockedIncrement(&g_conc_faults);
}

__declspec(noinline) int conc_target(int) {
    return static_cast<int>(InterlockedIncrement64(&g_conc_target_calls));
}

__declspec(noinline) int conc_call_through(void* volatile* slot, int x) {
    void* next = InterlockedCompareExchangePointer(slot, nullptr, nullptr);
    if (next == nullptr) return x;
    return reinterpret_cast<IntFn>(next)(x);
}

__declspec(noinline) int conc_a_detour(int x) {
    InterlockedIncrement64(&g_conc_a_calls);
    return conc_call_through(&g_conc_a_next, x);
}

__declspec(noinline) int conc_b_detour(int x) {
    InterlockedIncrement64(&g_conc_b_calls);
    return conc_call_through(&g_conc_b_next, x);
}

__declspec(noinline) int conc_c_detour(int x) {
    InterlockedIncrement64(&g_conc_c_calls);
    return conc_call_through(&g_conc_c_next, x);
}

DWORD WINAPI conc_worker(void*) {
    volatile IntFn fn = &conc_target;
    long long expected =
        static_cast<long long>(InterlockedCompareExchange64(&g_conc_expected, 0, 0)) + 1;
    while (InterlockedCompareExchange(&g_conc_stop, 1, 1) == 0) {
        const int result = fn(5);
        InterlockedIncrement64(&g_conc_calls);
        if (static_cast<long long>(result) != expected) {
            InterlockedIncrement64(&g_conc_wrong);
        }
        ++expected;
    }
    return 0;
}

void run_sharing_tests() {
    std::printf("\n[sharing: one target, two listeners]\n");

    std::uint8_t saved[32];
    std::memcpy(saved, reinterpret_cast<const void*>(&calculate), sizeof(saved));
    const std::uint64_t saved_hash =
        fnv1a(reinterpret_cast<const void*>(&calculate), sizeof(saved));

    HookStats before{};
    ck2se::hook_query_stats(&before);
    const std::uint32_t chunks_before = before.pool_chunks;
    const std::uint32_t slots_before = before.trampolines_in_use;

    ck2se::hook_set_fault_reporter(&fault_reporter, nullptr);

    HookHandle a{};
    HookHandle b{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&share_a_detour), &a),
                 HookResult::Ok, "listener A installs and patches the target");
    if (a.token == 0) {
        return;
    }
    g_share_a_hook = a;

    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&share_b_detour), &b),
                 HookResult::Ok, "listener B installs on the same target");
    g_share_b_hook = b;

    check(a.token != b.token, "each listener gets its own token");
    check(a.trampoline != b.trampoline, "each listener gets its own trampoline");
    check(a.target == b.target, "both handles name the same target");

    HookStats shared{};
    ck2se::hook_query_stats(&shared);
    check(shared.active_hooks == before.active_hooks + 2,
          "two listeners are active");
    check(shared.trampolines_in_use == slots_before + 1,
          "the target has ONE trampoline slot, not one per listener");
    check(shared.pool_chunks == chunks_before,
          "the second install allocated no second pool chunk");
    check(reinterpret_cast<const std::uint8_t*>(&calculate)[0] == 0xE9,
          "the target is patched exactly once");

    g_share_a_calls = 0;
    g_share_b_calls = 0;
    g_calculate_calls = 0;
    check(call_calculate(10) == (37 * 2) + 1000,
          "dispatch runs A then B then the original");
    check(g_share_a_calls == 1 && g_share_b_calls == 1,
          "each listener ran exactly once");
    check(g_calculate_calls == 1,
          "the original ran exactly once, not once per listener");

    g_calculate_calls = 0;
    check(ck2se::hook_original<IntFn>(a)(10) == 37 * 2,
          "A's trampoline runs the later listener");
    check(ck2se::hook_original<IntFn>(b)(10) == 37,
          "B's trampoline runs the original");
    check(g_calculate_calls == 2, "two direct trampoline calls ran the original twice");

    g_share_a_calls = 0;
    g_share_b_calls = 0;
    g_calculate_calls = 0;
    g_fault_reports = 0;
    g_share_fault_input = 12;
    const int faulted_result = call_calculate(12);
    g_share_fault_input = 0;
    check(faulted_result == (12 * 3 + 7) * 2,
          "a faulting listener is skipped and the chain continues");
    check(g_share_b_calls == 1, "the other listener ran after the fault");
    check(g_calculate_calls == 1, "the original ran once after the fault");
    check(g_fault_reports == 1, "the fault reporter saw the access violation");
    check(g_last_fault_code == 0xC0000005ul,
          "the reported code is the access violation");
    check(g_last_fault_continued == 1,
          "the reporter was told the call is skipped and the chain continues");

    check(instruction_inside(g_last_fault, reinterpret_cast<const void*>(&share_a_detour)),
          "the reported instruction lies inside the faulting detour");
    check(g_last_fault.instruction != g_last_fault.target,
          "the reported instruction is not the hop target (a dropped field would be)");
    check(g_last_fault.access == ck2se::HookFaultAccess::Write,
          "the report says the faulting instruction wrote");
    check(g_last_fault.accessed == nullptr,
          "the report names the accessed address (here, null)");
    check(g_last_fault.site == ck2se::HookFaultSite::HostModule,
          "the fault site is classified as the host image");
    check(g_last_fault.module[0] != '\0' && g_last_fault.moduleOffset != 0,
          "the report names the owning module and the instruction's offset in it");

    bool catch_works = false;
    try {
        throw 7;
    } catch (int value) {
        catch_works = (value == 7);
    }
    check(catch_works, "an ordinary throw/catch still works after containment");

    check_result(ck2se::hook_uninstall(&a), HookResult::Ok,
                 "listener A uninstalls");
    check(reinterpret_cast<const std::uint8_t*>(&calculate)[0] == 0xE9,
          "the patch is still there after one listener leaves");

    HookStats one_left{};
    ck2se::hook_query_stats(&one_left);
    check(one_left.active_hooks == before.active_hooks + 1,
          "one listener remains");
    check(one_left.trampolines_in_use == slots_before + 1,
          "the trampoline slot is still in use");

    g_share_b_calls = 0;
    g_calculate_calls = 0;
    check(call_calculate(10) == 74, "the remaining listener still fires");
    check(g_share_b_calls == 1 && g_calculate_calls == 1,
          "only the remaining listener and the original ran");
    check_result(ck2se::hook_uninstall(&a), HookResult::NotHooked,
                 "uninstalling A twice reports NotHooked");

    check_result(ck2se::hook_uninstall(&b), HookResult::Ok,
                 "listener B uninstalls");
    check(std::memcmp(saved, reinterpret_cast<const void*>(&calculate),
                      sizeof(saved)) == 0,
          "the target is byte-identical to the pre-patch copy");
    check(saved_hash ==
              fnv1a(reinterpret_cast<const void*>(&calculate), sizeof(saved)),
          "the target's hash matches the pre-patch copy");

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "no listener left behind");
    check(after.trampolines_in_use == slots_before,
          "the trampoline slot returned to the pool");

    g_calculate_calls = 0;
    g_share_b_calls = 0;
    check(call_calculate(10) == 37, "the original is back after the last uninstall");
    check(g_share_b_calls == 0 && g_calculate_calls == 1,
          "no listener runs after the last uninstall");

    HookHandle a_again{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&share_a_detour),
                                     &a_again),
                 HookResult::Ok, "reinstall after the target was restored");
    g_share_a_hook = a_again;
    check_result(ck2se::hook_uninstall(&a), HookResult::NotHooked,
                 "the old A handle cannot remove the new listener");
    check_result(ck2se::hook_uninstall(&a_again), HookResult::Ok,
                 "the new handle uninstalls");

    HookHandle first{};
    HookHandle duplicate{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&share_a_detour),
                                     &first),
                 HookResult::Ok, "install the same detour once");
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&share_a_detour),
                                     &duplicate),
                 HookResult::RefusedAlreadyHooked,
                 "the same detour on the same target is refused");
    check_result(ck2se::hook_uninstall(&first), HookResult::Ok,
                 "uninstall the single listener");

    std::printf("\n[sharing: by id and by address]\n");
    g_id_address = reinterpret_cast<std::uintptr_t>(&calculate);
    check_result(ck2se::hook_set_address_resolver(&test_resolver, nullptr),
                 HookResult::Ok, "resolver registered for mixed sharing");
    HookHandle by_id{};
    HookHandle by_address{};
    check_result(ck2se::hook_install_by_id(42,
                                           reinterpret_cast<void*>(&share_a_detour),
                                           &by_id),
                 HookResult::Ok, "listener by id installs");
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&share_b_detour),
                                     &by_address),
                 HookResult::Ok, "listener by address joins the same target");
    g_share_a_hook = by_id;
    g_share_b_hook = by_address;
    check(by_id.id == 42 && by_address.id == 0,
          "the by-id handle carries the id, the by-address handle carries 0");
    g_share_a_calls = 0;
    g_share_b_calls = 0;
    g_calculate_calls = 0;
    check(call_calculate(10) == (37 * 2) + 1000,
          "mixed by-id/by-address listeners both run in order");
    check(g_share_a_calls == 1 && g_share_b_calls == 1 &&
              g_calculate_calls == 1,
          "mixed sharing ran each listener once and the original once");
    check_result(ck2se::hook_uninstall(&by_id), HookResult::Ok,
                 "the by-id listener uninstalls");
    check(reinterpret_cast<const std::uint8_t*>(&calculate)[0] == 0xE9,
          "the by-address listener keeps the patch after the by-id one leaves");
    check_result(ck2se::hook_uninstall(&by_address), HookResult::Ok,
                 "the by-address listener uninstalls");
    check(std::memcmp(saved, reinterpret_cast<const void*>(&calculate),
                      sizeof(saved)) == 0,
          "mixed sharing restored the target byte for byte");
    ck2se::hook_set_address_resolver(nullptr, nullptr);

    ck2se::hook_set_fault_reporter(nullptr, nullptr);

    HookStats final_stats{};
    ck2se::hook_query_stats(&final_stats);
    check(final_stats.active_hooks == before.active_hooks,
          "sharing left no active listeners behind");
    check(final_stats.trampolines_in_use == slots_before,
          "sharing left no trampoline slot behind");
}

constexpr int kLiveArgA = 0x11;
constexpr int kLiveArgB = 0x22;
constexpr int kLiveArgC = 0x33;
constexpr int kLiveArgD = 0x44;
constexpr double kLiveArgE = 5.5;
constexpr double kLiveArgF = 6.5;
constexpr long long kLiveArgsOk = 7;
constexpr long long kLiveArgsWrong = 99;

using LiveFn = long long (*)(int, int, int, int, double, double);

volatile LONG64 g_live_stop = 0;
volatile LONG64 g_live_calls = 0;
volatile LONG64 g_live_wrong = 0;
volatile LONG64 g_live_bad_args = 0;
volatile LONG64 g_live_target_calls = 0;
volatile LONG64 g_live_expect = 0;
volatile LONG64 g_live_a_calls = 0;
volatile LONG64 g_live_b_calls = 0;

__declspec(noinline) long long live_target(int a, int b, int c, int d, double e,
                                           double f) {
    volatile int v0 = a + 1;
    volatile int v1 = v0 * 3 + b;
    volatile int v2 = v1 ^ (c << 2);
    volatile int v3 = v2 + d * 5;
    volatile int v4 = v3 - a * 7;
    volatile int v5 = v4 + b * 11;
    volatile int v6 = v5 ^ (c + d);
    volatile int v7 = v6 + v0 + v1 + v2 + v3;
    volatile double v8 = e * 2.0 + f;
    volatile double v9 = v8 - e;
    (void)v7;
    (void)v9;
    const bool args_ok = (a == kLiveArgA && b == kLiveArgB && c == kLiveArgC &&
                          d == kLiveArgD && e == kLiveArgE && f == kLiveArgF);
    if (!args_ok) {
        InterlockedIncrement64(&g_live_bad_args);
    }
    const long long index = InterlockedIncrement64(&g_live_target_calls);
    return index * 1000 + (args_ok ? kLiveArgsOk : kLiveArgsWrong);
}

HookHandle g_live_a_hook{};
HookHandle g_live_b_hook{};

__declspec(noinline) long long live_a_detour(int a, int b, int c, int d, double e,
                                             double f) {
    InterlockedIncrement64(&g_live_a_calls);
    return ck2se::hook_original<LiveFn>(g_live_a_hook)(a, b, c, d, e, f);
}

__declspec(noinline) long long live_b_detour(int a, int b, int c, int d, double e,
                                             double f) {
    InterlockedIncrement64(&g_live_b_calls);
    return ck2se::hook_original<LiveFn>(g_live_b_hook)(a, b, c, d, e, f);
}

DWORD WINAPI live_worker(void*) {
    volatile LiveFn fn = &live_target;
    long long expected =
        InterlockedCompareExchange64(&g_live_expect, 0, 0) + 1;
    while (InterlockedCompareExchange64(&g_live_stop, 1, 1) == 0) {
        const long long result = fn(kLiveArgA, kLiveArgB, kLiveArgC, kLiveArgD,
                                    kLiveArgE, kLiveArgF);
        InterlockedIncrement64(&g_live_calls);
        if (result != expected * 1000 + kLiveArgsOk) {
            InterlockedIncrement64(&g_live_wrong);
        }
        ++expected;
    }
    return 0;
}

void run_live_second_listener_test() {
    std::printf("\n[sharing: a second identity joins while the target is being called]\n");

    HookStats before{};
    ck2se::hook_query_stats(&before);

    const ULONGLONG start = GetTickCount64();
    HookHandle a{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&live_target),
                                     reinterpret_cast<void*>(&live_a_detour), &a),
                 HookResult::Ok, "first identity installs on the idle target");
    if (a.token == 0) {
        return;
    }
    g_live_a_hook = a;

    g_live_target_calls = 0;
    g_live_bad_args = 0;
    check(live_target(kLiveArgA, kLiveArgB, kLiveArgC, kLiveArgD, kLiveArgE,
                      kLiveArgF) == 1000 + kLiveArgsOk,
          "sole listener: the original ran once with every argument intact");

    g_live_stop = 0;
    g_live_calls = 0;
    g_live_wrong = 0;
    g_live_bad_args = 0;
    g_live_a_calls = 0;
    g_live_b_calls = 0;
    const long long expect_start = g_live_target_calls;
    g_live_expect = expect_start;

    HANDLE worker = CreateThread(nullptr, 0, &live_worker, nullptr, 0, nullptr);
    check(worker != nullptr, "worker thread created");
    if (worker == nullptr) {
        ck2se::hook_uninstall(&a);
        return;
    }

    const ULONGLONG warm_deadline = GetTickCount64() + 5000;
    while (g_live_calls < 2000 && GetTickCount64() < warm_deadline) {
        Sleep(0);
    }
    const long long warm_calls = g_live_calls;
    check(warm_calls >= 2000, "the worker hammered the single-listener path");
    check(g_live_wrong == 0, "sole listener under load: every call returned its own index");
    check(g_live_bad_args == 0,
          "sole listener under load: every argument reached the original intact");

    const long long calls_at_join = g_live_calls;
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&live_target),
                                     reinterpret_cast<void*>(&live_b_detour), &g_live_b_hook),
                 HookResult::Ok, "second identity joins the live target");
    check(reinterpret_cast<const std::uint8_t*>(&live_target)[0] == 0xE9,
          "the join did not write a second patch at the target");

    const ULONGLONG shared_deadline = GetTickCount64() + 5000;
    while (g_live_calls < calls_at_join + 20000 && GetTickCount64() < shared_deadline) {
        Sleep(0);
    }
    const long long shared_calls = g_live_calls - calls_at_join;

    check(shared_calls >= 20000, "the worker kept calling through the shared chain");
    check(g_live_wrong == 0,
          "shared: every call returned the original's own index (no skip, no double run)");
    check(g_live_bad_args == 0,
          "shared: every argument reached the original intact (rcx, rdx, r8, r9, xmm)");
    check(g_live_a_calls > 0 && g_live_b_calls > 0,
          "shared: both identities ran");

    const long long calls_before_leave = g_live_calls;
    check_result(ck2se::hook_uninstall(&g_live_b_hook), HookResult::Ok,
                 "second identity leaves the live target");
    const ULONGLONG left_deadline = GetTickCount64() + 5000;
    while (g_live_calls < calls_before_leave + 5000 && GetTickCount64() < left_deadline) {
        Sleep(0);
    }
    const long long left_calls = g_live_calls - calls_before_leave;

    check(left_calls >= 5000, "the worker kept calling after the second identity left");
    check(g_live_wrong == 0,
          "after the unlink: every call returned the original's own index");
    check(g_live_bad_args == 0, "after the unlink: every argument still arrived intact");

    InterlockedExchange64(&g_live_stop, 1);
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);

    check(g_live_target_calls - expect_start == g_live_calls,
          "across all three phases: the original ran exactly once per call");

    g_live_target_calls = 100;
    const long long via_entry = live_target(kLiveArgA, kLiveArgB, kLiveArgC, kLiveArgD,
                                            kLiveArgE, kLiveArgF);
    check(via_entry == 101 * 1000 + kLiveArgsOk,
          "after the worker stops: one call through the entry returns the right value");
    g_live_b_hook = HookHandle{};
    const long long via_trampoline =
        ck2se::hook_original<LiveFn>(a)(kLiveArgA, kLiveArgB, kLiveArgC, kLiveArgD,
                                        kLiveArgE, kLiveArgF);
    check(via_trampoline == 102 * 1000 + kLiveArgsOk,
          "the remaining listener's trampoline reaches the original with the arguments intact");

    std::printf("  ...  %lld calls total (%lld sole, %lld shared, %lld after the leave) "
                "in %llu ms, wrong %lld, bad args %lld\n",
                static_cast<long long>(g_live_calls), warm_calls, shared_calls, left_calls,
                static_cast<unsigned long long>(GetTickCount64() - start),
                static_cast<long long>(g_live_wrong),
                static_cast<long long>(g_live_bad_args));

    g_live_bad_args = 0;
    check_result(ck2se::hook_uninstall(&a), HookResult::Ok, "the last listener uninstalls");
    g_live_target_calls = 200;
    check(live_target(kLiveArgA, kLiveArgB, kLiveArgC, kLiveArgD, kLiveArgE,
                      kLiveArgF) == 201 * 1000 + kLiveArgsOk,
          "the restored target answers with its original code and value");
    check(g_live_bad_args == 0, "the restored target sees its arguments intact");
}

void run_fault_attribution_test() {
    std::printf("\n[fault attribution: three listeners, the middle one faults]\n");

    HookStats before{};
    ck2se::hook_query_stats(&before);

    check_result(ck2se::hook_set_fault_reporter(&fault_reporter, nullptr),
                 HookResult::Ok, "fault reporter registered");
    HookHandle l1{};
    HookHandle l2{};
    HookHandle l3{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&fault_l1_detour), &l1),
                 HookResult::Ok, "listener 1 installs");
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&fault_l2_detour), &l2),
                 HookResult::Ok, "listener 2 installs");
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&fault_l3_detour), &l3),
                 HookResult::Ok, "listener 3 installs");
    if (l1.token == 0 || l2.token == 0 || l3.token == 0) {
        return;
    }
    g_fault_l1_hook = l1;
    g_fault_l2_hook = l2;
    g_fault_l3_hook = l3;

    g_fault_l1_calls = 0;
    g_fault_l2_calls = 0;
    g_fault_l3_calls = 0;
    g_calculate_calls = 0;
    g_fault_reports = 0;
    g_last_fault_token = 0;
    g_fault_input = 77;

    const int result = call_calculate(77);
    g_fault_input = -1;

    check(result == 77 * 3 + 7, "the chain continues past the faulting listener");
    check(g_fault_l1_calls == 1,
          "listener 1 ran once - recovery did not re-run it");
    check(g_fault_l2_calls == 1, "listener 2 was entered once");
    check(g_fault_l3_calls == 1, "listener 3 ran after the fault");
    check(g_calculate_calls == 1, "the original ran exactly once");
    check(g_fault_reports == 1, "the fault was reported once");
    check(g_last_fault_code == 0xC0000005ul,
          "the reported code is the access violation");
    check(g_last_fault_token == l2.token,
          "the report names listener 2's token, not listener 1's");
    check(instruction_inside(g_last_fault, reinterpret_cast<const void*>(&fault_l2_detour)),
          "the reported instruction lies inside the faulting listener 2 detour");
    check(g_last_fault.instruction != g_last_fault.target,
          "the reported instruction is not the hop target");
    check(g_last_fault.access == ck2se::HookFaultAccess::Write &&
              g_last_fault.accessed == nullptr,
          "the report names a write to the null address");

    g_fault_l1_calls = 0;
    g_fault_l2_calls = 0;
    g_fault_l3_calls = 0;
    g_calculate_calls = 0;
    g_fault_reports = 0;
    check(call_calculate(10) == 37, "the chain returns the original's value");
    check(g_fault_l1_calls == 1 && g_fault_l2_calls == 1 &&
              g_fault_l3_calls == 1 && g_calculate_calls == 1,
          "no fault: three listeners and the original ran exactly once each");
    check(g_fault_reports == 0, "no fault, no report");

    check_result(ck2se::hook_uninstall(&l1), HookResult::Ok,
                 "listener 1 uninstalls");
    check_result(ck2se::hook_uninstall(&l2), HookResult::Ok,
                 "listener 2 uninstalls");
    check_result(ck2se::hook_uninstall(&l3), HookResult::Ok,
                 "listener 3 uninstalls");
    ck2se::hook_set_fault_reporter(nullptr, nullptr);

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "fault attribution left no listeners behind");
    check(after.trampolines_in_use == before.trampolines_in_use,
          "fault attribution left no trampoline slot behind");
}


constexpr DWORD kManagedDispatchCode = 0xE06D7363ul;
constexpr DWORD kClrDispatchCode = 0xE0434352ul;
constexpr ULONG_PTR kEhMagicNumber = 0x19930520ull;

struct ManagedTypeDescriptor {
    void* vftable;
    void* spare;
    char name[24];
};
struct ManagedCatchableType {
    std::uint32_t properties;
    std::uint32_t type;
    std::uint32_t pmfn_catch;
    std::uint32_t ext_catch;
};
struct ManagedCatchableArray {
    std::int32_t count;
    std::uint32_t types[1];
};
struct ManagedThrowInfo {
    std::uint32_t attributes;
    std::uint32_t pmfn_unwind;
    std::uint32_t forward_compat;
    std::uint32_t catchable_array;
};

ManagedTypeDescriptor g_clr_type{nullptr, nullptr, ".PEAVCLRException@@"};
ManagedCatchableType g_clr_catchable{0, 0, 0, 0};
ManagedCatchableArray g_clr_catchable_array{1, {0}};
ManagedThrowInfo g_clr_throw_info{0, 0, 0, 0};
int g_clr_object = 0;
const char* g_clr_type_name = ".PEAVCLRException@@";

void raise_clr_dispatch(DWORD code) {
    std::snprintf(g_clr_type.name, sizeof(g_clr_type.name), "%s", g_clr_type_name);
    const auto base =
        reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    g_clr_catchable.type = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&g_clr_type) - base);
    g_clr_catchable_array.types[0] = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&g_clr_catchable) - base);
    g_clr_throw_info.catchable_array = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&g_clr_catchable_array) - base);
    ULONG_PTR arguments[4] = {
        kEhMagicNumber,
        reinterpret_cast<ULONG_PTR>(&g_clr_object),
        reinterpret_cast<ULONG_PTR>(&g_clr_throw_info),
        static_cast<ULONG_PTR>(base),
    };
    RaiseException(code, EXCEPTION_NONCONTINUABLE, 4, arguments);
}

volatile int g_managed_l1_calls = 0;
volatile int g_managed_l2_calls = 0;
volatile int g_managed_catches = 0;
volatile int g_managed_fault_input = -1;
volatile int g_managed_native_throw = 0;
volatile int g_native_cpp_catches = 0;
volatile DWORD g_managed_dispatch = kManagedDispatchCode;
HookHandle g_managed_l1_hook{};
HookHandle g_managed_l2_hook{};

__declspec(noinline) int managed_target(int x) { return x * 3 + 7; }

int call_managed(int x) {
    volatile IntFn fn = &managed_target;
    return fn(x);
}

void native_throw_and_catch() {
    try {
        throw std::runtime_error("a native detour throw");
    } catch (const std::exception&) {
        ++g_native_cpp_catches;
    }
}

__declspec(noinline) int managed_l1_detour(int x) {
    ++g_managed_l1_calls;
    return ck2se::hook_original<IntFn>(g_managed_l1_hook)(x) + 10;
}

__declspec(noinline) int managed_l2_detour(int x) {
    ++g_managed_l2_calls;
    __try {
        raise_clr_dispatch(g_managed_dispatch);
    } __except (GetExceptionCode() == g_managed_dispatch
                    ? EXCEPTION_EXECUTE_HANDLER
                    : EXCEPTION_CONTINUE_SEARCH) {
        ++g_managed_catches;
    }
    if (g_managed_native_throw != 0) {
        native_throw_and_catch();
    }
    if (x == g_managed_fault_input) {
        volatile int* nowhere = nullptr;
        *nowhere = 1;
    }
    return ck2se::hook_original<IntFn>(g_managed_l2_hook)(x) + 1;
}

void run_managed_exception_test() {
    std::printf("\n[managed dispatch: the CLR's exception is not a detour fault]\n");

    HookStats before{};
    ck2se::hook_query_stats(&before);

    HookHandle l1{};
    HookHandle l2{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&managed_target),
                                     reinterpret_cast<void*>(&managed_l1_detour), &l1),
                 HookResult::Ok, "listener 1 installs on the managed target");
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&managed_target),
                                     reinterpret_cast<void*>(&managed_l2_detour), &l2),
                 HookResult::Ok, "listener 2 installs on the managed target");
    if (l1.token == 0 || l2.token == 0) {
        return;
    }
    g_managed_l1_hook = l1;
    g_managed_l2_hook = l2;

    check_result(ck2se::hook_set_fault_reporter(&fault_reporter, nullptr),
                 HookResult::Ok, "fault reporter registered");

    g_managed_l1_calls = 0;
    g_managed_l2_calls = 0;
    g_managed_catches = 0;
    g_managed_fault_input = -1;
    g_managed_dispatch = kManagedDispatchCode;
    g_fault_reports = 0;
    g_last_fault_code = 0;
    g_last_fault_continued = -1;

    const int result = call_managed(7);
    const int dispatch_reports = g_fault_reports;
    check(g_managed_catches == 1,
          "the detour's handler caught the CLR's managed dispatch");
    check(g_fault_reports == 0,
          "the managed dispatch was not reported as a detour fault");
    check(g_last_fault_continued == -1,
          "the reporter was never told the call cannot continue");
    check(result == 7 * 3 + 7 + 10 + 1,
          "the detour finished its frame and the chain returned the computed value");
    check(g_managed_l1_calls == 1 && g_managed_l2_calls == 1,
          "both listeners ran exactly once across the managed dispatch");

    g_managed_catches = 0;
    g_managed_dispatch = kClrDispatchCode;
    g_fault_reports = 0;
    const int legacy = call_managed(7);
    check(g_managed_catches == 1, "a 0xE0434352 CLR dispatch is caught in the detour");
    check(g_fault_reports == 0, "a 0xE0434352 CLR dispatch is not reported as a fault");
    check(legacy == result, "the legacy dispatch leaves the chain's answer unchanged");
    g_managed_dispatch = kManagedDispatchCode;

    g_managed_catches = 0;
    g_clr_type_name = ".PEAVException@@";
    g_fault_reports = 0;
    g_last_fault_continued = -1;
    const int dotnet10 = call_managed(7);
    check(g_managed_catches == 1,
          "a 0xE06D7363 record naming .PEAVException@@ is caught in the detour");
    check(g_fault_reports == 0,
          "the .NET 10 record is not reported as a native C++ throw");
    check(dotnet10 == result, "the .NET 10 record leaves the chain's answer unchanged");
    g_clr_type_name = ".PEAVCLRException@@";

    const bool dispatch_passed = (dispatch_reports == 0);
    if (dispatch_passed) {
        g_managed_l1_calls = 0;
        g_managed_l2_calls = 0;
        g_managed_catches = 0;
        g_managed_fault_input = 7;
        g_fault_reports = 0;
        g_last_fault_code = 0;
        g_last_fault_continued = -1;
        const int faulted = call_managed(7);
        g_managed_fault_input = -1;
        check(g_managed_catches == 1,
              "the managed dispatch was handled before the real fault");
        check(g_fault_reports == 1,
              "the real fault after the dispatch was reported once");
        check(g_last_fault_code == 0xC0000005ul,
              "the real fault is the access violation, not the managed dispatch");
        check(g_last_fault_continued == 1,
              "the real fault is contained and the chain continues");
        check(faulted == 7 * 3 + 7 + 10,
              "the faulting listener was skipped after the managed dispatch");

        g_managed_catches = 0;
        g_native_cpp_catches = 0;
        g_managed_native_throw = 1;
        g_fault_reports = 0;
        g_last_fault_code = 0;
        g_last_fault_continued = -1;
        const int native = call_managed(7);
        g_managed_native_throw = 0;
        check(g_native_cpp_catches == 1,
              "the native C++ throw was caught by the C++ runtime");
        check(g_fault_reports == 1,
              "the native C++ throw was reported once, not passed through as managed");
        check(g_last_fault_code == 0xE06D7363ul,
              "the report names the C++ exception code");
        check(g_last_fault_continued == 0,
              "a native throw is still declined as noncontinuable");
        check(native == 7 * 3 + 7 + 10 + 1,
              "the detour's own frame still returned after the native throw");
    } else {
        std::printf("  ...   skipping the post-dispatch fault: the managed dispatch "
                    "already corrupted the hop\n");
    }

    check_result(ck2se::hook_uninstall(&l1), HookResult::Ok,
                 "listener 1 uninstalls");
    check_result(ck2se::hook_uninstall(&l2), HookResult::Ok,
                 "listener 2 uninstalls");
    ck2se::hook_set_fault_reporter(nullptr, nullptr);

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "the managed dispatch test left no listeners behind");
    check(after.trampolines_in_use == before.trampolines_in_use,
          "the managed dispatch test left no trampoline slot behind");
}

volatile int g_ctx_calls_a = 0;
volatile int g_ctx_calls_b = 0;
volatile int g_ctx_fault_input = -1;
HookHandle g_ctx_a_hook{};
HookHandle g_ctx_b_hook{};

__declspec(noinline) int ctx_target(int x) { return x * 3 + 1; }

__declspec(noinline) int ctx_a_detour(int x) {
    ++g_ctx_calls_a;
    if (x == g_ctx_fault_input) {
        volatile int* nowhere = nullptr;
        *nowhere = 1;
    }
    return ck2se::hook_original<IntFn>(g_ctx_a_hook)(x) + 10;
}

__declspec(noinline) int ctx_b_detour(int x) {
    ++g_ctx_calls_b;
    return ck2se::hook_original<IntFn>(g_ctx_b_hook)(x) + 100;
}

void run_fault_context_test() {
    std::printf("\n[fault reporter: the context travels with the listener]\n");
    HookStats before{};
    ck2se::hook_query_stats(&before);
    int reporter_default = 0;
    int listener_a_context = 0;
    int listener_b_context = 0;

    check_result(ck2se::hook_set_fault_reporter(&fault_reporter, &reporter_default),
                 HookResult::Ok, "reporter registered with a default context");

    HookHandle a{};
    HookHandle b{};
    check_result(ck2se::hook_install_with_fault_context(
                     reinterpret_cast<void*>(&ctx_target),
                     reinterpret_cast<void*>(&ctx_a_detour), &listener_a_context, &a),
                 HookResult::Ok, "listener A installs with its own context");
    check_result(ck2se::hook_install_with_fault_context(
                     reinterpret_cast<void*>(&ctx_target),
                     reinterpret_cast<void*>(&ctx_b_detour), &listener_b_context, &b),
                 HookResult::Ok, "listener B installs with a different context");
    if (a.token == 0 || b.token == 0) {
        return;
    }
    g_ctx_a_hook = a;
    g_ctx_b_hook = b;

    g_ctx_calls_a = 0;
    g_ctx_calls_b = 0;
    g_fault_reports = 0;
    g_last_fault_context = nullptr;
    g_ctx_fault_input = 5;
    volatile IntFn fn = &ctx_target;
    const int faulted = fn(5);
    g_ctx_fault_input = -1;

    check(g_fault_reports == 1, "the fault in listener A was reported once");
    check(faulted == 16 + 100,
          "A was skipped and B still ran (the value is B's, over the original)");
    check(g_ctx_calls_a == 1 && g_ctx_calls_b == 1,
          "each listener ran exactly once");
    check(g_last_fault_context == &listener_a_context,
          "the report carries the faulting listener's own context");
    check(g_last_fault_context != &reporter_default,
          "the reporter's default does not override a listener's own context");

    check_result(ck2se::hook_uninstall(&a), HookResult::Ok, "listener A uninstalls");
    check_result(ck2se::hook_uninstall(&b), HookResult::Ok, "listener B uninstalls");

    check_result(ck2se::hook_install(reinterpret_cast<void*>(&ctx_target),
                                     reinterpret_cast<void*>(&ctx_a_detour), &a),
                 HookResult::Ok, "listener A installs without a context");
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&ctx_target),
                                     reinterpret_cast<void*>(&ctx_b_detour), &b),
                 HookResult::Ok, "listener B installs without a context");
    if (a.token == 0 || b.token == 0) {
        return;
    }
    g_ctx_a_hook = a;
    g_ctx_b_hook = b;

    g_fault_reports = 0;
    g_last_fault_context = nullptr;
    g_ctx_fault_input = 5;
    const int faulted_default = fn(5);
    g_ctx_fault_input = -1;

    check(g_fault_reports == 1 && faulted_default == 16 + 100,
          "the contextless listeners fault and continue the same way");
    check(g_last_fault_context == &reporter_default,
          "a listener with no context of its own reports the reporter's default");

    check_result(ck2se::hook_uninstall(&a), HookResult::Ok,
                 "contextless listener A uninstalls");
    check_result(ck2se::hook_uninstall(&b), HookResult::Ok,
                 "contextless listener B uninstalls");
    ck2se::hook_set_fault_reporter(nullptr, nullptr);

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "the context test left no listeners behind");
}


void run_fault_site_classification_test() {
    std::printf("\n[fault site: every classification, not only the injectable one]\n");

    HookHandle handle{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&calculate),
                                     reinterpret_cast<void*>(&calculate_detour), &handle),
                 HookResult::Ok, "site test installs a target to own a displaced window");
    if (handle.token == 0) {
        return;
    }

    const auto* target = reinterpret_cast<const std::uint8_t*>(&calculate);
    check(ck2se::hook_fault_site_of(target + 1, &calculate) ==
              ck2se::HookFaultSite::TargetWindow,
          "an instruction inside the target's displaced window is TargetWindow");
    check(ck2se::hook_fault_site_of(reinterpret_cast<const void*>(&fault_reporter),
                                    &calculate) == ck2se::HookFaultSite::HostModule,
          "an instruction elsewhere in the host image is HostModule");
    check(ck2se::hook_fault_site_of(handle.trampoline, &calculate) ==
              ck2se::HookFaultSite::EngineStub,
          "an instruction in a generated trampoline stub is EngineStub");
    check(ck2se::hook_fault_site_of(reinterpret_cast<const void*>(&GetTickCount),
                                    &calculate) == ck2se::HookFaultSite::OtherModule,
          "an instruction in another module is OtherModule");
    check(ck2se::hook_fault_site_of(
              reinterpret_cast<const void*>(static_cast<std::uintptr_t>(0x10)),
              &calculate) == ck2se::HookFaultSite::Unmapped,
          "an instruction no module owns is Unmapped");
    check(ck2se::hook_fault_site_of(nullptr, &calculate) ==
              ck2se::HookFaultSite::Unknown,
          "a null instruction is Unknown, not a guess");

    check_result(ck2se::hook_uninstall(&handle), HookResult::Ok,
                 "site test uninstalls and restores the target");
}


volatile int g_origfault_calls = 0;
volatile int g_origfault_handled = 0;
volatile int g_origfault_input = -1;
volatile int g_origfault_l1_calls = 0;
volatile int g_origfault_l2_calls = 0;
HookHandle g_origfault_l1{};
HookHandle g_origfault_l2{};

__declspec(noinline) int origfault_target(int x) {
    ++g_origfault_calls;
    if (x == g_origfault_input) {
        __try {
            *static_cast<volatile int*>(nullptr) = 1;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ++g_origfault_handled;
            return -99;
        }
    }
    return x + 5;
}

__declspec(noinline) int origfault_l1_detour(int x) {
    ++g_origfault_l1_calls;
    return ck2se::hook_original<IntFn>(g_origfault_l1)(x);
}

__declspec(noinline) int origfault_l2_detour(int x) {
    ++g_origfault_l2_calls;
    return ck2se::hook_original<IntFn>(g_origfault_l2)(x);
}

void run_original_fault_test() {
    std::printf("\n[original fault: it must propagate, not be contained and re-run]\n");

    HookStats before{};
    ck2se::hook_query_stats(&before);
    ck2se::hook_set_fault_reporter(&fault_reporter, nullptr);

    HookHandle l1{};
    HookHandle l2{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&origfault_target),
                                     reinterpret_cast<void*>(&origfault_l1_detour), &l1),
                 HookResult::Ok, "original-fault listener 1 installs");
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&origfault_target),
                                     reinterpret_cast<void*>(&origfault_l2_detour), &l2),
                 HookResult::Ok, "original-fault listener 2 installs (shared, last)");
    if (l1.token == 0 || l2.token == 0) {
        return;
    }
    g_origfault_l1 = l1;
    g_origfault_l2 = l2;

    volatile IntFn fn = &origfault_target;

    g_origfault_calls = 0;
    g_origfault_handled = 0;
    g_origfault_l1_calls = 0;
    g_origfault_l2_calls = 0;
    g_fault_reports = 0;
    check(fn(10) == 15, "no fault: the original's value reaches the caller");
    check(g_origfault_calls == 1 && g_origfault_l1_calls == 1 &&
              g_origfault_l2_calls == 1,
          "no fault: each listener and the original ran exactly once");

    g_origfault_calls = 0;
    g_origfault_handled = 0;
    g_origfault_l1_calls = 0;
    g_origfault_l2_calls = 0;
    g_fault_reports = 0;
    g_last_fault_token = 0;
    g_origfault_input = 20;
    const int result = fn(20);
    g_origfault_input = -1;

    check(result == -99,
          "the original's own handler value reaches the caller");
    check(g_origfault_calls == 1,
          "the original was entered exactly once - it was not re-run");
    check(g_origfault_handled == 1,
          "the original's own SEH handled the fault (it propagated, not contained)");
    check(g_fault_reports == 0,
          "the fault was not reported as a listener fault");
    check(g_origfault_l1_calls == 1 && g_origfault_l2_calls == 1,
          "each listener still ran exactly once around the original's fault");

    check_result(ck2se::hook_uninstall(&l1), HookResult::Ok,
                 "original-fault listener 1 uninstalls");
    check_result(ck2se::hook_uninstall(&l2), HookResult::Ok,
                 "original-fault listener 2 uninstalls");
    ck2se::hook_set_fault_reporter(nullptr, nullptr);

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "original-fault test left no listeners behind");
    check(after.trampolines_in_use == before.trampolines_in_use,
          "original-fault test left no trampoline slot behind");
}

volatile int g_lone_calls = 0;
volatile int g_lone_fault_input = -1;
HookHandle g_lone_hook{};

__declspec(noinline) int lone_target(int x) { return x * 3 + 7; }

__declspec(noinline) int lone_detour(int x) {
    ++g_lone_calls;
    if (x == g_lone_fault_input) {
        volatile int* nowhere = nullptr;
        *nowhere = 1;
    }
    return ck2se::hook_original<IntFn>(g_lone_hook)(x) + 1000;
}

void run_single_listener_fault_test() {
    std::printf("\n[one listener: its fault is contained like a shared one]\n");

    HookStats before{};
    ck2se::hook_query_stats(&before);
    ck2se::hook_set_fault_reporter(&fault_reporter, nullptr);

    HookHandle lone{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&lone_target),
                                     reinterpret_cast<void*>(&lone_detour), &lone),
                 HookResult::Ok, "the only listener installs on its own target");
    if (lone.token == 0) {
        return;
    }
    g_lone_hook = lone;

    volatile IntFn fn = &lone_target;
    g_lone_calls = 0;
    g_fault_reports = 0;
    check(fn(10) == 10 * 3 + 7 + 1000,
          "no fault: the lone listener runs over the original");

    g_lone_calls = 0;
    g_fault_reports = 0;
    g_last_fault_token = 0;
    g_last_fault_continued = -1;
    g_lone_fault_input = 12;
    const int contained = fn(12);
    g_lone_fault_input = -1;

    check(g_fault_reports == 1,
          "the lone listener's fault was reported exactly once");
    check(contained == 12 * 3 + 7,
          "the lone listener's fault was skipped and the original's value returned");
    check(g_lone_calls == 1,
          "the lone listener was entered once - a contained fault is not re-run");
    check(g_last_fault_code == 0xC0000005ul,
          "the report is the access violation, as for a shared listener");
    check(g_last_fault_token == lone.token,
          "the report carries the lone listener's own token");
    check(g_last_fault_continued == 1,
          "the reporter was told the call is skipped and the chain continues");
    check(instruction_inside(g_last_fault,
                             reinterpret_cast<const void*>(&lone_detour)),
          "the reported instruction lies inside the lone listener's detour");
    check(g_last_fault.site == ck2se::HookFaultSite::HostModule,
          "the lone listener's fault site is classified, not left Unknown");

    check_result(ck2se::hook_uninstall(&lone), HookResult::Ok,
                 "the only listener uninstalls");
    check(fn(10) == 37, "the original is back after the only listener leaves");

    HookHandle lone_orig{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&origfault_target),
                                     reinterpret_cast<void*>(&lone_detour), &lone_orig),
                 HookResult::Ok, "a lone listener installs over a target that can fault");
    if (lone_orig.token == 0) {
        return;
    }
    g_lone_hook = lone_orig;
    volatile IntFn orig = &origfault_target;

    g_origfault_calls = 0;
    g_origfault_handled = 0;
    g_lone_calls = 0;
    g_fault_reports = 0;
    g_origfault_input = 20;
    const int propagated = orig(20);
    g_origfault_input = -1;

    check(propagated == -99 + 1000,
          "the lone listener's original kept its own handler value");
    check(g_origfault_calls == 1,
          "the original was entered once - a lone listener does not re-run it");
    check(g_origfault_handled == 1,
          "the original's own SEH handled it (the last hop was disarmed)");
    check(g_fault_reports == 0,
          "the original's fault was not reported as a listener fault");
    check_result(ck2se::hook_uninstall(&lone_orig), HookResult::Ok,
                 "the lone listener over the faulting target uninstalls");
    ck2se::hook_set_fault_reporter(nullptr, nullptr);

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "the lone-listener test left no listeners behind");
    check(after.trampolines_in_use == before.trampolines_in_use,
          "the lone-listener test left no trampoline slot behind");
}

volatile int g_lone_nest_remaining = 0;
volatile int g_lone_nest_detour_calls = 0;
volatile int g_lone_nest_orig_calls = 0;
volatile int g_lone_nest_fault = 0;
HookHandle g_lone_nest_hook{};

__declspec(noinline) int lone_nest_target(int x) {
    ++g_lone_nest_orig_calls;
    return x + 1;
}

__declspec(noinline) int lone_nest_detour(int x) {
    ++g_lone_nest_detour_calls;
    if (g_lone_nest_remaining == 0 && g_lone_nest_fault != 0) {
        g_lone_nest_fault = 0;
        volatile int* nowhere = nullptr;
        *nowhere = 1;
    }
    int result;
    if (g_lone_nest_remaining > 0) {
        --g_lone_nest_remaining;
        volatile IntFn fn = &lone_nest_target;
        result = fn(x);
        ++g_lone_nest_remaining;
    } else {
        result = ck2se::hook_original<IntFn>(g_lone_nest_hook)(x);
    }
    return result;
}

void run_lone_deep_guard_test() {
    std::printf("\n[lone listener: nesting past the old 128-slot guard budget]\n");

    HookStats before{};
    ck2se::hook_query_stats(&before);

    HookHandle hook{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&lone_nest_target),
                                     reinterpret_cast<void*>(&lone_nest_detour), &hook),
                 HookResult::Ok, "the lone deep listener installs");
    if (hook.token == 0) {
        return;
    }
    g_lone_nest_hook = hook;
    ck2se::hook_set_fault_reporter(&fault_reporter, nullptr);
    volatile IntFn fn = &lone_nest_target;

    constexpr int kDepth = 200;  // 201 lone hops: 73 more than the old 128-slot cap
    g_lone_nest_remaining = kDepth;
    g_lone_nest_detour_calls = 0;
    g_lone_nest_orig_calls = 0;
    g_lone_nest_fault = 0;
    g_fault_reports = 0;

    check(fn(5) == 6, "no fault: the 200-deep lone chain returns the original's value");
    check(g_lone_nest_detour_calls == kDepth + 1,
          "every level entered the lone listener once");
    check(g_lone_nest_orig_calls == 1,
          "the original ran once at the bottom of the lone recursion");
    check(g_fault_reports == 0, "no fault was reported during the deep run");

    g_lone_nest_remaining = kDepth;
    g_lone_nest_detour_calls = 0;
    g_lone_nest_orig_calls = 0;
    g_lone_nest_fault = 1;
    g_fault_reports = 0;
    g_last_fault_token = 0;
    g_last_fault_continued = -1;

    check(fn(5) == 6,
          "a fault at the bottom of the 200-deep lone chain is contained");
    check(g_fault_reports == 1,
          "the deep lone fault was reported exactly once");
    check(g_last_fault_token == hook.token,
          "the deep lone report carries the listener's token");
    check(g_last_fault_continued == 1,
          "the deep lone fault was skipped and the chain continued");
    check(g_lone_nest_orig_calls == 1,
          "the original ran once - the contained level was not re-run");
    check(g_lone_nest_detour_calls == kDepth + 1,
          "the lone listener was entered once per level - contained is not re-run");

    check_result(ck2se::hook_uninstall(&hook), HookResult::Ok,
                 "the lone deep listener uninstalls");
    ck2se::hook_set_fault_reporter(nullptr, nullptr);
    check(fn(5) == 6, "the original is back after the lone deep listener leaves");

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "the lone deep test left no listeners behind");
    check(after.trampolines_in_use == before.trampolines_in_use,
          "the lone deep test left no trampoline slot behind");
}

