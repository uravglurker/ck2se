// The title half of the Character surface: the name decode and the title accessors.
#include "ck2net_character_internal.h"

namespace ck2net {
using namespace character_host;

namespace character_host {

void* CallCultureRegistry() noexcept {
    auto getter = reinterpret_cast<void* (__cdecl*)(void*, void*, void*, void*)>(
        g_engine.cultureRegistry);
    if (getter == nullptr) return nullptr;

    void* registry = nullptr;
    __try {
        registry = getter(nullptr, nullptr, nullptr, nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        registry = nullptr;
    }
    return registry;
}

void* CallCultureFind(void* registry, const void* name) noexcept {
    auto find = reinterpret_cast<void* (__cdecl*)(void*, const void*)>(g_engine.cultureFind);
    if (find == nullptr || registry == nullptr || name == nullptr) return nullptr;

    void* culture = nullptr;
    __try {
        culture = find(registry, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        culture = nullptr;
    }
    return culture;
}

void* ResolveCulture(void* registry, const char* name) {
    if (registry == nullptr || name == nullptr || name[0] == '\0') return nullptr;
    std::string key(name);
    void* culture = CallCultureFind(registry, &key);
    if (culture == nullptr || !ReligionNameIs(culture, kCultureNameOffset, name)) return nullptr;
    return culture;
}

}  // namespace character_host

int __cdecl CharacterCultureOf(void* character, void** outObject) noexcept {
    if (outObject != nullptr) *outObject = nullptr;
    if (!Alive(character)) return 0;

    void* culture = nullptr;
    if (!SafeRead(character, kCharacterCultureOffset, culture)) return 0;
    if (culture == nullptr || AskObject(culture, kCultureIsValidSlot) == 0) return 0;

    *outObject = culture;
    return 1;
}

int __cdecl CharacterCultureName(void* object, char* buffer, int capacity) noexcept {
    if (object == nullptr || buffer == nullptr || capacity <= 0) return -1;
    return ReadReligionName(object, kCultureNameOffset, buffer, capacity);
}

int __cdecl CharacterCultureNamed(const char* name, void** outObject) noexcept {
    if (outObject != nullptr) *outObject = nullptr;
    if (name == nullptr || name[0] == '\0' || outObject == nullptr) return 0;

    void* culture = ResolveCulture(CallCultureRegistry(), name);
    if (culture == nullptr) return 0;
    *outObject = culture;
    return 1;
}

namespace character_host {

void* CallCultureGroupFind(void* registry, const void* name) noexcept {
    auto find = reinterpret_cast<void* (__cdecl*)(void*, const void*)>(g_engine.cultureGroupFind);
    if (find == nullptr || registry == nullptr || name == nullptr) return nullptr;

    void* group = nullptr;
    __try {
        group = find(registry, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        group = nullptr;
    }
    return group;
}

void* ResolveCultureGroup(void* registry, const char* name) {
    if (registry == nullptr || name == nullptr || name[0] == '\0') return nullptr;
    std::string key(name);
    void* group = CallCultureGroupFind(registry, &key);
    if (group == nullptr || AskObject(group, kCultureGroupIsValidSlot) == 0) return nullptr;
    if (!ReligionNameIs(group, kCultureGroupNameOffset, name)) return nullptr;
    return group;
}

}  // namespace character_host


namespace character_host {

// The engine's Windows-1252: 0x80..0x9f map through this table, and the five the code page
constexpr std::uint16_t kCodePage1252[32] = {
    0x20ac, 0x0000, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021,
    0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0x0000, 0x017d, 0x0000,
    0x0000, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014,
    0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0x0000, 0x017e, 0x0178};

std::uint32_t CodePage1252Point(unsigned char value) noexcept {
    if (value < 0x80) return value;
    if (value < 0xa0) return kCodePage1252[value - 0x80];
    return value;
}

std::size_t EncodeCodePoint(std::uint32_t point, char* out) noexcept {
    if (point < 0x80) {
        out[0] = static_cast<char>(point);
        return 1;
    }
    if (point < 0x800) {
        out[0] = static_cast<char>(0xc0u | (point >> 6));
        out[1] = static_cast<char>(0x80u | (point & 0x3fu));
        return 2;
    }
    out[0] = static_cast<char>(0xe0u | (point >> 12));
    out[1] = static_cast<char>(0x80u | ((point >> 6) & 0x3fu));
    out[2] = static_cast<char>(0x80u | (point & 0x3fu));
    return 3;
}

struct TitlePoolView {
    const void* blocks;
    std::uint32_t blockCount;
    const void* entries;
    std::uint32_t entryCount;
};

bool g_titlePoolSaid = false;

void TitlePoolNotReadable() noexcept {
    if (g_titlePoolSaid) return;
    g_titlePoolSaid = true;
    Log(2, "the title pool is unreadable in this load - no title resolves, not a guessed slot");
}

// The four header fields, read from the pool the cell points at. False when the cell, the
bool ReadTitlePool(TitlePoolView& pool) noexcept {
    pool = TitlePoolView{};
    void* object = nullptr;
    if (g_engine.titlePoolCell == nullptr) return false;
    if (!SafeRead(g_engine.titlePoolCell, 0, object) || object == nullptr) return false;
    if (!SafeRead(object, kTitlePoolBlocks, pool.blocks)) return false;
    if (!SafeRead(object, kTitlePoolBlockCount, pool.blockCount)) return false;
    if (!SafeRead(object, kTitlePoolEntries, pool.entries)) return false;
    if (!SafeRead(object, kTitlePoolCount, pool.entryCount)) return false;
    return pool.blocks != nullptr && pool.entries != nullptr;
}

bool g_emptyTitleSaid = false;

// The empty CTitle by value: the cell holds a pointer and a record's +0x30 is compared with
bool ReadEmptyTitle(const void*& empty) noexcept {
    empty = nullptr;
    if (g_engine.emptyTitleCell == nullptr) return false;
    if (!SafeRead(g_engine.emptyTitleCell, 0, empty)) return false;
    return true;
}

void EmptyTitleNotReadable() noexcept {
    if (g_emptyTitleSaid) return;
    g_emptyTitleSaid = true;
    Log(2, "the empty-title cell is unreadable in this load - a title name is refused rather "
           "than read through a code pointer");
}

// The province table's {begin, end} pair, read from the world the cell points at. False
bool g_provinceWorldSaid = false;

void ProvinceWorldNotReadable() noexcept {
    if (g_provinceWorldSaid) return;
    g_provinceWorldSaid = true;
    Log(2, "the world pointer cell is unresolved or holds no world - a province answers 0, not "
           "a guessed range");
}

bool ReadProvinceTable(const void*& begin, const void*& end) noexcept {
    begin = nullptr;
    end = nullptr;
    const void* world = nullptr;
    if (!CharacterWorld(world)) return false;
    if (!SafeRead(world, kWorldProvinceBeginOffset, begin)) return false;
    if (!SafeRead(world, kWorldProvinceEndOffset, end)) return false;
    return begin != nullptr && end != nullptr &&
           reinterpret_cast<std::uintptr_t>(end) >= reinterpret_cast<std::uintptr_t>(begin);
}

// The slot an id names, from the block array. False when the id needs a block the pool
bool TitleSlot(const TitlePoolView& pool, std::uint32_t id, const void*& slot) noexcept {
    slot = nullptr;
    const std::uint32_t blockIndex = id >> kTitleBlockShift;
    if (blockIndex >= pool.blockCount) return false;
    void* block = nullptr;
    if (!SafeRead(pool.blocks, static_cast<std::size_t>(blockIndex) * sizeof(void*), block) ||
        block == nullptr) {
        return false;
    }
    slot = static_cast<const unsigned char*>(block) +
           static_cast<std::size_t>(id & kTitleSlotMask) * kTitleSlotStride;
    return true;
}

// The entry array's pointer for one id, and whether it points back at `slot` - the pool
bool TitleEntryOwns(const TitlePoolView& pool, std::uint32_t id, const void* slot) noexcept {
    void* entry = nullptr;
    if (!SafeRead(pool.entries,
                  static_cast<std::size_t>(id) * kTitleEntryStride + kTitleEntrySlot, entry)) {
        return false;
    }
    return entry != nullptr && entry == slot;
}

bool TitleSlotOwned(const TitlePoolView& pool, std::uint32_t id, const void*& slot) noexcept {
    return TitleSlot(pool, id, slot) && TitleEntryOwns(pool, id, slot);
}

enum TitleObjectFailure : int {
    kTitleFailureNone = 0,
    kTitleFailurePool = 1,          // the record class, but the pool's entry does not point back at it
    kTitleFailureUnidentified = 2,  // neither link proved it (and no class matched either)
};

// What one title object is, and the CTitle that holds its data.
struct TitleLookup {
    TitleObject shape;
    std::uint32_t recordId;   // the record's own id word, when shape is kTitleObjectRecord
    std::uint32_t ctitleId;   // the CTitle's own id word, or kTitleMarkerFree when it has none
    const void* ctitle;       // the data object, or null for a record that has none
    TitleObjectFailure failure;  // why shape is Unknown, for the one line that names it
};

// The class an object's own ctor wrote at its +0, or Unknown when this load resolved no class
TitleObject TitleClass(const void* object) noexcept {
    if (g_engine.titleRecordVtable == nullptr && g_engine.titleCtitleVtable == nullptr) {
        return kTitleObjectUnknown;
    }
    void* vtable = nullptr;
    if (!SafeRead(object, 0, vtable) || vtable == nullptr) return kTitleObjectUnknown;
    if (g_engine.titleRecordVtable != nullptr && vtable == g_engine.titleRecordVtable) {
        return kTitleObjectRecord;
    }
    if (g_engine.titleCtitleVtable != nullptr && vtable == g_engine.titleCtitleVtable) {
        return kTitleObjectCtitle;
    }
    return kTitleObjectUnknown;
}

TitleLookup TitleRecordFound(std::uint32_t recordId, const void* record) noexcept {
    TitleLookup found{};
    found.shape = kTitleObjectRecord;
    found.recordId = recordId;
    found.ctitleId = kTitleMarkerFree;
    found.failure = kTitleFailureNone;
    std::uint32_t ctitleId = kTitleMarkerFree;
    SafeRead(record, kTitleRecordCtitleOffset, found.ctitle);
    if (found.ctitle != nullptr && SafeRead(found.ctitle, kTitleCtitleIdOffset, ctitleId) &&
        ctitleId != kTitleMarkerFree) {
        found.ctitleId = ctitleId & ck2se::kTitleIdMask;
    }
    return found;
}

TitleLookup TitleCtitleFound(const void* ctitle, bool idVerified, std::uint32_t titleId) noexcept {
    TitleLookup found{};
    found.shape = kTitleObjectCtitle;
    found.ctitle = ctitle;
    found.ctitleId = idVerified ? (titleId & ck2se::kTitleIdMask) : kTitleMarkerFree;
    found.failure = kTitleFailureNone;
    return found;
}

// Which of the two title objects `object` is (ck2net_character.h, the shape contract).
TitleLookup LookupTitle(const void* object, const TitlePoolView& pool,
                        const void* empty) noexcept {
    TitleLookup found{};
    found.shape = kTitleObjectUnknown;
    found.ctitleId = kTitleMarkerFree;
    found.failure = kTitleFailureNone;
    if (object == nullptr) return found;

    if (empty != nullptr && object == empty) {
        found.shape = kTitleObjectCtitle;
        found.ctitle = object;
        return found;
    }

    std::uint32_t recordId = 0;
    bool isLinkProvedRecord = false;
    std::uint32_t marker = 0;
    if (SafeRead(object, kTitleRecordIdOffset, marker) && marker != kTitleMarkerFree) {
        const std::uint32_t id = marker & ck2se::kTitleIdMask;
        const void* slot = nullptr;
        if (id < pool.entryCount && TitleSlotOwned(pool, id, slot) && slot == object) {
            recordId = id;
            isLinkProvedRecord = true;
        }
    }

    std::uint32_t titleId = 0;
    bool isLinkProvedCtitle = false;
    if (SafeRead(object, kTitleCtitleIdOffset, titleId) && titleId != kTitleMarkerFree) {
        const std::uint32_t id = titleId & ck2se::kTitleIdMask;
        const void* slot = nullptr;
        if (id < pool.entryCount && TitleSlotOwned(pool, id, slot)) {
            const void* back = nullptr;
            if (SafeRead(slot, kTitleRecordCtitleOffset, back) && back == object) {
                isLinkProvedCtitle = true;
            }
        }
    }

    const TitleObject byClass = TitleClass(object);
    if (byClass == kTitleObjectRecord) {
        if (isLinkProvedRecord) return TitleRecordFound(recordId, object);
        found.failure = kTitleFailurePool;
        return found;
    }
    if (byClass == kTitleObjectCtitle) {
        return TitleCtitleFound(object, isLinkProvedCtitle, titleId);
    }

    if (isLinkProvedRecord) return TitleRecordFound(recordId, object);
    if (isLinkProvedCtitle) return TitleCtitleFound(object, true, titleId);
    found.failure = kTitleFailureUnidentified;
    return found;
}

// An object that is neither shape speaks once per pointer, and the first 16 distinct ones
constexpr int kTitleObjectSaidMax = 16;
const void* g_titleObjectSaid[kTitleObjectSaidMax] = {};
int g_titleObjectSaidCount = 0;
bool g_titleObjectSaidOverflow = false;

void TitleObjectRefused(const char* entry, const void* object,
                        TitleObjectFailure failure) noexcept {
    for (int index = 0; index < g_titleObjectSaidCount; ++index) {
        if (g_titleObjectSaid[index] == object) return;
    }
    if (g_titleObjectSaidCount >= kTitleObjectSaidMax) {
        if (!g_titleObjectSaidOverflow) {
            g_titleObjectSaidOverflow = true;
            Log(2, "title object: the first 16 distinct objects that could not be identified were "
                   "named - further ones are silent, not one line per handle");
        }
        return;
    }
    g_titleObjectSaid[g_titleObjectSaidCount++] = object;
    char text[400];
    if (failure == kTitleFailurePool) {
        std::snprintf(text, sizeof(text),
                      "%s: the object at %p carries the title pool record's class, but the pool's "
                      "entry at the id its +0x18 word names does not point back at it - no answer, "
                      "and its +0x3e0 is not read as a CTitle",
                      entry, object);
    } else {
        std::snprintf(text, sizeof(text),
                      "%s: the object at %p is neither a title pool record (its +0x18 id word names "
                      "no slot whose entry points back at it, or its class is another) nor a CTitle "
                      "(its +0x3e0 id word names no record whose +0x30 points back at it, or its "
                      "class is another) - no answer, not a guessed object",
                      entry, object);
    }
    Log(2, text);
}

bool ResolveTitleRecord(const void* title, void** outRecord) noexcept {
    if (outRecord != nullptr) *outRecord = nullptr;
    if (title == nullptr) return false;
    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) {
        TitlePoolNotReadable();
        return false;
    }
    const void* empty = nullptr;
    if (!ReadEmptyTitle(empty)) {
        EmptyTitleNotReadable();
        return false;
    }
    const TitleLookup found = LookupTitle(title, pool, empty);
    if (found.shape == kTitleObjectUnknown) {
        TitleObjectRefused("Title.Record", title, found.failure);
        return false;
    }
    if (found.shape == kTitleObjectRecord) {
        if (outRecord != nullptr) *outRecord = const_cast<void*>(title);
        return true;
    }
    // A CTitle: the pool entry its +0x3e0 id names is the record carrying the building vector.
    const void* ctitle = found.ctitle;
    if (ctitle == nullptr || ctitle == empty) return false;
    std::uint32_t titleId = 0;
    if (!SafeRead(ctitle, kTitleCtitleIdOffset, titleId)) return false;
    const std::uint32_t poolId = titleId & ck2se::kTitleIdMask;
    if (poolId >= pool.entryCount) return false;
    void* record = nullptr;
    if (!SafeRead(pool.entries,
                  static_cast<std::size_t>(poolId) * kTitleEntryStride + kTitleEntrySlot,
                  record)) {
        return false;
    }
    if (record == nullptr) return false;
    if (outRecord != nullptr) *outRecord = record;
    return true;
}


// The first 16 distinct refused ids speak. The table is a dedupe, not a sample: after it is
constexpr int kTitleIdSaidMax = 16;
int g_titleIdSaid[kTitleIdSaidMax] = {};
int g_titleIdSaidCount = 0;
bool g_titleIdSuppressedSaid = false;

void TitleIdRefused(int id, const char* why) noexcept {
    for (int index = 0; index < g_titleIdSaidCount; ++index) {
        if (g_titleIdSaid[index] == id) return;
    }
    if (g_titleIdSaidCount >= kTitleIdSaidMax) {
        if (!g_titleIdSuppressedSaid) {
            g_titleIdSuppressedSaid = true;
            char text[192];
            std::snprintf(text, sizeof(text),
                          "Title.Get: the first %d distinct refused ids were named - further "
                          "distinct refusals are silent, not one line per id (said once)",
                          kTitleIdSaidMax);
            Log(2, text);
        }
        return;
    }
    g_titleIdSaid[g_titleIdSaidCount++] = id;
    char text[208];
    std::snprintf(text, sizeof(text),
                  "Title.Get(%d): %s - no handle, not a guessed object", id, why);
    Log(1, text);
}

struct NameReadLog {
    const char* what;
    bool headerSaid;
    bool bytesSaid;
    bool badByteSaid[256];
};

NameReadLog g_titleNameLog = {"title name", false, false, {}};
NameReadLog g_characterNameLog = {"character name", false, false, {}};

// The first sight of a byte the code page leaves undefined, one line per value.
void NameByteRefused(NameReadLog& log, unsigned char value) noexcept {
    if (log.badByteSaid[value]) return;
    log.badByteSaid[value] = true;
    char text[224];
    std::snprintf(text, sizeof(text),
                  "%s: byte 0x%02x is not a character in Windows-1252 - answering no name, not "
                  "a substituted one",
                  log.what, static_cast<unsigned>(value));
    Log(2, text);
}

// True when [pointer, pointer + bytes) lies in one committed, readable page range.
bool CommittedReadable(const void* pointer, std::size_t bytes) noexcept {
    if (pointer == nullptr) return false;
    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(pointer, &info, sizeof(info)) == 0) return false;
    if (info.State != MEM_COMMIT) return false;
    if ((info.Protect & PAGE_NOACCESS) != 0 || (info.Protect & PAGE_GUARD) != 0) return false;
    if ((info.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                         PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) == 0) {
        return false;
    }
    const auto begin = reinterpret_cast<std::uintptr_t>(pointer);
    const auto regionEnd =
        reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
    return begin + bytes <= regionEnd;
}

void NamePageRefused(NameReadLog& log, bool header) noexcept {
    bool& said = header ? log.headerSaid : log.bytesSaid;
    if (said) return;
    said = true;
    char text[224];
    std::snprintf(text, sizeof(text),
                  header ? "%s: the string header is not in a committed page - answering no name"
                         : "%s: the string bytes are not in a committed page - answering no name",
                  log.what);
    Log(2, text);
}

// The name std::string at object+nameOffset: buffer at +0, size at +0x10, capacity at +0x18,
// with the guards the engine's own layout implies; false for a bad layout or unreadable page.
bool ReadNameString(const void* object, std::size_t nameOffset, NameReadLog& log, char* out,
                    std::size_t* outSize) noexcept {
    out[0] = '\0';
    *outSize = 0;
    if (object == nullptr) return false;

    const auto* field = static_cast<const unsigned char*>(object) + nameOffset;
    if (!CommittedReadable(field, 0x20)) {
        NamePageRefused(log, true);
        return false;
    }
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    if (!SafeRead(field, 0x10, size)) return false;
    if (!SafeRead(field, 0x18, capacity)) return false;
    if (capacity < 0xf) return false;
    if (capacity > kTitleNameMax) return false;
    if (size > capacity) return false;

    const void* data = field;  // inline while the capacity stays under the 16-byte buffer
    if (capacity > 0xf) {
        void* heap = nullptr;
        if (!SafeRead(field, 0, heap) || heap == nullptr) return false;
        if ((reinterpret_cast<std::uintptr_t>(heap) & 7u) != 0) return false;
        data = heap;
    }
    if (size != 0) {
        if (!CommittedReadable(data, static_cast<std::size_t>(size))) {
            NamePageRefused(log, false);
            return false;
        }
        __try {
            std::memcpy(out, data, static_cast<std::size_t>(size));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            out[0] = '\0';
            return false;
        }
    }
    out[size] = '\0';
    *outSize = static_cast<std::size_t>(size);
    return true;
}

// Windows-1252 -> UTF-8 into the caller's buffer, cut at a character boundary when the
int DecodeName(const char* raw, std::size_t size, NameReadLog& log, char* out,
               int capacity) noexcept {
    out[0] = '\0';
    const std::size_t room = static_cast<std::size_t>(capacity - 1);
    std::size_t used = 0;
    for (std::size_t index = 0; index < size && raw[index] != '\0'; ++index) {
        const auto value = static_cast<unsigned char>(raw[index]);
        const std::uint32_t point = CodePage1252Point(value);
        if (point == 0) {
            NameByteRefused(log, value);
            out[0] = '\0';
            return -1;
        }
        char encoded[3];
        const std::size_t length = EncodeCodePoint(point, encoded);
        if (used + length > room) break;
        std::memcpy(out + used, encoded, length);
        used += length;
    }
    out[used] = '\0';
    return static_cast<int>(used);
}

// One engine std::string at object+nameOffset decoded from Windows-1252 to UTF-8 into the
// caller's buffer, cut at a character boundary; the length written or -1 refused.
int ReadDecodedName(const void* object, std::size_t nameOffset, NameReadLog& log, char* out,
                    int capacity) noexcept {
    if (out != nullptr && capacity > 0) out[0] = '\0';
    if (object == nullptr || out == nullptr || capacity <= 0) return -1;
    char raw[kTitleNameMax + 1];
    std::size_t size = 0;
    if (!ReadNameString(object, nameOffset, log, raw, &size)) return -1;
    if (size == 0) return 0;
    return DecodeName(raw, size, log, out, capacity);
}

}  // namespace character_host

namespace {
int TitleGetPooled(int id, void** outTitle, bool loud) noexcept {
    if (outTitle != nullptr) *outTitle = nullptr;
    if (id < 0) {
        if (loud) TitleIdRefused(id, "is negative");
        return 0;
    }

    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) {
        TitlePoolNotReadable();
        return 0;
    }

