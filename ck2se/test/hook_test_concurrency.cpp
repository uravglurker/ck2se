#include "hook_test_fixture.h"

#include "hook_internal.h"

volatile LONG g_nest_rbx_mismatch = 0;
void* volatile g_nest_mid_next = nullptr;
volatile int g_nest_remaining = 0;
volatile int g_nest_orig_calls = 0;
volatile int g_nest_last_calls = 0;
HookHandle g_nest_l1{};
HookHandle g_nest_l2{};

__declspec(noinline) int nest_target(int x) {
    ++g_nest_orig_calls;
    return x + 1;
}

__declspec(noinline) int nest_last_detour(int x) {
    ++g_nest_last_calls;
    int result;
    if (g_nest_remaining > 0) {
        --g_nest_remaining;
        volatile IntFn fn = &nest_target;
        result = fn(x);
        ++g_nest_remaining;
    } else {
        result = ck2se::hook_original<IntFn>(g_nest_l2)(x);
    }
    return result;
}

std::uint8_t* build_nest_monitor() {
    std::uint8_t* page = allocate_executable_page();
    if (page == nullptr) {
        return nullptr;
    }
    std::size_t i = 0;
    auto emit = [&](std::initializer_list<std::uint8_t> bytes) {
        for (const std::uint8_t b : bytes) {
            page[i++] = b;
        }
    };
    auto emit64 = [&](std::uint64_t value) {
        std::memcpy(page + i, &value, sizeof(value));
        i += sizeof(value);
    };
    emit({0x48, 0x83, 0xEC, 0x28});
    emit({0x48, 0x89, 0x5C, 0x24, 0x20});
    emit({0x48, 0xB8});
    emit64(reinterpret_cast<std::uint64_t>(&g_nest_mid_next));
    emit({0x48, 0x8B, 0x00});
    emit({0xFF, 0xD0});
    emit({0x48, 0x8B, 0x54, 0x24, 0x20});
    emit({0x48, 0x39, 0xD3});
    emit({0x74, 0x11});
    emit({0x49, 0xB9});
    emit64(reinterpret_cast<std::uint64_t>(&g_nest_rbx_mismatch));
    emit({0x41, 0xC7, 0x01, 0x01, 0x00, 0x00, 0x00});
    emit({0x48, 0x83, 0xC4, 0x28});
    emit({0xC3});
    FlushInstructionCache(GetCurrentProcess(), page, i);
    return page;
}

void run_guard_budget_test() {
    std::printf("\n[guard budget: recursion past the 512 nested-hop limit]\n");

    HookStats before{};
    ck2se::hook_query_stats(&before);
    std::uint8_t* monitor = build_nest_monitor();
    check(monitor != nullptr, "rbx monitor stub allocated");
    if (monitor == nullptr) {
        return;
    }

    HookHandle l1{};
    HookHandle l2{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&nest_target),
                                     reinterpret_cast<void*>(monitor), &l1),
                 HookResult::Ok, "budget listener 1 (rbx monitor) installs");
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&nest_target),
                                     reinterpret_cast<void*>(&nest_last_detour), &l2),
                 HookResult::Ok, "budget listener 2 (recursion) shares the target");
    if (l1.token == 0 || l2.token == 0) {
        return;
    }
    g_nest_l1 = l1;
    g_nest_l2 = l2;
    g_nest_mid_next = l1.trampoline;  // the monitor continues at hop 2
    ck2se::hook_set_fault_reporter(&fault_reporter, nullptr);

    constexpr int kDepth = 300;  // 301 levels x 2 hops = 602 > 512
    g_nest_remaining = kDepth;
    g_nest_orig_calls = 0;
    g_nest_last_calls = 0;
    g_nest_rbx_mismatch = 0;
    g_fault_reports = 0;

    volatile IntFn fn = &nest_target;
    const int result = fn(5);

    check(result == 6, "the deep chain returns the original's value");
    check(g_nest_orig_calls == 1,
          "the original ran exactly once at the bottom of the recursion");
    check(g_nest_last_calls == kDepth + 1,
          "every recursion level entered the last listener once");
    check(2 * g_nest_last_calls > 512,
          "the chain nested deeper than the 512-slot guard budget");
    check(g_nest_rbx_mismatch == 0,
          "rbx stayed intact across every hop (no callee-saved corruption)");
    check(g_fault_reports == 0, "no fault was reported during the deep run");

    check_result(ck2se::hook_uninstall(&l1), HookResult::Ok,
                 "budget listener 1 uninstalls");
    check_result(ck2se::hook_uninstall(&l2), HookResult::Ok,
                 "budget listener 2 uninstalls");
    ck2se::hook_set_fault_reporter(nullptr, nullptr);

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "guard budget test left no listeners behind");
    check(after.trampolines_in_use == before.trampolines_in_use,
          "guard budget test left no trampoline slot behind");
}

