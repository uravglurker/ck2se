#include "hook_internal.h"

namespace ck2se {
namespace hook_detail {

bool fits_rel32(std::int64_t value) noexcept {
    return value >= -2147483648ll && value <= 2147483647ll;
}

std::int32_t load_i32(const std::uint8_t* address) noexcept {
    std::int32_t value = 0;
    std::memcpy(&value, address, sizeof(value));
    return value;
}

void store_i32(std::uint8_t* address, std::int32_t value) noexcept {
    std::memcpy(address, &value, sizeof(value));
}

std::uint64_t distance(std::uint64_t a, std::uint64_t b) noexcept {
    return (a > b) ? (a - b) : (b - a);
}

bool within_reach(const void* target, const void* trampoline) noexcept {
    return distance(reinterpret_cast<std::uint64_t>(target),
                    reinterpret_cast<std::uint64_t>(trampoline)) <= kReach;
}

std::uint8_t* chunk_slot_address(std::uint32_t chunk, std::uint32_t slot) {
    return g_chunks[chunk].base + static_cast<std::size_t>(slot) * kSlotSize;
}

bool pool_slot_used(std::uint32_t chunk, std::uint32_t slot) noexcept {
    const std::uint64_t mask = 1ull << (slot % 64);
    return (g_chunks[chunk].used[slot / 64] & mask) != 0;
}

void pool_mark_used(std::uint32_t chunk, std::uint32_t slot) noexcept {
    g_chunks[chunk].used[slot / 64] |= (1ull << (slot % 64));
}

void pool_mark_free(std::uint32_t chunk, std::uint32_t slot) noexcept {
    g_chunks[chunk].used[slot / 64] &= ~(1ull << (slot % 64));
}

std::uint8_t* allocate_chunk_near(const void* target) {
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    const std::uint64_t granularity = info.dwAllocationGranularity;
    if (granularity == 0 || kChunkSize % granularity != 0) {
        return nullptr;
    }

    const std::uint64_t base_target =
        reinterpret_cast<std::uint64_t>(target) / granularity * granularity;
    const std::uint64_t lowest = granularity;
    const std::uint64_t steps = kReach / granularity;

    for (std::uint64_t step = 0; step <= steps; ++step) {
        const std::uint64_t down_step = step * granularity;
        const std::uint64_t candidates[2] = {
            (base_target >= lowest + down_step) ? base_target - down_step : 0,
            (base_target <= UINT64_MAX - down_step) ? base_target + down_step : 0,
        };
        for (const std::uint64_t candidate : candidates) {
            if (candidate == 0 || candidate < lowest) {
                continue;
            }
            MEMORY_BASIC_INFORMATION memory{};
            if (VirtualQuery(reinterpret_cast<LPCVOID>(candidate), &memory,
                             sizeof(memory)) != sizeof(memory)) {
                continue;
            }
            if (memory.State != MEM_FREE || memory.RegionSize < kChunkSize) {
                continue;
            }
            void* allocated = VirtualAlloc(reinterpret_cast<LPVOID>(candidate),
                                           kChunkSize,
                                           MEM_RESERVE | MEM_COMMIT,
                                           PAGE_EXECUTE_READWRITE);
            if (allocated == nullptr) {
                continue;
            }
            if (!within_reach(target, allocated) ||
                !within_reach(target, static_cast<std::uint8_t*>(allocated) +
                                          kChunkSize - 1)) {
                VirtualFree(allocated, 0, MEM_RELEASE);
                continue;
            }
            return static_cast<std::uint8_t*>(allocated);
        }
    }
    return nullptr;
}

bool pool_acquire(const void* target, std::uint32_t* out_chunk,
                  std::uint32_t* out_slot) {
    for (std::uint32_t pass = 0; pass < 2; ++pass) {
        for (std::uint32_t chunk = 0; chunk < g_chunk_count; ++chunk) {
            if (!g_chunks[chunk].alive) {
                continue;
            }
            std::uint8_t* base = g_chunks[chunk].base;
            if (!within_reach(target, base) ||
                !within_reach(target, base + kChunkSize - 1)) {
                continue;
            }
            for (std::uint32_t slot = 0; slot < kSlotsPerChunk; ++slot) {
                if (pool_slot_used(chunk, slot)) {
                    continue;
                }
                const void* last = g_chunks[chunk].last_target[slot];
                if (pass == 0) {
                    if (last != target) {
                        continue;
                    }
                } else if (last != nullptr) {
                    continue;
                }
                pool_mark_used(chunk, slot);
                g_chunks[chunk].last_target[slot] = target;
                ++g_slots_in_use;
                *out_chunk = chunk;
                *out_slot = slot;
                return true;
            }
        }
    }

    if (g_chunk_count >= kMaxChunks) {
        return false;
    }
    std::uint8_t* base = allocate_chunk_near(target);
    if (base == nullptr) {
        return false;
    }
    const std::uint32_t chunk = g_chunk_count++;
    g_chunks[chunk].base = base;
    g_chunks[chunk].alive = true;
    std::memset(g_chunks[chunk].used, 0, sizeof(g_chunks[chunk].used));
    std::memset(g_chunks[chunk].last_target, 0,
                sizeof(g_chunks[chunk].last_target));
    pool_mark_used(chunk, 0);
    g_chunks[chunk].last_target[0] = target;
    g_slots_in_use = g_slots_in_use + 1;
    *out_chunk = chunk;
    *out_slot = 0;
    return true;
}

void pool_release(std::uint32_t chunk, std::uint32_t slot) {
    if (chunk >= g_chunk_count || !pool_slot_used(chunk, slot)) {
        return;
    }
    pool_mark_free(chunk, slot);
    g_chunks[chunk].last_target[slot] = nullptr;
    if (g_slots_in_use > 0) {
        --g_slots_in_use;
    }
}

void pool_retire(std::uint32_t chunk, std::uint32_t slot) {
    if (chunk >= g_chunk_count || !pool_slot_used(chunk, slot)) {
        return;
    }
    pool_mark_free(chunk, slot);
    if (g_slots_in_use > 0) {
        --g_slots_in_use;
    }
}


std::uint32_t stub_slot_count(std::uint32_t kind) noexcept {
    return (kind == kStubKindTrampoline)
               ? static_cast<std::uint32_t>(kStubPageSize / kTrampolineStubSize)
               : static_cast<std::uint32_t>(kStubPageSize / kLinkStubSize);
}

std::uint32_t stub_slot_size(std::uint32_t kind) noexcept {
    return (kind == kStubKindTrampoline) ? kTrampolineStubSize : kLinkStubSize;
}

bool stub_slot_used(std::uint32_t page, std::uint32_t slot) noexcept {
    return (g_stub_pages[page].used[slot / 64] & (1ull << (slot % 64))) != 0;
}

void stub_slot_mark(std::uint32_t page, std::uint32_t slot, bool used) noexcept {
    if (used) {
        g_stub_pages[page].used[slot / 64] |= (1ull << (slot % 64));
    } else {
        g_stub_pages[page].used[slot / 64] &= ~(1ull << (slot % 64));
    }
}

std::uint8_t* stub_alloc(std::uint32_t kind, const void* owner) {
    const std::uint32_t count = stub_slot_count(kind);
    const std::uint32_t size = stub_slot_size(kind);
    for (std::uint32_t page = 0; page < g_stub_page_count; ++page) {
        if (!g_stub_pages[page].alive || g_stub_pages[page].kind != kind) {
            continue;
        }
        for (std::uint32_t slot = 0; slot < count; ++slot) {
            if (stub_slot_used(page, slot)) {
                continue;
            }
            const void* last = g_stub_owner[page][slot];
            if (last != nullptr && last != owner) {
                continue;
            }
            stub_slot_mark(page, slot, true);
            g_stub_owner[page][slot] = owner;
            return g_stub_pages[page].base + slot * size;
        }
    }

    if (g_stub_page_count >= kMaxStubPages) {
        return nullptr;
    }
    void* base = VirtualAlloc(nullptr, kStubPageSize, MEM_RESERVE | MEM_COMMIT,
                              PAGE_EXECUTE_READWRITE);
    if (base == nullptr) {
        return nullptr;
    }
    const std::uint32_t page = g_stub_page_count;
    g_stub_pages[page].base = static_cast<std::uint8_t*>(base);
    g_stub_pages[page].kind = kind;
    g_stub_pages[page].alive = true;
    std::memset(g_stub_pages[page].used, 0, sizeof(g_stub_pages[page].used));
    stub_slot_mark(page, 0, true);
    g_stub_owner[page][0] = owner;
    g_stub_page_count = page + 1;
    return static_cast<std::uint8_t*>(base);
}

void stub_free(std::uint8_t* address, std::uint32_t kind) {
    if (address == nullptr) {
        return;
    }
    const std::uint32_t count = stub_slot_count(kind);
    const std::uint32_t size = stub_slot_size(kind);
    for (std::uint32_t page = 0; page < g_stub_page_count; ++page) {
        std::uint8_t* base = g_stub_pages[page].base;
        if (!g_stub_pages[page].alive || g_stub_pages[page].kind != kind ||
            address < base || address >= base + kStubPageSize) {
            continue;
        }
        const std::uint32_t offset =
            static_cast<std::uint32_t>(address - base);
        if (offset % size != 0) {
            return;
        }
        const std::uint32_t slot = offset / size;
        if (slot < count) {
            stub_slot_mark(page, slot, false);
        }
        return;
    }
}


namespace {

using NtGetNextThreadFn = LONG(NTAPI*)(HANDLE, HANDLE, ACCESS_MASK, ULONG, ULONG,
                                      PHANDLE);

constexpr LONG kStatusNoMoreEntries = static_cast<LONG>(0x8000001A);

NtGetNextThreadFn resolve_next_thread() {
    static NtGetNextThreadFn fn = []() -> NtGetNextThreadFn {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (ntdll == nullptr) {
            return nullptr;
        }
        return reinterpret_cast<NtGetNextThreadFn>(
            GetProcAddress(ntdll, "NtGetNextThread"));
    }();
    return fn;
}

bool suspend_handle(SuspendedSet* set, HANDLE thread) {
    if (set->count >= kMaxSuspendedThreads) {
        set->overflow = true;
        CloseHandle(thread);
        return false;
    }
    if (SuspendThread(thread) == static_cast<DWORD>(-1)) {
        CloseHandle(thread);
        return false;
    }
    set->handles[set->count++] = thread;
    return true;
}

bool freeze_snapshot_threads(SuspendedSet* set);

bool freeze_process_threads(SuspendedSet* set, NtGetNextThreadFn next_thread) {
    const DWORD self = GetCurrentThreadId();
    HANDLE process = GetCurrentProcess();
    HANDLE cursor = nullptr;
    bool failed = false;
    while (true) {
        HANDLE next = nullptr;
        const LONG status = next_thread(process, cursor,
                                        THREAD_QUERY_LIMITED_INFORMATION, 0, 0,
                                        &next);
        if (status < 0) {
            if (cursor != nullptr) {
                CloseHandle(cursor);
            }
            if (status != kStatusNoMoreEntries) {
                failed = true;
            }
            break;
        }
        if (cursor != nullptr) {
            CloseHandle(cursor);
        }
        cursor = next;
        const DWORD id = GetThreadId(cursor);
        if (id == 0 || id == self) {
            continue;
        }
        HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, id);
        if (thread == nullptr) {
            continue;
        }
        if (!suspend_handle(set, thread) && set->overflow) {
            CloseHandle(cursor);
            break;
        }
    }
    if (failed) {
        thaw_threads(set);
        set->overflow = false;
        return freeze_snapshot_threads(set);
    }
    return !set->overflow;
}

bool freeze_snapshot_threads(SuspendedSet* set) {
    const DWORD self = GetCurrentThreadId();
    const DWORD process = GetCurrentProcessId();

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        set->overflow = true;
        return false;
    }
    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    if (Thread32First(snapshot, &entry)) {
        do {
            if (entry.th32OwnerProcessID != process ||
                entry.th32ThreadID == self) {
                continue;
            }
            if (set->count >= kMaxSuspendedThreads) {
                set->overflow = true;
                break;
            }
            HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE,
                                       entry.th32ThreadID);
            if (thread == nullptr) {
                continue;
            }
            if (SuspendThread(thread) == static_cast<DWORD>(-1)) {
                CloseHandle(thread);
                continue;
            }
            set->handles[set->count++] = thread;
        } while (Thread32Next(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return !set->overflow;
}

}  // namespace

bool freeze_other_threads(SuspendedSet* set) {
    set->count = 0;
    set->overflow = false;
    const NtGetNextThreadFn next_thread = resolve_next_thread();
    const bool frozen = next_thread != nullptr
                            ? freeze_process_threads(set, next_thread)
                            : freeze_snapshot_threads(set);
    if (!frozen) {
        thaw_threads(set);
    }
    return frozen;
}

void thaw_threads(SuspendedSet* set) {
    for (std::uint32_t i = set->count; i > 0; --i) {
        HANDLE thread = set->handles[i - 1];
        ResumeThread(thread);
        CloseHandle(thread);
    }
    set->count = 0;
}

bool make_writable(void* address, std::size_t size, PageProtection* saved) {
    saved->count = 0;
    constexpr std::uintptr_t kPageSize = 4096;
    std::uintptr_t start = reinterpret_cast<std::uintptr_t>(address);
    const std::uintptr_t end = start + size;
    for (std::uintptr_t page = start & ~(kPageSize - 1); page < end;
         page += kPageSize) {
        if (saved->count >= 2) {
            for (std::uint32_t i = 0; i < saved->count; ++i) {
                DWORD ignored = 0;
                VirtualProtect(saved->page[i], kPageSize,
                               saved->old_protect[i], &ignored);
            }
            saved->count = 0;
            return false;
        }
        DWORD old = 0;
        if (VirtualProtect(reinterpret_cast<LPVOID>(page), kPageSize,
                           PAGE_EXECUTE_READWRITE, &old) == 0) {
            for (std::uint32_t i = 0; i < saved->count; ++i) {
                DWORD ignored = 0;
                VirtualProtect(saved->page[i], kPageSize,
                               saved->old_protect[i], &ignored);
            }
            saved->count = 0;
            return false;
        }
        saved->page[saved->count] = reinterpret_cast<void*>(page);
        saved->old_protect[saved->count] = old;
        ++saved->count;
    }
    return true;
}

void restore_protection(const PageProtection* saved) {
    for (std::uint32_t i = 0; i < saved->count; ++i) {
        DWORD ignored = 0;
        VirtualProtect(saved->page[i], 4096, saved->old_protect[i], &ignored);
    }
}

}  // namespace hook_detail
}  // namespace ck2se
