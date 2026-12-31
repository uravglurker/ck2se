// Timed character flags: the plugin's deadline index and the daily update sweep hook.
#pragma once

#include <cstdint>

namespace ck2net {

// One timed flag the index tracks: the character id, the interned flag id and the saved deadline
// date word (a multiple of 0x18). No raw character pointers are held here.
struct TimedFlagIndexEntry {
    int characterId;
    int flagId;
    int deadline;
};

// Whether the daily update detour (FUN_140788a10) is installed. A future deadline without the
// sweep would never clear, so SetFlag(name, days) and ExtendFlag refuse while it is false.
bool TimedFlagsHookInstalled() noexcept;
void TimedFlagsSetHookInstalled(bool installed) noexcept;

// The engine date accessor (FUN_140780a60) over the live world: false when the world cell, the
// accessor or the date word cannot be read.
bool CurrentTimedNow(int& now) noexcept;

// The index, touched on the game thread only.
void TimedFlagIndexUpsert(int characterId, int flagId, int deadline) noexcept;
void TimedFlagIndexDrop(int characterId, int flagId) noexcept;
void TimedFlagIndexClear() noexcept;
int TimedFlagIndexCount() noexcept;
bool TimedFlagIndexAt(int index, TimedFlagIndexEntry& out) noexcept;

// The daily sweep: rebuilds the index when the world epoch moved (or it was never built), then
// clears expired entries, dropping absent, re-stamped and dead-character entries.
void SweepTimedFlags() noexcept;

// Drops the index, hook state and once-per-process lines; used by the test seams.
void ResetTimedFlagsState() noexcept;
// Clears the once-per-process refusal lines of the timed flag entries (ck2net_character.cpp).
void ResetTimedFlagRefusals() noexcept;

}  // namespace ck2net