namespace {

volatile LONG g_drain_entered = 0;
volatile LONG g_drain_release = 0;
volatile LONG g_drain_original_calls = 0;

__declspec(noinline) int drain_target(int x) {
    InterlockedIncrement(&g_drain_original_calls);
    return x + 1;
}

__declspec(noinline) int drain_detour(int x) {
    InterlockedExchange(&g_drain_entered, 1);
    while (InterlockedCompareExchange(&g_drain_release, 1, 1) == 0) {
        Sleep(0);
    }
    return x + 100;
}

struct DrainCallArgs {
    int x;
    int result;
};

DWORD WINAPI drain_caller_thread(void* param) {
    DrainCallArgs* args = static_cast<DrainCallArgs*>(param);
    volatile IntFn fn = &drain_target;
    args->result = fn(args->x);
    return 0;
}

struct DrainUninstallArgs {
    HookHandle handle;
    HookResult result;
};

DWORD WINAPI drain_uninstall_thread(void* param) {
    DrainUninstallArgs* args = static_cast<DrainUninstallArgs*>(param);
    args->result = ck2se::hook_uninstall(&args->handle);
    return 0;
}

ck2se::hook_detail::TargetRecord* find_active_target(void* target) {
    for (ck2se::hook_detail::TargetRecord& record :
         ck2se::hook_detail::g_targets) {
        if (record.active && record.target == target) {
            return &record;
        }
    }
    return nullptr;
}

bool thread_observed_in_range(HANDLE thread, std::uintptr_t begin,
                              std::uintptr_t end, DWORD timeout_ms) {
    const ULONGLONG start = GetTickCount64();
    while (GetTickCount64() - start < timeout_ms) {
        if (SuspendThread(thread) == static_cast<DWORD>(-1)) {
            return false;
        }
        CONTEXT context{};
        context.ContextFlags = CONTEXT_CONTROL;
        const bool read = GetThreadContext(thread, &context) != FALSE;
        ResumeThread(thread);
        if (read && context.Rip >= begin && context.Rip < end) {
            return true;
        }
        Sleep(1);
    }
    return false;
}

}  // namespace

