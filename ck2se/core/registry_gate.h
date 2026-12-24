#pragma once

#include <cstdint>

namespace ck2se {

struct RegistrySignal {
    std::uint8_t lock = 0;         // 0x17773D4 (RVA): the TBB spinlock byte, 0 when released
    std::uint8_t ready = 0;        // 0x1667576 (RVA): DAT_141667576, set at #L91
    std::uint16_t mainCall = 0;    // 0x1767584 (RVA): DAT_141767584, the 16-bit store at #L39
    std::uintptr_t bucketA = 0;    // 0x17675A8 (RVA): DAT_1417675a8, the first bucket array
    std::uintptr_t bucketB = 0;    // 0x17675B0 (RVA): DAT_1417675b0, the second bucket array
    std::uintptr_t nameMap = 0;    // 0x1767598 (RVA): DAT_141767598, the name map
};

bool RegistrySignalReady(const RegistrySignal& signal) noexcept;

const char* RegistrySignalUnmet(const RegistrySignal& signal) noexcept;

// The lock is read first, then an acquire fence, then the other five RVAs.
RegistrySignal ReadGameRegistrySignal(void* context) noexcept;

bool RegistryTableReadyNow() noexcept;

}  // namespace ck2se
