#include "registry_gate.h"

#include <windows.h>

#include <atomic>

namespace ck2se {
namespace {

constexpr std::uintptr_t kLockRva = 0x17773D4;      // DAT_1417773d4, #L23..#L34, released at #L92
constexpr std::uintptr_t kReadyRva = 0x1667576;     // DAT_141667576, set at #L69 and #L91
constexpr std::uintptr_t kMainCallRva = 0x1767584;  // DAT_141767584 = (u16)param_2, #L39
constexpr std::uintptr_t kBucketARva = 0x17675A8;   // DAT_1417675a8, allocated #L58-L70
constexpr std::uintptr_t kBucketBRva = 0x17675B0;   // DAT_1417675b0, allocated #L72-L83
constexpr std::uintptr_t kNameMapRva = 0x1767598;   // DAT_141767598, allocated #L85-L90

std::uint8_t ReadByte(std::uintptr_t address) noexcept {
    return *reinterpret_cast<const volatile std::uint8_t*>(address);
}

std::uint16_t ReadU16(std::uintptr_t address) noexcept {
    return *reinterpret_cast<const volatile std::uint16_t*>(address);
}

std::uintptr_t ReadPointer(std::uintptr_t address) noexcept {
    return *reinterpret_cast<const volatile std::uintptr_t*>(address);
}

}  // namespace

bool RegistrySignalReady(const RegistrySignal& signal) noexcept {
    return signal.lock == 0 && signal.ready == 1 && signal.mainCall == 1 &&
           signal.bucketA != 0 && signal.bucketB != 0 && signal.nameMap != 0;
}

const char* RegistrySignalUnmet(const RegistrySignal& signal) noexcept {
    if (signal.lock != 0) return "the spinlock is held (0x17773D4 != 0)";
    if (signal.ready != 1) return "the ready flag is clear (0x1667576 != 1)";
    if (signal.mainCall != 1) return "the main-call marker is not 1 (0x1767584)";
    if (signal.bucketA == 0) return "the first bucket array is null (0x17675A8)";
    if (signal.bucketB == 0) return "the second bucket array is null (0x17675B0)";
    if (signal.nameMap == 0) return "the name map is null (0x1767598)";
    return "ready";
}

RegistrySignal ReadGameRegistrySignal(void* /*context*/) noexcept {
    RegistrySignal signal;
    const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    if (base == 0) return signal;

    __try {
        signal.lock = ReadByte(base + kLockRva);
        std::atomic_thread_fence(std::memory_order_acquire);
        signal.ready = ReadByte(base + kReadyRva);
        signal.mainCall = ReadU16(base + kMainCallRva);
        signal.bucketA = ReadPointer(base + kBucketARva);
        signal.bucketB = ReadPointer(base + kBucketBRva);
        signal.nameMap = ReadPointer(base + kNameMapRva);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        signal = RegistrySignal{};
    }
    return signal;
}

bool RegistryTableReadyNow() noexcept {
    return RegistrySignalReady(ReadGameRegistrySignal(nullptr));
}

}  // namespace ck2se