void run_gate_drain_test() {
    std::printf("\n[call gate: writer drains a live reader; "
                "waiting caller exits via the disabled stub]\n");

    HookStats before{};
    ck2se::hook_query_stats(&before);

    InterlockedExchange(&g_drain_entered, 0);
    InterlockedExchange(&g_drain_release, 0);
    InterlockedExchange(&g_drain_original_calls, 0);

    HookHandle handle{};
    check_result(ck2se::hook_install(reinterpret_cast<void*>(&drain_target),
                                     reinterpret_cast<void*>(&drain_detour), &handle),
                 HookResult::Ok, "the gate listener installs");
    if (handle.token == 0) {
        return;
    }

    ck2se::hook_detail::TargetRecord* record =
        find_active_target(reinterpret_cast<void*>(&drain_target));
    check(record != nullptr, "the target record is published for the gate test");
    if (record == nullptr || record->relay == nullptr || record->count == 0) {
        ck2se::hook_uninstall(&handle);
        return;
    }
    std::uint8_t* const relay = record->relay;
    std::uint8_t* const link_stub =
        ck2se::hook_detail::g_listeners[record->listeners[0]].link_stub;
    check(link_stub != nullptr, "the listener's link stub is allocated");
    if (link_stub == nullptr) {
        ck2se::hook_uninstall(&handle);
        return;
    }
    volatile LONG* const gate = ck2se::hook_detail::relay_gate_ptr(relay);
    const std::uint64_t link_hash =
        fnv1a(link_stub, ck2se::hook_detail::kLinkStubSize);

    DrainCallArgs caller_args{5, 0};
    HANDLE caller = CreateThread(nullptr, 0, &drain_caller_thread,
                                 &caller_args, 0, nullptr);
    check(caller != nullptr, "the blocking caller thread was created");
    if (caller == nullptr) {
        ck2se::hook_uninstall(&handle);
        return;
    }
    const ULONGLONG enter_deadline = GetTickCount64() + 5000;
    while (InterlockedCompareExchange(&g_drain_entered, 1, 1) == 0 &&
           GetTickCount64() < enter_deadline) {
        Sleep(1);
    }
    check(InterlockedCompareExchange(&g_drain_entered, 1, 1) == 1,
          "the detour is running inside a guarded hop");
    check(InterlockedCompareExchange(gate, 0, 0) == 1,
          "the hop holds one call-gate reader count while its detour runs");

    DrainUninstallArgs uninstall_args{handle, HookResult::Ok};
    HANDLE uninstaller = CreateThread(nullptr, 0, &drain_uninstall_thread,
                                      &uninstall_args, 0, nullptr);
    check(uninstaller != nullptr, "the uninstall thread was created");
    if (uninstaller == nullptr) {
        InterlockedExchange(&g_drain_release, 1);
        WaitForSingleObject(caller, INFINITE);
        CloseHandle(caller);
        ck2se::hook_uninstall(&handle);
        return;
    }

    bool writer_seen = false;
    const ULONGLONG writer_deadline = GetTickCount64() + 5000;
    while (GetTickCount64() < writer_deadline) {
        const LONG state = InterlockedCompareExchange(gate, 0, 0);
        if ((state & static_cast<LONG>(ck2se::hook_detail::kGateWriter)) != 0) {
            writer_seen = true;
            break;
        }
        Sleep(1);
    }
    check(writer_seen, "the uninstall writer holds the gate while waiting");
    const DWORD early = WaitForSingleObject(uninstaller, 100);
    check(early == WAIT_TIMEOUT, "the writer blocks while the reader is live");
    if (early == WAIT_OBJECT_0) {
        InterlockedExchange(&g_drain_release, 1);
        WaitForSingleObject(caller, INFINITE);
        WaitForSingleObject(uninstaller, INFINITE);
        CloseHandle(caller);
        CloseHandle(uninstaller);
        return;
    }

    DrainCallArgs waiter_args{7, 0};
    HANDLE waiter = CreateThread(nullptr, 0, &drain_caller_thread,
                                 &waiter_args, 0, nullptr);
    check(waiter != nullptr, "the second caller thread was created");
    bool waiter_in_relay = false;
    if (waiter != nullptr) {
        waiter_in_relay = thread_observed_in_range(
            waiter, reinterpret_cast<std::uintptr_t>(relay),
            reinterpret_cast<std::uintptr_t>(relay) +
                ck2se::hook_detail::kRelayHeadOffset,
            5000);
    }
    check(waiter_in_relay, "the second caller is spinning in the relay's gate loop");

    InterlockedExchange(&g_drain_release, 1);
    const DWORD caller_done = WaitForSingleObject(caller, 5000);
    check(caller_done == WAIT_OBJECT_0,
          "the in-flight caller finishes after release");
    const DWORD uninstall_done = WaitForSingleObject(uninstaller, 5000);
    check(uninstall_done == WAIT_OBJECT_0,
          "the uninstall finishes once the reader drains");
    if (waiter != nullptr) {
        const DWORD waiter_done = WaitForSingleObject(waiter, 5000);
        check(waiter_done == WAIT_OBJECT_0,
              "the waiting caller finishes after the uninstall");
    }
    CloseHandle(caller);
    CloseHandle(uninstaller);
    if (waiter != nullptr) {
        CloseHandle(waiter);
    }

    check_result(uninstall_args.result, HookResult::Ok,
                 "the last uninstall reports Ok");
    check(caller_args.result == 105,
          "the blocked hop returns its detour's value");
    if (waiter != nullptr) {
        check(waiter_args.result == 8,
              "the relay-waiting caller returns the restored original's value");
    }
    check(InterlockedCompareExchange(&g_drain_original_calls, 0, 0) == 1,
          "the original ran exactly once (only for the disabled-stub caller)");

    void* head = nullptr;
    std::memcpy(&head, relay + ck2se::hook_detail::kRelayHeadOffset,
                sizeof(head));
    check(head == static_cast<void*>(relay + ck2se::hook_detail::kRelayDisabledOffset),
          "the relay head points at the disabled stub after the last uninstall");
    check(InterlockedCompareExchange(gate, 0, 0) == 0,
          "the call gate is balanced back to zero");
    check(fnv1a(link_stub, ck2se::hook_detail::kLinkStubSize) == link_hash,
          "the freed link stub's bytes are unchanged (stub pages stay mapped)");
    MEMORY_BASIC_INFORMATION memory{};
    check(VirtualQuery(link_stub, &memory, sizeof(memory)) == sizeof(memory) &&
              memory.State == MEM_COMMIT,
          "the stub page stays committed after the uninstall");

    volatile IntFn fn = &drain_target;
    check(fn(7) == 8, "the target answers with its original code after the uninstall");

    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "the gate drain test left no listeners behind");
    check(after.trampolines_in_use == before.trampolines_in_use,
          "the gate drain test left no trampoline slot behind");
}