    const std::uint32_t index = static_cast<std::uint32_t>(id);
    if (index >= pool.entryCount) {
        if (loud) TitleIdRefused(id, "is past this pool's entry count");
        return 0;
    }
    const void* slot = nullptr;
    if (!TitleSlot(pool, index, slot)) {
        if (loud) TitleIdRefused(id, "names a block this pool never allocated");
        return 0;
    }
    if (!TitleEntryOwns(pool, index, slot)) {
        if (loud) TitleIdRefused(id, "names a slot this pool's entry does not point back at");
        return 0;
    }
    std::uint32_t marker = 0;
    if (!SafeRead(slot, kTitleRecordIdOffset, marker)) {
        if (loud) TitleIdRefused(id, "names a slot whose id word cannot be read");
        return 0;
    }
    if (marker == kTitleMarkerFree) {
        if (loud) TitleIdRefused(id, "names a slot the pool holds as free");
        return 0;
    }

    if (outTitle != nullptr) *outTitle = const_cast<void*>(slot);
    return 1;
}
}  // namespace

int __cdecl CharacterTitleGet(int id, void** outTitle) noexcept {
    return TitleGetPooled(id, outTitle, true);
}

int __cdecl CharacterTitleGetQuiet(int id, void** outTitle) noexcept {
    return TitleGetPooled(id, outTitle, false);
}

int __cdecl CharacterTitlePoolStamp(TitlePoolStamp* outStamp) noexcept {
    if (outStamp == nullptr) return 0;
    *outStamp = TitlePoolStamp{};
    TitlePoolView view{};
    if (!ReadTitlePool(view)) return 0;
    void* pool = nullptr;
    if (!SafeRead(g_engine.titlePoolCell, 0, pool) || pool == nullptr) return 0;
    std::uint32_t highestId = 0;
    std::uint32_t used = 0;
    if (!SafeRead(pool, kTitlePoolHighestId, highestId)) return 0;
    if (!SafeRead(pool, kTitlePoolUsed, used)) return 0;
    outStamp->pool = pool;
    outStamp->entries = view.entries;
    outStamp->capacity = view.entryCount;
    outStamp->highestId = highestId;
    outStamp->used = used;
    return 1;
}

int __cdecl CharacterTitlePoolIds(std::uint32_t* ids, int idsCapacity, int* outCount,
                                  TitlePoolStamp* outStamp) noexcept {
    if (outCount != nullptr) *outCount = 0;
    TitlePoolStamp stamp{};
    if (!CharacterTitlePoolStamp(&stamp)) return 0;
    if (outStamp != nullptr) *outStamp = stamp;
    if (stamp.capacity > static_cast<std::uint32_t>(INT_MAX)) return 0;
    if (static_cast<int>(stamp.capacity) > idsCapacity) return 0;
    if (stamp.capacity > 0 && ids == nullptr) return 0;
    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) return 0;
    if (pool.entryCount != stamp.capacity) return 0;
    int count = 0;
    for (std::uint32_t id = 0; id < pool.entryCount; ++id) {
        const void* slot = nullptr;
        if (!TitleSlot(pool, id, slot)) continue;
        if (!TitleEntryOwns(pool, id, slot)) continue;
        std::uint32_t marker = 0;
        if (!SafeRead(slot, kTitleRecordIdOffset, marker)) continue;
        if (marker == kTitleMarkerFree) continue;
        ids[count++] = id;
    }
    if (outCount != nullptr) *outCount = count;
    return 1;
}

