// The world as an id set. One id array per game day, every caller in that day reuses it, nothing is refused.
// The world source is the vector at world+0x100 (bucket A only; +0x148 is not enumerated), the province array at +0x278 and the title pool behind the title_pool cell.
// The array holds ids, not handles: a handle dies with the call that produced it, an id is re-resolvable through the by-id registry.
// The day is (world+0x34c - 43800000) / 0x18; a load is detected by the world-ctor epoch, not by the date.
// The scan counter is attribution: the second scan by a caller in a day writes one line, and the world is still served.
#pragma once

#include <cstdint>

namespace ck2net {

// The world sources, in the order of the ABI (entries 49-50): appending a source appends here.
enum WorldSource : int {
    kWorldSourceCharacters = 0,
    kWorldSourceProvinces = 1,
    kWorldSourceTitles = 2,   // allocated title pool entries, in pool id order
    kWorldSourceCount
};

// -> the enumerated id count, materialising the source once per game day; 0 for an unknown source.
int __cdecl WorldSourceCount(int source, const char* caller) noexcept;

// -> the enumerated count and, when the index is in range, the id at it; *outId starts at -1.
int __cdecl WorldSourceStep(int source, int index, int* outId) noexcept;

// -> 1 and the live character; 0 for an unknown id or one whose +0x1e9 bit is clear. The engine's by-id registry, not a scan.
int __cdecl WorldCharacterById(int id, void** outCharacter) noexcept;

// Diagnostics: materialisations since process start, and the day the current array was taken on (-1 when none).
int WorldSourceMaterialisations(int source) noexcept;
int WorldSourceDay(int source) noexcept;

// The load epoch: bumped on every CWorld construction, so a freed CWorld reallocated at the same address cannot pass the stamp.
void WorldEpochBump() noexcept;
unsigned int WorldEpoch() noexcept;

}  // namespace ck2net