void run_concurrency_test() {
    std::printf("\n[concurrency: add/remove while a second thread calls]\n");

    constexpr int kSteadyCalls = 200000;
    constexpr int kMaxCycles = 100000;

    void* volatile* pointers[3] = {&g_conc_a_next, &g_conc_b_next,
                                   &g_conc_c_next};
    void* detours[3] = {reinterpret_cast<void*>(&conc_a_detour),
                        reinterpret_cast<void*>(&conc_b_detour),
                        reinterpret_cast<void*>(&conc_c_detour)};
    for (void* volatile* pointer : pointers) {
        InterlockedExchangePointer(pointer, nullptr);
    }

    HookStats before{};
    ck2se::hook_query_stats(&before);
    ck2se::hook_set_fault_reporter(&conc_fault_reporter, nullptr);

    HookHandle handles[3]{};
    for (int i = 0; i < 3; ++i) {
        check_result(ck2se::hook_install(reinterpret_cast<void*>(&conc_target),
                                         detours[i], &handles[i]),
                     HookResult::Ok, "initial listener installs");
        if (handles[i].token == 0) {
            return;
        }
        InterlockedExchangePointer(pointers[i], handles[i].trampoline);
    }

    g_conc_stop = 0;
    g_conc_faults = 0;
    g_conc_calls = 0;
    g_conc_wrong = 0;
    g_conc_a_calls = 0;
    g_conc_b_calls = 0;
    g_conc_c_calls = 0;
    g_conc_target_calls = 0;
    g_conc_expected = 0;

    HANDLE worker = CreateThread(nullptr, 0, &conc_worker, nullptr, 0, nullptr);
    check(worker != nullptr, "worker thread created for the steady phase");
    if (worker == nullptr) {
        for (int i = 0; i < 3; ++i) {
            ck2se::hook_uninstall(&handles[i]);
        }
        return;
    }
    const ULONGLONG steady_start = GetTickCount64();
    while (g_conc_calls < kSteadyCalls &&
           GetTickCount64() < steady_start + 10000) {
        Sleep(0);
    }
    InterlockedExchange(&g_conc_stop, 1);
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);

    const long long steady_calls = g_conc_calls;
    check(steady_calls > 0,
          "the worker called the target with all three listeners installed");
    check(g_conc_a_calls == steady_calls && g_conc_b_calls == steady_calls &&
              g_conc_c_calls == steady_calls,
          "steady: each listener ran exactly once per call");
    check(g_conc_target_calls == steady_calls,
          "steady: the original ran exactly once per call");
    check(g_conc_wrong == 0,
          "steady: every call returned the target's running total");
    std::printf("  ...  steady: %lld calls, a=%lld b=%lld c=%lld, target=%lld\n",
                static_cast<long long>(steady_calls),
                static_cast<long long>(g_conc_a_calls),
                static_cast<long long>(g_conc_b_calls),
                static_cast<long long>(g_conc_c_calls),
                static_cast<long long>(g_conc_target_calls));

    const long long target_before_churn = g_conc_target_calls;
    const ULONGLONG churn_start = GetTickCount64();
    const ULONGLONG deadline = churn_start + 10000;  // 10 seconds
    g_conc_stop = 0;
    g_conc_faults = 0;
    g_conc_calls = 0;
    g_conc_wrong = 0;
    g_conc_a_calls = 0;
    g_conc_b_calls = 0;
    g_conc_c_calls = 0;
    g_conc_expected = target_before_churn;

    worker = CreateThread(nullptr, 0, &conc_worker, nullptr, 0, nullptr);
    check(worker != nullptr, "worker thread created for the churn phase");
    if (worker == nullptr) {
        for (int i = 0; i < 3; ++i) {
            ck2se::hook_uninstall(&handles[i]);
        }
        return;
    }

    bool loop_ok = true;
    int completed = 0;
    int cur = 0;
    // A fast churn can outrun the new worker's first call; keep the window
    // open until a call lands in it (the deadline bounds a real stall).
    while (completed < kMaxCycles || g_conc_calls == 0) {
        if ((completed & 0xFF) == 0 && GetTickCount64() >= deadline) {
            break;
        }
        if (ck2se::hook_uninstall(&handles[cur]) != HookResult::Ok) {
            loop_ok = false;
            break;
        }
        if (ck2se::hook_install(reinterpret_cast<void*>(&conc_target),
                                detours[cur], &handles[cur]) != HookResult::Ok) {
            loop_ok = false;
            break;
        }
        InterlockedExchangePointer(pointers[cur], handles[cur].trampoline);
        ++completed;
        cur = (cur + 1) % 3;
    }

    InterlockedExchange(&g_conc_stop, 1);
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);
    for (void* volatile* pointer : pointers) {
        InterlockedExchangePointer(pointer, nullptr);
    }

    const long long churn_calls = g_conc_calls;
    check(loop_ok, "every add/remove operation succeeded");
    check(completed > 0, "the churn ran at least one cycle");
    check(churn_calls > 0, "the worker called the target while the chain churned");
    check(g_conc_faults == 0, "no call faulted while listeners churned");
    check(g_conc_wrong == 0,
          "churn: every call returned the target's running total");
    check(g_conc_target_calls - target_before_churn == churn_calls,
          "churn: the original ran exactly once per call");
    check(g_conc_a_calls <= churn_calls && g_conc_b_calls <= churn_calls &&
              g_conc_c_calls <= churn_calls,
          "churn: no listener ran more than once per call");
    std::printf("  ...  %d add/remove cycles in %llu ms, %lld worker calls "
                "(a=%lld b=%lld c=%lld), %ld fault(s), %lld wrong result(s)\n",
                completed,
                static_cast<unsigned long long>(GetTickCount64() - churn_start),
                static_cast<long long>(churn_calls),
                static_cast<long long>(g_conc_a_calls),
                static_cast<long long>(g_conc_b_calls),
                static_cast<long long>(g_conc_c_calls),
                static_cast<long>(g_conc_faults),
                static_cast<long long>(g_conc_wrong));
    ck2se::hook_set_fault_reporter(nullptr, nullptr);

    for (int i = 0; i < 3; ++i) {
        check_result(ck2se::hook_uninstall(&handles[i]), HookResult::Ok,
                     "listener uninstalls after the churn");
    }
    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "concurrency left no listeners behind");
    check(after.trampolines_in_use == before.trampolines_in_use,
          "concurrency left no trampoline slot behind");
    g_conc_target_calls = 0;
    check(conc_target(5) == 1, "the target answers with its original code again");
}

