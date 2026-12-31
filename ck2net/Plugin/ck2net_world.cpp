// The world as an id set, engine-free half: this file owns the day-scoped array, the load epoch and the attribution counter.
#include "ck2net_world.h"

#include "ck2net_character.h"

#include <windows.h>

#include <atomic>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ck2net {
namespace {

template <typename T>
bool SafeRead(const void* base, std::size_t offset, T& out) noexcept {
    if (base == nullptr) return false;
    __try {
        std::memcpy(&out, static_cast<const unsigned char*>(base) + offset, sizeof(T));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

void Log(int level, const char* text) noexcept {
    CharacterLog(level, text);
}

const char* SourceName(int source) noexcept {
    if (source == kWorldSourceCharacters) return "character";
    if (source == kWorldSourceProvinces) return "province";
    if (source == kWorldSourceTitles) return "title";
    return "unknown";
}

struct SourceView {
    const void* world;
    const void* begin;
    const void* end;
    std::uint32_t highest;   // the highest character id, the province table's last index or the title pool's highest id
    std::uint32_t rawDate;   // world+0x34c, the engine's own date word
    int day;                 // (rawDate - 43800000) / 0x18
    bool province;
    bool titles;             // the title pool behind title_pool; the tuple below is its reuse stamp
    const void* pool;
    const void* entries;
    std::uint32_t poolCapacity;
    std::uint32_t poolUsed;
};

struct SourceCache {
    bool valid;
    const void* world;
    const void* begin;
    const void* end;
    std::uint32_t highest;
    std::uint32_t rawDate;
    unsigned int epoch;
    int day;
    int count;
    int capacity;            // the ids buffer's capacity
    int materialisations;
    std::uint32_t* ids;
    bool titles;
    const void* pool;
    const void* entries;
    std::uint32_t poolCapacity;
    std::uint32_t poolUsed;
};

SourceCache g_sources[kWorldSourceCount] = {};
bool g_unreadableSaid[kWorldSourceCount] = {};
bool g_materialiseSaid[kWorldSourceCount] = {};
bool g_unknownSourceSaid = false;

// The load epoch: a pointer compare cannot tell a freed CWorld reallocated at the same address from the old one.
std::atomic<unsigned int> g_worldEpoch{0};

bool ReadSourceView(int source, SourceView& view) noexcept {
    view = SourceView{};
    const void* world = nullptr;
    if (!CharacterWorld(world)) return false;

    std::uint32_t date = 0;
    if (!SafeRead(world, kWorldDateOffset, date)) return false;
    view.world = world;
    view.rawDate = date;
    view.day = static_cast<int>((static_cast<std::int64_t>(date) - kWorldDateEpoch) /
                                kWorldDateTicksPerDay);

    if (source == kWorldSourceCharacters) {
        const void* begin = nullptr;
        const void* end = nullptr;
        std::uint32_t highest = 0;
        if (!SafeRead(world, kWorldCharacterBeginOffset, begin)) return false;
        if (!SafeRead(world, kWorldCharacterEndOffset, end)) return false;
        if (!SafeRead(world, kWorldHighestCharacterIdOffset, highest)) return false;
        // A world with no characters has a zeroed vector: an empty source, not an unreadable one.
        if (begin == nullptr && end == nullptr) {
            view.begin = nullptr;
            view.end = nullptr;
            view.highest = highest;
            view.province = false;
            return true;
        }
        if (begin == nullptr || end == nullptr) return false;
        if (reinterpret_cast<std::uintptr_t>(end) < reinterpret_cast<std::uintptr_t>(begin)) {
            return false;
        }
        view.begin = begin;
        view.end = end;
        view.highest = highest;
        view.province = false;
        return true;
    }

    if (source == kWorldSourceProvinces) {
        const void* begin = nullptr;
        const void* end = nullptr;
        if (!SafeRead(world, kWorldProvinceBeginOffset, begin)) return false;
        if (!SafeRead(world, kWorldProvinceEndOffset, end)) return false;
        if (begin == nullptr || end == nullptr) return false;
        if (reinterpret_cast<std::uintptr_t>(end) < reinterpret_cast<std::uintptr_t>(begin)) {
            return false;
        }
        const std::uintptr_t span = reinterpret_cast<std::uintptr_t>(end) -
                                    reinterpret_cast<std::uintptr_t>(begin);
        const std::uintptr_t elements = span / sizeof(void*);
        if (elements > UINT_MAX) return false;
        view.begin = begin;
        view.end = end;
        view.highest = static_cast<std::uint32_t>(elements > 0 ? elements - 1 : 0);
        view.province = true;
        return true;
    }

    if (source == kWorldSourceTitles) {
        TitlePoolStamp stamp{};
        if (!CharacterTitlePoolStamp(&stamp)) return false;
        view.titles = true;
        view.pool = stamp.pool;
        view.entries = stamp.entries;
        view.poolCapacity = stamp.capacity;
        view.poolUsed = stamp.used;
        view.highest = stamp.highestId;
        return true;
    }

    return false;
}

bool Materialise(SourceCache& cache, const SourceView& view) noexcept {
    if (view.titles) {
        // The pool reuses freed slots, so a pool header change costs one walk instead of the
        // append-only reuse the character and province arrays allow.
        for (int attempt = 0; attempt < 2; ++attempt) {
            TitlePoolStamp stamp{};
            if (!CharacterTitlePoolStamp(&stamp)) return false;
            if (stamp.capacity > static_cast<std::uint32_t>(INT_MAX)) return false;
            if (static_cast<int>(stamp.capacity) > cache.capacity) {
                void* grown = std::realloc(cache.ids,
                                           static_cast<std::size_t>(stamp.capacity) * sizeof(std::uint32_t));
                if (grown == nullptr) return false;
                cache.ids = static_cast<std::uint32_t*>(grown);
                cache.capacity = static_cast<int>(stamp.capacity);
            }
            int count = 0;
            TitlePoolStamp walked{};
            if (!CharacterTitlePoolIds(cache.ids, cache.capacity, &count, &walked)) continue;
            cache.valid = true;
            cache.titles = true;
            cache.world = view.world;
            cache.begin = nullptr;
            cache.end = nullptr;
            cache.pool = walked.pool;
            cache.entries = walked.entries;
            cache.poolCapacity = walked.capacity;
            cache.poolUsed = walked.used;
            cache.highest = walked.highestId;
            cache.rawDate = view.rawDate;
            cache.epoch = WorldEpoch();
            cache.day = view.day;
            cache.count = count;
            ++cache.materialisations;
            return true;
        }
        return false;
    }

    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(view.begin);
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(view.end);
    const std::uintptr_t span = end - begin;
    if (span % sizeof(void*) != 0) return false;
    const std::size_t elements = span / sizeof(void*);
    if (elements > static_cast<std::size_t>(INT_MAX)) return false;

    if (elements > 0 && static_cast<std::size_t>(cache.capacity) < elements) {
        void* grown = std::realloc(cache.ids, elements * sizeof(std::uint32_t));
        if (grown == nullptr) return false;
        cache.ids = static_cast<std::uint32_t*>(grown);
        cache.capacity = static_cast<int>(elements);
    }

    int count = 0;
    if (view.province) {
        for (std::size_t index = 1; index < elements; ++index) {
            void* slot = nullptr;
            if (!SafeRead(reinterpret_cast<const void*>(begin + index * sizeof(void*)), 0,
                          slot)) {
                return false;
            }
            if (slot != nullptr) cache.ids[count++] = static_cast<std::uint32_t>(index);
        }
    } else {
        for (std::size_t index = 0; index < elements; ++index) {
            void* object = nullptr;
            if (!SafeRead(reinterpret_cast<const void*>(begin + index * sizeof(void*)), 0,
                          object)) {
                return false;
            }
            if (object == nullptr) continue;
            std::uint32_t id = 0;
            if (!SafeRead(object, kCharacterIdOffset, id)) continue;
            cache.ids[count++] = id;
        }
    }

    cache.valid = true;
    cache.titles = false;
    cache.world = view.world;
    cache.begin = view.begin;
    cache.end = view.end;
    cache.pool = nullptr;
    cache.entries = nullptr;
    cache.poolCapacity = 0;
    cache.poolUsed = 0;
    cache.highest = view.highest;
    cache.rawDate = view.rawDate;
    cache.epoch = WorldEpoch();
    cache.day = view.day;
    cache.count = count;
    ++cache.materialisations;
    return true;
}

bool EnsureSource(int source, SourceView& view) noexcept {
    if (source < 0 || source >= kWorldSourceCount) {
        if (!g_unknownSourceSaid) {
            g_unknownSourceSaid = true;
            Log(2, "WorldSource: a source number this build does not know - answering no ids, "
                   "not another set");
        }
        return false;
    }

    if (!ReadSourceView(source, view)) {
        // A cache from an earlier read cannot answer for a source that is unreadable now.
        g_sources[source].valid = false;
        g_sources[source].count = 0;
        if (!g_unreadableSaid[source]) {
            g_unreadableSaid[source] = true;
            const char* missing =
                source == kWorldSourceCharacters
                    ? "the world pointer or its character vector is absent"
                    : source == kWorldSourceProvinces
                          ? "the world pointer or its province table is absent"
                          : "the title pool is absent or unreadable";
            char text[256];
            std::snprintf(text, sizeof(text),
                          "the world source is unreadable: %s - answering no ids, not a guessed "
                          "range",
                          missing);
            Log(2, text);
        }
        return false;
    }

    SourceCache& cache = g_sources[source];
    const bool sameWorld = cache.valid && cache.world == view.world;
    const bool sameDay = sameWorld && cache.day == view.day;
    const bool sameEpoch = sameDay && cache.epoch == WorldEpoch();
    const bool reuse =
        view.titles
            ? sameEpoch && cache.titles && cache.pool == view.pool &&
                  cache.entries == view.entries && cache.poolCapacity == view.poolCapacity &&
                  cache.poolUsed == view.poolUsed && cache.highest == view.highest
            : sameEpoch &&
                  reinterpret_cast<std::uintptr_t>(view.end) >=
                      reinterpret_cast<std::uintptr_t>(cache.end) &&
                  view.highest >= cache.highest && view.rawDate >= cache.rawDate;
    if (reuse) return true;

    if (!Materialise(cache, view)) {
        cache.count = 0;
        cache.valid = false;
        if (!g_materialiseSaid[source]) {
            g_materialiseSaid[source] = true;
            Log(2, "the world source could not be materialised (a fault or no memory) - "
                   "answering no ids for this load");
        }
        return false;
    }
    return true;
}


constexpr int kScanSlots = 32;

struct ScanRecord {
    int source;
    std::uint32_t callerHash;
    int count;
    bool logged;
};

ScanRecord g_scans[kScanSlots] = {};
int g_scanCount = 0;
std::int64_t g_scanDay = INT_MIN - 1LL;

std::uint32_t HashCaller(const char* caller) noexcept {
    std::uint32_t hash = 2166136261u;
    if (caller == nullptr) return hash;
    for (int index = 0; index < 511 && caller[index] != '\0'; ++index) {
        hash ^= static_cast<unsigned char>(caller[index]);
        hash *= 16777619u;
    }
    return hash;
}

void NoteScan(int source, const char* caller, int day) noexcept {
    if (g_scanDay != day) {
        g_scanDay = day;
        for (int index = 0; index < kScanSlots; ++index) g_scans[index] = ScanRecord{};
        g_scanCount = 0;
    }

    const std::uint32_t hash = HashCaller(caller);
    for (int index = 0; index < g_scanCount; ++index) {
        if (g_scans[index].source != source || g_scans[index].callerHash != hash) continue;
        ++g_scans[index].count;
        if (g_scans[index].count == 2 && !g_scans[index].logged) {
            g_scans[index].logged = true;
            char text[512];
            std::snprintf(text, sizeof(text),
                          "ck2net: mod '%s' scanned the %s world source %d times on day %d - "
                          "the id array is reused, not rebuilt; this line is attribution, not "
                          "a refusal",
                          caller != nullptr && caller[0] != '\0' ? caller : "(unknown)",
                          SourceName(source), g_scans[index].count, day);
            Log(1, text);
        }
        return;
    }

    int slot = g_scanCount;
    if (slot >= kScanSlots) {
        slot = 0;
        for (int index = 1; index < kScanSlots; ++index) {
            if (g_scans[index].count < g_scans[slot].count) slot = index;
        }
    } else {
        ++g_scanCount;
    }
    g_scans[slot].source = source;
    g_scans[slot].callerHash = hash;
    g_scans[slot].count = 1;
    g_scans[slot].logged = false;
}

}  // namespace

int __cdecl WorldSourceCount(int source, const char* caller) noexcept {
    SourceView view{};
    if (!EnsureSource(source, view)) return 0;
    NoteScan(source, caller, view.day);
    return g_sources[source].count;
}

int __cdecl WorldSourceStep(int source, int index, int* outId) noexcept {
    if (outId != nullptr) *outId = -1;
    if (source < 0 || source >= kWorldSourceCount) {
        SourceView view{};
        EnsureSource(source, view);  // one refusal line for an unknown source
        return 0;
    }
    SourceCache& cache = g_sources[source];
    if (!cache.valid) {
        SourceView view{};
        if (!EnsureSource(source, view)) return 0;
    }
    if (outId != nullptr && index >= 0 && index < cache.count) {
        *outId = static_cast<int>(cache.ids[index]);
    }
    return cache.count;
}

int __cdecl WorldCharacterById(int id, void** outCharacter) noexcept {
    if (outCharacter == nullptr) return 0;
    *outCharacter = nullptr;
    if (id <= 0) return 0;

    void* object = CharacterByIdLookup(id);
    if (object == nullptr) return 0;
    if (CharacterIsValid(object) == 0) return 0;
    *outCharacter = object;
    return 1;
}

int WorldSourceMaterialisations(int source) noexcept {
    if (source < 0 || source >= kWorldSourceCount) return -1;
    return g_sources[source].materialisations;
}

int WorldSourceDay(int source) noexcept {
    if (source < 0 || source >= kWorldSourceCount) return -1;
    return g_sources[source].valid ? g_sources[source].day : -1;
}

void WorldEpochBump() noexcept {
    g_worldEpoch.fetch_add(1, std::memory_order_acq_rel);
}

unsigned int WorldEpoch() noexcept {
    return g_worldEpoch.load(std::memory_order_acquire);
}

}  // namespace ck2net