int __cdecl CharacterTitleRank(void* title) noexcept {
    if (title == nullptr) return 0;
    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) {
        TitlePoolNotReadable();
        return 0;
    }
    const void* empty = nullptr;
    if (!ReadEmptyTitle(empty)) {
        EmptyTitleNotReadable();
        return 0;
    }
    const TitleLookup found = LookupTitle(title, pool, empty);
    if (found.shape == kTitleObjectUnknown) {
        TitleObjectRefused("Title.Rank", title, found.failure);
        return 0;
    }
    return TitleTierOnCtitle(found.ctitle);
}

int __cdecl CharacterTitleProvince(void* title) noexcept {
    if (title == nullptr) return 0;
    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) {
        TitlePoolNotReadable();
        return 0;
    }
    const void* empty = nullptr;
    if (!ReadEmptyTitle(empty)) {
        EmptyTitleNotReadable();
        return 0;
    }
    const TitleLookup found = LookupTitle(title, pool, empty);
    if (found.shape == kTitleObjectUnknown) {
        TitleObjectRefused("Title.Province", title, found.failure);
        return 0;
    }
    return TitleProvinceOnCtitle(found.ctitle);
}

// `has_building` in title scope. The body
unsigned char __cdecl CharacterTitleHasBuilding(void* title, const char* name) noexcept {
    if (title == nullptr || name == nullptr || name[0] == '\0') return 0;

    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) {
        TitlePoolNotReadable();
        return 0;
    }
    const void* empty = nullptr;
    if (!ReadEmptyTitle(empty)) {
        EmptyTitleNotReadable();
        return 0;
    }
    const TitleLookup found = LookupTitle(title, pool, empty);
    if (found.shape == kTitleObjectUnknown) {
        TitleObjectRefused("Title.HasBuilding", title, found.failure);
        return 0;
    }
    if (found.ctitle == nullptr) return 0;

    std::uint32_t titleId = 0;
    if (!SafeRead(found.ctitle, kTitleCtitleIdOffset, titleId)) return 0;
    const std::uint32_t poolId = titleId & ck2se::kTitleIdMask;
    if (poolId >= pool.entryCount) return 0;
    const void* record = nullptr;
    if (!SafeRead(pool.entries,
                  static_cast<std::size_t>(poolId) * kTitleEntryStride + kTitleEntrySlot,
                  record)) {
        return 0;
    }
    if (record == nullptr) return 0;

    void* building = ResolveBuilding(name);
    if (building == nullptr) {
        if (!g_unknownBuildingSaid) {
            g_unknownBuildingSaid = true;
            char text[320];
            std::snprintf(text, sizeof(text),
                          "has_building: '%s' is not a building in this build's registry - "
                          "answering false (said once)",
                          name);
            Log(1, text);
        }
        return 0;
    }

    __try {
        const void* first = nullptr;
        const void* last = nullptr;
        if (!SafeRead(record, kTitleRecordBuildingBeginOffset, first)) return 0;
        if (!SafeRead(record, kTitleRecordBuildingEndOffset, last)) return 0;
        if (first == nullptr || last == nullptr || last < first) return 0;
        for (const unsigned char* entry = static_cast<const unsigned char*>(first);
             entry < static_cast<const unsigned char*>(last); entry += sizeof(void*)) {
            void* held = nullptr;
            std::memcpy(&held, entry, sizeof(void*));
            if (held == building) return 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return 0;
}

namespace {
// `add_building` / `remove_building` in title scope: the settlement writer the effect body calls
// (add 0x14056D010#L92, behind the holding-type gate at #L80; remove 0x14056D5F0#L84). The writer
// receives the pool record resolved through the handle's CTitle, the same record Title.HasBuilding
// reads the vector from, so the add reads back through the trigger.
unsigned char TitleWriteBuilding(void* title, const char* name, bool add) noexcept {
    if (title == nullptr || name == nullptr || name[0] == '\0') return 0;
    void* writer = add ? g_engine.holdingAddBuilding : g_engine.holdingRemoveBuilding;
    if (writer == nullptr) {
        Log(2, add ? "add_building: the engine's settlement writer did not resolve - nothing was "
                     "written"
                   : "remove_building: the engine's settlement writer did not resolve - nothing "
                     "was removed");
        return 0;
    }

    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) return 0;
    const void* empty = nullptr;
    if (!ReadEmptyTitle(empty)) return 0;
    const TitleLookup found = LookupTitle(title, pool, empty);
    if (found.shape == kTitleObjectUnknown || found.ctitle == nullptr) {
        TitleObjectRefused(add ? "Title.AddBuilding" : "Title.RemoveBuilding", title,
                           found.failure);
        return 0;
    }

    // The effect passes the POOL RECORD to the writer - the object the context's title id indexes
    // (0x14056D010#L60-L64) and whose +0x50/+0x58 the has_building trigger reads. The record is
    // the same one Title.HasBuilding resolves, not the CTitle behind it.
    std::uint32_t titleId = 0;
    if (!SafeRead(found.ctitle, kTitleCtitleIdOffset, titleId)) return 0;
    const std::uint32_t poolId = titleId & ck2se::kTitleIdMask;
    if (poolId >= pool.entryCount) return 0;
    void* record = nullptr;
    if (!SafeRead(pool.entries,
                  static_cast<std::size_t>(poolId) * kTitleEntryStride + kTitleEntrySlot,
                  record)) {
        return 0;
    }
    if (record == nullptr) return 0;

    void* building = ResolveBuilding(name);
    if (building == nullptr) {
        if (!g_unknownBuildingSaid) {
            g_unknownBuildingSaid = true;
            char text[320];
            std::snprintf(text, sizeof(text),
                          "%s: '%s' is not a building in this build's registry - nothing was "
                          "written (said once)",
                          add ? "add_building" : "remove_building", name);
            Log(1, text);
        }
        return 0;
    }

    if (add) {
        // The effect's own gate: the building's holding type must equal the title's
        // (0x14056D010#L80); a mismatch does nothing there, and the member says why.
        std::int32_t titleType = 0;
        std::int32_t buildingType = 0;
        if (!SafeRead(record, 0x2c, titleType) || !SafeRead(building, 0x480, buildingType))
            return 0;
        if (titleType != buildingType) {
            char text[320];
            std::snprintf(text, sizeof(text),
                          "add_building: '%s' is a holding type %d building and this title is type "
                          "%d - the effect does nothing here either (0x14056D010#L80)",
                          name, static_cast<int>(buildingType), static_cast<int>(titleType));
            Log(1, text);
            return 0;
        }
    }

    __try {
        if (add) {
            reinterpret_cast<void(__cdecl*)(void*, void*, char, char)>(writer)(record, building, 1,
                                                                               0);
        } else {
            reinterpret_cast<void(__cdecl*)(void*, void*, char)>(writer)(record, building, 1);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, add ? "add_building: the engine's settlement writer faulted - nothing was written"
                   : "remove_building: the engine's settlement writer faulted - nothing was "
                     "removed");
        return 0;
    }
    return 1;
}
}  // namespace