volatile LONG64 g_conc_fault_entries = 0;

__declspec(noinline) int conc_fault_detour(int) {
    InterlockedIncrement64(&g_conc_fault_entries);
    volatile int* nowhere = nullptr;
    *nowhere = 1;
    return 0;  // never reached: the hop contains the fault and skips this frame
}

void run_concurrency_fault_test() {
    std::printf("\n[concurrency: a listener faults repeatedly while others churn]\n");

    constexpr int kSteadyCalls = 100000;
    constexpr int kMaxCycles = 20000;

    void* volatile* pointers[3] = {&g_conc_a_next, &g_conc_b_next,
                                   &g_conc_c_next};
    void* detours[4] = {reinterpret_cast<void*>(&conc_a_detour),
                        reinterpret_cast<void*>(&conc_fault_detour),
                        reinterpret_cast<void*>(&conc_b_detour),
                        reinterpret_cast<void*>(&conc_c_detour)};
    const int transparent_index[3] = {0, 2, 3};  // a, b, c; index 1 is the fault
    for (void* volatile* pointer : pointers) {
        InterlockedExchangePointer(pointer, nullptr);
    }

    HookStats before{};
    ck2se::hook_query_stats(&before);
    ck2se::hook_set_fault_reporter(&conc_fault_reporter, nullptr);

    HookHandle handles[4]{};
    for (int i = 0; i < 4; ++i) {
        check_result(ck2se::hook_install(reinterpret_cast<void*>(&conc_target),
                                         detours[i], &handles[i]),
                     HookResult::Ok, "fault-mix listener installs");
        if (handles[i].token == 0) {
            return;
        }
    }
    InterlockedExchangePointer(&g_conc_a_next, handles[0].trampoline);
    InterlockedExchangePointer(&g_conc_b_next, handles[2].trampoline);
    InterlockedExchangePointer(&g_conc_c_next, handles[3].trampoline);

    g_conc_stop = 0;
    g_conc_faults = 0;
    g_conc_calls = 0;
    g_conc_wrong = 0;
    g_conc_a_calls = 0;
    g_conc_b_calls = 0;
    g_conc_c_calls = 0;
    g_conc_target_calls = 0;
    g_conc_expected = 0;
    g_conc_fault_entries = 0;

    HANDLE worker = CreateThread(nullptr, 0, &conc_worker, nullptr, 0, nullptr);
    check(worker != nullptr, "worker thread created for the fault steady phase");
    if (worker == nullptr) {
        for (int i = 0; i < 4; ++i) {
            ck2se::hook_uninstall(&handles[i]);
        }
        return;
    }
    const ULONGLONG steady_start = GetTickCount64();
    while (g_conc_calls < kSteadyCalls &&
           GetTickCount64() < steady_start + 10000) {
        Sleep(0);
    }
    InterlockedExchange(&g_conc_stop, 1);
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);

    const long long steady_calls = g_conc_calls;
    check(steady_calls > 0, "the worker called the faulting chain");
    check(g_conc_fault_entries == steady_calls,
          "steady+fault: the faulting listener was entered exactly once per call");
    check(g_conc_faults == steady_calls,
          "steady+fault: every fault was contained and reported once");
    check(g_conc_a_calls == steady_calls && g_conc_b_calls == steady_calls &&
              g_conc_c_calls == steady_calls,
          "steady+fault: every other listener still ran exactly once per call");
    check(g_conc_target_calls == steady_calls,
          "steady+fault: the original ran exactly once per call");
    check(g_conc_wrong == 0,
          "steady+fault: every call returned the target's running total");
    std::printf("  ...  steady+fault: %lld calls, a=%lld b=%lld c=%lld, "
                "faults=%ld, target=%lld\n",
                static_cast<long long>(steady_calls),
                static_cast<long long>(g_conc_a_calls),
                static_cast<long long>(g_conc_b_calls),
                static_cast<long long>(g_conc_c_calls),
                static_cast<long>(g_conc_faults),
                static_cast<long long>(g_conc_target_calls));

    const long long target_before_churn = g_conc_target_calls;
    const ULONGLONG churn_start = GetTickCount64();
    const ULONGLONG deadline = churn_start + 10000;
    g_conc_stop = 0;
    g_conc_faults = 0;
    g_conc_calls = 0;
    g_conc_wrong = 0;
    g_conc_a_calls = 0;
    g_conc_b_calls = 0;
    g_conc_c_calls = 0;
    g_conc_expected = target_before_churn;
    g_conc_fault_entries = 0;

    worker = CreateThread(nullptr, 0, &conc_worker, nullptr, 0, nullptr);
    check(worker != nullptr, "worker thread created for the fault churn phase");
    if (worker == nullptr) {
        for (int i = 0; i < 4; ++i) {
            ck2se::hook_uninstall(&handles[i]);
        }
        return;
    }

    bool loop_ok = true;
    int completed = 0;
    int cur = 0;
    // A fast churn can outrun the new worker's first call; keep the window
    // open until a call lands in it (the deadline bounds a real stall).
    while (completed < kMaxCycles || g_conc_calls == 0) {
        if ((completed & 0xFF) == 0 && GetTickCount64() >= deadline) {
            break;
        }
        const int index = transparent_index[cur];
        if (ck2se::hook_uninstall(&handles[index]) != HookResult::Ok) {
            loop_ok = false;
            break;
        }
        if (ck2se::hook_install(reinterpret_cast<void*>(&conc_target),
                                detours[index], &handles[index]) != HookResult::Ok) {
            loop_ok = false;
            break;
        }
        void* volatile* slot = (index == 0) ? &g_conc_a_next
                               : (index == 2) ? &g_conc_b_next
                                              : &g_conc_c_next;
        InterlockedExchangePointer(slot, handles[index].trampoline);
        ++completed;
        cur = (cur + 1) % 3;
    }

    InterlockedExchange(&g_conc_stop, 1);
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);
    for (void* volatile* pointer : pointers) {
        InterlockedExchangePointer(pointer, nullptr);
    }

    const long long churn_calls = g_conc_calls;
    check(loop_ok, "fault churn: every add/remove operation succeeded");
    check(completed > 0, "fault churn: the churn ran at least one cycle");
    check(churn_calls > 0, "fault churn: the worker called the target while churning");
    check(g_conc_fault_entries == churn_calls,
          "fault churn: the faulting listener was entered exactly once per call");
    check(g_conc_faults == churn_calls,
          "fault churn: every fault was contained once, none escaped");
    check(g_conc_wrong == 0,
          "fault churn: every call returned the target's running total");
    check(g_conc_target_calls - target_before_churn == churn_calls,
          "fault churn: the original ran exactly once per call");
    check(g_conc_a_calls <= churn_calls && g_conc_b_calls <= churn_calls &&
              g_conc_c_calls <= churn_calls,
          "fault churn: no listener ran more than once per call");
    std::printf("  ...  %d add/remove cycles in %llu ms, %lld worker calls "
                "(a=%lld b=%lld c=%lld), %ld fault(s), %lld wrong result(s)\n",
                completed,
                static_cast<unsigned long long>(GetTickCount64() - churn_start),
                static_cast<long long>(churn_calls),
                static_cast<long long>(g_conc_a_calls),
                static_cast<long long>(g_conc_b_calls),
                static_cast<long long>(g_conc_c_calls),
                static_cast<long>(g_conc_faults),
                static_cast<long long>(g_conc_wrong));
    ck2se::hook_set_fault_reporter(nullptr, nullptr);

    for (int i = 0; i < 4; ++i) {
        check_result(ck2se::hook_uninstall(&handles[i]), HookResult::Ok,
                     "fault-mix listener uninstalls");
    }
    HookStats after{};
    ck2se::hook_query_stats(&after);
    check(after.active_hooks == before.active_hooks,
          "concurrency+fault left no listeners behind");
    check(after.trampolines_in_use == before.trampolines_in_use,
          "concurrency+fault left no trampoline slot behind");
    g_conc_target_calls = 0;
    check(conc_target(5) == 1, "the target answers with its original code again");
}

