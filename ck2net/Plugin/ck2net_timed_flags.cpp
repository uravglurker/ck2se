// Timed character flags: the in-memory deadline index and the daily update detour.
#include "ck2net_character_internal.h"
#include "ck2net_timed_flags.h"
#include "ck2net_world.h"

#include <vector>

namespace ck2net {

namespace {

std::vector<TimedFlagIndexEntry> g_timedFlags;
unsigned int g_timedFlagEpoch = 0;
bool g_timedFlagsBuilt = false;
bool g_timedFlagsHookInstalled = false;
bool g_sweepFaultSaid = false;
bool g_sweepClearFaultSaid = false;

void SaySweepOnce(bool& said, const char* text) noexcept {
    if (said) return;
    said = true;
    CharacterLog(2, text);
}

struct FlagStoreView {
    const std::int32_t* ids;
    const std::int32_t* dates;
    int count;
    int dateCount;
};

bool ReadFlagStoreView(void* store, FlagStoreView& view) noexcept {
    view = FlagStoreView{};
    const void* idsBegin = nullptr;
    const void* idsEnd = nullptr;
    const void* datesBegin = nullptr;
    const void* datesEnd = nullptr;
    if (!character_host::SafeRead(store, kFlagStoreIdBeginOffset, idsBegin)) return false;
    if (!character_host::SafeRead(store, kFlagStoreIdEndOffset, idsEnd)) return false;
    if (!character_host::SafeRead(store, kFlagStoreDateBeginOffset, datesBegin)) return false;
    if (!character_host::SafeRead(store, kFlagStoreDateEndOffset, datesEnd)) return false;
    if (idsBegin == nullptr || idsEnd == nullptr || datesBegin == nullptr || datesEnd == nullptr)
        return false;
    const std::uintptr_t idBegin = reinterpret_cast<std::uintptr_t>(idsBegin);
    const std::uintptr_t idEnd = reinterpret_cast<std::uintptr_t>(idsEnd);
    const std::uintptr_t dateBegin = reinterpret_cast<std::uintptr_t>(datesBegin);
    const std::uintptr_t dateEnd = reinterpret_cast<std::uintptr_t>(datesEnd);
    if (idEnd < idBegin || dateEnd < dateBegin) return false;
    if ((idEnd - idBegin) % sizeof(std::int32_t) != 0 ||
        (dateEnd - dateBegin) % sizeof(std::int32_t) != 0)
        return false;
    const std::uintptr_t idBytes = idEnd - idBegin;
    const std::uintptr_t dateBytes = dateEnd - dateBegin;
    view.ids = static_cast<const std::int32_t*>(idsBegin);
    view.dates = static_cast<const std::int32_t*>(datesBegin);
    view.count = static_cast<int>(idBytes / sizeof(std::int32_t));
    view.dateCount = static_cast<int>(dateBytes / sizeof(std::int32_t));
    return true;
}

int FindFlagIndex(const FlagStoreView& view, int flagId) noexcept {
    if (view.ids == nullptr || view.count <= 0) return -1;
    __try {
        for (int index = 0; index < view.count; ++index) {
            if (view.ids[index] == flagId) return index;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    return -1;
}

bool ReadFlagDateAt(const FlagStoreView& view, int index, int& date) noexcept {
    if (view.dates == nullptr || index < 0 || index >= view.dateCount) return false;
    return character_host::SafeRead(view.dates + index, 0, date);
}

bool CallFlagClearRaw(void* store, int flagId) noexcept {
    auto clear =
        reinterpret_cast<void(__cdecl*)(void*, int)>(character_host::g_engine.flagClear);
    if (clear == nullptr || store == nullptr) return false;
    __try {
        clear(store, flagId);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

void SweepTimedFlagEntries(int now) noexcept {
    std::size_t index = 0;
    while (index < g_timedFlags.size()) {
        const TimedFlagIndexEntry entry = g_timedFlags[index];
        bool keep = false;
        void* character = CharacterByIdLookup(entry.characterId);
        if (character != nullptr && character_host::Alive(character)) {
            void* record = nullptr;
            if (character_host::SafeRead(character, kCharacterRecordOffset, record) &&
                record != nullptr) {
                void* store = static_cast<unsigned char*>(record) + kRecordFlagStoreOffset;
                FlagStoreView view{};
                if (ReadFlagStoreView(store, view)) {
                    const int found = FindFlagIndex(view, entry.flagId);
                    if (found >= 0) {
                        int date = 0;
                        if (ReadFlagDateAt(view, found, date)) {
                            if (date != entry.deadline) {
                                // Re-stamped by a script or plain set: cancel the timer, leave it held.
                            } else if (date <= now) {
                                if (CallFlagClearRaw(store, entry.flagId)) {
                                    // Cleared by the engine's flag clear body.
                                } else {
                                    SaySweepOnce(g_sweepClearFaultSaid,
                                                 "timed flag sweep: the engine flag clear call "
                                                 "failed - the entry is kept for the next tick");
                                    keep = true;
                                }
                            } else {
                                keep = true;
                            }
                        }
                    }
                }
            }
        }
        if (keep)
            ++index;
        else
            g_timedFlags.erase(g_timedFlags.begin() + index);
    }
}

bool RebuildTimedFlagIndex(const void* world, int now, unsigned int epoch) noexcept {
    g_timedFlags.clear();
    g_timedFlagsBuilt = false;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!character_host::SafeRead(world, kWorldCharacterBeginOffset, begin)) return false;
    if (!character_host::SafeRead(world, kWorldCharacterEndOffset, end)) return false;
    if (begin == nullptr && end == nullptr) {
        g_timedFlagsBuilt = true;
        g_timedFlagEpoch = epoch;
        return true;
    }
    if (begin == nullptr || end == nullptr) return false;
    const std::uintptr_t beginAddress = reinterpret_cast<std::uintptr_t>(begin);
    const std::uintptr_t endAddress = reinterpret_cast<std::uintptr_t>(end);
    if (endAddress < beginAddress) return false;
    if ((endAddress - beginAddress) % sizeof(void*) != 0) return false;
    const std::size_t characters = (endAddress - beginAddress) / sizeof(void*);
    for (std::size_t index = 0; index < characters; ++index) {
        void* character = nullptr;
        if (!character_host::SafeRead(
                reinterpret_cast<const void*>(beginAddress + index * sizeof(void*)), 0,
                character)) {
            return false;
        }
        if (character == nullptr) continue;
        std::uint32_t characterId = 0;
        if (!character_host::SafeRead(character, kCharacterIdOffset, characterId)) continue;
        if (characterId == 0) continue;
        void* record = nullptr;
        if (!character_host::SafeRead(character, kCharacterRecordOffset, record)) continue;
        if (record == nullptr) continue;
        void* store = static_cast<unsigned char*>(record) + kRecordFlagStoreOffset;
        FlagStoreView view{};
        if (!ReadFlagStoreView(store, view)) continue;
        const int count = view.count < view.dateCount ? view.count : view.dateCount;
        for (int flagIndex = 0; flagIndex < count; ++flagIndex) {
            int date = 0;
            if (!ReadFlagDateAt(view, flagIndex, date)) continue;
            if (date < now) continue;
            int flagId = 0;
            if (!character_host::SafeRead(view.ids + flagIndex, 0, flagId)) continue;
            TimedFlagIndexUpsert(static_cast<int>(characterId), flagId, date);
        }
    }
    g_timedFlagsBuilt = true;
    g_timedFlagEpoch = epoch;
    return true;
}

}  // namespace

bool TimedFlagsHookInstalled() noexcept { return g_timedFlagsHookInstalled; }

void TimedFlagsSetHookInstalled(bool installed) noexcept {
    g_timedFlagsHookInstalled = installed;
}

bool CurrentTimedNow(int& now) noexcept {
    const void* world = nullptr;
    if (!CharacterWorld(world) || world == nullptr) return false;
    if (character_host::g_engine.currentDate == nullptr) return false;
    auto accessor =
        reinterpret_cast<int*(__cdecl*)(void*)>(character_host::g_engine.currentDate);
    int* word = nullptr;
    __try {
        word = accessor(const_cast<void*>(world));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (word == nullptr) return false;
    int value = 0;
    if (!character_host::SafeRead(word, 0, value)) return false;
    now = value;
    return true;
}

void TimedFlagIndexUpsert(int characterId, int flagId, int deadline) noexcept {
    if (characterId <= 0) return;
    for (TimedFlagIndexEntry& entry : g_timedFlags) {
        if (entry.characterId == characterId && entry.flagId == flagId) {
            entry.deadline = deadline;
            return;
        }
    }
    try {
        g_timedFlags.push_back(TimedFlagIndexEntry{characterId, flagId, deadline});
    } catch (...) {
    }
}

void TimedFlagIndexDrop(int characterId, int flagId) noexcept {
    if (characterId <= 0) return;
    for (std::size_t index = 0; index < g_timedFlags.size(); ++index) {
        if (g_timedFlags[index].characterId == characterId &&
            g_timedFlags[index].flagId == flagId) {
            g_timedFlags.erase(g_timedFlags.begin() + index);
            return;
        }
    }
}

void TimedFlagIndexClear() noexcept { g_timedFlags.clear(); }

int TimedFlagIndexCount() noexcept { return static_cast<int>(g_timedFlags.size()); }

bool TimedFlagIndexAt(int index, TimedFlagIndexEntry& out) noexcept {
    if (index < 0 || static_cast<std::size_t>(index) >= g_timedFlags.size()) return false;
    out = g_timedFlags[static_cast<std::size_t>(index)];
    return true;
}

void SweepTimedFlags() noexcept {
    const void* world = nullptr;
    if (!CharacterWorld(world) || world == nullptr) {
        g_timedFlags.clear();
        g_timedFlagsBuilt = false;
        g_timedFlagEpoch = 0;
        return;
    }
    int now = 0;
    if (!CurrentTimedNow(now)) {
        SaySweepOnce(g_sweepFaultSaid,
                     "timed flag sweep: the current date could not be read - the sweep was "
                     "abandoned");
        return;
    }
    const unsigned int epoch = WorldEpoch();
    if (!g_timedFlagsBuilt || g_timedFlagEpoch != epoch) {
        if (!RebuildTimedFlagIndex(world, now, epoch)) {
            g_timedFlags.clear();
            g_timedFlagsBuilt = false;
            SaySweepOnce(g_sweepFaultSaid,
                         "timed flag sweep: the world character list or a flag store could not be "
                         "read - the index rebuild was abandoned");
            return;
        }
    }
    SweepTimedFlagEntries(now);
}

void ResetTimedFlagsState() noexcept {
    g_timedFlags.clear();
    g_timedFlagsBuilt = false;
    g_timedFlagEpoch = 0;
    g_timedFlagsHookInstalled = false;
    g_sweepFaultSaid = false;
    g_sweepClearFaultSaid = false;
    ResetTimedFlagRefusals();
}

}  // namespace ck2net