unsigned char __cdecl CharacterTitleAddBuilding(void* title, const char* name) noexcept {
    return TitleWriteBuilding(title, name, true);
}

unsigned char __cdecl CharacterTitleRemoveBuilding(void* title, const char* name) noexcept {
    return TitleWriteBuilding(title, name, false);
}

int __cdecl CharacterTitleName(void* title, char* buffer, int capacity) noexcept {
    if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
    if (title == nullptr || buffer == nullptr || capacity <= 0) return -1;

    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) {
        TitlePoolNotReadable();
        return -1;
    }
    const void* empty = nullptr;
    if (!ReadEmptyTitle(empty)) {
        EmptyTitleNotReadable();
        return -1;
    }
    const TitleLookup found = LookupTitle(title, pool, empty);
    if (found.shape == kTitleObjectUnknown) {
        TitleObjectRefused("Title.Name", title, found.failure);
        return -1;
    }
    // Either shape resolves to the CTitle: a record's +0x30 (never the record, whose +0x10 is
    const void* ctitle = found.ctitle;
    if (ctitle == nullptr || ctitle == empty) return -1;

    return ReadDecodedName(ctitle, kTitleNameOffset, g_titleNameLog, buffer, capacity);
}

int __cdecl CharacterName(void* character, char* buffer, int capacity) noexcept {
    if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
    if (buffer == nullptr || capacity <= 0) return -1;
    if (character == nullptr) return 0;  // the empty handle answers the empty string
    return ReadDecodedName(character, kCharacterNameOffset, g_characterNameLog, buffer, capacity);
}