volatile LONG64 g_cost_calls = 0;
HookHandle g_cost_hooks[3]{};
void* volatile g_cost_next[3] = {nullptr, nullptr, nullptr};

__declspec(noinline) int cost_target(int x) {
    InterlockedIncrement64(&g_cost_calls);
    return x + 1;
}

__declspec(noinline) int cost_call_through(void* volatile* slot, int x) {
    void* next = InterlockedCompareExchangePointer(slot, nullptr, nullptr);
    if (next == nullptr) return x;
    return reinterpret_cast<IntFn>(next)(x);
}

__declspec(noinline) int cost_detour0(int x) {
    return cost_call_through(&g_cost_next[0], x);
}
__declspec(noinline) int cost_detour1(int x) {
    return cost_call_through(&g_cost_next[1], x);
}
__declspec(noinline) int cost_detour2(int x) {
    return cost_call_through(&g_cost_next[2], x);
}

double measure_dispatch_cost(int listeners, int calls, bool* result_ok) {
    void* detours[3] = {reinterpret_cast<void*>(&cost_detour0),
                        reinterpret_cast<void*>(&cost_detour1),
                        reinterpret_cast<void*>(&cost_detour2)};
    for (int i = 0; i < 3; ++i) {
        InterlockedExchangePointer(&g_cost_next[i], nullptr);
    }
    for (int i = 0; i < listeners; ++i) {
        if (ck2se::hook_install(reinterpret_cast<void*>(&cost_target),
                                detours[i], &g_cost_hooks[i]) != HookResult::Ok) {
            *result_ok = false;
            return 0.0;
        }
        InterlockedExchangePointer(&g_cost_next[i],
                                   g_cost_hooks[i].trampoline);
    }

    volatile IntFn fn = &cost_target;
    constexpr int kWarmup = 20000;
    for (int i = 0; i < kWarmup; ++i) {
        (void)fn(5);
    }

    LARGE_INTEGER frequency{};
    LARGE_INTEGER begin{};
    LARGE_INTEGER end{};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&begin);
    int last = 0;
    for (int i = 0; i < calls; ++i) {
        last = fn(5);
    }
    QueryPerformanceCounter(&end);
    *result_ok = (last == 6);

    for (int i = 0; i < listeners; ++i) {
        if (ck2se::hook_uninstall(&g_cost_hooks[i]) != HookResult::Ok) {
            *result_ok = false;
        }
        InterlockedExchangePointer(&g_cost_next[i], nullptr);
    }

    const double seconds =
        static_cast<double>(end.QuadPart - begin.QuadPart) /
        static_cast<double>(frequency.QuadPart);
    return (seconds > 0.0) ? static_cast<double>(calls) / seconds : 0.0;
}

void run_dispatch_cost_benchmark() {
    std::printf("\n[dispatch cost: 1 vs 3 listeners]\n");
    constexpr int kCalls = 2000000;
    bool one_ok = false;
    bool three_ok = false;
    const double one = measure_dispatch_cost(1, kCalls, &one_ok);
    const double three = measure_dispatch_cost(3, kCalls, &three_ok);
    check(one_ok, "benchmark: the single-listener path returns the original value");
    check(three_ok, "benchmark: the three-listener path returns the original value");
    const double one_ns = (one > 0.0) ? 1e9 / one : 0.0;
    const double three_ns = (three > 0.0) ? 1e9 / three : 0.0;
    std::printf("  ...  1 listener: %.1f M calls/s (%.1f ns/call)\n",
                one / 1e6, one_ns);
    std::printf("  ...  3 listeners: %.1f M calls/s (%.1f ns/call), "
                "%.2fx the single-listener time\n",
                three / 1e6, three_ns,
                (one_ns > 0.0) ? three_ns / one_ns : 0.0);
}

