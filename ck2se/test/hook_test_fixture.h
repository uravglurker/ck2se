// The hook engine test's shared surface: the two counters, the check helpers, the executable
// page allocator and the run_* entry points. hook_test.cpp defines the helpers and drives the
// areas in the order the one file ran them; the areas live in hook_test_fault.cpp and
// hook_test_concurrency.cpp.
#pragma once

#include "ck2se_hook.h"

#include "hook_decode.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>

using ck2se::HookHandle;
using ck2se::HookResult;
using ck2se::HookStats;
using ck2se::hook_internal::DecodedInstruction;
using ck2se::hook_internal::DecodeStatus;

extern int g_failures;
extern int g_checks;

void check(bool condition, const char* what);
void check_result(HookResult got, HookResult want, const char* what);
std::uint64_t fnv1a(const void* data, std::size_t size);
std::uint8_t* allocate_executable_page();

// The one target every area hooks: its body, its detour and the counter each one bumps.
extern volatile int g_calculate_calls;
extern volatile int g_detour_calls;
extern HookHandle g_calculate_hook;
extern std::uintptr_t g_id_address;

typedef int (*IntFn)(int);

int calculate(int x);
int calculate_detour(int x);
int call_calculate(int x);
std::uintptr_t test_resolver(std::uint64_t id, void* context) noexcept;

// The concurrent-sharing fixture: three chained listeners and their worker. hook_test_fault.cpp
// defines it; hook_test_concurrency.cpp runs its own churn over the same target.
extern volatile int g_fault_reports;
extern volatile LONG g_conc_stop;
extern volatile LONG g_conc_faults;
extern volatile LONG64 g_conc_calls;
extern volatile LONG64 g_conc_wrong;
extern volatile LONG64 g_conc_a_calls;
extern volatile LONG64 g_conc_b_calls;
extern volatile LONG64 g_conc_c_calls;
extern volatile LONG64 g_conc_target_calls;
extern volatile LONG64 g_conc_expected;
extern void* volatile g_conc_a_next;
extern void* volatile g_conc_b_next;
extern void* volatile g_conc_c_next;

void fault_reporter(void* context, const ck2se::HookFaultDetails& fault,
                    bool chain_continues) noexcept;
void conc_fault_reporter(void*, const ck2se::HookFaultDetails&, bool) noexcept;
int conc_target(int x);
int conc_a_detour(int x);
int conc_b_detour(int x);
int conc_c_detour(int x);
DWORD WINAPI conc_worker(void*);

void run_decoder_tests();
void run_local_function_test();
void run_rip_relative_test();
void run_rel32_test();
void run_cycle_test();
void run_rehook_test();
void run_refusal_tests();
void run_id_tests();
void run_sharing_tests();
void run_live_second_listener_test();
void run_fault_attribution_test();
void run_managed_exception_test();
void run_fault_context_test();
void run_fault_site_classification_test();
void run_original_fault_test();
void run_single_listener_fault_test();
void run_lone_deep_guard_test();
void run_guard_budget_test();
void run_gate_drain_test();
void run_concurrency_test();
void run_concurrency_fault_test();
void run_dispatch_cost_benchmark();