int __cdecl CharacterTitleId(void* title) noexcept {
    if (title == nullptr) return -1;

    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) {
        TitlePoolNotReadable();
        return -1;
    }
    const void* empty = nullptr;
    if (!ReadEmptyTitle(empty)) {
        EmptyTitleNotReadable();
        return -1;
    }
    const TitleLookup found = LookupTitle(title, pool, empty);
    if (found.shape == kTitleObjectRecord) return static_cast<int>(found.recordId);
    if (found.shape == kTitleObjectCtitle) {
        // 0xffffffff is the engine's "no id": 58 of the capture's 4,863 CTitles carry it.
        return found.ctitleId == kTitleMarkerFree ? -1 : static_cast<int>(found.ctitleId);
    }
    TitleObjectRefused("Title.Id", title, found.failure);
    return -1;
}

void* __cdecl CharacterTitleHolder(void* title) noexcept {
    if (title == nullptr) return nullptr;

    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) {
        TitlePoolNotReadable();
        return nullptr;
    }
    const void* empty = nullptr;
    if (!ReadEmptyTitle(empty)) {
        EmptyTitleNotReadable();
        return nullptr;
    }
    const TitleLookup found = LookupTitle(title, pool, empty);
    if (found.shape == kTitleObjectUnknown) {
        TitleObjectRefused("Title.Holder", title, found.failure);
        return nullptr;
    }
    const void* ctitle = found.ctitle;
    if (ctitle == nullptr || ctitle == empty) return nullptr;

    void* holder = nullptr;
    if (!SafeRead(ctitle, kTitleHolderOffset, holder)) return nullptr;
    return holder;
}

void* __cdecl CharacterTitleTargetObject(void* title) noexcept {
    if (title == nullptr) return nullptr;
    TitlePoolView pool{};
    if (!ReadTitlePool(pool)) return nullptr;
    const void* empty = nullptr;
    if (!ReadEmptyTitle(empty)) return nullptr;
    const TitleLookup found = LookupTitle(title, pool, empty);
    if (found.shape == kTitleObjectUnknown || found.ctitle == nullptr ||
        found.ctitle == empty) {
        return nullptr;
    }
    if (AskObject(const_cast<void*>(found.ctitle), kTitleIsValidSlot) == 0) return nullptr;
    return const_cast<void*>(found.ctitle);
}

// Entry 22's title arm, moved here because it resolves the shape the title surface proves: a
unsigned char __cdecl CharacterIsValidScope(void* object, int kind) noexcept {
    if (object == nullptr) return 0;
    unsigned char answer = 0;
    __try {
        switch (kind) {
            case kScopeValidityCharacter:
                answer = Alive(object) ? 1 : 0;
                break;
            case kScopeValidityTitle: {
                TitlePoolView pool{};
                const void* empty = nullptr;
                if (!ReadTitlePool(pool)) {
                    TitlePoolNotReadable();
                    break;
                }
                if (!ReadEmptyTitle(empty)) {
                    EmptyTitleNotReadable();
                    break;
                }
                const TitleLookup found = LookupTitle(object, pool, empty);
                if (found.shape == kTitleObjectUnknown) {
                    TitleObjectRefused("IsValidScope(title)", object, found.failure);
                    break;
                }
                answer = AskObject(const_cast<void*>(found.ctitle), kTitleIsValidSlot) != 0 ? 1 : 0;
                break;
            }
            case kScopeValidityProvince: {
                // The link carries the id as the object value, not a pointer. The engine's own
                const auto id = reinterpret_cast<std::uintptr_t>(object);
                const void* begin = nullptr;
                const void* end = nullptr;
                if (!ReadProvinceTable(begin, end)) {
                    ProvinceWorldNotReadable();
                    break;
                }
                const auto span = reinterpret_cast<std::uintptr_t>(end) -
                                  reinterpret_cast<std::uintptr_t>(begin);
                const auto count = span / sizeof(void*);
                if (id == 0 || id >= count) break;
                const void* slot = nullptr;
                if (!SafeRead(static_cast<const unsigned char*>(begin) + id * sizeof(void*), 0,
                              slot)) {
                    break;
                }
                answer = slot != nullptr ? 1 : 0;
                break;
            }
            case kScopeValidityDynasty: {
                // The engine's own gate first (`& 2` at #L10), then the call: the order is
                if (!Alive(object)) {
                    DynastyCharacterEmpty();
                    break;
                }
                void* dynasty = nullptr;
                if (!SafeRead(object, kCharacterDynastyOffset, dynasty) || dynasty == nullptr) {
                    DynastyFieldEmpty();
                    break;
                }
                answer = AskObject(dynasty, kDynastyNotLowbornSlot) != 0 ? 1 : 0;
                break;
            }
            default:
                // Bloodline and every unassigned number: no proved test, no answer that
                ValidityKindNotProved(kind);
                break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = 0;
    }
    return answer;
}

}  // namespace ck2net
