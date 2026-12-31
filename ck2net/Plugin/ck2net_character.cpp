// The Character accessors, engine-free half.
#include "ck2net_character_internal.h"
#include "ck2net_active_events.h"
#include "ck2net_timed_flags.h"

#include <windows.h>

#include <atomic>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace ck2net {
using namespace character_host;
namespace character_host {

bool g_unknownTraitSaid = false;
bool g_unknownTraitRemoveSaid = false;
bool g_unknownLawSaid = false;
bool g_hasGlobalFlagWorldSaid = false;
bool g_setGlobalFlagWorldSaid = false;
bool g_clearGlobalFlagWorldSaid = false;
bool g_timedDaysSaid = false;
bool g_timedCapSaid = false;
bool g_timedHookSaid = false;
bool g_timedUnwiredSaid = false;
bool g_timedFaultSaid = false;

static_assert(sizeof(std::string) == 0x20,
              "the engine's variable and flag setters take an MSVC std::string");
struct MsStringLayout {
    char buffer[16];
    std::size_t size;
    std::size_t capacity;
};
static_assert(sizeof(MsStringLayout) == 0x20, "MSVC std::string is 0x20 bytes");
static_assert(offsetof(MsStringLayout, size) == 0x10, "std::string size lives at +0x10");
static_assert(offsetof(MsStringLayout, capacity) == 0x18,
              "std::string capacity lives at +0x18");
constexpr std::size_t kMsStringInlineCapacity = sizeof(MsStringLayout::buffer) - 1;

void Log(int level, const char* text) noexcept {
    if (g_engine.log != nullptr && text != nullptr) g_engine.log(level, text);
}


bool Alive(const void* character) noexcept {
    unsigned char flags = 0;
    if (!SafeRead(character, kCharacterValidityFlagsOffset, flags)) return false;
    return (flags & kCharacterValidBit) != 0;
}

void* Record(const void* character) noexcept {
    void* record = nullptr;
    SafeRead(character, kCharacterRecordOffset, record);
    return record;
}

using ByteMethod = unsigned char(__cdecl*)(void*);

// A virtual call through `object`'s vtable at a byte offset; 0 when the object, its
unsigned char AskObject(void* object, std::size_t slotOffset) noexcept {
    void* vtable = nullptr;
    void* method = nullptr;
    if (!SafeRead(object, 0, vtable) || vtable == nullptr) return 0;
    if (!SafeRead(vtable, slotOffset, method) || method == nullptr) return 0;

    unsigned char answer = 0;
    __try {
        answer = reinterpret_cast<ByteMethod>(method)(object);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = 0;
    }
    return answer;
}

bool g_validityKindSaid[64] = {};
bool g_validityUnknownSaid = false;

void ValidityKindNotProved(int kind) noexcept {
    if (kind >= 0 && kind < 64) {
        if (g_validityKindSaid[kind]) return;
        g_validityKindSaid[kind] = true;
    } else {
        if (g_validityUnknownSaid) return;
        g_validityUnknownSaid = true;
    }
    char text[160];
    std::snprintf(text, sizeof(text),
                  "IsValidScope: no proven validity test for scope kind %d in this build - "
                  "answering 0, not data",
                  kind);
    Log(2, text);
}

bool g_dynastyCharacterEmptySaid = false;
bool g_dynastyFieldEmptySaid = false;

void DynastyCharacterEmpty() noexcept {
    if (g_dynastyCharacterEmptySaid) return;
    g_dynastyCharacterEmptySaid = true;
    Log(2, "IsValidScope kind 6: the character fails the engine's +0x1e9 validity bit - the "
           "dynasty call is not made and the answer is 0, not lowborn-ness read off freed memory");
}

void DynastyFieldEmpty() noexcept {
    if (g_dynastyFieldEmptySaid) return;
    g_dynastyFieldEmptySaid = true;
    Log(2, "IsValidScope kind 6: the character's dynasty field at +0xc0 is null - no call is made "
           "and the answer is 0, as the trigger's own assert does");
}

// The name-resolving entry point (CK2AL FUN_1406e9390) takes a pointer whose +8 is the
struct NamedArgument {
    void* unused;
    std::string name;
};

void* CallResolve(void* argument) noexcept {
    auto resolve = reinterpret_cast<void* (__cdecl*)(void*)>(g_engine.resolveNamed);
    if (resolve == nullptr) return nullptr;
    void* resolved = nullptr;
    __try {
        resolved = resolve(argument);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        resolved = nullptr;
    }
    return resolved;
}

bool CallAddWealth(void* character, std::int64_t amount) noexcept {
    auto addWealth = reinterpret_cast<void (__cdecl*)(void*, std::int64_t*)>(g_engine.addWealth);
    if (addWealth == nullptr) return false;
    __try {
        addWealth(character, &amount);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool ReadTraitId(void* trait, std::uint32_t& id) noexcept {
    std::uint32_t found = 0;
    if (!SafeRead(trait, kTraitIdOffset, found)) return false;
    id = found;
    return true;
}

void CallTraitInsert(void* character, void* trait) noexcept {
    auto insert = reinterpret_cast<void (__cdecl*)(void*, void*, char)>(g_engine.traitInsert);
    if (insert == nullptr) return;
    __try {
        insert(character, trait, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "add_trait: the engine's insert call faulted; nothing was added");
    }
}

// The engine's own erase; its third argument selects the recompute pair (1), not an add/remove flag.
void CallTraitErase(void* character, void* trait) noexcept {
    auto erase = reinterpret_cast<void (__cdecl*)(void*, void*, char)>(g_engine.traitErase);
    if (erase == nullptr) return;
    __try {
        erase(character, trait, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "remove_trait: the engine's erase call faulted; nothing was removed");
    }
}

void* FlagStore(const void* character) noexcept {
    void* record = Record(character);
    if (record == nullptr) return nullptr;
    return static_cast<unsigned char*>(record) + kRecordFlagStoreOffset;
}

// The world's flag store container at world+0x68: the same 0x40-byte shape as a character's
// record+0x70. False when the world cell did not resolve, the world is null, or the store header
// cannot be read; the caller answers 0 / no-op and logs one line.
bool WorldFlagStore(void*& store) noexcept {
    store = nullptr;
    const void* world = nullptr;
    if (!CharacterWorld(world) || world == nullptr) return false;
    void* base = static_cast<unsigned char*>(const_cast<void*>(world)) + kWorldFlagStoreOffset;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(base, kFlagStoreIdBeginOffset, begin)) return false;
    if (!SafeRead(base, kFlagStoreIdEndOffset, end)) return false;
    if (begin != nullptr && end != nullptr && end < begin) return false;
    store = base;
    return true;
}

void SayGlobalFlagStoreOnce(bool& said, const char* call) noexcept {
    if (said) return;
    said = true;
    char text[192];
    std::snprintf(text, sizeof(text),
                  "%s: the world flag store at world+0x68 is unavailable (the world pointer is "
                  "unresolved or null, or the store is unreadable) - answering 0 / no-op",
                  call);
    Log(2, text);
}

void* VariableStore(const void* character) noexcept {
    void* record = Record(character);
    if (record == nullptr) return nullptr;
    return static_cast<unsigned char*>(record) + kRecordVariableStoreOffset;
}

// The store's own lookup (CK2AL FUN_140462070): case-insensitive, 0 when the name is
void* FindVariable(void* store, const char* name) noexcept {
    auto find = reinterpret_cast<void* (__cdecl*)(void*, const char*)>(g_engine.variableFind);
    if (find == nullptr || store == nullptr || name == nullptr) return nullptr;
    void* entry = nullptr;
    __try {
        entry = find(store, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        entry = nullptr;
    }
    return entry;
}

void CallSetVariable(void* store, const void* name, const std::int32_t* value) noexcept {
    auto set = reinterpret_cast<void (__cdecl*)(void*, const void*, const std::int32_t*)>(
        g_engine.variableSet);
    if (set == nullptr || store == nullptr || name == nullptr || value == nullptr) return;
    __try {
        set(store, name, value);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;  // the write did not happen and there is nothing to undo
    }
}

void WriteVariable(void* store, const char* name, std::int32_t value) noexcept {
    std::string key(name);
    CallSetVariable(store, &key, &value);
}

// A plain character flag is interned under the script name itself (0x140569400 clears the
// name field and keeps the parse-time id; only the script's `flag@target` form builds a
// suffixed key at runtime). The character's own store holds the interned ids.
int ProbeFlag(const std::string& key) noexcept {
    auto probe = reinterpret_cast<int(__cdecl*)(const std::string*)>(g_engine.flagProbe);
    if (probe == nullptr) return -1;
    int id = -1;
    __try {
        id = probe(&key);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        id = -1;
    }
    return id;
}

int InternFlag(const std::string& key) noexcept {
    auto intern = reinterpret_cast<int(__cdecl*)(const std::string*)>(g_engine.flagIntern);
    if (intern == nullptr) return -1;
    int id = -1;
    __try {
        id = intern(&key);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        id = -1;
    }
    return id;
}

void CallFlagSet(void* store, int id) noexcept {
    auto set = reinterpret_cast<void(__cdecl*)(void*, int)>(g_engine.flagSet);
    if (set == nullptr || store == nullptr) return;
    __try {
        set(store, id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;  // the write did not happen and there is nothing to undo
    }
}

void CallFlagClear(void* store, int id) noexcept {
    auto clear = reinterpret_cast<void(__cdecl*)(void*, int)>(g_engine.flagClear);
    if (clear == nullptr || store == nullptr) return;
    __try {
        clear(store, id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
}

// The id vector scan (0x140B27120#L26-L34), in its own function so __try does not sit in
bool FlagIdPresent(void* store, int id) noexcept {
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(store, kFlagStoreIdBeginOffset, begin)) return false;
    if (!SafeRead(store, kFlagStoreIdEndOffset, end)) return false;
    if (begin == nullptr || end == nullptr || end < begin) return false;
    __try {
        for (const auto* flag = static_cast<const std::int32_t*>(begin);
             flag < static_cast<const std::int32_t*>(end); ++flag) {
            if (*flag == id) return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return false;
}

void SayTimedOnce(bool& said, int level, const char* text) noexcept {
    if (said) return;
    said = true;
    Log(level, text);
}

int CharacterIdWord(const void* character) noexcept {
    std::uint32_t id = 0;
    if (!SafeRead(character, kCharacterIdOffset, id)) return 0;
    return static_cast<int>(id);
}

// Finds the flag id in the store's id vector and reads the parallel date word at the same index.
// False for not held or an unreadable store vector.
bool ReadFlagEntry(void* store, int id, int& outIndex, int& outDate) noexcept {
    const void* idsBegin = nullptr;
    const void* idsEnd = nullptr;
    const void* datesBegin = nullptr;
    const void* datesEnd = nullptr;
    if (!SafeRead(store, kFlagStoreIdBeginOffset, idsBegin)) return false;
    if (!SafeRead(store, kFlagStoreIdEndOffset, idsEnd)) return false;
    if (!SafeRead(store, kFlagStoreDateBeginOffset, datesBegin)) return false;
    if (!SafeRead(store, kFlagStoreDateEndOffset, datesEnd)) return false;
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
    const int count = static_cast<int>((idEnd - idBegin) / sizeof(std::int32_t));
    const int dateCount = static_cast<int>((dateEnd - dateBegin) / sizeof(std::int32_t));
    __try {
        const auto* ids = static_cast<const std::int32_t*>(idsBegin);
        const auto* dates = static_cast<const std::int32_t*>(datesBegin);
        for (int index = 0; index < count; ++index) {
            if (ids[index] != id) continue;
            if (index >= dateCount) return false;
            outIndex = index;
            outDate = dates[index];
            return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return false;
}

bool WriteFlagDateAt(void* store, int index, int date) noexcept {
    if (store == nullptr || index < 0) return false;
    const void* datesBegin = nullptr;
    const void* datesEnd = nullptr;
    if (!SafeRead(store, kFlagStoreDateBeginOffset, datesBegin)) return false;
    if (!SafeRead(store, kFlagStoreDateEndOffset, datesEnd)) return false;
    if (datesBegin == nullptr || datesEnd == nullptr) return false;
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(datesBegin);
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(datesEnd);
    if (end < begin || (end - begin) % sizeof(std::int32_t) != 0) return false;
    if (static_cast<std::size_t>(index) >= (end - begin) / sizeof(std::int32_t)) return false;
    __try {
        std::memcpy(const_cast<unsigned char*>(static_cast<const unsigned char*>(datesBegin)) +
                        static_cast<std::size_t>(index) * sizeof(std::int32_t),
                    &date, sizeof(date));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool ResolveTrait(const char* name, void*& trait, std::uint32_t& id) noexcept {
    trait = nullptr;
    if (g_engine.resolveNamed == nullptr || name == nullptr || name[0] == '\0') return false;

    NamedArgument argument{};
    argument.name.assign(name);
    void* resolved = CallResolve(&argument);
    if (resolved == nullptr) return false;
    if (AskObject(resolved, kTraitIsValidSlot) == 0) return false;
    if (!ReadTraitId(resolved, id)) return false;
    trait = resolved;
    return true;
}



struct ContainerPlace {
    const void* base;
    std::size_t beginOffset;
    std::size_t endOffset;
};

// The realm object: *(record + 0xb0) is a wrapper and the realm is the pointer at wrapper+8
void* RealmObject(const void* character) noexcept {
    void* record = Record(character);
    if (record == nullptr) return nullptr;
    void* wrapper = nullptr;
    if (!SafeRead(record, kRecordRealmWrapperOffset, wrapper) || wrapper == nullptr) return nullptr;
    void* realm = nullptr;
    if (!SafeRead(wrapper, kRealmWrapperObjectOffset, realm)) return nullptr;
    return realm;
}

// The court head's realm: any_courtier's own chain, *(*(*(char+0x130)+0x28)+0xb0)+8. For
void* CourtRealmObject(const void* character) noexcept {
    void* head = nullptr;
    if (!SafeRead(character, kCharacterCourtHeadOffset, head) || head == nullptr) return nullptr;
    void* record = Record(head);
    if (record == nullptr) return nullptr;
    void* wrapper = nullptr;
    if (!SafeRead(record, kRecordRealmWrapperOffset, wrapper) || wrapper == nullptr) return nullptr;
    void* realm = nullptr;
    if (!SafeRead(wrapper, kRealmWrapperObjectOffset, realm)) return nullptr;
    return realm;
}

bool ContainerPlaceFor(const void* character, int container, ContainerPlace& place) noexcept {
    place = ContainerPlace{};
    switch (container) {
        case kContainerTitles:
            place.base = RealmObject(character);
            place.beginOffset = kRealmTitleBeginOffset;
            place.endOffset = kRealmTitleEndOffset;
            break;
        case kContainerVassals:
            place.base = RealmObject(character);
            place.beginOffset = kRealmVassalBeginOffset;
            place.endOffset = kRealmVassalEndOffset;
            break;
        case kContainerCourtiers:
            place.base = CourtRealmObject(character);
            place.beginOffset = kRealmCourtierBeginOffset;
            place.endOffset = kRealmCourtierEndOffset;
            break;
        case kContainerChildren:
            place.base = character;
            place.beginOffset = kCharacterChildBeginOffset;
            place.endOffset = kCharacterChildEndOffset;
            break;
        default:
            return false;
    }
    return place.base != nullptr;
}

// (end - begin) >> 3, the expression every walking body uses. A null or reversed pair is
int VectorCount(const void* begin, const void* end) noexcept {
    if (begin == nullptr || end == nullptr) return 0;
    const auto* first = static_cast<const unsigned char*>(begin);
    const auto* last = static_cast<const unsigned char*>(end);
    if (last < first) return 0;
    const std::size_t count =
        static_cast<std::size_t>(last - first) / sizeof(void*);
    if (count > static_cast<std::size_t>(INT_MAX)) return INT_MAX;
    return static_cast<int>(count);
}

namespace {

const void* RealmOfRecord(const void* record) noexcept {
    if (record == nullptr) return nullptr;
    const void* wrapper = nullptr;
    if (!SafeRead(record, kRecordRealmWrapperOffset, wrapper) || wrapper == nullptr) return nullptr;
    const void* realm = nullptr;
    if (!SafeRead(wrapper, kRealmWrapperObjectOffset, realm)) return nullptr;
    return realm;
}

const void* CourtHead(const void* character) noexcept {
    const void* head = nullptr;
    if (!SafeRead(character, kCharacterCourtHeadOffset, head)) return nullptr;
    return head;
}

bool ElementFrom(const void* begin, const void* end, int index, void*& element) noexcept {
    element = nullptr;
    if (index < 0 || index >= VectorCount(begin, end)) return false;
    void* value = nullptr;
    if (!SafeRead(begin, static_cast<std::size_t>(index) * sizeof(void*), value)) return false;
    element = value;
    return true;
}

template <typename Visitor>
bool VisitPair(const void* base, std::size_t beginOffset, std::size_t endOffset,
               Visitor visit) noexcept {
    if (base == nullptr) return true;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(base, beginOffset, begin)) return true;
    if (!SafeRead(base, endOffset, end)) return true;
    const int count = VectorCount(begin, end);
    for (int index = 0; index < count; ++index) {
        void* element = nullptr;
        if (!ElementFrom(begin, end, index, element)) continue;
        if (!visit(element)) return false;
    }
    return true;
}

bool KeptByFlags(const void* element) noexcept {
    const void* record = nullptr;
    if (!SafeRead(element, kCharacterRecordOffset, record) || record == nullptr) return true;
    unsigned char flags = 0;
    if (!SafeRead(record, kRecordSecondFlagsOffset, flags)) return true;
    return (flags & kRecordSecondFlagBit) == 0;
}

bool KeptByDates(const void* element) noexcept {
    const void* world = nullptr;
    if (!CharacterWorld(world) || world == nullptr) return true;
    std::int32_t now = 0;
    if (!SafeRead(world, kWorldDateOffset, now)) return true;
    std::int32_t born = 0;
    std::int32_t died = 0;
    if (!SafeRead(element, kCharacterBirthDateOffset, born)) return true;
    if (!SafeRead(element, kCharacterDeathDateOffset, died)) return true;
    return born <= now && now < died;
}

bool KeptByVassalLink(const void* element, const void* courtHead) noexcept {
    if (element == nullptr) return false;
    const void* record = nullptr;
    if (!SafeRead(element, kCharacterRecordOffset, record) || record == nullptr) return true;
    unsigned char flags = 0;
    if (!SafeRead(record, kRecordFlagsOffset, flags)) return true;
    if ((flags & kRecordPlayerBit) == 0) return true;
    const void* link = nullptr;
    if (!SafeRead(element, kCharacterCourtLinkOffset, link)) return true;
    return link != courtHead || link == element;
}

}  // namespace

template <typename Visitor>
void VisitSetCandidates(void* character, int kind, Visitor visit) noexcept {
    switch (kind) {
        case kContainerSiblings: {
            const void* parents[2] = {nullptr, nullptr};
            SafeRead(character, kCharacterFatherOffset, parents[0]);
            SafeRead(character, kCharacterMotherOffset, parents[1]);
            int position = 0;
            for (const void* parent : parents) {
                if (parent == nullptr || !Alive(parent)) continue;
                const bool keepGoing = VisitPair(
                    parent, kCharacterChildBeginOffset, kCharacterChildEndOffset,
                    [&](void* child) -> bool {
                        const bool next = visit(position, child);
                        ++position;
                        return next;
                    });
                if (!keepGoing) return;
            }
            return;
        }
        case kContainerDynastyMembers: {
            const void* dynasty = nullptr;
            if (!SafeRead(character, kCharacterDynastyOffset, dynasty) || dynasty == nullptr) return;
            int position = 0;
            VisitPair(dynasty, kDynastyMemberBeginOffset, kDynastyMemberEndOffset,
                      [&](void* member) -> bool {
                          const bool next = visit(position, member);
                          ++position;
                          return next;
                      });
            return;
        }
        case kContainerRealmCharacters: {
            const void* realm = RealmOfRecord(Record(character));
            if (realm != nullptr) {
                const void* titlesBegin = nullptr;
                const void* titlesEnd = nullptr;
                const bool titled =
                    SafeRead(realm, kRealmTitleBeginOffset, titlesBegin) &&
                    SafeRead(realm, kRealmTitleEndOffset, titlesEnd) && titlesBegin != nullptr &&
                    titlesEnd != nullptr && titlesEnd > titlesBegin;
                if (!titled) realm = nullptr;
            }
            if (realm == nullptr) realm = RealmOfRecord(Record(CourtHead(character)));
            if (realm == nullptr) return;

            int position = 0;
            if (!VisitPair(realm, kRealmCourtierBeginOffset, kRealmCourtierEndOffset,
                           [&](void* courtier) -> bool {
                               const bool next = visit(position, courtier);
                               ++position;
                               return next;
                           })) {
                return;
            }
            const void* lordsBegin = nullptr;
            const void* lordsEnd = nullptr;
            if (!SafeRead(realm, kRealmLordBeginOffset, lordsBegin)) return;
            if (!SafeRead(realm, kRealmLordEndOffset, lordsEnd)) return;
            const int lords = VectorCount(lordsBegin, lordsEnd);
            for (int index = 0; index < lords; ++index) {
                void* lord = nullptr;
                if (!ElementFrom(lordsBegin, lordsEnd, index, lord)) continue;
                const void* lordRealm = RealmOfRecord(Record(lord));
                if (!VisitPair(lordRealm, kRealmCourtierBeginOffset, kRealmCourtierEndOffset,
                               [&](void* courtier) -> bool {
                                   const bool next = visit(position, courtier);
                                   ++position;
                                   return next;
                               })) {
                    return;
                }
            }
            return;
        }
        case kContainerCourtiers:
        case kContainerCourtiersOrVassals: {
            const void* realm = RealmOfRecord(Record(CourtHead(character)));
            if (realm == nullptr) return;
            const void* head = CourtHead(character);
            int position = 0;
            if (!VisitPair(realm, kRealmCourtierBeginOffset, kRealmCourtierEndOffset,
                           [&](void* courtier) -> bool {
                               const bool next = visit(position, courtier);
                               ++position;
                               return next;
                           })) {
                return;
            }
            if (!VisitPair(realm, kRealmCourtSecondBeginOffset, kRealmCourtSecondEndOffset,
                           [&](void* courtier) -> bool {
                               const bool next = visit(position, courtier);
                               ++position;
                               return next;
                           })) {
                return;
            }
            if (kind == kContainerCourtiersOrVassals &&
                !VisitPair(realm, kRealmVassalBeginOffset, kRealmVassalEndOffset,
                           [&](void* vassal) -> bool {
                               if (!KeptByVassalLink(vassal, head)) {
                                   ++position;                                      return true;
                               }
                               const bool next = visit(position, vassal);
                               ++position;
                               return next;
                           })) {
                return;
            }
            return;
        }
        default:
            return;
    }
}

bool SetSawElementBefore(void* character, int kind, int position, void* element) noexcept {
    bool seen = false;
    VisitSetCandidates(character, kind, [&](int earlier, void* candidate) -> bool {
        if (earlier >= position) return false;
        if (candidate == element) {
            seen = true;
            return false;
        }
        return true;
    });
    return seen;
}

int SetWalk(void* character, int kind, int index, void** outElement) noexcept {
    if (outElement != nullptr) *outElement = nullptr;
    if (character == nullptr || !Alive(character)) return 0;

    const bool dateFiltered = kind == kContainerSiblings || kind == kContainerDynastyMembers;
    const bool selfExcluded = dateFiltered;

    int accepted = 0;
    void* found = nullptr;
    VisitSetCandidates(character, kind, [&](int position, void* element) -> bool {
        if (element == nullptr) return true;
        if (selfExcluded && element == character) return true;
        if (kind == kContainerSiblings && SetSawElementBefore(character, kind, position, element)) {
            return true;
        }
        if (dateFiltered && !(KeptByFlags(element) && KeptByDates(element))) return true;
        if (found == nullptr && accepted == index && index >= 0) found = element;
        ++accepted;
        return true;
    });
    if (found != nullptr && outElement != nullptr) *outElement = found;
    return accepted;
}

}  // namespace character_host

void Character_Initialize(const CharacterEngine& engine) noexcept {
    // Read the version before the copy: a caller built against an older, shorter struct must
    if (engine.version != kCharacterEngineVersion) {
        char text[176];
        std::snprintf(text, sizeof(text),
                      "character engine version %d, this build speaks %d - every Character "
                      "accessor stays inert",
                      engine.version, kCharacterEngineVersion);
        Log(2, text);
        g_engine = CharacterEngine{};
        return;
    }
    g_engine = engine;
}

bool CharacterWorld(const void*& world) noexcept {
    world = nullptr;
    void* value = nullptr;
    if (g_engine.worldPointerCell == nullptr) return false;
    if (!SafeRead(g_engine.worldPointerCell, 0, value) || value == nullptr) return false;
    world = value;
    return true;
}

namespace {

// GameStatusRead's slot layout, mirrored by ck2net/Api/GameStatus.cs.
constexpr int kStatusPhase = 0;
constexpr int kStatusPausedKnown = 1;
constexpr int kStatusPaused = 2;
constexpr int kStatusSpeedKnown = 3;
constexpr int kStatusSpeed = 4;
constexpr int kStatusDateKnown = 5;
constexpr int kStatusDate = 6;
constexpr int kStatusPlayerKnown = 7;
constexpr int kStatusPlayerId = 8;
// pausedByEvent: -1 unknown/omit, 0 false, 1 true. The engine stops time for waiting event
// windows without setting the pause byte: idler+0x16c8 counts live waiting windows, and the idler
// tick skips the time-advance call when the single-player byte idler+0x328 is 0, that count is
// positive and the active player is valid (ActiveEventWaitState). Slot 2 paused is the effective
// state: the manual pause byte idler+0x5238 OR the event-wait stop.
constexpr int kStatusPausedByEvent = 9;
constexpr int kStatusPausedByEventUnknown = -1;
constexpr int kStatusSlots = 10;

constexpr int kPhaseUnknown = 0;
constexpr int kPhaseLauncher = 1;
constexpr int kPhaseMainMenu = 2;
constexpr int kPhaseInGame = 3;

constexpr int kMonthDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

// The engine's calendar from the world date word (0x140362B00#L102-L110): 365-day years and the
// twelve lengths at DAT_140ffc230. Returns YYYYMMDD or 0 when the word holds no date.
int CalendarDate(const void* world) noexcept {
    std::uint32_t dateWord = 0;
    if (world == nullptr || !SafeRead(world, kWorldDateOffset, dateWord) || dateWord == 0) return 0;
    const std::int64_t day =
        (static_cast<std::int64_t>(dateWord) - kWorldDateEpoch) / kWorldDateTicksPerDay;
    if (day < 0) return 0;
    const int year = static_cast<int>(day / 365);
    int dayOfYear = static_cast<int>(day - static_cast<std::int64_t>(year) * 365);
    int month = 0;
    while (month < 12 && dayOfYear >= kMonthDays[month]) {
        dayOfYear -= kMonthDays[month];
        ++month;
    }
    if (month >= 12 || year < 0 || year > 9999) return 0;
    return year * 10000 + (month + 1) * 100 + (dayOfYear + 1);
}

// Returns the UTF-8 byte length written, 0 for an empty raw name, or -1 when a non-empty
// name cannot encode even one character into capacity - 1 bytes (the caller omits player).
int WriteStatusName(const char* raw, int rawLength, char* out, int capacity) noexcept {
    if (out == nullptr || capacity <= 0) return -1;
    out[0] = '\0';
    if (raw == nullptr || rawLength <= 0) return 0;
    if (capacity <= 1) return -1;
    if (rawLength > 255) rawLength = 255;
    wchar_t wide[256];
    const int wideLength = MultiByteToWideChar(1252, 0, raw, rawLength, wide, 256);
    if (wideLength > 0) {
        // WideCharToMultiByte returns 0 for a too-small buffer: shrink the wide input one
        // character at a time until the UTF-8 conversion fits, truncating on a character boundary.
        for (int keep = wideLength; keep > 0; --keep) {
            const int written =
                WideCharToMultiByte(CP_UTF8, 0, wide, keep, out, capacity - 1, nullptr, nullptr);
            if (written > 0) {
                out[written] = '\0';
                return written;
            }
        }
        out[0] = '\0';
        return -1;
    }
    int limit = capacity - 1;
    if (limit > rawLength) limit = rawLength;
    if (limit <= 0) return -1;
    std::memcpy(out, raw, static_cast<std::size_t>(limit));
    out[limit] = '\0';
    return limit;
}

}  // namespace

namespace {

// The session-control markers, written on the game thread. g_returnToMenuPending names the
// idler a return-to-menu request was sent to; it is cleared whenever a status read observes a
// phase other than inGame, so a later session whose idler is allocated at the same address is a
// fresh request, never the stale pending one.
std::atomic<bool> g_quitArmed{false};
std::atomic<void*> g_returnToMenuPending{nullptr};

}  // namespace

unsigned char __cdecl GameStatusRead(int* values, char* nameUtf8, int nameCapacity) noexcept {
    if (values == nullptr) return 0;
    for (int slot = 0; slot < kStatusSlots; ++slot) values[slot] = 0;
    values[kStatusPausedByEvent] = kStatusPausedByEventUnknown;
    if (nameUtf8 != nullptr && nameCapacity > 0) nameUtf8[0] = '\0';

    if (g_engine.worldPointerCell == nullptr) {  // unresolved cell: phase unknown
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
        return 1;
    }
    void* world = nullptr;
    if (!SafeRead(g_engine.worldPointerCell, 0, world)) {
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
        return 1;
    }
    if (world == nullptr) {
        // The in-process launcher branch runs before the game app and world exist
        // (0x14080E4F0#L1458-L1483 -> app at #L1396-L1440; world cell zero until 0x14077D110#L17).
        values[kStatusPhase] = kPhaseLauncher;
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
        return 1;
    }
    if (g_engine.idlerPointerCell == nullptr) {  // unresolved: main menu vs inGame unknown
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
        return 1;
    }
    void* idler = nullptr;
    if (!SafeRead(g_engine.idlerPointerCell, 0, idler)) {
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
        return 1;
    }
    if (idler == nullptr) {
        // A world exists (content loaded) but no session idler was created: the main menu.
        values[kStatusPhase] = kPhaseMainMenu;
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
        return 1;
    }
    values[kStatusPhase] = kPhaseInGame;

    unsigned char paused = 0;
    if (SafeRead(idler, kSessionIdlerPausedOffset, paused)) {
        values[kStatusPausedKnown] = 1;
        const bool manualPaused = paused != 0;
        const int wait = ActiveEventWaitState();
        if (wait == 1) {
            values[kStatusPaused] = 1;
            values[kStatusPausedByEvent] = 1;
        } else if (wait == 0) {
            values[kStatusPaused] = manualPaused ? 1 : 0;
            values[kStatusPausedByEvent] = 0;
        } else {
            values[kStatusPaused] = manualPaused ? 1 : 0;
        }
    }

    std::int32_t speedIndex = -1;
    if (SafeRead(world, kWorldGameSpeedOffset, speedIndex) && speedIndex >= 0 && speedIndex <= 4) {
        values[kStatusSpeedKnown] = 1;
        values[kStatusSpeed] = static_cast<int>(speedIndex) + 1;
    }

    const int date = CalendarDate(world);
    if (date != 0) {
        values[kStatusDateKnown] = 1;
        values[kStatusDate] = date;
    }

    void* player = nullptr;
    if (SafeRead(world, kWorldPlayerOffset, player) && player != nullptr) {
        unsigned char flags = 0;
        if (SafeRead(player, kCharacterValidityFlagsOffset, flags) &&
            (flags & kCharacterValidBit) != 0) {
            std::int32_t playerId = 0;
            if (SafeRead(player, kCharacterIdOffset, playerId)) {
                char rawName[256];
                const int nameLength = character_host::ReadReligionName(
                    player, kCharacterNameOffset, rawName, static_cast<int>(sizeof(rawName)));
                if (nameLength >= 0) {
                    const int written =
                        WriteStatusName(rawName, nameLength, nameUtf8, nameCapacity);
                    if (written >= 0) {
                        values[kStatusPlayerKnown] = 1;
                        values[kStatusPlayerId] = static_cast<int>(playerId);
                    }
                }
            }
        }
    }
    return 1;
}

int SessionPlayerRead(void** outPlayer, void** outWorld) noexcept {
    if (outPlayer != nullptr) *outPlayer = nullptr;
    if (outWorld != nullptr) *outWorld = nullptr;
    if (g_engine.worldPointerCell == nullptr) return 0;
    void* world = nullptr;
    if (!SafeRead(g_engine.worldPointerCell, 0, world)) return 0;
    if (world == nullptr) return 1;
    if (g_engine.idlerPointerCell == nullptr) return 0;
    void* idler = nullptr;
    if (!SafeRead(g_engine.idlerPointerCell, 0, idler)) return 0;
    if (idler == nullptr) return 2;
    if (outWorld != nullptr) *outWorld = world;
    void* player = nullptr;
    if (!SafeRead(world, kWorldPlayerOffset, player) || player == nullptr) return 3;
    unsigned char flags = 0;
    if (!SafeRead(player, kCharacterValidityFlagsOffset, flags) ||
        (flags & kCharacterValidBit) == 0)
        return 3;
    if (outPlayer != nullptr) *outPlayer = player;
    return 3;
}

namespace {

// POST /game/time's plain blocks (ck2net/gen/abi.csv word 163). Request: flags (bit 0 pause,
// bit 1 speed, bit 2 pauseOn), the pause byte value, the HTTP speed 1..5, the pauseOn date
// YYYYMMDD or 0 to clear. Reply: paused 0/1, speed 1..5, armed pauseOn or 0.
constexpr int kTimeRequestFlags = 0;
constexpr int kTimeRequestPause = 1;
constexpr int kTimeRequestSpeed = 2;
constexpr int kTimeRequestPauseOn = 3;
constexpr int kTimeFlagPause = 1;
constexpr int kTimeFlagSpeed = 2;
constexpr int kTimeFlagPauseOn = 4;
constexpr int kTimeReplyPaused = 0;
constexpr int kTimeReplySpeed = 1;
constexpr int kTimeReplyPauseOn = 2;
constexpr int kTimeReplySlots = 3;

constexpr unsigned char kTimeApplied = 0;
constexpr unsigned char kTimeLauncher = 1;
constexpr unsigned char kTimeMainMenu = 2;
constexpr unsigned char kTimePhaseUnknown = 3;
constexpr unsigned char kTimeRefused = 4;
constexpr unsigned char kTimeUnavailable = 5;

// The one-shot auto-pause date (0 = not armed) and the session it was armed in. Written on the
// game thread by GameTimeWrite/GameTimeTick, cleared from the save path on load events.
std::atomic<int> g_pauseOnDate{0};
std::atomic<const void*> g_pauseOnWorld{nullptr};
std::atomic<const void*> g_pauseOnIdler{nullptr};

}  // namespace

void GameTimeClearPauseOn() noexcept {
    g_pauseOnDate.store(0, std::memory_order_release);
    g_pauseOnWorld.store(nullptr, std::memory_order_relaxed);
    g_pauseOnIdler.store(nullptr, std::memory_order_relaxed);
}

int GameTimeArmedPauseOn() noexcept {
    return g_pauseOnDate.load(std::memory_order_acquire);
}

// The phase check GameStatusRead and SessionPlayerRead use; outWorld/outIdler are set only for
// inGame. Returns the GameStatusRead phase code (0 unknown, 1 launcher, 2 mainMenu, 3 inGame).
static int SessionPointers(void*& outWorld, void*& outIdler) noexcept {
    outWorld = nullptr;
    outIdler = nullptr;
    if (g_engine.worldPointerCell == nullptr) return 0;
    void* world = nullptr;
    if (!SafeRead(g_engine.worldPointerCell, 0, world)) return 0;
    if (world == nullptr) return 1;
    if (g_engine.idlerPointerCell == nullptr) return 0;
    void* idler = nullptr;
    if (!SafeRead(g_engine.idlerPointerCell, 0, idler)) return 0;
    if (idler == nullptr) return 2;
    outWorld = world;
    outIdler = idler;
    return 3;
}

int SessionWorldIdlerRead(void** outWorld, void** outIdler) noexcept {
    void* world = nullptr;
    void* idler = nullptr;
    const int phase = SessionPointers(world, idler);
    if (outWorld != nullptr) *outWorld = world;
    if (outIdler != nullptr) *outIdler = idler;
    return phase;
}

unsigned char __cdecl GameTimeWrite(const int* request, int* reply) noexcept {
    if (reply != nullptr) {
        for (int slot = 0; slot < kTimeReplySlots; ++slot) reply[slot] = 0;
    }
    if (request == nullptr || reply == nullptr) return kTimeRefused;
    const int flags = request[kTimeRequestFlags];
    if (flags == 0 || (flags & ~(kTimeFlagPause | kTimeFlagSpeed | kTimeFlagPauseOn)) != 0) {
        return kTimeRefused;
    }
    const bool setPause = (flags & kTimeFlagPause) != 0;
    const bool setSpeed = (flags & kTimeFlagSpeed) != 0;
    const bool setPauseOn = (flags & kTimeFlagPauseOn) != 0;
    if (setPause && request[kTimeRequestPause] != 0 && request[kTimeRequestPause] != 1) {
        return kTimeRefused;
    }
    if (setSpeed && (request[kTimeRequestSpeed] < 1 || request[kTimeRequestSpeed] > 5)) {
        return kTimeRefused;
    }
    if (setPauseOn && request[kTimeRequestPauseOn] < 0) return kTimeRefused;

    void* world = nullptr;
    void* idler = nullptr;
    const int phase = SessionPointers(world, idler);
    if (phase == 1) return kTimeLauncher;
    if (phase == 2) return kTimeMainMenu;
    if (phase != 3) return kTimePhaseUnknown;

    // The verified globals the console and the top bar use: the paused byte at idler+0x5238
    // (toggled 0x14064F560#L16) and the speed index at world+0x378 (console store
    // 0x1403E0B00#L54). The console's `paused` vtable call (0x14064C020) is a confirmation flow,
    // so the route sets the same byte the toggle's normal arm assigns.
    if (setPause) {
        const unsigned char value = request[kTimeRequestPause] != 0 ? 1 : 0;
        if (!SafeWrite(idler, kSessionIdlerPausedOffset, value)) return kTimeUnavailable;
    }
    if (setSpeed) {
        const std::int32_t index = static_cast<std::int32_t>(request[kTimeRequestSpeed] - 1);
        if (!SafeWrite(world, kWorldGameSpeedOffset, index)) return kTimeUnavailable;
    }
    if (setPauseOn) {
        const int date = request[kTimeRequestPauseOn];
        if (date == 0) {
            GameTimeClearPauseOn();
        } else {
            g_pauseOnWorld.store(world, std::memory_order_relaxed);
            g_pauseOnIdler.store(idler, std::memory_order_relaxed);
            g_pauseOnDate.store(date, std::memory_order_release);
        }
    }

    unsigned char paused = 0;
    if (!SafeRead(idler, kSessionIdlerPausedOffset, paused)) return kTimeUnavailable;
    std::int32_t speedIndex = -1;
    if (!SafeRead(world, kWorldGameSpeedOffset, speedIndex) || speedIndex < 0 ||
        speedIndex > 4) {
        return kTimeUnavailable;
    }
    reply[kTimeReplyPaused] = paused != 0 ? 1 : 0;
    reply[kTimeReplySpeed] = static_cast<int>(speedIndex) + 1;
    reply[kTimeReplyPauseOn] = g_pauseOnDate.load(std::memory_order_acquire);
    return kTimeApplied;
}

// Runs on the game pump tick before the dispatch drain, on the game thread. Skips while the save
// guard holds; clears the armed date when the phase positively leaves inGame or the world/idler
// pointer changes; otherwise fires once when the game date reaches the armed YYYYMMDD.
void GameTimeTick(bool saveGuardHeld) noexcept {
    if (saveGuardHeld) return;
    const int armed = g_pauseOnDate.load(std::memory_order_acquire);
    if (armed == 0) return;

    void* world = nullptr;
    void* idler = nullptr;
    const int phase = SessionPointers(world, idler);
    if (phase == 1 || phase == 2) {
        GameTimeClearPauseOn();
        return;
    }
    if (phase != 3) return;
    if (world != g_pauseOnWorld.load(std::memory_order_relaxed) ||
        idler != g_pauseOnIdler.load(std::memory_order_relaxed)) {
        GameTimeClearPauseOn();
        return;
    }
    const int today = CalendarDate(world);
    if (today <= 0 || today < armed) return;
    if (!SafeWrite(idler, kSessionIdlerPausedOffset, static_cast<unsigned char>(1))) return;
    GameTimeClearPauseOn();
    char text[160];
    std::snprintf(text, sizeof(text),
                  "game time: pauseOn %08d reached at game date %08d - the game is paused", armed,
                  today);
    Log(0, text);
}

namespace {

constexpr unsigned char kLoadLoaded = 0;
constexpr unsigned char kLoadLauncher = 1;
constexpr unsigned char kLoadPhaseUnknown = 2;
constexpr unsigned char kLoadMissing = 3;
constexpr unsigned char kLoadEngineUnavailable = 4;
constexpr unsigned char kLoadFaulted = 5;
constexpr unsigned char kLoadPlayerUnavailable = 6;
constexpr unsigned char kLoadRefusedInGame = 7;

constexpr std::size_t kSaveDirectoryMax = 1024;
constexpr std::size_t kLoadPathMax = 512;
constexpr int kSavePathWideMax = 1024;
constexpr char kSavePathPrefix[] = "save games/";

std::atomic<int> g_saveDirectoryLength{0};
char g_saveDirectory[kSaveDirectoryMax] = {};
ActiveUserDirectoryFn g_activeUserDirectorySource = nullptr;

// The engine loader takes a PHYSFS-relative "save games/..." path (0x14077E900#L45, #L75-L77);
// anything else - a rooted path, a backslash, a colon or ".." - is refused before any engine call.
bool SavePathValid(const char* path) noexcept {
    if (path == nullptr) return false;
    const std::size_t prefixLength = sizeof(kSavePathPrefix) - 1;
    if (std::strncmp(path, kSavePathPrefix, prefixLength) != 0) return false;
    const std::size_t length = std::strlen(path);
    if (length <= prefixLength || length >= kLoadPathMax) return false;
    if (path[length - 1] == '/') return false;
    bool segmentStart = true;
    for (std::size_t index = prefixLength; index < length; ++index) {
        const unsigned char c = static_cast<unsigned char>(path[index]);
        if (c < 0x20 || c == 0x7f || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' ||
            c == '<' || c == '>' || c == '|')
            return false;
        if (c == '/') {
            if (segmentStart) return false;
            segmentStart = true;
            continue;
        }
        if (segmentStart && c == '.') {
            std::size_t end = index;
            while (end < length && path[end] != '/') ++end;
            const std::size_t segmentLength = end - index;
            if (segmentLength == 1 || (segmentLength == 2 && path[index + 1] == '.'))
                return false;
        }
        segmentStart = false;
    }
    return true;
}

// The engine's own open (0x14077E900#L45) hands PHYSFS an empty stream when the file is missing and
// still parses it, so the file is proven readable before the loader is called. The captured save
// folder is joined with the relative path's tail ("save games" is the folder itself). A reparse
// point (symlink or junction) at any segment inside the save folder is refused, so the check cannot
// be steered outside it. The handle is closed before the engine opens by path: a file swapped in
// that window is not closable here.
bool SaveFileReadable(const char* relative) noexcept {
    const int directoryLength = g_saveDirectoryLength.load(std::memory_order_acquire);
    if (directoryLength <= 0) return false;
    const std::size_t prefixLength = sizeof(kSavePathPrefix) - 1;
    const std::size_t relativeLength = std::strlen(relative);
    char path[kSaveDirectoryMax + kLoadPathMax] = {};
    std::size_t at = 0;
    for (; at < static_cast<std::size_t>(directoryLength); ++at) path[at] = g_saveDirectory[at];
    for (std::size_t index = prefixLength - 1; index < relativeLength; ++index) {
        const char c = relative[index];
        path[at++] = c == '/' ? '\\' : c;
    }
    path[at] = '\0';
    wchar_t wideDirectory[kSavePathWideMax] = {};
    const int wideDirectoryLength = MultiByteToWideChar(
        CP_UTF8, 0, g_saveDirectory, directoryLength, wideDirectory, kSavePathWideMax - 1);
    if (wideDirectoryLength <= 0) return false;
    wchar_t wide[kSavePathWideMax] = {};
    // Leave room for the terminating NUL: the converted path must be strictly shorter than the buffer.
    const int wideLength = MultiByteToWideChar(CP_UTF8, 0, path, static_cast<int>(at), wide,
                                               kSavePathWideMax - 1);
    if (wideLength <= 0 || wideLength >= kSavePathWideMax) return false;
    wide[wideLength] = L'\0';

    // Every directory inside the save folder that the relative path passes through must be a real
    // directory, not a reparse point.
    for (int index = wideDirectoryLength; index < wideLength; ++index) {
        if (wide[index] != L'\\') continue;
        const wchar_t saved = wide[index];
        wide[index] = L'\0';
        const DWORD folderAttributes = GetFileAttributesW(wide);
        wide[index] = saved;
        if (folderAttributes == INVALID_FILE_ATTRIBUTES ||
            (folderAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 ||
            (folderAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            return false;
    }

    const DWORD attributes = GetFileAttributesW(wide);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ||
        (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
        return false;
    const HANDLE file = CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    CloseHandle(file);
    return true;
}

bool CallSaveLoad(void* world, const void* pathObject) noexcept {
    auto load = reinterpret_cast<void(__cdecl*)(void*, void*)>(g_engine.saveLoad);
    if (load == nullptr) return false;
    __try {
        load(world, const_cast<void*>(pathObject));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool CallSavePostLoad(void* world) noexcept {
    auto postLoad = reinterpret_cast<void(__cdecl*)(void*)>(g_engine.savePostLoad);
    if (postLoad == nullptr) return false;
    __try {
        postLoad(world);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

constexpr std::size_t kWorldUiRootOffset = 0x370;

bool CallSaveClearControllers(void* world) noexcept {
    auto clear = reinterpret_cast<void(__cdecl*)(void*)>(g_engine.saveClearControllers);
    if (clear == nullptr) return false;
    __try {
        clear(world);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

// The engine object table lookup 0x1400D3FA0 takes {type,id} at +0/+4 (0x14011D680 resolves a
// soft reference from its +8 key pair the same way).
void* ResolveSavePlayerObject(int playerType, int playerId) noexcept {
    auto resolve = reinterpret_cast<void* (__cdecl*)(const void*)>(g_engine.objectResolve);
    if (resolve == nullptr) return nullptr;
    const unsigned int key[2] = {static_cast<unsigned int>(playerType),
                                 static_cast<unsigned int>(playerId)};
    void* object = nullptr;
    __try {
        object = resolve(key);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        object = nullptr;
    }
    return object;
}

// Names the exact step a restore failed at so a live 503 says which check refused, with the
// values it saw. One line per failed attempt.
void LogRestoreStep(const char* step, const char* detail, long long a, long long b) noexcept {
    char text[320];
    std::snprintf(text, sizeof(text),
                  "game load: saved player restore failed at %s: %s (0x%llx, 0x%llx)", step,
                  detail, static_cast<unsigned long long>(a), static_cast<unsigned long long>(b));
    Log(2, text);
}

// The soft reference 0x1407C6A60 binds to a human record: +0 the cached character pointer, +8 the
// {type, id} key pair (the record ctor copies the key into record+0x40 and the pointer into
// record+0x38; 0x1403D7F00#L113-L124 builds the same three fields). The record keeps the 8-byte
// key alone at +0x40.
struct SaveHumanSoftRef {
    void* character;
    unsigned int type;
    unsigned int id;
};

struct SaveHumanKey {
    unsigned int type;
    unsigned int id;
};

// What 0x140405660 does for the local player when its guard lets it run, for the states where the
// guard skips the command: 0x140405C3F-L0x140405C67 returns unless world+0x50C (learning scenario,
// 0x1407131D0#L78 / token 0x3066 0x140783070#L212), world+0x62A (in-game UI active: idler slot 0x20
// 0x140661910#L1599 sets it, frontend teardown 0x14070EBB0#L467 clears it) or the local human
// record's +0x54 download_status (set to 1000 only for a multiplayer host record, 0x140765DC0#L16-
// L18) is non-zero. A single-player main-menu load has all three zero, so the command is a no-op.
// This follows the console `play` body 0x1403D7F00#L105-L131 instead: create (when no record for the
// local player id is listed) and bind the "Human" record to the saved character (0x1407C67A0,
// 0x1407C6A60, 0x14078E410), run 0x14078C3C0(world, character, 1) (controller map entry, world+0x3F0
// through 0x14078E900, human mark) and set the record's local/observer bytes the command's tail
// writes (0x140405660#L385-L399, #L481-L482). The record add precedes 0x14078C3C0 so an add fault
// leaves world+0x3F0 at the post-load singleton instead of half-restored.
bool ApplyMainMenuPlayerRestore(void* world, void* character, int playerType, int playerId,
                                int localPlayerId) noexcept {
    auto findRecord = reinterpret_cast<void* (__cdecl*)(void*, int)>(g_engine.humanRecordFind);
    auto makeRecord =
        reinterpret_cast<void* (__cdecl*)(void*, void*, int)>(g_engine.humanRecordCtor);
    auto bindRecord =
        reinterpret_cast<void (__cdecl*)(void*, const void*)>(g_engine.humanRecordBind);
    auto addRecord = reinterpret_cast<void (__cdecl*)(void*, void*)>(g_engine.humanRecordAdd);
    auto localRecord = reinterpret_cast<void* (__cdecl*)(void*)>(g_engine.humanRecordLocal);
    auto setController =
        reinterpret_cast<void (__cdecl*)(void*, void*, int)>(g_engine.saveSetController);
    if (findRecord == nullptr || makeRecord == nullptr || bindRecord == nullptr ||
        addRecord == nullptr || localRecord == nullptr || setController == nullptr) {
        LogRestoreStep("fallback-entries", "human-record restore entry is unresolved", 0, 0);
        return false;
    }
    SaveHumanSoftRef ref{character, static_cast<unsigned>(playerType),
                         static_cast<unsigned>(playerId)};
    void* record = nullptr;
    bool findFaulted = false;
    __try {
        record = findRecord(world, localPlayerId);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        findFaulted = true;
        record = nullptr;
    }
    int foundId = -1;
    const bool listed =
        record != nullptr && SafeRead(record, kHumanRecordIdOffset, foundId) &&
        foundId == localPlayerId;
    if (!listed) {
        alignas(8) unsigned char buffer[0x80] = {};
        MsStringLayout name;
        std::memset(&name, 0, sizeof(name));
        std::memcpy(name.buffer, "Human", 5);
        name.size = 5;
        name.capacity = kMsStringInlineCapacity;
        bool made = false;
        bool faulted = false;
        __try {
            record = makeRecord(buffer, &name, localPlayerId);
            if (record == nullptr) record = buffer;
            bindRecord(record, &ref);
            addRecord(world, record);
            setController(world, character, 1);
            made = true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            made = false;
        }
        if (!made) {
            LogRestoreStep("human-record",
                           faulted ? "0x1407C67A0/0x1407C6A60/0x14078E410/0x14078C3C0 faulted"
                                   : "human record setup did not complete",
                           static_cast<long long>(reinterpret_cast<std::uintptr_t>(character)),
                           localPlayerId);
            return false;
        }
    } else {
        bool bound = false;
        bool faulted = false;
        __try {
            bindRecord(record, &ref);
            setController(world, character, 1);
            bound = true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
            bound = false;
        }
        if (!bound) {
            LogRestoreStep("human-record-bind",
                           faulted ? "0x1407C6A60/0x14078C3C0 faulted"
                                   : "human record bind did not complete",
                           static_cast<long long>(reinterpret_cast<std::uintptr_t>(character)),
                           localPlayerId);
            return false;
        }
    }
    void* local = nullptr;
    __try {
        local = localRecord(world);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        local = nullptr;
    }
    int recordId = -1;
    void* recordCharacter = nullptr;
    SaveHumanKey recordKey{0, 0};
    const bool readable = local != nullptr &&
                          SafeRead(local, kHumanRecordIdOffset, recordId) &&
                          SafeRead(local, kHumanRecordCharacterOffset, recordCharacter) &&
                          SafeRead(local, kHumanRecordKeyOffset, recordKey);
    if (!readable || recordCharacter != character || recordKey.type != ref.type ||
        recordKey.id != ref.id || recordId != localPlayerId) {
        char detail[160];
        std::snprintf(detail, sizeof(detail),
                      "local human record 0x%llx is not bound to character 0x%llx (id %d key %u:%u, findFaulted %d)",
                      static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(local)),
                      static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(recordCharacter)),
                      recordId, recordKey.type, recordKey.id, findFaulted ? 1 : 0);
        LogRestoreStep("human-record-check", detail,
                       static_cast<long long>(reinterpret_cast<std::uintptr_t>(character)),
                       localPlayerId);
        return false;
    }
    SafeWrite(local, kHumanRecordObserverOffset, static_cast<unsigned char>(0));
    SafeWrite(local, kHumanRecordLocalFlagOffset, static_cast<unsigned char>(1));
    return true;
}

// The menu after a load (0x14074FDA0#L3996-L4025) runs the set_controller command synchronously:
// build a 0xB0 command with the new player character and the post-load player slot, execute its
// body and release it through its vtable slot 0. The session local player id is the one the
// command's own checks compare (session+0xac, fetched from world+0x370's vtable slot 0xE0, which
// 0x14064F2E0 resolves to [app+0x218]). When the command ran guarded and left world+0x3F0 alone
// (the main-menu load), the same record bind and controller write run directly
// (ApplyMainMenuPlayerRestore). Only the mainMenu phase reaches this: LoadSaveCore refuses an
// inGame load before any engine call, because the inGame phase's world+0x62A != 0 makes the
// command body itself enter the in-game-only setController path (0x14078C3C0 0x78C57A) that
// faulted at 0x1402330EE on a kept idler.
bool RestoreSavePlayer(void* world, int playerType, int playerId) noexcept {
    void* character = ResolveSavePlayerObject(playerType, playerId);
    if (character == nullptr) {
        char detail[96];
        std::snprintf(detail, sizeof(detail), "object lookup 0x1400D3FA0({type %d, id %d}) returned null",
                      playerType, playerId);
        LogRestoreStep("object-lookup", detail, 0, 0);
        return false;
    }
    unsigned char flags = 0;
    if (!SafeRead(character, kCharacterValidityFlagsOffset, flags) ||
        (flags & kCharacterValidBit) == 0) {
        char detail[96];
        std::snprintf(detail, sizeof(detail), "character+0x1E9 validity bit 2 is clear (flags 0x%02x)",
                      static_cast<unsigned>(flags));
        LogRestoreStep("character-validity", detail, reinterpret_cast<long long>(character),
                       static_cast<long long>(flags));
        return false;
    }

    void* uiRoot = nullptr;
    if (!SafeRead(world, kWorldUiRootOffset, uiRoot) || uiRoot == nullptr) {
        LogRestoreStep("ui-root", "world+0x370 is null or unreadable", reinterpret_cast<long long>(world),
                       reinterpret_cast<long long>(uiRoot));
        return false;
    }
    void* vtable = nullptr;
    if (!SafeRead(uiRoot, 0, vtable) || vtable == nullptr) {
        LogRestoreStep("ui-root-vtable", "UI root vtable is null or unreadable",
                       reinterpret_cast<long long>(uiRoot), reinterpret_cast<long long>(vtable));
        return false;
    }
    void* accessorRaw = nullptr;
    if (!SafeRead(vtable, 0xe0, accessorRaw) || accessorRaw == nullptr) {
        LogRestoreStep("session-accessor", "vtable+0xE0 session accessor is null or unreadable",
                       reinterpret_cast<long long>(vtable), reinterpret_cast<long long>(accessorRaw));
        return false;
    }
    using SessionAccessorFn = void* (__cdecl*)(void*);
    void* session = nullptr;
    __try {
        session = reinterpret_cast<SessionAccessorFn>(accessorRaw)(uiRoot);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        session = nullptr;
    }
    if (session == nullptr) {
        LogRestoreStep("session", "session accessor returned null or faulted",
                       reinterpret_cast<long long>(uiRoot), reinterpret_cast<long long>(accessorRaw));
        return false;
    }
    int localPlayerId = 0;
    if (!SafeRead(session, 0xac, localPlayerId)) {
        LogRestoreStep("session-local-id", "session+0xAC local player id is unreadable",
                       reinterpret_cast<long long>(session), 0);
        return false;
    }

    void* previousPlayer = nullptr;
    if (!SafeRead(world, kWorldPlayerOffset, previousPlayer) || previousPlayer == nullptr) {
        LogRestoreStep("previous-player", "world+0x3F0 is null or unreadable after the load",
                       reinterpret_cast<long long>(world), reinterpret_cast<long long>(previousPlayer));
        return false;
    }

    auto allocate = reinterpret_cast<void* (__cdecl*)(std::size_t)>(g_engine.controllerCommandAlloc);
    auto build = reinterpret_cast<void* (__cdecl*)(void*, void*, void*, int, unsigned char)>(
        g_engine.controllerCommandBuild);
    auto execute = reinterpret_cast<void (__cdecl*)(void*)>(g_engine.controllerCommandExecute);
    auto release = reinterpret_cast<void* (__cdecl*)(void*)>(g_engine.sessionFree);
    if (allocate == nullptr || build == nullptr || execute == nullptr) {
        LogRestoreStep("entries", "command alloc/build/execute entry is unresolved",
                       reinterpret_cast<long long>(g_engine.controllerCommandAlloc),
                       reinterpret_cast<long long>(g_engine.controllerCommandBuild));
        return false;
    }

    void* command = nullptr;
    __try {
        command = allocate(0xb0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        command = nullptr;
    }
    if (command == nullptr) {
        LogRestoreStep("command-alloc", "operator_new(0xB0) returned null or faulted", 0, 0);
        return false;
    }

    bool built = false;
    bool buildFaulted = false;
    void* builtReturn = nullptr;
    __try {
        builtReturn = build(command, character, previousPlayer, localPlayerId,
                            static_cast<unsigned char>(0));
        built = builtReturn == command;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        buildFaulted = true;
        built = false;
    }
    if (!built) {
        char detail[128];
        std::snprintf(detail, sizeof(detail),
                      "set_controller build 0x1404055A0 returned 0x%llx, expected command 0x%llx"
                      " (character 0x%llx previous 0x%llx localId %d faulted %d)",
                      static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(builtReturn)),
                      static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(command)),
                      static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(character)),
                      static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(previousPlayer)),
                      localPlayerId, buildFaulted ? 1 : 0);
        LogRestoreStep("command-build", detail, 0, 0);
        if (release != nullptr) {
            __try {
                release(command);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
        return false;
    }

    bool ran = false;
    bool executeFaulted = false;
    __try {
        execute(command);
        ran = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        executeFaulted = true;
        ran = false;
    }

    // Destroy through vtable slot 0 with delete flag 1 (engine 0x14074FDA0#L4024); if the
    // built command's vtable cannot be read, fall back to the raw engine free.
    void* commandVtable = nullptr;
    void* slot0 = nullptr;
    bool destroyAttempted = false;
    if (SafeRead(command, 0, commandVtable) && commandVtable != nullptr &&
        SafeRead(commandVtable, 0, slot0) && slot0 != nullptr) {
        destroyAttempted = true;
        __try {
            reinterpret_cast<void (__cdecl*)(void*, int)>(slot0)(command, 1);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (!destroyAttempted && release != nullptr) {
        __try {
            release(command);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }

    if (!ran) {
        LogRestoreStep("command-execute",
                       executeFaulted ? "set_controller execute 0x140405660 faulted"
                                      : "set_controller execute did not run",
                       reinterpret_cast<long long>(command), 0);
        return false;
    }
    void* activePlayer = nullptr;
    if (!SafeRead(world, kWorldPlayerOffset, activePlayer) || activePlayer != character) {
        unsigned char learning = 0;
        unsigned char uiReady = 0;
        SafeRead(world, 0x50c, learning);
        SafeRead(world, 0x62a, uiReady);
        char note[192];
        std::snprintf(note, sizeof(note),
                      "game load: the set_controller command 0x140405660 left world+0x3F0 at 0x%llx "
                      "(world+0x50C=%u world+0x62A=%u) - running the human record and controller "
                      "restore directly",
                      static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(activePlayer)),
                      static_cast<unsigned>(learning), static_cast<unsigned>(uiReady));
        Log(0, note);
        if (!ApplyMainMenuPlayerRestore(world, character, playerType, playerId, localPlayerId)) {
            char detail[160];
            std::snprintf(detail, sizeof(detail),
                          "set_controller left world+0x3F0 at 0x%llx instead of character 0x%llx and "
                          "the human record restore failed",
                          static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(activePlayer)),
                          static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(character)));
            LogRestoreStep("player-slot", detail, reinterpret_cast<long long>(activePlayer),
                           reinterpret_cast<long long>(character));
            return false;
        }
        void* after = nullptr;
        if (!SafeRead(world, kWorldPlayerOffset, after) || after != character) {
            char detail[160];
            std::snprintf(detail, sizeof(detail),
                          "human record restore left world+0x3F0 at 0x%llx instead of character 0x%llx",
                          static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(after)),
                          static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(character)));
            LogRestoreStep("player-slot-after-restore", detail, reinterpret_cast<long long>(after),
                           reinterpret_cast<long long>(character));
            return false;
        }
        return true;
    }
    return true;
}

// The main-menu frontend object and its identity: world+0x370 holds it while the game sits at
// the main menu (0x14070A750#L142-L143 writes the launch flags, #L283 stores the object;
// 0x14070BB10#L585 calls the launch 0x140710A00 from its tick). The frontend class is the
// vtable at 0x141064B80 (slot 0x08 = 0x14070BB10, slot 0xE0 = 0x14064F2E0, slot 0xE8 =
// 0x14064F2F0); +0x65 is the multiplayer flag 0x140710A00#L101 branches on, +0x328 the launch
// mode byte (0 single-player at 0x14075DED0#L154) and +0x1425 the launch flag 0x14075DED0#L160
// sets and 0x140710A00#L55 tests.
constexpr std::size_t kFrontendMultiplayerFlagOffset = 0x65;
constexpr std::size_t kFrontendLaunchModeOffset = 0x328;
constexpr std::size_t kFrontendLaunchFlagOffset = 0x1425;
constexpr std::size_t kLaunchSessionSize = 0x3f8;

// A small MSVC std::string in the engine's own layout (SSO buffer + size + capacity 0x0f), built
// without heap allocation or a destructor so the engine session ctor can read it as
// std::string* (the layout is asserted at the top of this file).
void InitSmallString(MsStringLayout& out, const char* text) noexcept {
    std::memset(&out, 0, sizeof(out));
    const std::size_t length = text != nullptr ? std::strlen(text) : 0;
    const std::size_t kept = length < kMsStringInlineCapacity ? length : kMsStringInlineCapacity;
    if (kept > 0) std::memcpy(out.buffer, text, kept);
    out.size = kept;
    out.capacity = kMsStringInlineCapacity;
}

// Reproduces the single-player launch session setup of 0x14075DED0#L96-L152: an 0x3f8-byte
// session built by 0x140C39C80(name "Launch", host "localhost") and installed through the
// frontend's slot 0xE8 (0x14064F2F0#L11-L18: frees the old session, stores the new one at
// app+0x218 and sets its +0x3a8/+0x3b0 callbacks). Both strings are read-only sources in the
// engine's std::string layout; the allocated session is engine memory freed by the engine.
bool InstallLaunchSession(void* frontend) noexcept {
    if (g_engine.sessionAllocate == nullptr || g_engine.sessionCreate == nullptr ||
        g_engine.sessionInstall == nullptr || g_engine.sessionFree == nullptr)
        return false;
    MsStringLayout name;
    MsStringLayout host;
    InitSmallString(name, "Launch");
    InitSmallString(host, "localhost");
    using AllocateFn = void* (__cdecl*)(std::size_t);
    using CreateFn = void* (__cdecl*)(void*, void*, void*);
    using InstallFn = void (__cdecl*)(void*, void*);
    using FreeFn = void (__cdecl*)(void*);
    const auto allocate = reinterpret_cast<AllocateFn>(g_engine.sessionAllocate);
    const auto create = reinterpret_cast<CreateFn>(g_engine.sessionCreate);
    const auto install = reinterpret_cast<InstallFn>(g_engine.sessionInstall);
    const auto release = reinterpret_cast<FreeFn>(g_engine.sessionFree);
    void* session = nullptr;
    __try {
        session = allocate(kLaunchSessionSize);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        session = nullptr;
    }
    if (session == nullptr) return false;
    bool created = false;
    __try {
        created = create(session, &name, &host) == session;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        created = false;
    }
    if (!created) {
        // The ctor faulted or did not return the object: release the raw 0x3f8 allocation so
        // repeated attempts cannot leak it.
        __try {
            release(session);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        return false;
    }
    __try {
        install(frontend, session);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

// The menu load-and-play RNG-state command (0x1407CE0E0 builds token 0x28e1 with vtable
// 0x14106D138; its execute slot 6 is 0x1407CE150) carries the seed at +0x80 and counter at +0x84.
// The execute body writes DAT_141767580 / DAT_14166758c, seeds the global MT19937 at
// DAT_14165CC10 through 0x140C47C30 (0x140C47A00) and stores the pair at *(world+0x408) through
// 0x14078C340. The engine menu reaches it from 0x14075D950 -> 0x14075D460; the route never runs
// that handler, so the random generator stayed all zero and FUN_140C47D00 returned 0 for every
// roll (the engine's province MTTH scheduler 0x1404E6560 then spun forever at the first due
// province event). Run the same command body on a command-shaped stack block.
constexpr std::size_t kRandomStateCommandSize = 0x88;
constexpr std::size_t kRandomStateCommandSeedOffset = 0x80;
constexpr std::size_t kRandomStateCommandCounterOffset = 0x84;

bool ApplyRandomStateSeed(std::uint32_t& outSeed) noexcept {
    if (g_engine.randomStateSeed == nullptr) return false;
    std::uint32_t seed = static_cast<std::uint32_t>(::GetTickCount()) ^ 0x9e3779b9u;
    if (seed == 0) seed = 1;
    outSeed = seed;
    const std::uint32_t counter = 0;
    alignas(8) unsigned char command[kRandomStateCommandSize] = {};
    std::memcpy(command + kRandomStateCommandSeedOffset, &seed, sizeof(seed));
    std::memcpy(command + kRandomStateCommandCounterOffset, &counter, sizeof(counter));
    bool ok = false;
    __try {
        using ApplyFn = void(__cdecl*)(void*);
        reinterpret_cast<ApplyFn>(g_engine.randomStateSeed)(command);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

}  // namespace

void SetSaveDirectory(const char* utf8SaveFolder) noexcept {
    g_saveDirectoryLength.store(0, std::memory_order_release);
    if (utf8SaveFolder == nullptr) return;
    const std::size_t length = std::strlen(utf8SaveFolder);
    if (length == 0 || length >= kSaveDirectoryMax) return;
    std::memcpy(g_saveDirectory, utf8SaveFolder, length + 1);
    g_saveDirectoryLength.store(static_cast<int>(length), std::memory_order_release);
}

int __cdecl GetSaveDirectory(char* buffer, int capacity) noexcept {
    if (buffer == nullptr || capacity <= 0) return 0;
    buffer[0] = '\0';
    const int length = g_saveDirectoryLength.load(std::memory_order_acquire);
    if (length <= 0 || length >= capacity) return 0;
    std::memcpy(buffer, g_saveDirectory, static_cast<std::size_t>(length));
    buffer[length] = '\0';
    return length;
}

void SetActiveUserDirectorySource(ActiveUserDirectoryFn source) noexcept {
    g_activeUserDirectorySource = source;
}

ActiveUserDirectoryFn ActiveUserDirectorySource() noexcept {
    return g_activeUserDirectorySource;
}

bool ResolveSaveEventPath(const char* streamPathUtf8, char* buffer, int capacity) noexcept {
    if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
    if (streamPathUtf8 == nullptr || streamPathUtf8[0] == '\0') return false;
    if (!SavePathValid(streamPathUtf8)) {
        char text[1024];
        std::snprintf(text, sizeof(text),
                      "save event: refused a path outside save games/ (%s) - no co-save path",
                      streamPathUtf8);
        Log(1, text);
        return false;
    }
    static bool activeDirectorySaid = false;
    ActiveUserDirectoryFn source = g_activeUserDirectorySource;
    char user[kSaveDirectoryMax] = {};
    std::uint32_t bytes = 0;
    if (source != nullptr) bytes = source(user, static_cast<std::uint32_t>(sizeof(user) - 16));
    if (source == nullptr || bytes == 0 || bytes >= sizeof(user) - 16 || user[0] == '\0') {
        if (!activeDirectorySaid) {
            activeDirectorySaid = true;
            Log(1, "save event: the active user directory did not resolve - no co-save path");
        }
        return false;
    }
    std::size_t userLength = bytes;
    while (userLength > 0 && (user[userLength - 1] == '\\' || user[userLength - 1] == '/'))
        --userLength;
    if (userLength == 0) {
        if (!activeDirectorySaid) {
            activeDirectorySaid = true;
            Log(1, "save event: the active user directory did not resolve - no co-save path");
        }
        return false;
    }
    const std::size_t streamLength = std::strlen(streamPathUtf8);
    const std::size_t needed = userLength + 1 + streamLength + 1;
    if (buffer == nullptr || capacity <= 0 || needed > static_cast<std::size_t>(capacity)) {
        char text[1024];
        std::snprintf(text, sizeof(text),
                      "save event: the save path for '%s' is too long - no co-save path",
                      streamPathUtf8);
        Log(1, text);
        return false;
    }
    std::memcpy(buffer, user, userLength);
    std::size_t at = userLength;
    buffer[at++] = '\\';
    for (std::size_t index = 0; index < streamLength; ++index)
        buffer[at++] = streamPathUtf8[index] == '/' ? '\\' : streamPathUtf8[index];
    buffer[at] = '\0';
    return true;
}

int __cdecl ReadActiveSaveDirectory(char* buffer, int capacity) noexcept {
    if (buffer == nullptr || capacity <= 0) return 0;
    buffer[0] = '\0';
    ActiveUserDirectoryFn source = g_activeUserDirectorySource;
    if (source == nullptr) {
        SetSaveDirectory(nullptr);
        return 0;
    }
    char user[kSaveDirectoryMax] = {};
    const std::uint32_t bytes = source(user, static_cast<std::uint32_t>(sizeof(user) - 16));
    if (bytes == 0 || bytes >= sizeof(user) - 16 || user[0] == '\0') {
        SetSaveDirectory(nullptr);
        return 0;
    }
    std::string saveGames(user, bytes);
    while (!saveGames.empty() && (saveGames.back() == '\\' || saveGames.back() == '/'))
        saveGames.pop_back();
    saveGames += "\\save games";
    if (saveGames.size() >= kSaveDirectoryMax) {
        SetSaveDirectory(nullptr);
        return 0;
    }
    SetSaveDirectory(saveGames.c_str());
    const int length = g_saveDirectoryLength.load(std::memory_order_acquire);
    if (length <= 0 || length >= capacity) return 0;
    std::memcpy(buffer, g_saveDirectory, static_cast<std::size_t>(length));
    buffer[length] = '\0';
    return length;
}

// The player's menu Load, on the game thread: the loader half the menu's load dialog calls
// (0x140767550#L102, #L121: the local-save loader and its post-load pass). It is synchronous:
// the parse returns before the next frame. Word 165 is the loader-only shape (existing callers);
// word 172 LoadSaveWithPlayer adds the saved player restore the menu's own load performs.
// Only the mainMenu phase is accepted: the engine's menu has no in-game load, and the inGame
// post-restore sequence (0x14078F5D0/0x14078C950/0x14078DB90 on a kept idler with world+0x62A
// set) faulted at 0x1402330EE inside 0x14078C3C0's in-game-only block (0x78C57A), leaving the
// live session's clock frozen; an inGame request is refused before any engine
// call so the live session is untouched. *outPhase is written only on 0 loaded (always 2) and
// stays 0 on every refusal.
namespace {

unsigned char LoadSaveCore(const char* relativePathUtf8, bool withPlayer, int playerType,
                           int playerId, int* outPhase) noexcept {
    if (outPhase != nullptr) *outPhase = 0;
    const char* label =
        relativePathUtf8 != nullptr && relativePathUtf8[0] != '\0' ? relativePathUtf8 : "?";
    if (!SavePathValid(relativePathUtf8)) {
        char text[192];
        std::snprintf(text, sizeof(text),
                      "game load: refused a path outside save games/ (%s) - 404", label);
        Log(1, text);
        return kLoadMissing;
    }
    if (!SaveFileReadable(relativePathUtf8)) {
        char text[192];
        std::snprintf(text, sizeof(text),
                      "game load: '%s' is missing or unreadable under the save folder - 404", label);
        Log(1, text);
        return kLoadMissing;
    }
    if (withPlayer && (playerType <= 0 || playerId <= 0)) {
        char text[192];
        std::snprintf(text, sizeof(text),
                      "game load: '%s' does not name a saved player character (type %d id %d)",
                      label, playerType, playerId);
        Log(2, text);
        return kLoadPlayerUnavailable;
    }

    void* world = nullptr;
    void* idler = nullptr;
    const int phase = SessionPointers(world, idler);
    if (phase == 1) return kLoadLauncher;
    if (phase != 2 && phase != 3) return kLoadPhaseUnknown;
    if (phase == 3) {
        char text[224];
        std::snprintf(text, sizeof(text),
                      "game load: refused an inGame load of '%s' - the engine has no in-game "
                      "load; the live session is kept (409)",
                      label);
        Log(1, text);
        return kLoadRefusedInGame;
    }
    // SessionPointers only hands out the world once an idler exists; the main menu has a
    // world and no idler, and the save loads into that world (0x140767550#L102).
    world = nullptr;
    if (g_engine.worldPointerCell == nullptr ||
        !SafeRead(g_engine.worldPointerCell, 0, world) || world == nullptr)
        return kLoadPhaseUnknown;
    if (g_engine.saveLoad == nullptr || g_engine.savePostLoad == nullptr) {
        Log(2, "game load: the engine save loader did not resolve - 503");
        return kLoadEngineUnavailable;
    }
    if (withPlayer &&
        (g_engine.saveClearControllers == nullptr ||
         g_engine.objectResolve == nullptr || g_engine.controllerCommandAlloc == nullptr ||
         g_engine.controllerCommandBuild == nullptr ||
         g_engine.controllerCommandExecute == nullptr)) {
        Log(2, "game load: the saved-player restore entry did not resolve - 503");
        return kLoadEngineUnavailable;
    }

    if (withPlayer) {
        // 0x140767550#L54 resets the controller map and human records before the load.
        if (!CallSaveClearControllers(world)) {
            Log(2, "game load: the controller reset faulted - the load was not started");
            return kLoadFaulted;
        }
    }

    std::string relative(relativePathUtf8);
    if (!CallSaveLoad(world, &relative)) {
        char text[192];
        std::snprintf(text, sizeof(text), "game load: the engine save loader faulted on '%s'",
                      label);
        Log(2, text);
        return kLoadFaulted;
    }
    if (!CallSavePostLoad(world)) {
        Log(2, "game load: the post-load character pass faulted - the world is loaded but not fixed up");
        return kLoadFaulted;
    }
    if (withPlayer) {
        if (!RestoreSavePlayer(world, playerType, playerId)) {
            char text[192];
            std::snprintf(text, sizeof(text),
                          "game load: the saved player character (type %d id %d) could not be "
                          "restored - the loaded session has no active player",
                          playerType, playerId);
            Log(2, text);
            return kLoadPlayerUnavailable;
        }
        char restored[160];
        std::snprintf(restored, sizeof(restored),
                      "game load: restored the saved player character (type %d id %d) as the "
                      "active local player",
                      playerType, playerId);
        Log(0, restored);
    }
    if (outPhase != nullptr) *outPhase = 2;
    char text[192];
    std::snprintf(text, sizeof(text),
                  "game load: loaded '%s' into the world on the game thread (phase mainMenu)",
                  label);
    Log(0, text);
    return kLoadLoaded;
}

}  // namespace

unsigned char __cdecl LoadSave(const char* relativePathUtf8, int* outPhase) noexcept {
    return LoadSaveCore(relativePathUtf8, false, 0, 0, outPhase);
}

unsigned char __cdecl LoadSaveWithPlayer(const char* relativePathUtf8, int playerType,
                                         int playerId, int* outPhase) noexcept {
    return LoadSaveCore(relativePathUtf8, true, playerType, playerId, outPhase);
}

// Arms the main-menu frontend session launch on the game thread: the single-player tail of
// 0x14075DED0. Installs a fresh 0x3f8 "Launch" session (0x14075DED0#L96-L152), sets
// frontend+0x328 = 0 (#L154) and writes frontend+0x1425 = 1 (#L160). The loaded save is already
// in the world; the next frontend tick (0x14070BB10#L585 -> 0x140710A00#L55-L296) runs the
// launch against that session, restores players and controllers, builds the session idler
// (writes DAT_141666c08 and world+0x370) and turns the phase to inGame.
unsigned char __cdecl ArmFrontendLaunch() noexcept {
    void* world = nullptr;
    void* idler = nullptr;
    const int phase = SessionPointers(world, idler);
    if (phase == 3) return 1;
    if (phase != 2) return 2;
    // SessionPointers only hands out the world for inGame; the main menu has a world and no
    // idler, and the frontend object hangs off that world (0x14070A750#L283).
    world = nullptr;
    if (g_engine.worldPointerCell == nullptr ||
        !SafeRead(g_engine.worldPointerCell, 0, world) || world == nullptr)
        return 2;
    if (g_engine.frontendVtable == nullptr) {
        Log(2, "game load launch: the main-menu frontend vtable did not resolve (not the pinned "
               "image) - not armed");
        return 3;
    }
    void* uiRoot = nullptr;
    if (!SafeRead(world, kWorldUiRootOffset, uiRoot) || uiRoot == nullptr) {
        Log(2, "game load launch: the main-menu UI root (world+0x370) is unreadable - not armed");
        return 3;
    }
    void* vtable = nullptr;
    if (!SafeRead(uiRoot, 0, vtable) || vtable != g_engine.frontendVtable) {
        Log(2, "game load launch: the UI root is not the main-menu frontend object - not armed");
        return 3;
    }
    unsigned char multiplayer = 0;
    if (!SafeRead(uiRoot, kFrontendMultiplayerFlagOffset, multiplayer)) {
        Log(2, "game load launch: the frontend multiplayer flag is unreadable - not armed");
        return 3;
    }
    if (multiplayer != 0) {
        Log(1, "game load launch: the frontend is in multiplayer mode; the menu Load is "
               "single-player only - not armed");
        return 3;
    }
    unsigned char flag = 0;
    if (!SafeRead(uiRoot, kFrontendLaunchFlagOffset, flag)) {
        Log(2, "game load launch: the frontend launch flag is unreadable - not armed");
        return 3;
    }
    if (flag != 0) return 1;
    if (g_engine.sessionAllocate == nullptr || g_engine.sessionCreate == nullptr ||
        g_engine.sessionInstall == nullptr || g_engine.sessionFree == nullptr) {
        Log(2, "game load launch: the session setup entry did not resolve - not armed");
        return 3;
    }
    if (g_engine.randomStateSeed == nullptr) {
        Log(2, "game load launch: the RNG-state seed entry did not resolve - not armed");
        return 3;
    }
    std::uint32_t randomSeed = 0;
    if (!ApplyRandomStateSeed(randomSeed)) {
        Log(2, "game load launch: seeding the engine random state faulted - not armed");
        return 4;
    }
    char seeded[192];
    std::snprintf(seeded, sizeof(seeded),
                  "game load launch: seeded the engine random state (seed 0x%08x, counter 0) - "
                  "the menu load-and-play RNG command 0x28e1 does the same",
                  static_cast<unsigned int>(randomSeed));
    Log(0, seeded);
    if (!InstallLaunchSession(uiRoot)) {
        Log(2, "game load launch: creating or installing the Launch session failed or faulted - "
               "not armed");
        return 3;
    }
    // The Launch session is installed (old session freed) before these two byte writes, matching
    // 0x14075DED0#L152-L160. A write fault here would answer 4 while the new session stays
    // installed; the frontend page is normal engine-heap memory so that fault is not expected.
    if (!SafeWrite(uiRoot, kFrontendLaunchModeOffset, static_cast<unsigned char>(0)) ||
        !SafeWrite(uiRoot, kFrontendLaunchFlagOffset, static_cast<unsigned char>(1))) {
        Log(2, "game load launch: writing the frontend launch bytes faulted - not armed");
        return 4;
    }
    Log(0, "game load launch: installed the Launch session and armed the frontend launch "
           "(frontend+0x1425 = 1); the next frontend tick runs 0x140710A00");
    return 0;
}

namespace {

// The launcher UI object (0x140D78610 result): +0x88 is the exit flag the launcher loop tests
// (0x140D76F90#L17, #L36) and +0x30 the result it returns (0x140D76F90#L39; Play sets 0,
// 0x140D7E1A0#L19-L20, Continue 1, default Cancel 2 at 0x140D78610#L70).
constexpr std::size_t kLauncherUiExitFlagOffset = 0x88;

constexpr unsigned char kLaunchAccepted = 0;
constexpr unsigned char kLaunchPastLauncher = 1;
constexpr unsigned char kLaunchPhaseUnknown = 2;
constexpr unsigned char kLaunchAlreadyLeaving = 3;
constexpr unsigned char kLaunchUnavailable = 4;

// Written on the game thread by the pump detour (NoteLauncherUiObject) and read on the same
// thread by LauncherPlay; the atomics keep the plain pointer/flag well defined across the
// native and managed sides. A stale UI pointer is never dereferenced past the phase/accepted
// guards: once Play is accepted, or a world exists, LauncherPlay returns before reading it.
std::atomic<void*> g_launcherUiObject{nullptr};
std::atomic<bool> g_launcherPlayAccepted{false};

}  // namespace

void ResetLauncherPlayState() noexcept {
    g_launcherUiObject.store(nullptr, std::memory_order_release);
    g_launcherPlayAccepted.store(false, std::memory_order_release);
}

void NoteLauncherUiObject(void* uiObject) noexcept {
    if (uiObject == nullptr || g_engine.worldPointerCell == nullptr) return;
    void* world = nullptr;
    if (!SafeRead(g_engine.worldPointerCell, 0, world) || world != nullptr) return;
    g_launcherUiObject.store(uiObject, std::memory_order_release);
}

// Presses Play in the in-process launcher from the game thread: the launcher loop
// (0x140D76F90) calls the pump with the launcher UI object at arg0 every frame
// (0x140D76F90#L19-L20), and the Play button callback (0x140D7E1A0, bound to play_button at
// 0x140D78610#L601-L603) sets the exit flag and result word the loop and main read
// (main 0x14080E4F0: #L1483 loop call, #L1513-L1520 result 0 falls into app construction).
unsigned char __cdecl LauncherPlay() noexcept {
    if (g_engine.worldPointerCell == nullptr) return kLaunchPhaseUnknown;
    void* world = nullptr;
    if (!SafeRead(g_engine.worldPointerCell, 0, world)) return kLaunchPhaseUnknown;
    if (world != nullptr) return kLaunchPastLauncher;
    if (g_launcherPlayAccepted.exchange(true, std::memory_order_acq_rel)) {
        return kLaunchAlreadyLeaving;
    }
    void* uiObject = g_launcherUiObject.load(std::memory_order_acquire);
    unsigned char exitFlag = 0;
    if (uiObject == nullptr || !SafeRead(uiObject, kLauncherUiExitFlagOffset, exitFlag)) {
        g_launcherPlayAccepted.store(false, std::memory_order_release);
        Log(2, "game launch: the launcher UI object is not available - 503");
        return kLaunchUnavailable;
    }
    if (exitFlag != 0) {
        // The launcher is already leaving (a Play/Continue/Cancel click set +0x88); never
        // overwrite the result word it is about to return.
        g_launcherPlayAccepted.store(false, std::memory_order_release);
        return kLaunchAlreadyLeaving;
    }
    if (g_engine.launcherPlay == nullptr) {
        g_launcherPlayAccepted.store(false, std::memory_order_release);
        Log(2, "game launch: the launcher Play handler did not resolve - 503");
        return kLaunchUnavailable;
    }
    auto play = reinterpret_cast<void(__cdecl*)(void*)>(g_engine.launcherPlay);
    __try {
        play(uiObject);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_launcherPlayAccepted.store(false, std::memory_order_release);
        Log(2, "game launch: the launcher Play handler faulted - 503");
        return kLaunchUnavailable;
    }
    Log(0, "game launch: pressed Play in the in-process launcher on the game thread; the "
           "launcher loop exits and the game builds its app");
    return kLaunchAccepted;
}

namespace {

// POST /game/quit (ABI word 190) and POST /game/return-to-menu (ABI word 191). Both endpoints
// push the engine's own signals on the game thread; plain atomics only, no handles cross.
constexpr std::uint32_t kSdlQuitEventType = 0x100;
constexpr unsigned char kQuitArmedNow = 0;
constexpr unsigned char kQuitAlreadyArmed = 1;
constexpr unsigned char kQuitPhaseUnknown = 2;
constexpr unsigned char kQuitSignalUnavailable = 3;
constexpr unsigned char kQuitPushed = 0;
constexpr unsigned char kQuitNotArmed = 4;
constexpr unsigned char kQuitPushFailed = 5;
constexpr unsigned char kQuitInvalid = 6;
constexpr unsigned char kReturnRequested = 0;
constexpr unsigned char kReturnLauncher = 1;
constexpr unsigned char kReturnMainMenu = 2;
constexpr unsigned char kReturnPhaseUnknown = 3;
constexpr unsigned char kReturnUnavailable = 4;
// The idler's leave-to-menu request byte (idler+0x6611), read to tell a still-pending request
// from a new idler object allocated at the same address.
constexpr std::size_t kSessionIdlerReturnToMenuOffset = 0x6611;

bool g_sdlPushEventSaid = false;

// The game's SDL2.dll export, resolved on the game thread at the first quit arm so the plugin
// does not load SDL2 before the game does (the test build uses the engine field directly).
void* ResolveSdlPushEvent() noexcept {
    if (g_engine.sdlPushEvent != nullptr) return g_engine.sdlPushEvent;
#if defined(CK2NET_TEST_SEAMS)
    return nullptr;
#else
    HMODULE sdl = GetModuleHandleA("SDL2.dll");
    if (sdl == nullptr) sdl = LoadLibraryA("SDL2.dll");
    void* push = sdl != nullptr ? reinterpret_cast<void*>(GetProcAddress(sdl, "SDL_PushEvent"))
                               : nullptr;
    if (push == nullptr) {
        if (!g_sdlPushEventSaid) {
            g_sdlPushEventSaid = true;
            Log(2, "game quit: SDL2.dll or its SDL_PushEvent export did not resolve - the clean "
                   "exit path is unavailable (503)");
        }
        return nullptr;
    }
    g_engine.sdlPushEvent = push;
    return push;
#endif
}

}  // namespace

// The clean exit: the engine's menu quit handlers push SDL_QUIT (type 0x100) themselves
// (frontend exit 0x140711AE0#L42; the in-game quit tick block 0x1406507E0#L1976-L1981 after its
// teardown). The pump 0x140CF99A0#L68-L70 returns 1 when SDL_PollEvent yields it, the game loop
// 0x140C2E990#L50-L58 writes app+0x1E5 and app+0x198, and the main loop 0x140C2ED20#L53-L111
// runs POPS_Shutdown, SteamAPI_Shutdown and exit(0). In the launcher phase the pump's 1 sets the
// launcher exit flag (0x140D76F90#L22-L24) and main destroys the launcher and returns 0
// (0x14080E4F0#L1483, #L1522-L1524). Op 0 arms without touching the queue so the route can
// answer 200 first; op 1 pushes the event.
unsigned char __cdecl QuitGame(int op) noexcept {
    if (op != 0 && op != 1) return kQuitInvalid;
    if (op == 0) {
        void* world = nullptr;
        void* idler = nullptr;
        const int phase = SessionPointers(world, idler);
        if (phase == 0) {
            Log(2, "game quit: the game state is unavailable (phase unknown) - 503");
            return kQuitPhaseUnknown;
        }
        if (ResolveSdlPushEvent() == nullptr) {
            Log(2, "game quit: SDL_PushEvent did not resolve - the clean exit path is "
                   "unavailable (503)");
            return kQuitSignalUnavailable;
        }
        if (g_quitArmed.exchange(true, std::memory_order_acq_rel)) return kQuitAlreadyArmed;
        char text[192];
        std::snprintf(text, sizeof(text),
                      "game quit: clean exit armed on the game thread (phase %s); the HTTP reply "
                      "is written before the SDL_QUIT event is pushed",
                      phase == 1 ? "launcher" : phase == 2 ? "mainMenu" : "inGame");
        Log(0, text);
        return kQuitArmedNow;
    }
    if (!g_quitArmed.exchange(false, std::memory_order_acq_rel)) {
        Log(2, "game quit: the commit ran without an armed quit - 503");
        return kQuitNotArmed;
    }
    void* pushEntry = ResolveSdlPushEvent();
    if (pushEntry == nullptr) {
        Log(2, "game quit: SDL_PushEvent did not resolve - no exit event was pushed (503)");
        return kQuitPushFailed;
    }
    // SDL_Event's first field is the 32-bit type; the rest is zeroed (the event is 56 bytes on
    // SDL2 x64; 64 leaves margin and SDL reads only its own sizeof(SDL_Event)).
    alignas(8) unsigned char event[64] = {};
    std::memcpy(event, &kSdlQuitEventType, sizeof(kSdlQuitEventType));
    auto push = reinterpret_cast<int(__cdecl*)(void*)>(pushEntry);
    int pushed = 0;
    __try {
        pushed = push(event);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "game quit: SDL_PushEvent faulted - no exit event was queued (503)");
        return kQuitPushFailed;
    }
    if (pushed == 0) {
        Log(2, "game quit: SDL_PushEvent refused the SDL_QUIT event - no exit event was queued "
               "(503)");
        return kQuitPushFailed;
    }
    Log(0, "game quit: pushed SDL_QUIT (0x100) through SDL_PushEvent on the game thread - the "
           "pump returns 1 and the engine shuts down (POPS_Shutdown, SteamAPI_Shutdown, exit)");
    return kQuitPushed;
}

// The engine's own Quit to Menu action: 0x14064BA80 writes idler+0x6611 = 1 (the end-game
// QUIT_TO_MENU AgreeButton handler 0x14068A3E0#L9 calls it with the idler). The next idler tick
// 0x1406507E0#L1720-L1860 handles +0x6611: it stops the launch session transport, installs a
// fresh InitialSession on the frontend, clears world+0x62A, runs FUN_140389BB0 to rebuild the
// world with the main-menu view, then constructs a fresh main-menu frontend 0x14070A750 and
// installs it through 0x140C2E910; the app's view switch destroys the old idler (0x140649920)
// which clears DAT_141666c08, so GameStatusRead reports mainMenu and /game/load runs again.
unsigned char __cdecl ReturnToMenu() noexcept {
    void* world = nullptr;
    void* idler = nullptr;
    const int phase = SessionPointers(world, idler);
    if (phase == 1) {
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
        return kReturnLauncher;
    }
    if (phase == 2) {
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
        return kReturnMainMenu;
    }
    if (phase != 3) {
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
        Log(2, "game return-to-menu: the game state is unavailable (phase unknown) - 503");
        return kReturnPhaseUnknown;
    }
    if (g_engine.returnToMenu == nullptr) {
        Log(2, "game return-to-menu: the engine quit-to-menu entry 0x14064ba80 did not resolve "
               "- 503");
        return kReturnUnavailable;
    }
    if (g_returnToMenuPending.load(std::memory_order_acquire) == idler) {
        // Only a request still pending on the live idler is one request: the leave flag must
        // still be set. A new idler object at the same address has a clear +0x6611 byte, so a
        // session that returned to the menu and reloaded is never mistaken for the old request.
        unsigned char leaveFlag = 0;
        if (SafeRead(idler, kSessionIdlerReturnToMenuOffset, leaveFlag) && leaveFlag != 0)
            return kReturnRequested;
        g_returnToMenuPending.store(nullptr, std::memory_order_release);
    }
    auto quitToMenu = reinterpret_cast<void(__cdecl*)(void*)>(g_engine.returnToMenu);
    __try {
        quitToMenu(idler);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "game return-to-menu: the engine quit-to-menu entry 0x14064ba80 faulted - 503");
        return kReturnUnavailable;
    }
    g_returnToMenuPending.store(idler, std::memory_order_release);
    Log(0, "game return-to-menu: called the engine quit-to-menu entry 0x14064ba80 on the session "
           "idler (idler+0x6611 = 1); the next idler tick tears the session down and rebuilds "
           "the main-menu frontend");
    return kReturnRequested;
}

void ResetSessionControlState() noexcept {
    g_quitArmed.store(false, std::memory_order_release);
    g_returnToMenuPending.store(nullptr, std::memory_order_release);
}

namespace character_host {

// The body context the character RNG readers fall back to; the by-id lookup needs none.
void* CurrentBodyContext() noexcept {
    if (g_engine.currentContext == nullptr) return nullptr;
    auto current = reinterpret_cast<void* (__cdecl*)()>(g_engine.currentContext);
    __try {
        return current();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

}  // namespace character_host

// 0x1406E8480 ignores the context for a positive id with the request flags clear: it returns the
// registry object directly, so the lookup works without a body context.
void* CharacterByIdLookup(int id) noexcept {
    if (g_engine.characterById == nullptr || id <= 0) return nullptr;

    // The first argument is the link request (+0 the id), not the context.
    alignas(16) unsigned char request[0x108] = {};
    std::memcpy(request, &id, sizeof(id));
    auto resolve =
        reinterpret_cast<void* (__cdecl*)(void*, void*, char)>(g_engine.characterById);
    void* object = nullptr;
    __try {
        object = resolve(request, nullptr, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    return object;
}

void CharacterLog(int level, const char* text) noexcept {
    Log(level, text);
}

// The by-id lookup owns no context; kept for the harness teardown seam.
void Character_Shutdown() noexcept {}

int __cdecl CharacterGetId(void* character) noexcept {
    if (!Alive(character)) return 0;
    std::uint32_t id = 0;
    if (!SafeRead(character, kCharacterIdOffset, id)) return 0;
    return static_cast<int>(id);
}

unsigned char __cdecl CharacterIsValid(void* character) noexcept {
    return Alive(character) ? 1 : 0;
}

int __cdecl CharacterGetAge(void* character) noexcept {
    if (!Alive(character)) return 0;
    std::uint16_t age = 0;
    if (!SafeRead(character, kCharacterAgeOffset, age)) return 0;
    return static_cast<int>(age);
}

int __cdecl CharacterGetPrestige(void* character) noexcept {
    if (!Alive(character)) return 0;
    std::int32_t prestige = 0;
    if (!SafeRead(Record(character), kRecordPrestigeOffset, prestige)) return 0;
    return prestige;
}

int __cdecl CharacterGetPiety(void* character) noexcept {
    if (!Alive(character)) return 0;
    std::int32_t piety = 0;
    if (!SafeRead(Record(character), kRecordPietyOffset, piety)) return 0;
    return piety;
}

// Wealth is a Q15 int64 at record+0x1b4; the managed member divides by 0x8000 (the same unit the
// display shifts out, 0x1407FF400#L95-L98).
std::int64_t __cdecl CharacterGetWealth(void* character) noexcept {
    if (!Alive(character)) return 0;
    std::int64_t wealth = 0;
    if (!SafeRead(Record(character), kRecordWealthOffset, wealth)) return 0;
    return wealth;
}

// A double write: add (value - current) as the nearest whole Q15 step through the engine's own
// mutation, so an exact value lands exactly and the money_in statistic is bumped (the conversion at
// 0x14055E6A0#L25-L26, the money_in work at #L53-L77).
void __cdecl CharacterSetWealth(void* character, double value) noexcept {
    if (!Alive(character)) return;
    std::int64_t wealth = 0;
    if (!SafeRead(Record(character), kRecordWealthOffset, wealth)) {
        Log(2, "Wealth: the character has no record, so there is no current value to add to; "
               "nothing was written");
        return;
    }
    const double delta = value - static_cast<double>(wealth) / static_cast<double>(kWealthUnit);
    if (delta == 0.0) return;
    const double q15 = delta * static_cast<double>(kWealthUnit);
    if (!(q15 >= -9223372036854775808.0 && q15 < 9223372036854775808.0)) {
        Log(2, "Wealth: the write is not a finite Q15 amount; the treasury is unchanged");
        return;
    }
    if (!CallAddWealth(character, std::llround(q15))) {
        Log(2, "Wealth: the engine's own add is missing or faulted; the treasury is unchanged");
    }
}

unsigned char __cdecl CharacterIsLanded(void* character) noexcept {
    if (!Alive(character) || g_engine.primaryTitle == nullptr) return 0;
    auto primaryTitle = reinterpret_cast<void* (__cdecl*)(void*)>(g_engine.primaryTitle);
    void* title = nullptr;
    __try {
        title = primaryTitle(character);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return AskObject(title, kTitleIsValidSlot) != 0 ? 1 : 0;
}

void* __cdecl CharacterPrimaryTitle(void* character) noexcept {
    if (!Alive(character) || g_engine.primaryTitle == nullptr) return nullptr;
    auto primaryTitle = reinterpret_cast<void* (__cdecl*)(void*)>(g_engine.primaryTitle);
    void* title = nullptr;
    __try {
        title = primaryTitle(character);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    if (title == nullptr) return nullptr;
    return AskObject(title, kTitleIsValidSlot) != 0 ? title : nullptr;
}

// `in_command`: the engine's own test, one call (0x1401AE040#L9-L18). The object at +0xcf0 answers
// through vtable slot 9 first, then the record's +0xcf8 pointer; the trigger body inlines the same
// read behind the +0x1e9 validity gate (0x140B1C8D0#L11-L25), which Alive() supplies here.
unsigned char __cdecl CharacterInCommand(void* character) noexcept {
    if (!Alive(character) || g_engine.inCommand == nullptr) return 0;
    auto read = reinterpret_cast<unsigned char(__cdecl*)(void*)>(g_engine.inCommand);
    unsigned char answer = 0;
    __try {
        answer = read(character);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = 0;
    }
    return answer != 0 ? 1 : 0;
}

unsigned char __cdecl CharacterIsMarried(void* character) noexcept {
    if (!Alive(character)) return 0;
    void* first = nullptr;
    void* last = nullptr;
    if (!SafeRead(character, kCharacterSpouseBeginOffset, first)) return 0;
    if (!SafeRead(character, kCharacterSpouseEndOffset, last)) return 0;
    if (first == nullptr || last == nullptr) return 0;
    return first != last ? 1 : 0;
}

unsigned char __cdecl CharacterSameSex(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other)) return 0;
    unsigned char mine = 0;
    unsigned char theirs = 0;
    if (!SafeRead(character, kCharacterValidityFlagsOffset, mine)) return 0;
    if (!SafeRead(other, kCharacterValidityFlagsOffset, theirs)) return 0;
    return ((mine ^ theirs) & kCharacterSexBit) == 0 ? 1 : 0;
}

unsigned char __cdecl CharacterIsOppositeSex(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other)) return 0;
    unsigned char mine = 0;
    unsigned char theirs = 0;
    if (!SafeRead(character, kCharacterValidityFlagsOffset, mine)) return 0;
    if (!SafeRead(other, kCharacterValidityFlagsOffset, theirs)) return 0;
    return ((mine ^ theirs) & kCharacterSexBit) != 0 ? 1 : 0;
}

unsigned char __cdecl CharacterIsAi(void* character) noexcept {
    void* record = nullptr;
    if (!SafeRead(character, kCharacterRecordOffset, record)) return 0;
    if (record == nullptr) return 1;
    unsigned char flags = 0;
    if (!SafeRead(record, kRecordFlagsOffset, flags)) return 0;
    return (flags & kRecordPlayerBit) == 0 ? 1 : 0;
}

namespace character_host {
struct OpinionRequest {
    void* character;   // +0x00: the one whose opinion it is
    void* other;       // +0x08: the one the opinion is about
    void* realm;       // +0x10: the trigger's realm character; never read by the body
    void* breakdown;   // +0x18: MSVC std::string for the itemised breakdown; null = none
    unsigned int flags;  // +0x20: the option bytes +0x20..+0x22; clear = a plain opinion
};
static_assert(sizeof(OpinionRequest) == 0x28, "the opinion request is five fields");
static_assert(offsetof(OpinionRequest, breakdown) == 0x18, "the breakdown slot is +0x18");
static_assert(offsetof(OpinionRequest, flags) == 0x20, "the option bytes start at +0x20");
}  // namespace character_host

int __cdecl CharacterOpinionOf(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other) || g_engine.opinion == nullptr) return INT_MIN;

    OpinionRequest request{};
    request.character = character;
    request.other = other;
    auto opinion = reinterpret_cast<int(__cdecl*)(OpinionRequest*)>(g_engine.opinion);
    int answer = INT_MIN;
    __try {
        answer = opinion(&request);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = INT_MIN;
    }
    return answer;
}

namespace character_host {

// The two std::string-layout values below are built here and only read by the engine: the empty
// origin string is SSO (capacity 0xf); the opinion-type key is SSO up to 15 bytes and borrowed
// heap form (pointer at +0x0, capacity = length) for longer names. No std::string crosses the DLL
// boundary in either direction.
std::int32_t TodayTicks() noexcept {
    const void* world = nullptr;
    std::uint32_t date = 0;
    if (!CharacterWorld(world) || !SafeRead(world, kWorldDateOffset, date)) return 0;
    return static_cast<std::int32_t>(date);
}

// The engine's own add (0x140257E90): `count` rows of `type`, each expiring at `expiry`.
bool CallOpinionAdd(void* character, void* other, void* type, std::int32_t expiry,
                    unsigned int count) noexcept {
    if (g_engine.opinionAdd == nullptr || type == nullptr) return false;
    MsStringLayout origin{};
    origin.capacity = 0xf;
    auto add = reinterpret_cast<void(__cdecl*)(void*, void*, void*, std::int32_t*,
                                               void*, unsigned int)>(g_engine.opinionAdd);
    bool wrote = false;
    __try {
        add(character, other, type, &expiry, &origin, count);
        wrote = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        wrote = false;
    }
    return wrote;
}

void* NamedOpinionType(const char* modifier) noexcept {
    if (g_engine.relationManagerCell == nullptr || g_engine.relationTypeFind == nullptr) return nullptr;
    void* manager = nullptr;
    if (!SafeRead(g_engine.relationManagerCell, 0, manager) || manager == nullptr) return nullptr;

    // The finder (0x1401AC900#L20-L24) reads capacity at +0x18: below 0x10 the text is inline,
    // else +0x0 is a data pointer. It only reads the key, so a long name borrows the caller's
    // text in heap form instead of allocating across the CRT; vanilla keys reach 50 bytes.
    MsStringLayout key{};
    const std::size_t length = std::strlen(modifier);
    if (length <= kMsStringInlineCapacity) {
        key.capacity = kMsStringInlineCapacity;
        std::memcpy(key.buffer, modifier, length);
    } else {
        const char* text = modifier;
        static_assert(sizeof(key.buffer) >= sizeof(text), "the heap pointer lives in the buffer");
        std::memcpy(key.buffer, &text, sizeof(text));
        key.capacity = length;
    }
    key.size = length;

    auto find = reinterpret_cast<void*(__cdecl*)(void*, void*)>(g_engine.relationTypeFind);
    void* type = nullptr;
    __try {
        type = find(static_cast<unsigned char*>(manager) + kRelationTypeMapOffset, &key);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        type = nullptr;
    }
    return type;
}

}  // namespace character_host

unsigned char __cdecl CharacterAddOpinion(void* character, void* other, const char* modifier,
                                          int value, int years, int months) noexcept {
    using namespace character_host;
    if (!Alive(character) || !Alive(other) || character == other) return 0;
    if (g_engine.opinionAdd == nullptr) {
        Log(2, "opinion: the engine's opinion add did not resolve in this load - nothing written");
        return 0;
    }
    const std::int32_t today = TodayTicks();
    if (today <= 0) {
        Log(2, "opinion: the world date did not resolve in this load - nothing written");
        return 0;
    }
    std::int32_t expiry = today;

    if (modifier != nullptr && modifier[0] != '\0') {
        void* type = NamedOpinionType(modifier);
        if (type == nullptr) {
            char text[192];
            std::snprintf(text, sizeof(text),
                          "opinion: '%s' is not an opinion-modifier definition in this load - "
                          "nothing written",
                          modifier);
            Log(2, text);
            return 0;
        }
        // The engine's own duration rule: years wins over months, and 0 means "no duration" -> eternal.
        if (years != 0) {
            expiry += static_cast<std::int32_t>(years) * kOpinionYearTicks;
        } else if (months != 0) {
            if (g_engine.addMonths == nullptr) {
                Log(2, "opinion: the calendar-month add did not resolve in this load - months "
                       "cannot be honoured, nothing written");
                return 0;
            }
            auto addMonths =
                reinterpret_cast<void(__cdecl*)(std::int32_t*, int)>(g_engine.addMonths);
            bool added = false;
            __try {
                addMonths(&expiry, months);
                added = true;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                added = false;
            }
            if (!added) {
                Log(2, "opinion: the engine's calendar-month add faulted - nothing written");
                return 0;
            }
        } else {
            expiry += kOpinionEternalTicks;
        }
        return CallOpinionAdd(character, other, type, expiry, 1) ? 1 : 0;
    }

    if (value <= 0) {
        Log(1, "opinion: a non-positive value is not a row count - the engine adds `value` one-point "
               "rows and has no negative row (0x14056E840); nothing written");
        return 0;
    }
    void* type = nullptr;
    if (g_engine.opinionTypeCell == nullptr ||
        !SafeRead(g_engine.opinionTypeCell, 0, type) || type == nullptr) {
        Log(2, "opinion: the default opinion-modifier type did not resolve in this load - nothing "
               "written");
        return 0;
    }
    return CallOpinionAdd(character, other, type, expiry + kOpinionEternalTicks,
                          static_cast<unsigned int>(value))
               ? 1
               : 0;
}

namespace character_host {

// The effect body takes the last entry of the spouse vector (0x14059A370#L54-L62) and lets
// FUN_14020F540's own liveness gate decide whether that spouse can be divorced (#L88).
void* LastSpouse(const void* character) noexcept {
    void* begin = nullptr;
    void* end = nullptr;
    if (!SafeRead(character, kCharacterSpouseBeginOffset, begin) ||
        !SafeRead(character, kCharacterSpouseEndOffset, end)) {
        return nullptr;
    }
    if (begin == nullptr || end == nullptr) return nullptr;
    const auto count = (reinterpret_cast<std::intptr_t>(end) -
                        reinterpret_cast<std::intptr_t>(begin)) /
                       static_cast<std::intptr_t>(sizeof(void*));
    if (count <= 0) return nullptr;
    void* spouse = nullptr;
    if (!SafeRead(begin, static_cast<std::size_t>(count - 1) * sizeof(void*), spouse)) {
        return nullptr;
    }
    return spouse;
}

bool CallDivorce(void* fn, void* character, void* spouse) noexcept {
    if (fn == nullptr) {
        Log(2, "add_betrothal: the engine's divorce body did not resolve in this load - nothing "
               "written");
        return false;
    }
    auto divorce = reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(fn);
    __try {
        // The body passes the character as param_2 too; FUN_14020F540 never reads param_2.
        divorce(character, character, spouse);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "add_betrothal: the engine's divorce body faulted - nothing written");
        return false;
    }
    return true;
}

void CallRelationWrite(void* fn, void* character, void* other, const char* what) noexcept {
    if (fn == nullptr) {
        char text[128];
        std::snprintf(text, sizeof(text),
                      "%s: the engine's relation writer did not resolve in this load - nothing "
                      "written",
                      what);
        Log(2, text);
        return;
    }
    auto write = reinterpret_cast<void(__cdecl*)(void*, void*)>(fn);
    __try {
        write(character, other);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        char text[128];
        std::snprintf(text, sizeof(text), "%s: the engine's relation write faulted", what);
        Log(2, text);
    }
}

}  // namespace character_host

void __cdecl CharacterAddFriend(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other) || character == other) return;
    character_host::CallRelationWrite(g_engine.addFriend, character, other, "add_friend");
}

void __cdecl CharacterAddRival(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other) || character == other) return;
    character_host::CallRelationWrite(g_engine.addRival, character, other, "add_rival");
}

void __cdecl CharacterAddLover(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other) || character == other) return;
    // The engine's `add_lover` writes the relation both ways (0x1405CD650#L~78-L82).
    character_host::CallRelationWrite(g_engine.addLover, character, other, "add_lover");
    character_host::CallRelationWrite(g_engine.addLover, other, character, "add_lover");
}

void __cdecl CharacterAddBetrothal(void* character, void* other) noexcept {
    using namespace character_host;
    if (!Alive(character) || !Alive(other) || character == other) return;
    if (g_engine.betroth == nullptr) {
        Log(2, "add_betrothal: the engine's betrothal writer did not resolve in this load - "
               "nothing written");
        return;
    }
    // The body divorces each side's last spouse before the mutual write (0x14059A370#L54-L67); the
    // two prior-betrothal clears at #L51-L52 happen again inside 0x1401FACB0 (#L101/#L109).
    void* spouse = LastSpouse(character);
    if (spouse != nullptr && !CallDivorce(g_engine.divorce, character, spouse)) return;
    spouse = LastSpouse(other);
    if (spouse != nullptr && !CallDivorce(g_engine.divorce, other, spouse)) return;
    // 0x1401FACB0 writes both characters' betrothal slots (+0xcd8) and fires on_betrothal both
    // ways; the effect body calls it once (0x14059A370#L67), so this is one mutual call.
    CallRelationWrite(g_engine.betroth, character, other, "add_betrothal");
}

void __cdecl CharacterRevealPlot(void* character, void* discoverer) noexcept {
    using namespace character_host;
    if (!Alive(character)) return;
    if (g_engine.characterPlot == nullptr || g_engine.revealPlot == nullptr) {
        Log(2, "reveal_plot: the engine's plot getter or reveal body did not resolve in this load "
               "- nothing written");
        return;
    }
    void* plot = nullptr;
    auto getPlot = reinterpret_cast<void*(__cdecl*)(void*)>(g_engine.characterPlot);
    __try {
        plot = getPlot(character);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        plot = nullptr;
    }
    if (plot == nullptr) return;  // no plot: the body's own guard does nothing
    void* definition = nullptr;
    if (!SafeRead(plot, kPlotDefinitionOffset, definition) || definition == nullptr) return;
    unsigned char active = 0;
    if (!SafeRead(definition, kPlotActiveOffset, active) || active == 0) return;
    if (discoverer != nullptr && !Alive(discoverer)) return;
    auto reveal = reinterpret_cast<void(__cdecl*)(void*, char, char, void*)>(g_engine.revealPlot);
    __try {
        // param_2 = 1 and param_3 = 0 are the reveal_plot arm's own values (0x1405A3E00#L55).
        reveal(plot, 1, 0, discoverer);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "reveal_plot: the engine's reveal body faulted");
    }
}

// The vector scan both HasTrait forms make: the u16 pair at +0x150..+0x158, compared with
bool TraitIdInSet(const void* character, std::uint32_t id) noexcept {
    const std::uint16_t wanted = static_cast<std::uint16_t>(id);

    const std::uint16_t* first = nullptr;
    const std::uint16_t* last = nullptr;
    if (!SafeRead(character, kCharacterTraitBeginOffset, first)) return false;
    if (!SafeRead(character, kCharacterTraitEndOffset, last)) return false;
    if (first == nullptr || last == nullptr || last < first) return false;

    __try {
        for (const std::uint16_t* traitId = first; traitId < last; ++traitId) {
            if (*traitId == wanted) return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return false;
}

unsigned char __cdecl CharacterHasTrait(void* character, const char* name) noexcept {
    if (!Alive(character)) return 0;

    void* trait = nullptr;
    std::uint32_t id = 0;
    if (!ResolveTrait(name, trait, id)) return 0;
    return TraitIdInSet(character, id) ? 1 : 0;
}

unsigned char __cdecl CharacterHasTraitId(void* character, int id) noexcept {
    if (!Alive(character) || id < 0) return 0;
    return TraitIdInSet(character, static_cast<std::uint32_t>(id)) ? 1 : 0;
}

int __cdecl CharacterTraitNamed(const char* name, int* outId, void** outTrait) noexcept {
    if (outId != nullptr) *outId = -1;
    if (outTrait != nullptr) *outTrait = nullptr;

    void* trait = nullptr;
    std::uint32_t id = 0;
    if (!ResolveTrait(name, trait, id)) return 0;
    if (outId != nullptr) *outId = static_cast<int>(id);
    if (outTrait != nullptr) *outTrait = trait;
    return 1;
}

void __cdecl CharacterAddTrait(void* character, const char* name) noexcept {
    if (!Alive(character)) return;

    void* trait = nullptr;
    std::uint32_t id = 0;
    if (!ResolveTrait(name, trait, id)) {
        if (!g_unknownTraitSaid) {
            g_unknownTraitSaid = true;
            char text[320];
            std::snprintf(text, sizeof(text),
                          "add_trait: '%s' is not a trait in this build's registry - nothing "
                          "was added (said once)",
                          name != nullptr ? name : "");
            Log(1, text);
        }
        return;
    }
    CallTraitInsert(character, trait);
}

void __cdecl CharacterRemoveTrait(void* character, const char* name) noexcept {
    if (!Alive(character)) return;

    void* trait = nullptr;
    std::uint32_t id = 0;
    if (!ResolveTrait(name, trait, id)) {
        if (!g_unknownTraitRemoveSaid) {
            g_unknownTraitRemoveSaid = true;
            char text[320];
            std::snprintf(text, sizeof(text),
                          "remove_trait: '%s' is not a trait in this build's registry - "
                          "nothing was removed (said once)",
                          name != nullptr ? name : "");
            Log(1, text);
        }
        return;
    }
    CallTraitErase(character, trait);
}

int __cdecl CharacterTraitSet(void* character, int index, int* outId) noexcept {
    if (outId != nullptr) *outId = -1;
    if (!Alive(character)) return 0;

    const std::uint16_t* first = nullptr;
    const std::uint16_t* last = nullptr;
    if (!SafeRead(character, kCharacterTraitBeginOffset, first)) return 0;
    if (!SafeRead(character, kCharacterTraitEndOffset, last)) return 0;
    if (first == nullptr || last == nullptr || last < first) return 0;

    const std::size_t count = static_cast<std::size_t>(last - first);
    if (count > static_cast<std::size_t>(INT_MAX)) return INT_MAX;
    if (index < 0 || static_cast<std::size_t>(index) >= count) return static_cast<int>(count);

    std::uint16_t id = 0;
    if (!SafeRead(first, static_cast<std::size_t>(index) * sizeof(std::uint16_t), id))
        return static_cast<int>(count);
    if (outId != nullptr) *outId = static_cast<int>(id);
    return static_cast<int>(count);
}

unsigned char __cdecl CharacterHasVariable(void* character, const char* name) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return 0;
    return FindVariable(VariableStore(character), name) != nullptr ? 1 : 0;
}

int __cdecl CharacterGetVariable(void* character, const char* name) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return 0;
    std::int32_t value = 0;
    if (!SafeRead(FindVariable(VariableStore(character), name), kVariableEntryValueOffset, value)) {
        return 0;
    }
    return value;
}

// AddVariable: change_variable's current + delta, done in uint32 because the engine's add
void __cdecl CharacterAddVariable(void* character, const char* name, int delta) noexcept {
    // change_variable reads before it writes, so without its lookup the whole add is inert.
    if (!Alive(character) || name == nullptr || name[0] == '\0' ||
        g_engine.variableFind == nullptr) {
        return;
    }
    void* store = VariableStore(character);
    if (store == nullptr) return;

    std::int32_t current = 0;
    SafeRead(FindVariable(store, name), kVariableEntryValueOffset, current);
    const std::uint32_t sum =
        static_cast<std::uint32_t>(current) + static_cast<std::uint32_t>(delta);
    WriteVariable(store, name, static_cast<std::int32_t>(sum));
}

void __cdecl CharacterSetVariable(void* character, const char* name, int value) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return;
    void* store = VariableStore(character);
    if (store == nullptr) return;
    WriteVariable(store, name, value);
}

unsigned char __cdecl CharacterHasFlag(void* character, const char* name) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return 0;
    void* store = FlagStore(character);
    if (store == nullptr) return 0;

    const int id = ProbeFlag(std::string(name));
    if (id == -1) return 0;
    return FlagIdPresent(store, id) ? 1 : 0;
}

void __cdecl CharacterSetFlag(void* character, const char* name) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return;
    void* store = FlagStore(character);
    if (store == nullptr) return;

    const int id = InternFlag(std::string(name));
    if (id == -1) return;
    CallFlagSet(store, id);
    const int characterId = CharacterIdWord(character);
    if (characterId > 0) TimedFlagIndexDrop(characterId, id);
}

// ClearFlag: clr_character_flag. Probe only - an unknown name is nothing to remove and
void __cdecl CharacterClearFlag(void* character, const char* name) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return;
    void* store = FlagStore(character);
    if (store == nullptr) return;

    const int id = ProbeFlag(std::string(name));
    if (id == -1) return;
    CallFlagClear(store, id);
    const int characterId = CharacterIdWord(character);
    if (characterId > 0) TimedFlagIndexDrop(characterId, id);
}

unsigned char __cdecl CharacterHasGlobalFlag(const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return 0;
    void* store = nullptr;
    if (!WorldFlagStore(store)) {
        SayGlobalFlagStoreOnce(g_hasGlobalFlagWorldSaid, "HasGlobalFlag");
        return 0;
    }

    const int id = ProbeFlag(std::string(name));
    if (id == -1) return 0;
    return FlagIdPresent(store, id) ? 1 : 0;
}

void __cdecl CharacterSetGlobalFlag(const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return;
    void* store = nullptr;
    if (!WorldFlagStore(store)) {
        SayGlobalFlagStoreOnce(g_setGlobalFlagWorldSaid, "SetGlobalFlag");
        return;
    }

    const int id = InternFlag(std::string(name));
    if (id == -1) return;
    CallFlagSet(store, id);
}

void __cdecl CharacterClearGlobalFlag(const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return;
    void* store = nullptr;
    if (!WorldFlagStore(store)) {
        SayGlobalFlagStoreOnce(g_clearGlobalFlagWorldSaid, "ClearGlobalFlag");
        return;
    }

    const int id = ProbeFlag(std::string(name));
    if (id == -1) return;
    CallFlagClear(store, id);
}

unsigned char __cdecl CharacterFlagDaysLeft(void* character, const char* name,
                                            int* outDays) noexcept {
    if (outDays != nullptr) *outDays = -2;
    if (!Alive(character) || name == nullptr || name[0] == '\0') return 0;
    void* store = FlagStore(character);
    if (store == nullptr) return 0;
    if (g_engine.flagProbe == nullptr || g_engine.currentDate == nullptr) {
        SayTimedOnce(g_timedUnwiredSaid, 2,
                     "the character flag pointers or the date accessor are not wired in this load "
                     "- FlagDaysLeft answers no days");
        return 0;
    }

    const int id = ProbeFlag(std::string(name));
    if (id == -1) return 0;
    int index = -1;
    int date = 0;
    if (!ReadFlagEntry(store, id, index, date)) return 0;
    int now = 0;
    if (!CurrentTimedNow(now)) {
        SayTimedOnce(g_timedFaultSaid, 2,
                     "FlagDaysLeft: the current date could not be read - answering no days");
        return 0;
    }
    if (date <= now) {
        if (outDays != nullptr) *outDays = -1;
        return 1;
    }
    std::int64_t remaining =
        (static_cast<std::int64_t>(date) - static_cast<std::int64_t>(now)) /
        kFlagDeadlineDayTicks;
    if (remaining < 1) remaining = 1;
    if (remaining > 2147483647) remaining = 2147483647;
    if (outDays != nullptr) *outDays = static_cast<int>(remaining);
    return 1;
}

void __cdecl CharacterSetTimedFlag(void* character, const char* name, int days) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return;
    void* store = FlagStore(character);
    if (store == nullptr) return;
    if (g_engine.flagIntern == nullptr || g_engine.flagSet == nullptr ||
        g_engine.currentDate == nullptr) {
        SayTimedOnce(g_timedUnwiredSaid, 2,
                     "the character flag pointers or the date accessor are not wired in this load "
                     "- SetFlag(name, days) writes nothing");
        return;
    }
    if (days < 1) {
        SayTimedOnce(g_timedDaysSaid, 1,
                     "set_character_flag: days must be at least 1 - nothing was written");
        return;
    }
    if (!TimedFlagsHookInstalled()) {
        SayTimedOnce(g_timedHookSaid, 2,
                     "the daily update hook is not installed - SetFlag(name, days) refuses so no "
                     "future deadline is left uncleared");
        return;
    }
    int now = 0;
    if (!CurrentTimedNow(now)) {
        SayTimedOnce(g_timedFaultSaid, 2,
                     "SetFlag(name, days): the current date could not be read - nothing was "
                     "written");
        return;
    }
    const std::int64_t deadline =
        static_cast<std::int64_t>(now) + static_cast<std::int64_t>(days) * kFlagDeadlineDayTicks;
    if (deadline > kFlagDeadlineMaxDateWord || deadline > 0x7fffffff) {
        SayTimedOnce(g_timedCapSaid, 1,
                     "set_character_flag: the deadline would pass the last exact date word "
                     "(446453376) - nothing was written");
        return;
    }

    const int id = InternFlag(std::string(name));
    if (id == -1) return;
    CallFlagSet(store, id);
    int index = -1;
    int date = 0;
    if (!ReadFlagEntry(store, id, index, date)) {
        SayTimedOnce(g_timedFaultSaid, 2,
                     "SetFlag(name, days): the flag store entry could not be read after the set - "
                     "the deadline was not written");
        return;
    }
    if (!WriteFlagDateAt(store, index, static_cast<int>(deadline))) {
        SayTimedOnce(g_timedFaultSaid, 2,
                     "SetFlag(name, days): the deadline date could not be written - the flag "
                     "stays a plain flag");
        return;
    }
    const int characterId = CharacterIdWord(character);
    if (characterId > 0) TimedFlagIndexUpsert(characterId, id, static_cast<int>(deadline));
}

int __cdecl CharacterReduceFlagDays(void* character, const char* name, int days,
                                    int* outDays) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return 0;
    if (days < 1) {
        SayTimedOnce(g_timedDaysSaid, 1,
                     "reduce_character_flag: days must be at least 1 - nothing was changed");
        return 0;
    }
    void* store = FlagStore(character);
    if (store == nullptr) return 0;
    if (g_engine.flagProbe == nullptr || g_engine.flagClear == nullptr ||
        g_engine.currentDate == nullptr) {
        SayTimedOnce(g_timedUnwiredSaid, 2,
                     "the character flag pointers or the date accessor are not wired in this load "
                     "- ReduceFlag changes nothing");
        return 0;
    }

    const int id = ProbeFlag(std::string(name));
    if (id == -1) return 0;
    int index = -1;
    int date = 0;
    if (!ReadFlagEntry(store, id, index, date)) return 0;
    int now = 0;
    if (!CurrentTimedNow(now)) {
        SayTimedOnce(g_timedFaultSaid, 2,
                     "ReduceFlag: the current date could not be read - nothing was changed");
        return 0;
    }
    if (date <= now) {
        if (outDays != nullptr) *outDays = -1;
        return 3;
    }

    const std::int64_t newDeadline =
        static_cast<std::int64_t>(date) - static_cast<std::int64_t>(days) * kFlagDeadlineDayTicks;
    const int characterId = CharacterIdWord(character);
    if (newDeadline <= static_cast<std::int64_t>(now)) {
        CallFlagClear(store, id);
        if (FlagIdPresent(store, id)) {
            SayTimedOnce(g_timedFaultSaid, 2,
                         "ReduceFlag: the engine flag clear body left the flag in place - nothing "
                         "was changed");
            return 0;
        }
        if (characterId > 0) TimedFlagIndexDrop(characterId, id);
        if (outDays != nullptr) *outDays = 0;
        return 2;
    }
    if (!WriteFlagDateAt(store, index, static_cast<int>(newDeadline))) {
        SayTimedOnce(g_timedFaultSaid, 2,
                     "ReduceFlag: the new deadline could not be written - nothing was changed");
        return 0;
    }
    if (characterId > 0) TimedFlagIndexUpsert(characterId, id, static_cast<int>(newDeadline));
    if (outDays != nullptr) {
        *outDays = static_cast<int>((newDeadline - static_cast<std::int64_t>(now)) /
                                    kFlagDeadlineDayTicks);
    }
    return 1;
}

int __cdecl CharacterExtendFlagDays(void* character, const char* name, int days,
                                    int* outDays) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return 0;
    if (days < 1) {
        SayTimedOnce(g_timedDaysSaid, 1,
                     "extend_character_flag: days must be at least 1 - nothing was changed");
        return 0;
    }
    void* store = FlagStore(character);
    if (store == nullptr) return 0;
    if (g_engine.flagProbe == nullptr || g_engine.currentDate == nullptr) {
        SayTimedOnce(g_timedUnwiredSaid, 2,
                     "the character flag pointers or the date accessor are not wired in this load "
                     "- ExtendFlag changes nothing");
        return 0;
    }

    const int id = ProbeFlag(std::string(name));
    if (id == -1) return 0;
    int index = -1;
    int date = 0;
    if (!ReadFlagEntry(store, id, index, date)) return 0;
    int now = 0;
    if (!CurrentTimedNow(now)) {
        SayTimedOnce(g_timedFaultSaid, 2,
                     "ExtendFlag: the current date could not be read - nothing was changed");
        return 0;
    }
    if (date <= now) {
        if (outDays != nullptr) *outDays = -1;
        return 3;
    }
    if (!TimedFlagsHookInstalled()) {
        SayTimedOnce(g_timedHookSaid, 2,
                     "the daily update hook is not installed - ExtendFlag refuses so no future "
                     "deadline is left uncleared");
        return 0;
    }

    const std::int64_t newDeadline =
        static_cast<std::int64_t>(date) + static_cast<std::int64_t>(days) * kFlagDeadlineDayTicks;
    if (newDeadline > kFlagDeadlineMaxDateWord || newDeadline > 0x7fffffff) {
        SayTimedOnce(g_timedCapSaid, 1,
                     "extend_character_flag: the new deadline would pass the last exact date word "
                     "(446453376) - nothing was changed");
        return 0;
    }
    if (!WriteFlagDateAt(store, index, static_cast<int>(newDeadline))) {
        SayTimedOnce(g_timedFaultSaid, 2,
                     "ExtendFlag: the new deadline could not be written - nothing was changed");
        return 0;
    }
    const int characterId = CharacterIdWord(character);
    if (characterId > 0) TimedFlagIndexUpsert(characterId, id, static_cast<int>(newDeadline));
    if (outDays != nullptr) {
        *outDays = static_cast<int>((newDeadline - static_cast<std::int64_t>(now)) /
                                    kFlagDeadlineDayTicks);
    }
    return 1;
}

void ResetTimedFlagRefusals() noexcept {
    g_timedDaysSaid = false;
    g_timedCapSaid = false;
    g_timedHookSaid = false;
    g_timedUnwiredSaid = false;
    g_timedFaultSaid = false;
}


int __cdecl InternBareName(const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return -1;
    std::string key(name);
    return InternFlag(key);
}

int __cdecl ProbeBareName(const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return -1;
    std::string key(name);
    return ProbeFlag(key);
}


int DemesneProvinceWalk(const void* character, int index, void** outId) noexcept;

namespace character_host {
TitleObject TitleClass(const void* object) noexcept;
}  // namespace character_host

int __cdecl CharacterContainerCount(void* character, int container) noexcept {
    if (container < 0 || container >= kContainerCount) return -1;
    if (!Alive(character)) return 0;
    if (container == kContainerDemesneProvinces) {
        return DemesneProvinceWalk(character, -1, nullptr);
    }
    if (container == kContainerCourtiers || container >= kContainerSiblings) {
        return character_host::SetWalk(character, container, -1, nullptr);
    }
    ContainerPlace place{};
    if (!ContainerPlaceFor(character, container, place)) return 0;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(place.base, place.beginOffset, begin)) return 0;
    if (!SafeRead(place.base, place.endOffset, end)) return 0;
    return VectorCount(begin, end);
}

int __cdecl CharacterContainerStep(void* character, int container, int index,
                                   void** outElement) noexcept {
    if (outElement != nullptr) *outElement = nullptr;
    if (container < 0 || container >= kContainerCount) return -1;
    if (!Alive(character) || index < 0) return 0;
    if (container == kContainerDemesneProvinces) {
        return DemesneProvinceWalk(character, index, outElement);
    }
    if (container == kContainerCourtiers || container >= kContainerSiblings) {
        return character_host::SetWalk(character, container, index, outElement);
    }

    ContainerPlace place{};
    if (!ContainerPlaceFor(character, container, place)) return 0;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(place.base, place.beginOffset, begin)) return 0;
    if (!SafeRead(place.base, place.endOffset, end)) return 0;

    const int count = VectorCount(begin, end);
    if (index >= count) return count;

    __try {
        void* element = nullptr;
        std::memcpy(&element,
                    static_cast<const unsigned char*>(begin) +
                        static_cast<std::size_t>(index) * sizeof(void*),
                    sizeof(void*));
        if (outElement != nullptr) *outElement = element;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // An element that cannot be read is a null handle, not a wrong one, and the walk
        if (outElement != nullptr) *outElement = nullptr;
    }
    return count;
}

// The tier on a CTitle: 1..5 is the engine's ladder; anything else (0, or a value a later
int TitleTierOnCtitle(const void* ctitle) noexcept {
    if (ctitle == nullptr) return 0;
    std::int32_t kind = 0;
    __try {
        std::memcpy(&kind, static_cast<const unsigned char*>(ctitle) + kTitleKindOffset,
                    sizeof(kind));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return kind >= 1 && kind <= 5 ? static_cast<int>(kind) : 0;
}

// The county's province id on a CTitle: the uint16 at +0x3e4, read only when the rank is
int TitleProvinceOnCtitle(const void* ctitle) noexcept {
    if (ctitle == nullptr) return 0;
    std::int32_t kind = 0;
    std::uint16_t province = 0;
    __try {
        std::memcpy(&kind, static_cast<const unsigned char*>(ctitle) + kTitleKindOffset,
                    sizeof(kind));
        if (kind != 2) return 0;
        std::memcpy(&province, static_cast<const unsigned char*>(ctitle) + kTitleProvinceOffset,
                    sizeof(province));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return static_cast<int>(province);
}

// The realm's live title pair filtered to counties; a record is skipped, never read as a CTitle.
int DemesneProvinceWalk(const void* character, int index, void** outId) noexcept {
    if (outId != nullptr) *outId = nullptr;
    void* realm = RealmObject(character);
    if (realm == nullptr) return 0;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(realm, kRealmTitleBeginOffset, begin)) return 0;
    if (!SafeRead(realm, kRealmTitleEndOffset, end)) return 0;

    const int titles = VectorCount(begin, end);
    int count = 0;
    void* found = nullptr;
    for (int slot = 0; slot < titles; ++slot) {
        const void* title = nullptr;
        __try {
            std::memcpy(&title,
                        static_cast<const unsigned char*>(begin) +
                            static_cast<std::size_t>(slot) * sizeof(void*),
                        sizeof(void*));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            title = nullptr;
        }
        if (TitleClass(title) == kTitleObjectRecord) continue;
        const int province = TitleProvinceOnCtitle(title);
        if (province <= 0) continue;
        if (count == index) {
            found = reinterpret_cast<void*>(static_cast<std::uintptr_t>(province));
        }
        ++count;
    }
    if (outId != nullptr) *outId = found;
    return count;
}



namespace character_host {

void* FirstElement(const void* base, std::size_t beginOffset, std::size_t endOffset) noexcept {
    if (base == nullptr) return nullptr;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(base, beginOffset, begin)) return nullptr;
    if (!SafeRead(base, endOffset, end)) return nullptr;
    if (begin == nullptr || end == nullptr || end <= begin) return nullptr;
    void* element = nullptr;
    if (!SafeRead(begin, 0, element)) return nullptr;
    return element;
}

std::int32_t TraitModifier(std::size_t index, std::size_t ordinal) noexcept {
    if (g_engine.traitRegistry == nullptr) return 0;
    void* registry = nullptr;
    if (!SafeRead(g_engine.traitRegistry, 0, registry) || registry == nullptr) return 0;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(registry, kTraitRegistryBeginOffset, begin)) return 0;
    if (!SafeRead(registry, kTraitRegistryEndOffset, end)) return 0;
    if (begin == nullptr || end == nullptr) return 0;
    const std::size_t count =
        static_cast<std::size_t>(static_cast<const unsigned char*>(end) -
                                 static_cast<const unsigned char*>(begin)) / sizeof(void*);
    void* trait = nullptr;
    if (ordinal < count) {
        if (!SafeRead(begin, ordinal * sizeof(void*), trait)) return 0;
    }
    if (trait == nullptr) {
        // Past the end, or a hole: the body substitutes DAT_141667548, the empty record.
        auto* empty = reinterpret_cast<unsigned char*>(g_engine.traitRegistry) +
                      (kTraitRegistryEmptyRva - kTraitRegistryRva);
        if (!SafeRead(empty, 0, trait) || trait == nullptr) return 0;
    }
    const std::size_t offset = kTraitModifierBaseOffset + index * sizeof(std::int32_t);
    std::int32_t value = 0;
    if (!SafeRead(trait, offset, value)) return 0;
    return value;
}

// value = base + modifier/1000 (or the trait sum); += penalty/1000 when negative; floored at 0.
int AttributeTotal(void* character, std::size_t baseOffset, std::size_t modifierOffset,
                   std::size_t penaltyOffset, std::size_t modifierIndex,
                   std::size_t penaltyIndex) noexcept {
    std::int8_t base = 0;
    if (!SafeRead(character, baseOffset, base)) return 0;
    std::int32_t value = base;
    std::int32_t second = 0;

    void* record = Record(character);
    if (record != nullptr) {
        std::int32_t modifier = 0;
        std::int32_t penalty = 0;
        if (!SafeRead(record, modifierOffset, modifier)) return 0;
        if (!SafeRead(record, penaltyOffset, penalty)) return 0;
        value += modifier / 1000;
        second = penalty;
    } else {
        const std::uint16_t* first = nullptr;
        const std::uint16_t* last = nullptr;
        if (!SafeRead(character, kCharacterTraitBeginOffset, first)) return 0;
        if (!SafeRead(character, kCharacterTraitEndOffset, last)) return 0;
        if (first == nullptr || last == nullptr || last < first) return value < 0 ? 0 : value;
        const std::size_t count = static_cast<std::size_t>(last - first);
        for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
            std::uint16_t traitId = 0;
            if (!SafeRead(first, ordinal * sizeof(std::uint16_t), traitId)) break;
            value += TraitModifier(modifierIndex, traitId) / 1000;
            second += TraitModifier(penaltyIndex, traitId);
        }
    }

    if (second < 0) value += second / 1000;
    return value < 0 ? 0 : value;
}

// A law name -> the law object, through the engine's own registry map: the manager
void* CallLawManager() noexcept {
    auto manager = reinterpret_cast<void* (__cdecl*)(void*, void*, void*, void*)>(
        g_engine.lawManager);
    if (manager == nullptr) return nullptr;

    void* game = nullptr;
    __try {
        game = manager(nullptr, nullptr, nullptr, nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        game = nullptr;
    }
    return game;
}

void* CallLawFind(void* map, const void* name) noexcept {
    auto find = reinterpret_cast<void* (__cdecl*)(void*, const void*)>(g_engine.lawMapFind);
    if (find == nullptr || map == nullptr || name == nullptr) return nullptr;

    void* law = nullptr;
    __try {
        law = find(map, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        law = nullptr;
    }
    return law;
}

void* ResolveLaw(const char* name) {
    if (g_engine.lawManager == nullptr || g_engine.lawMapFind == nullptr) return nullptr;
    if (name == nullptr || name[0] == '\0') return nullptr;

    void* game = CallLawManager();
    if (game == nullptr) return nullptr;
    std::string key(name);
    return CallLawFind(static_cast<unsigned char*>(game) + kLawRegistryMapOffset, &key);
}

// A building name -> the building definition, through the engine's own registry.
void* CallBuildingRegistry() noexcept {
    auto accessor = reinterpret_cast<void* (__cdecl*)()>(g_engine.buildingRegistry);
    if (accessor == nullptr) return nullptr;

    void* registry = nullptr;
    __try {
        registry = accessor();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        registry = nullptr;
    }
    return registry;
}

void* ResolveBuilding(const char* name) {
    if (g_engine.buildingRegistry == nullptr || g_engine.lawMapFind == nullptr) return nullptr;
    if (name == nullptr || name[0] == '\0') return nullptr;

    void* registry = CallBuildingRegistry();
    if (registry == nullptr) return nullptr;
    std::string key(name);
    return CallLawFind(registry, &key);
}

}  // namespace character_host

namespace {
// The scaled-value rule in the body's own order (0x14055FC20#L54): the income is truncated to
// thousandths first, then multiplied by the operand and divided by 1000.
//   income_thousandths = (int)(multiplier_q15 * 0x1F40000 >> 30)
//   value              = income_thousandths * operand / 1000
int ScaledThousandths(long long multiplierQ15, int thousandths) noexcept {
    const int income = static_cast<int>((multiplierQ15 * 0x1F40000LL) >> 0x1E);
    return static_cast<int>((static_cast<long long>(income) * thousandths) / 1000);
}

// The bare form's bounds: min = max = 0, written by the effect's defaulting parse when the block
// leaves them unset (0x1402A1810#L48-L49); the ctor does not touch +0x88/+0x8C (0x1405434F0#L8-L12
// stops at +0x80). max == 0 is the body's "no upper bound" test (0x14055FC20#L89).
constexpr int kScaledMin = 0;
constexpr int kScaledMax = 0;
}  // namespace

// `scaled_wealth = X` as an effect (0x14055FC20): the amount is X of the character's yearly income.
// The multiplier is record+0x1F4 in Q15 (written as income(+0x1C4) * 12 at 0x1401DC880#L577); the
// value is script thousandths; a magnitude below one gold is lifted to one gold in the arm the
// operand's sign selects (#L88-L93, and 0 is below 1000 too). The writers take the CHARACTER, not
// the record (0x14024BAA0#L12-L13, 0x14024BF80#L11-L13), and the positive arm accumulates the same
// delta at record+0x344 (#L103-L105). The player's `money_in` observer (#L106-L131) is not ported.
unsigned char __cdecl CharacterScaledWealth(void* character, int thousandths) noexcept {
    if (!Alive(character)) return 0;
    const void* record = nullptr;
    SafeRead(character, kCharacterRecordOffset, record);
    if (record == nullptr) {
        Log(2, "scaled_wealth: the character has no record - nothing was written");
        return 0;
    }
    long long multiplier = 0;
    SafeRead(record, 0x1F4, multiplier);
    const int value = ScaledThousandths(multiplier, thousandths);
    __try {
        if (thousandths < 0) {
            // The body's iVar5 starts at MIN and only takes the value inside the gate
            // (0x14055FC20#L79-L84): a failed test keeps MIN, and the remove's amount is -MIN.
            int lift = kScaledMin;
            if (value <= kScaledMin && (kScaledMax == 0 || kScaledMax <= value)) {
                lift = value;
                if (-1000 < lift) lift = -1000;
            }
            if (g_engine.wealthRemove == nullptr) return 0;
            long long positive = (static_cast<long long>(lift < 0 ? -lift : lift) * 0x8000) / 1000;
            reinterpret_cast<void(__cdecl*)(void*, int, long long*, char)>(g_engine.wealthRemove)(
                character, 7, &positive, 1);
        } else {
            // The same shape against the add (0x14055FC20#L95-L99); the body writes and accrues
            // only above zero (`DAT_14176ba90 < pvVar1`, #L96).
            int lift = kScaledMin;
            if (kScaledMin <= value && (kScaledMax == 0 || value <= kScaledMax)) {
                lift = value;
                if (lift < 1000) lift = 1000;
            }
            long long delta = (static_cast<long long>(lift) * 0x8000) / 1000;
            if (delta > 0) {
                if (g_engine.addWealth == nullptr) return 0;
                reinterpret_cast<void(__cdecl*)(void*, long long*)>(g_engine.addWealth)(character,
                                                                                       &delta);
                auto* accrued = static_cast<unsigned char*>(const_cast<void*>(record)) + 0x344;
                long long total = 0;
                std::memcpy(&total, accrued, sizeof(total));
                total += delta;
                std::memcpy(accrued, &total, sizeof(total));
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "scaled_wealth: the treasury write faulted - nothing was written");
        return 0;
    }
    return 1;
}

// `scaled_wealth = X` as a trigger (0x140B13510): true when the treasury holds X of the
// character's yearly income. The body's own order (0x140ACD710#L17-L20): the operand becomes
// Q15 first (truncating), the income's Q15 is multiplied, the product shifts back; the clamp
// pair is the same clause's +0x90/+0x94, which the ctor sets to INT_MIN/INT_MAX
// (0x140AC4190#L15-L16), so a bare key clamps nothing; token 1 ('=' in a trigger) answers
// scaled <= treasury (0x140ACEA80#L21-L22); +0x1e9 bit 1 is the validity gate
// (0x140B13510#L14-L17).
unsigned char __cdecl CharacterScaledWealthIs(void* character, int thousandths) noexcept {
    if (!Alive(character)) return 0;
    const void* record = Record(character);
    if (record == nullptr) return 0;
    long long income = 0;
    long long treasury = 0;
    if (!SafeRead(record, kRecordYearlyIncomeOffset, income) ||
        !SafeRead(record, kRecordWealthOffset, treasury)) {
        return 0;
    }
    const long long minQ15 =
        (static_cast<long long>(INT_MIN) * 0x40000000LL) / 0x1F40000;
    const long long maxQ15 =
        (static_cast<long long>(INT_MAX) * 0x40000000LL) / 0x1F40000;
    long long scaled =
        ((static_cast<long long>(thousandths) * 0x40000000LL) / 0x1F40000) * income >> 15;
    if (scaled < minQ15) scaled = minQ15;
    if (maxQ15 < scaled) scaled = maxQ15;
    return treasury >= scaled ? 1 : 0;
}

// `society_member_of`, `society_rank` and its block form: the society object a character's pool id
// names, then its type. record+0xa94 is a pool id (the membership setter writes the pool object's
// slot word there, 0x140250E70#L15-L19); the pool maps it to the object (0x1401524D0#L10-L18) whose
// +0xc8 is the type the clause compares (0x140B5B2A0#L41-L55, 0x1406DB670#L2330-L2333).
namespace character_host {

struct SocietyPlace {
    void* instance = nullptr;
    void* type = nullptr;
};

// The pool object's own validity virtual (0x140B5B2A0#L50 reads it through the +0x10 object) is not
// reproduced: the body does not show the call's `this`, and a wrong-guess virtual could delete the
// object it is meant to test. The read requires a live pool object with a type instead, which is
// what that gate is there to establish.
bool SocietyPlaceFor(const void* character, SocietyPlace& place) noexcept {
    place = SocietyPlace{};
    void* record = Record(character);
    if (record == nullptr || g_engine.societyById == nullptr) return false;
    std::uint32_t id = 0;
    if (!SafeRead(record, kRecordSocietyIdOffset, id)) return false;
    // The engine's own test is the whole word against -1 (0x140B5B040#L45-L47); the pool masks what
    // it is given (0x1401524D0#L10), so no mask is applied here.
    if (id == kNoSocietyId) return false;
    auto lookup = reinterpret_cast<void*(__cdecl*)(void*)>(g_engine.societyById);
    void* instance = nullptr;
    __try {
        instance = lookup(&id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        instance = nullptr;
    }
    if (instance == nullptr) return false;
    void* type = nullptr;
    if (!SafeRead(instance, kSocietyTypeOffset, type) || type == nullptr) return false;
    place.instance = instance;
    place.type = type;
    return true;
}

// The id -> interned name array 0x141667590 holds 0x1fffe cells (0x141667590..0x141767580).
// 0x141667588 is only the static table's last id (0x140C37A40#L120-L123); a name interned at
// load sits above it, bounded only by the token space 0x1fffd (0x140C37D50#L64-L65).
constexpr std::uint32_t kTokenSpaceMaxId = 0x1fffd;

// The name the type was registered under. The type's token at +0x310 (0x140A10700#L55) indexes the
// token -> name array (0x140C37D50#L30-L33 reads it the same way); +0x318 is the localised display
// text, so it is not the identity a script name comparison may use (0x140A10700#L60-L63).
bool SocietyTypeNamed(const void* type, const char* name, std::size_t nameLength) noexcept {
    if (type == nullptr || name == nullptr || g_engine.tokenNameArray == nullptr) return false;
    std::uint32_t token = 0;
    if (!SafeRead(type, kSocietyTypeTokenOffset, token)) return false;
    if (token > kTokenSpaceMaxId) return false;
    __try {
        const auto* cells = reinterpret_cast<const std::uintptr_t*>(g_engine.tokenNameArray);
        const std::uintptr_t cell = cells[token];
        if (cell == 0) return false;
        const auto* bytes = reinterpret_cast<const unsigned char*>(cell);
        const std::size_t size = *reinterpret_cast<const std::size_t*>(bytes + 0x10);
        const std::size_t capacity = *reinterpret_cast<const std::size_t*>(bytes + 0x18);
        const char* text = capacity < kMsStringInlineCapacity + 1
                               ? reinterpret_cast<const char*>(bytes)
                               : *reinterpret_cast<const char* const*>(bytes);
        if (text == nullptr || size != nameLength || size > 4096) return false;
        return std::memcmp(text, name, size) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The rank the member list carries for this character: element+0x1c, -1 when the list does not
// hold him (0x140A0B7C0#L12-L25 then 0x140A08CD0#L13-L20, the pair 0x140B5B660#L80-L88 calls). The
// pair takes the *pool object* as its first argument - the id's resolved instance, not its +0xc8
// type (0x140B5B660#L72-L81).
int SocietyRankOf(const SocietyPlace& place, void* character) noexcept {
    if (place.instance == nullptr || g_engine.societyMember == nullptr ||
        g_engine.societyMemberAt == nullptr) {
        return -1;
    }
    auto isMember =
        reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(g_engine.societyMember);
    auto memberAt = reinterpret_cast<void*(__cdecl*)(void*, void*)>(g_engine.societyMemberAt);
    __try {
        if (isMember(place.instance, character) == 0) return -1;
        void* element = memberAt(place.instance, character);
        if (element == nullptr) return -1;
        int rank = 0;
        if (!SafeRead(element, kSocietyMemberRankOffset, rank)) return -1;
        return rank;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
}  // namespace character_host

unsigned char __cdecl CharacterSocietyMemberOf(void* character, const char* society) noexcept {
    if (!Alive(character) || society == nullptr || society[0] == '\0') return 0;
    character_host::SocietyPlace place;
    if (!character_host::SocietyPlaceFor(character, place)) return 0;
    return character_host::SocietyTypeNamed(place.type, society, std::strlen(society)) ? 1 : 0;
}

int __cdecl CharacterSocietyRank(void* character) noexcept {
    if (!Alive(character)) return -1;
    character_host::SocietyPlace place;
    if (!character_host::SocietyPlaceFor(character, place)) return -1;
    return character_host::SocietyRankOf(place, character);
}

unsigned char __cdecl CharacterSocietyRankIs(void* character, const char* society,
                                             int rank) noexcept {
    if (!Alive(character) || society == nullptr || society[0] == '\0') return 0;
    character_host::SocietyPlace place;
    if (!character_host::SocietyPlaceFor(character, place)) return 0;
    if (!character_host::SocietyTypeNamed(place.type, society, std::strlen(society))) return 0;
    return character_host::SocietyRankOf(place, character) == rank ? 1 : 0;
}

// `imprison = yes` in character scope: the engine's prison action that the one-operand arm calls
// (0x140593610#L53). The operand that names a jailer is not ported.
unsigned char __cdecl CharacterImprison(void* character) noexcept {
    if (!Alive(character)) return 0;
    if (g_engine.characterImprison == nullptr) {
        Log(2, "imprison: the prison action did not resolve in this load - nothing happened");
        return 0;
    }
    __try {
        reinterpret_cast<void(__cdecl*)(void*, char, char)>(g_engine.characterImprison)(
            character, 0, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "imprison: the prison action faulted - nothing happened");
        return 0;
    }
    return 1;
}

int __cdecl CharacterGetLearning(void* character) noexcept {
    if (!Alive(character)) return 0;
    __try {
        return AttributeTotal(character, kCharacterLearningOffset, kRecordLearningModifierOffset,
                              kRecordLearningPenaltyOffset, kLearningModifierIndex,
                              kLearningPenaltyIndex);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int __cdecl CharacterGetMartial(void* character) noexcept {
    if (!Alive(character)) return 0;
    __try {
        return AttributeTotal(character, kCharacterMartialOffset, kRecordMartialModifierOffset,
                              kRecordMartialPenaltyOffset, kMartialModifierIndex,
                              kMartialPenaltyIndex);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int __cdecl CharacterGetDiplomacy(void* character) noexcept {
    if (!Alive(character)) return 0;
    __try {
        return AttributeTotal(character, kCharacterDiplomacyOffset,
                              kRecordDiplomacyModifierOffset, kRecordDiplomacyPenaltyOffset,
                              kDiplomacyModifierIndex, kDiplomacyPenaltyIndex);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int __cdecl CharacterGetStewardship(void* character) noexcept {
    if (!Alive(character)) return 0;
    __try {
        return AttributeTotal(character, kCharacterStewardshipOffset,
                              kRecordStewardshipModifierOffset, kRecordStewardshipPenaltyOffset,
                              kStewardshipModifierIndex, kStewardshipPenaltyIndex);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int __cdecl CharacterGetIntrigue(void* character) noexcept {
    if (!Alive(character)) return 0;
    __try {
        return AttributeTotal(character, kCharacterIntrigueOffset,
                              kRecordIntrigueModifierOffset, kRecordIntriguePenaltyOffset,
                              kIntrigueModifierIndex, kIntriguePenaltyIndex);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int __cdecl CharacterGetTier(void* character) noexcept {
    if (!Alive(character)) return 0;
    void* title = nullptr;
    __try {
        title = FirstElement(RealmObject(character), kRealmTitleBeginOffset,
                             kRealmTitleEndOffset);
        if (title == nullptr) {
            title = FirstElement(character, kCharacterTitleBeginOffset,
                                 kCharacterTitleEndOffset);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return TitleTierOnCtitle(title);
}

// has_law: the law the name resolves to, the realm's top title - the court head's realm,
unsigned char __cdecl CharacterHasLaw(void* character, const char* name) noexcept {
    if (!Alive(character)) return 0;

    void* law = ResolveLaw(name);
    if (law == nullptr || AskObject(law, kLawIsValidSlot) == 0) {
        if (!g_unknownLawSaid) {
            g_unknownLawSaid = true;
            char text[320];
            std::snprintf(text, sizeof(text),
                          "has_law: '%s' is not a law in this build's registry - answering "
                          "false (said once)",
                          name != nullptr ? name : "");
            Log(1, text);
        }
        return 0;
    }

    void* title = nullptr;
    const void* first = nullptr;
    const void* last = nullptr;
    __try {
        title = FirstElement(CourtRealmObject(character), kRealmTitleBeginOffset,
                             kRealmTitleEndOffset);
        if (title == nullptr) return 0;
        if (!SafeRead(title, kTitleLawBeginOffset, first)) return 0;
        if (!SafeRead(title, kTitleLawEndOffset, last)) return 0;
        if (first == nullptr || last == nullptr || last < first) return 0;
        for (const unsigned char* entry = static_cast<const unsigned char*>(first);
             entry < static_cast<const unsigned char*>(last); entry += sizeof(void*)) {
            void* held = nullptr;
            std::memcpy(&held, entry, sizeof(void*));
            if (held == law) return 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return 0;
}


namespace character_host {

void* CallReligionRegistry() noexcept {
    auto getter = reinterpret_cast<void* (__cdecl*)(void*, void*, void*, void*)>(
        g_engine.religionRegistry);
    if (getter == nullptr) return nullptr;

    void* registry = nullptr;
    __try {
        registry = getter(nullptr, nullptr, nullptr, nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        registry = nullptr;
    }
    return registry;
}

bool ReligionVector(const void* registry, std::size_t beginOffset, std::size_t endOffset,
                    const void*& begin, const void*& end) noexcept {
    begin = nullptr;
    end = nullptr;
    if (!SafeRead(registry, beginOffset, begin)) return false;
    if (!SafeRead(registry, endOffset, end)) return false;
    return begin != nullptr && end != nullptr && end >= begin;
}

void* ReligionVectorAt(const void* begin, const void* end, std::size_t index) noexcept {
    if (begin == nullptr || end == nullptr) return nullptr;
    const std::size_t count =
        static_cast<std::size_t>(static_cast<const unsigned char*>(end) -
                                 static_cast<const unsigned char*>(begin)) /
        sizeof(void*);
    if (index >= count) return nullptr;
    void* object = nullptr;
    if (!SafeRead(begin, index * sizeof(void*), object)) return nullptr;
    return object;
}

// The object's own name, an MSVC std::string at nameOffset: the buffer at +0 is the
int ReadReligionName(const void* object, std::size_t nameOffset, char* buffer,
                     int capacity) noexcept {
    if (object == nullptr || buffer == nullptr || capacity <= 0) return -1;

    const char* bytes = nullptr;
    std::size_t size = 0;
    std::size_t limit = 0;
    __try {
        limit = Read<std::size_t>(object, nameOffset + 0x18);
        size = Read<std::size_t>(object, nameOffset + 0x10);
        if (limit >= 0x10) {
            bytes = Read<const char*>(object, nameOffset);
        } else {
            bytes = static_cast<const char*>(object) + nameOffset;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    if (bytes == nullptr) return -1;
    if (size > limit) size = limit;
    const std::size_t room = static_cast<std::size_t>(capacity - 1);
    if (size > room) size = room;

    __try {
        if (size != 0) std::memcpy(buffer, bytes, size);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    buffer[size] = '\0';
    return static_cast<int>(size);
}

bool ReligionNameIs(const void* object, std::size_t nameOffset, const char* name) noexcept {
    if (object == nullptr || name == nullptr || name[0] == '\0') return false;
    const std::size_t wanted = std::strlen(name);
    if (wanted == 0) return false;

    const char* bytes = nullptr;
    std::size_t size = 0;
    std::size_t limit = 0;
    __try {
        limit = Read<std::size_t>(object, nameOffset + 0x18);
        size = Read<std::size_t>(object, nameOffset + 0x10);
        if (limit >= 0x10) {
            bytes = Read<const char*>(object, nameOffset);
        } else {
            bytes = static_cast<const char*>(object) + nameOffset;
        }
        if (bytes == nullptr || size != wanted || size > limit) return false;
        return std::memcmp(bytes, name, size) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void* CallReligionFind(void* registry, const void* name) noexcept {
    auto find = reinterpret_cast<void* (__cdecl*)(void*, const void*)>(g_engine.religionFind);
    if (find == nullptr || registry == nullptr || name == nullptr) return nullptr;

    void* religion = nullptr;
    __try {
        religion = find(registry, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        religion = nullptr;
    }
    return religion;
}

void* ResolveReligion(void* registry, const char* name) {
    if (registry == nullptr || name == nullptr || name[0] == '\0') return nullptr;
    std::string key(name);
    void* religion = CallReligionFind(registry, &key);
    if (religion == nullptr || !ReligionNameIs(religion, kReligionNameOffset, name)) return nullptr;
    return religion;
}

void* CallReligionGroupFind(void* map, const void* name) noexcept {
    auto find = reinterpret_cast<void* (__cdecl*)(void*, const void*)>(g_engine.religionGroupFind);
    if (find == nullptr || map == nullptr || name == nullptr) return nullptr;

    void* group = nullptr;
    __try {
        group = find(map, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        group = nullptr;
    }
    return group;
}

void* ResolveReligionGroup(void* registry, const char* name) {
    if (registry == nullptr || name == nullptr || name[0] == '\0') return nullptr;
    std::string key(name);
    void* group = CallReligionGroupFind(registry, &key);
    if (group == nullptr || !ReligionNameIs(group, kReligionGroupNameOffset, name)) return nullptr;
    return group;
}

// The ordinal the registry itself indexes this object by: read +0x100 and answer it only
int ReligionOrdinal(void* registry, void* religion) noexcept {
    if (registry == nullptr || religion == nullptr) return -1;
    int ordinal = -1;
    if (!SafeRead(religion, kReligionOrdinalOffset, ordinal) || ordinal < 0) return -1;

    const void* begin = nullptr;
    const void* end = nullptr;
    if (!ReligionVector(registry, kReligionRegistryBeginOffset, kReligionRegistryEndOffset, begin,
                        end)) {
        return -1;
    }
    return ReligionVectorAt(begin, end, static_cast<std::size_t>(ordinal)) == religion ? ordinal
                                                                                     : -1;
}

}  // namespace character_host

int __cdecl CharacterReligionOf(void* character, int kind, int* outId, void** outObject,
                                void** outGroup) noexcept {
    if (outId != nullptr) *outId = -1;
    if (outObject != nullptr) *outObject = nullptr;
    if (outGroup != nullptr) *outGroup = nullptr;
    if (!Alive(character)) return 0;
    if (kind < kReligionPublic || kind > kReligionTrue) return 0;

    void* religion = nullptr;
    if (kind == kReligionPublic) {
        if (!SafeRead(character, kCharacterReligionOffset, religion)) return 0;
    } else {
        void* record = Record(character);
        if (record != nullptr) {
            if (!SafeRead(record, kRecordTrueReligionOffset, religion)) return 0;
        }
        if (religion == nullptr || AskObject(religion, kReligionIsValidSlot) == 0) {
            if (kind == kReligionSecret) return 0;
            religion = nullptr;
            if (!SafeRead(character, kCharacterReligionOffset, religion)) return 0;
        }
    }
    if (religion == nullptr || AskObject(religion, kReligionIsValidSlot) == 0) return 0;

    void* group = nullptr;
    if (!SafeRead(religion, kReligionGroupOffset, group)) group = nullptr;

    if (outObject != nullptr) *outObject = religion;
    if (outGroup != nullptr) *outGroup = group;
    if (outId != nullptr) {
        void* registry = CallReligionRegistry();
        *outId = ReligionOrdinal(registry, religion);
    }
    return 1;
}

namespace character_host {
void* CallCultureRegistry() noexcept;
void* ResolveCultureGroup(void* registry, const char* name);
}  // namespace character_host

int __cdecl CharacterReligionName(void* object, int nameKind, char* buffer,
                                  int capacity) noexcept {
    if (object == nullptr || buffer == nullptr || capacity <= 0) return -1;
    const std::size_t nameOffset =
        nameKind == kReligionNameGroup          ? kReligionGroupNameOffset
        : nameKind == kReligionNameCultureGroup ? kCultureGroupNameOffset
                                                : kReligionNameOffset;
    return ReadReligionName(object, nameOffset, buffer, capacity);
}

int __cdecl CharacterReligionNamed(const char* name, int nameKind, void** outObject) noexcept {
    if (outObject != nullptr) *outObject = nullptr;
    if (name == nullptr || name[0] == '\0' || outObject == nullptr) return 0;

    void* object = nullptr;
    if (nameKind == kReligionNameCultureGroup) {
        object = ResolveCultureGroup(CallCultureRegistry(), name);
    } else {
        void* registry = CallReligionRegistry();
        object = nameKind == kReligionNameGroup ? ResolveReligionGroup(registry, name)
                                                : ResolveReligion(registry, name);
    }
    if (object == nullptr) return 0;
    *outObject = object;
    return 1;
}

// A religion object's registry ordinal, without a character: the same read
int __cdecl CharacterReligionId(void* object) noexcept {
    if (object == nullptr) return -1;
    return ReligionOrdinal(CallReligionRegistry(), object);
}


// `has_heresies`: a religion in the registry whose parent (+0x110) is this character's religion and
// whose +0x120 is not that religion (0x140AD72C0#L54-L76). The body's province fallback belongs to a
// province scope, so a character with no live religion answers false instead of the province's faith.
unsigned char __cdecl CharacterHasHeresies(void* character) noexcept {
    if (!Alive(character)) return 0;

    void* religion = nullptr;
    if (!SafeRead(character, kCharacterReligionOffset, religion)) return 0;
    if (religion == nullptr || AskObject(religion, kReligionIsValidSlot) == 0) return 0;

    const void* begin = nullptr;
    const void* end = nullptr;
    if (!character_host::ReligionVector(character_host::CallReligionRegistry(),
                                        kReligionRegistryBeginOffset,
                                        kReligionRegistryEndOffset, begin, end)) {
        return 0;
    }
    const std::size_t count =
        static_cast<std::size_t>(static_cast<const unsigned char*>(end) -
                                 static_cast<const unsigned char*>(begin)) /
        sizeof(void*);

    __try {
        for (std::size_t index = 0; index < count; ++index) {
            void* candidate = nullptr;
            if (!SafeRead(begin, index * sizeof(void*), candidate) || candidate == nullptr) {
                continue;
            }
            void* parent = nullptr;
            void* second = nullptr;
            if (!SafeRead(candidate, kReligionParentOffset, parent)) continue;
            if (!SafeRead(candidate, kReligionSecondLinkOffset, second)) continue;
            if (parent == religion && second != religion) return 1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return 0;
}


namespace character_host {

// A script word's token id through the interner (0x140C37D50): an unknown word gets a fresh id, so a
// negative answer here is a fault, not an "absent" word.
int CallTokenId(const std::string& key) noexcept {
    auto lookup = reinterpret_cast<unsigned int(__cdecl*)(const std::string*)>(g_engine.tokenId);
    unsigned int answer = 0xffffffffu;
    __try {
        answer = lookup(&key);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = 0xffffffffu;
    }
    return static_cast<int>(answer);
}

int TokenId(const char* text) noexcept {
    std::string key(text);
    return CallTokenId(key);
}

struct DlcAlias {
    const char* spelling;
    const char* canonical;
};

// The three spellings the clause's parse accepts besides the list's own name, each mapped to the
// name the list holds (0x140B3C6D0#L156-L268: "Reapers" 0x4000, "Mystics"/"Monks and Mystics" 0x10000).
constexpr DlcAlias kDlcAliases[] = {
    {"Reapers", "The Reaper's Due"},
    {"Mystics", "Monks And Mystics"},
    {"Monks and Mystics", "Monks And Mystics"},
};

unsigned char CallDlcPresent(const std::string& key) noexcept {
    auto present =
        reinterpret_cast<unsigned char(__cdecl*)(const std::string*)>(g_engine.dlcPresent);
    unsigned char answer = 0;
    __try {
        answer = present(&key);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = 0;
    }
    return answer;
}

}  // namespace character_host

// `has_dlc = "Name"`: the game's DLC list, not the scope. The clause body reads its own word (+0x60)
// and answers the matching per-DLC byte (0x140B3CB70, slot 6 of vtable 0x1410D0B40), and the list
// answers a name with the loaded mask (0x1408E4A20#L10-L16), so the character form is the same test
// as any other scope's. An unknown name answers false: the parse stores the clause word only on a
// match and the switch has no arm for any other word. The contract is the list, not the parse table.
unsigned char __cdecl CharacterHasDlc(void* character, const char* name) noexcept {
    (void)character;
    if (g_engine.dlcPresent == nullptr || name == nullptr || name[0] == '\0') return 0;

    const char* canonical = name;
    for (const character_host::DlcAlias& alias : character_host::kDlcAliases) {
        if (std::strcmp(name, alias.spelling) == 0) {
            canonical = alias.canonical;
            break;
        }
    }

    std::string key(canonical);
    return character_host::CallDlcPresent(key) != 0 ? 1 : 0;
}

// `has_game_rule = { name = X value = Y }`: both words become token ids and the rule's selected
// option id must equal the value's (0x140B58FD0#L10-L14 over the manager at world+0x530).
unsigned char __cdecl CharacterHasGameRule(void* character, const char* name,
                                           const char* value) noexcept {
    (void)character;
    if (g_engine.tokenId == nullptr || g_engine.gameRuleSelected == nullptr) return 0;
    if (name == nullptr || name[0] == '\0' || value == nullptr || value[0] == '\0') return 0;

    const void* world = nullptr;
    if (!CharacterWorld(world) || world == nullptr) return 0;

    const int rule = character_host::TokenId(name);
    if (rule < 0) return 0;
    const int option = character_host::TokenId(value);
    if (option < 0) return 0;

    void* manager = static_cast<unsigned char*>(const_cast<void*>(world)) + kWorldGameRulesOffset;
    auto selected = reinterpret_cast<int(__cdecl*)(void*, int)>(g_engine.gameRuleSelected);
    int chosen = -1;
    __try {
        chosen = selected(manager, rule);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        chosen = -1;
    }
    return chosen != -1 && chosen == option ? 1 : 0;
}


// `is_friend` / `is_rival`: the pair test itself, with the validity gate every body makes.
unsigned char __cdecl CharacterIsFriend(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other) || character == other) return 0;
    if (g_engine.pairFriend == nullptr) return 0;
    auto test = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(g_engine.pairFriend);
    unsigned char answer = 0;
    __try {
        answer = test(character, other);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = 0;
    }
    return answer != 0 ? 1 : 0;
}

unsigned char __cdecl CharacterIsRival(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other) || character == other) return 0;
    if (g_engine.pairRival == nullptr) return 0;
    auto test = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(g_engine.pairRival);
    unsigned char answer = 0;
    __try {
        answer = test(character, other);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = 0;
    }
    return answer != 0 ? 1 : 0;
}

namespace character_host {
namespace {

// A shared parent only counts when the engine's own parent object is live: for a character with no
// father that slot holds the empty character, whose validity bit is clear (0x140B16450#L15-L18).
bool SharedLiveParent(const void* mine, const void* theirs, std::size_t offset) noexcept {
    const void* left = nullptr;
    const void* right = nullptr;
    if (!SafeRead(mine, offset, left) || !SafeRead(theirs, offset, right)) return false;
    if (left == nullptr || left != right) return false;
    return Alive(left);
}

// The first title of the character's realm vector (record+0xb0 -> +8 -> +0x38..+0x40), which is the
// rank the liege walk compares; 0 for a character with no realm, as the body's empty title answers.
// The expression is the one 0x140B19F10#L77-L91 and 0x140421BD0#L35-L50 use.
bool FirstRealmTitleKind(const void* character, unsigned int& kind) noexcept {
    kind = 0;
    const void* record = nullptr;
    if (!SafeRead(character, kCharacterRecordOffset, record) || record == nullptr) return true;
    const void* wrapper = nullptr;
    if (!SafeRead(record, kRecordRealmWrapperOffset, wrapper) || wrapper == nullptr) return true;
    const void* realm = nullptr;
    if (!SafeRead(wrapper, kRealmWrapperObjectOffset, realm) || realm == nullptr) return true;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(realm, kRealmTitleBeginOffset, begin)) return false;
    if (!SafeRead(realm, kRealmTitleEndOffset, end)) return false;
    if (begin == nullptr || end == nullptr || begin == end) return true;
    const void* title = nullptr;
    if (!SafeRead(begin, 0, title) || title == nullptr) return true;
    int value = 0;
    if (!SafeRead(title, kTitleKindOffset, value)) return false;
    kind = value > 0 ? static_cast<unsigned int>(value) : 0;
    return true;
}

}  // namespace
}  // namespace character_host

// `sibling = <scope>`: a shared father (+0xd0) or a shared mother (+0xd8), each live.
unsigned char __cdecl CharacterIsSibling(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other)) return 0;
    if (character_host::SharedLiveParent(character, other, kCharacterFatherOffset)) return 1;
    if (character_host::SharedLiveParent(character, other, kCharacterMotherOffset)) return 1;
    return 0;
}

// `is_liege_or_above = <scope>`: this character's liege chain (+0x1a8) reaches the argument. The
// walk stops where the body stops - the chain closing on itself, or a liege that is not a higher
// rank - and is bounded at 64 links, which the body leaves to the chain's own closure.
unsigned char __cdecl CharacterIsLiegeOrAbove(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other) || character == other) return 0;
    const void* liege = nullptr;
    if (!SafeRead(character, kCharacterCourtLinkOffset, liege) || liege == nullptr) return 0;
    unsigned int previousKind = 0;
    for (int step = 0; step < 64; ++step) {
        if (liege == other) return 1;
        const void* next = nullptr;
        if (!SafeRead(liege, kCharacterCourtLinkOffset, next) || next == nullptr) return 0;
        if (next == liege) return 0;
        unsigned int kind = 0;
        if (!character_host::FirstRealmTitleKind(next, kind)) return 0;
        if (!(previousKind < kind)) return 0;
        previousKind = kind;
        liege = next;
    }
    return 0;
}

namespace {

// The engine's at_location resolver (0x1402026F0), the body the trigger 0x140B27DB0 calls for
// both sides: an unlanded courtier resolves through its court head (+0x130) to the host's province.
void* ResolveLocationProvince(void* character) noexcept {
    if (!Alive(character) || g_engine.characterLocation == nullptr) return nullptr;
    auto location = reinterpret_cast<void*(__cdecl*)(void*, void*)>(g_engine.characterLocation);
    void* provinceObject = nullptr;
    __try {
        provinceObject = location(character, nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        provinceObject = nullptr;
    }
    return provinceObject;
}

}  // namespace

// `at_location = <province>`: the province object the character is in, against the argument's id.
unsigned char __cdecl CharacterIsAtLocation(void* character, int province) noexcept {
    if (province < 0 || province > 0xffff) return 0;
    void* provinceObject = ResolveLocationProvince(character);
    if (provinceObject == nullptr) return 0;
    unsigned short id = 0;
    if (!SafeRead(provinceObject, kProvinceIdOffset, id)) return 0;
    return id == static_cast<unsigned short>(province) ? 1 : 0;
}

// `is_alive = yes`: the record's death bit clear and the world date inside [birth, death). The date
// comes from the engine's own accessor, so a debug clock is read the way the body reads it.
unsigned char __cdecl CharacterIsAlive(void* character) noexcept {
    if (!Alive(character)) return 0;
    const void* record = Record(character);
    if (record != nullptr) {
        unsigned char flags = 0;
        if (!SafeRead(record, kRecordSecondFlagsOffset, flags)) return 0;
        if ((flags & kRecordSecondFlagBit) != 0) return 0;
    }
    std::int32_t birth = 0;
    std::int32_t death = 0;
    if (!SafeRead(character, kCharacterBirthDateOffset, birth)) return 0;
    if (!SafeRead(character, kCharacterDeathDateOffset, death)) return 0;
    if (g_engine.isAliveDateCell != nullptr) {
        std::int32_t reference = 0;
        if (SafeRead(g_engine.isAliveDateCell, 0, reference) && !(reference < death)) return 1;
    }
    if (g_engine.currentDate == nullptr) return 0;
    auto clock = reinterpret_cast<std::int32_t*(__cdecl*)(void*)>(g_engine.currentDate);
    const void* world = nullptr;
    if (!CharacterWorld(world) || world == nullptr) return 0;
    std::int32_t* word = nullptr;
    __try {
        word = clock(const_cast<void*>(world));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        word = nullptr;
    }
    if (word == nullptr) return 0;
    std::int32_t now = 0;
    if (!SafeRead(word, 0, now)) return 0;
    return now >= birth && now < death ? 1 : 0;
}

// `is_powerful_vassal = yes`: the engine's whole test, one call.
unsigned char __cdecl CharacterIsPowerfulVassal(void* character) noexcept {
    if (!Alive(character) || g_engine.powerfulVassal == nullptr) return 0;
    auto test = reinterpret_cast<unsigned char(__cdecl*)(void*)>(g_engine.powerfulVassal);
    unsigned char answer = 0;
    __try {
        answer = test(character);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = 0;
    }
    return answer != 0 ? 1 : 0;
}

// `at_location = <character>`: the same id read, for a caller that holds the other handle.
int __cdecl CharacterLocationProvince(void* character) noexcept {
    void* provinceObject = ResolveLocationProvince(character);
    if (provinceObject == nullptr) return -1;
    unsigned short id = 0;
    if (!SafeRead(provinceObject, kProvinceIdOffset, id)) return -1;
    return static_cast<int>(id);
}

// `is_lover = <scope>`: the argument's own lover set holds this character, which is the direction
// the body walks (0x140B1F880#L31-L45). add_lover pushes both sides, so the pair is symmetric.
unsigned char __cdecl CharacterIsLover(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other)) return 0;
    const void* record = Record(other);
    if (record == nullptr) return 0;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(record, kRecordLoverBeginOffset, begin)) return 0;
    if (!SafeRead(record, kRecordLoverEndOffset, end)) return 0;
    if (begin == nullptr || end == nullptr || begin == end) return 0;
    const auto bytes = reinterpret_cast<std::uintptr_t>(end) - reinterpret_cast<std::uintptr_t>(begin);
    if (bytes % sizeof(void*) != 0) return 0;
    const std::size_t count = bytes / sizeof(void*);
    if (count == 0 || count > 0x10000) return 0;
    for (std::size_t index = 0; index < count; ++index) {
        void* entry = nullptr;
        if (!SafeRead(begin, index * sizeof(void*), entry)) return 0;
        if (entry == character) return 1;
    }
    return 0;
}

// `is_female = yes`: the +0x1e9 sex bit, gated on the validity bit (0x140B1B230#L9-L12).
unsigned char __cdecl CharacterIsFemale(void* character) noexcept {
    if (!Alive(character)) return 0;
    unsigned char flags = 0;
    if (!SafeRead(character, kCharacterValidityFlagsOffset, flags)) return 0;
    return (flags & kCharacterSexBit) != 0 ? 1 : 0;
}

// `is_patrician = yes`: the family-palace title exists. The body asks the family_palace nav body
// and then the title's own IsValid - the same pair CharacterIsLanded makes over the primary title.
unsigned char __cdecl CharacterIsPatrician(void* character) noexcept {
    if (!Alive(character) || g_engine.familyPalace == nullptr) return 0;
    auto familyPalace = reinterpret_cast<void*(__cdecl*)(void*)>(g_engine.familyPalace);
    void* title = nullptr;
    __try {
        title = familyPalace(character);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return AskObject(title, kTitleIsValidSlot) != 0 ? 1 : 0;
}

// `is_heretic = yes`: the public faith's parent passes its own IsValid (0x140AD7010#L62-L63).
unsigned char __cdecl CharacterIsHeretic(void* character) noexcept {
    if (!Alive(character)) return 0;
    void* religion = nullptr;
    if (!SafeRead(character, kCharacterReligionOffset, religion) || religion == nullptr) return 0;
    void* parent = nullptr;
    if (!SafeRead(religion, kReligionParentOffset, parent) || parent == nullptr) return 0;
    return AskObject(parent, kReligionIsValidSlot) != 0 ? 1 : 0;
}

namespace {

// The relation-kind codes `is_close_relative`'s switch accepts (0x140AD9DF0#L49-L98). The interior
// 0x2d is a hole, not a range member: the switch has no case for it even though
// 0x1402099B0#L268-L272 returns it for a female scope.
bool IsCloseRelativeKind(unsigned int kind) noexcept {
    return kind <= 0x19 || kind == 0x1f || kind == 0x20 ||
           (kind >= 0x28 && kind <= 0x2c) || (kind >= 0x2e && kind <= 0x34) ||
           kind == 0x36 || kind == 0x37;
}

}  // namespace

// `is_close_relative = <scope>`: the engine's relation-kind code for the pair, then the body's set.
unsigned char __cdecl CharacterIsCloseRelative(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other) || g_engine.relationKind == nullptr) return 0;
    auto kindOf = reinterpret_cast<unsigned int(__cdecl*)(void*, void*)>(g_engine.relationKind);
    unsigned int kind = 0;
    __try {
        kind = kindOf(character, other);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return IsCloseRelativeKind(kind) ? 1 : 0;
}

// `is_mother = <scope>`: the argument's mother link is this character (0x140B16B00#L10-L16).
unsigned char __cdecl CharacterIsMotherOf(void* character, void* other) noexcept {
    if (!Alive(character) || !Alive(other)) return 0;
    void* mother = nullptr;
    if (!SafeRead(other, kCharacterMotherOffset, mother)) return 0;
    return mother == character ? 1 : 0;
}

namespace {

// The database cell is a pointer slot: the title database exists only after the load.
void* TitleDatabase() noexcept {
    if (g_engine.titleDatabaseCell == nullptr) return nullptr;
    void* database = nullptr;
    if (!SafeRead(g_engine.titleDatabaseCell, 0, database)) return nullptr;
    return database;
}

void* CallTitleFind(void* find, void* hash, void* name) noexcept {
    if (find == nullptr || hash == nullptr || name == nullptr) return nullptr;
    auto call = reinterpret_cast<void* (__cdecl*)(void*, void*)>(find);
    void* definition = nullptr;
    __try {
        definition = call(hash, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        definition = nullptr;
    }
    return definition;
}

void* CallPlotManager(void* manager) noexcept {
    if (manager == nullptr) return nullptr;
    auto call = reinterpret_cast<void* (__cdecl*)()>(manager);
    void* game = nullptr;
    __try {
        game = call();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        game = nullptr;
    }
    return game;
}

void* CallPlotFind(void* find, void* map, void* name) noexcept {
    if (find == nullptr || map == nullptr || name == nullptr) return nullptr;
    auto call = reinterpret_cast<void* (__cdecl*)(void*, void*)>(find);
    void* definition = nullptr;
    __try {
        definition = call(map, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        definition = nullptr;
    }
    return definition;
}

}  // namespace

// A name through the title DB's own finder over one of its hashes (0x140A87680, id 18147).
void* CharacterTitleDefinition(const char* name, int hashKind) noexcept {
    if (name == nullptr || name[0] == '\0') return nullptr;
    if (g_engine.minorTitleFind == nullptr) return nullptr;
    void* database = TitleDatabase();
    if (database == nullptr) return nullptr;
    const std::size_t hashOffset = hashKind == 1 ? kJobTitleHashOffset : kMinorTitleHashOffset;
    std::string key(name);
    return CallTitleFind(g_engine.minorTitleFind,
                         static_cast<unsigned char*>(database) + hashOffset, &key);
}

// `has_minor_title = <name>`: name -> ordinal -> the character record's byte at +0xd0[ordinal].
// A finder miss answers 0 here. The body instead substitutes the empty definition and reads its ordinal,
// 0 (0x140AE4D80#L62-L66) - a slot no title occupies, because the shipped load numbers them from 1
// (0x140A835C0). Same answer, chosen here rather than read.
unsigned char __cdecl CharacterHasMinorTitle(void* character, const char* name) noexcept {
    if (!Alive(character)) return 0;
    void* definition = CharacterTitleDefinition(name, 0);
    if (definition == nullptr) return 0;
    unsigned short ordinal = 0;
    if (!SafeRead(definition, kTitleOrdinalOffset, ordinal)) return 0;
    void* record = Record(character);
    if (record == nullptr) return 0;
    unsigned char* array = nullptr;
    if (!SafeRead(record, kCharacterMinorTitleArrayOffset, array) || array == nullptr) return 0;
    unsigned char present = 0;
    if (!SafeRead(array, ordinal, present)) return 0;
    return present != 0 ? 1 : 0;
}

// `has_job_title = <name>`: the held job title at record+0xf0 must be the registry object the
// name's definition carries at its ordinal (0x140AE3100#L73-L98). The body's liveness gate runs
// first: the record's dead bit, then the date window the reference-date cell opens.
unsigned char __cdecl CharacterHasJobTitle(void* character, const char* name) noexcept {
    if (!Alive(character)) return 0;
    void* record = Record(character);
    if (record != nullptr) {
        unsigned char flags = 0;
        if (SafeRead(record, kRecordSecondFlagsOffset, flags) &&
            (flags & kRecordSecondFlagBit) != 0)
            return 0;
    }
    std::int32_t birth = 0;
    std::int32_t death = 0;
    if (!SafeRead(character, kCharacterBirthDateOffset, birth)) return 0;
    if (!SafeRead(character, kCharacterDeathDateOffset, death)) return 0;
    if (g_engine.isAliveDateCell != nullptr) {
        std::int32_t reference = 0;
        if (SafeRead(g_engine.isAliveDateCell, 0, reference) && reference < death) {
            if (g_engine.currentDate == nullptr) return 0;
            auto clock = reinterpret_cast<std::int32_t*(__cdecl*)(void*)>(g_engine.currentDate);
            const void* world = nullptr;
            if (!CharacterWorld(world) || world == nullptr) return 0;
            std::int32_t* word = nullptr;
            __try {
                word = clock(const_cast<void*>(world));
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                word = nullptr;
            }
            std::int32_t now = 0;
            if (word == nullptr || !SafeRead(word, 0, now)) return 0;
            if (now < birth || death <= now) return 0;
        }
    }
    if (record == nullptr) return 0;
    void* held = nullptr;
    if (!SafeRead(record, kCharacterJobTitleOffset, held) || held == nullptr) return 0;
    if (AskObject(held, kTitleIsValidSlot) == 0) return 0;
    void* definition = CharacterTitleDefinition(name, 1);
    if (definition == nullptr) return 0;
    unsigned short ordinal = 0;
    if (!SafeRead(definition, kTitleOrdinalOffset, ordinal)) return 0;
    void* database = TitleDatabase();
    if (database == nullptr) return 0;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(database, kJobTitleVectorOffset, begin)) return 0;
    if (!SafeRead(database, kJobTitleVectorOffset + sizeof(void*), end)) return 0;
    const int count = VectorCount(begin, end);
    if (ordinal >= count) return 0;
    void* registered = nullptr;
    if (!SafeRead(begin, static_cast<std::size_t>(ordinal) * sizeof(void*), registered)) return 0;
    return registered == held ? 1 : 0;
}

// `has_plot = <name>`: the character's plot definition (record+0x128 -> +0x10) against the
// definition the plot manager's map answers for the name (0x140ADAEA0#L73-L80).
unsigned char __cdecl CharacterHasPlot(void* character, const char* name) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return 0;
    void* record = Record(character);
    if (record == nullptr) return 0;
    void* plot = nullptr;
    if (!SafeRead(record, kRecordPlotOffset, plot) || plot == nullptr) return 0;
    void* mine = nullptr;
    if (!SafeRead(plot, kPlotDefinitionOffset, mine) || mine == nullptr) return 0;
    if (g_engine.plotManager == nullptr || g_engine.lawMapFind == nullptr) return 0;
    void* game = CallPlotManager(g_engine.plotManager);
    if (game == nullptr) return 0;
    std::string key(name);
    void* definition = CallPlotFind(g_engine.lawMapFind,
                                    static_cast<unsigned char*>(game) + kPlotManagerMapOffset,
                                    &key);
    return definition != nullptr && definition == mine ? 1 : 0;
}

// `num_of_count_titles = N`: the realm title vector's tier-2 entries, the vector the Titles
// container walks. The comparison to N is the caller's (0x140B36E80#L112-L127).
int __cdecl CharacterNumOfCountTitles(void* character) noexcept {
    if (!Alive(character)) return 0;
    const void* realm = RealmObject(character);
    if (realm == nullptr) return 0;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(realm, kRealmTitleBeginOffset, begin)) return 0;
    if (!SafeRead(realm, kRealmTitleEndOffset, end)) return 0;
    const int titles = VectorCount(begin, end);
    int count = 0;
    for (int index = 0; index < titles; ++index) {
        void* title = nullptr;
        if (!SafeRead(begin, static_cast<std::size_t>(index) * sizeof(void*), title)) return count;
        std::int32_t kind = 0;
        if (title == nullptr || !SafeRead(title, kTitleKindOffset, kind)) continue;
        if (kind == 2) ++count;
    }
    return count;
}

// `prisoner` (character trigger): the record's +0xd6c bit 0x20. The body at 0x140B265E0 - the gap
// body the trigger arm 0x140AB7957 builds (ctor 0x140AC51D0, vtable 0x1410AFBB0 slot 6) - gates on
// +0x1e9 bit 2 and then answers "record bit == the clause byte"; with no record it answers true
// only for the clause byte 0. The member answers the bit alone, so `prisoner = no` is !IsPrisoner.
unsigned char __cdecl CharacterIsPrisoner(void* character) noexcept {
    if (!Alive(character)) return 0;
    void* record = Record(character);
    if (record == nullptr) return 0;
    unsigned char flags = 0;
    if (!SafeRead(record, kRecordPrisonerOffset, flags)) return 0;
    return (flags & kRecordPrisonerBit) != 0 ? 1 : 0;
}

// `fertility = <delta>` (effect): the body reads base (+0x194), adds the value and hands the sum to
// the engine's setter, which writes the base and recomputes +0x198. The finalise rebuilds +0x198
// from +0x194, so the delta survives it - a store to the effective slot would not
// (0x1405A7820#L80-L83, 0x1401EF760#L13-L22, 0x1401B9300#L1109). The sum wraps like the body's
// int addition; there is no clamp in either.
unsigned char __cdecl CharacterAddFertility(void* character, int milli) noexcept {
    if (!Alive(character)) return 0;
    void* record = Record(character);
    if (record == nullptr) return 0;
    if (g_engine.fertilitySet == nullptr) {
        Log(2, "fertility: the engine's setter did not resolve in this load - nothing written");
        return 0;
    }
    std::int32_t base = 0;
    if (!SafeRead(record, kRecordBaseFertilityOffset, base)) return 0;
    std::int32_t total = static_cast<std::int32_t>(static_cast<std::uint32_t>(base) +
                                                   static_cast<std::uint32_t>(milli));
    auto set = reinterpret_cast<void(__cdecl*)(void*, std::int32_t*)>(g_engine.fertilitySet);
    __try {
        set(character, &total);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return 1;
}

// One tech-point pool on the character's realm. The body resolves the realm from the record
// (record+0xb0 -> +8), asks the realm's own IsValid (+0x30) and only then adds the milli value to
// the pool and floors it at 0; with no realm the body writes to a null singleton whose IsValid
// answers 0, which this fails closed the same way (0x140561FE0#L15-L31).
namespace {
unsigned char AddRealmTechPoints(void* character, std::size_t offset, int milli) noexcept {
    if (!Alive(character)) return 0;
    void* realm = RealmObject(character);
    if (realm == nullptr) return 0;
    if (AskObject(realm, kRealmIsValidSlot) == 0) return 0;
    std::int32_t current = 0;
    if (!SafeRead(realm, offset, current)) return 0;
    std::int32_t total = static_cast<std::int32_t>(static_cast<std::uint32_t>(current) +
                                                   static_cast<std::uint32_t>(milli));
    if (total < 0) total = 0;
    return SafeWrite(realm, offset, total) ? 1 : 0;
}
}  // namespace

unsigned char __cdecl CharacterAddMilitaryTechPoints(void* character, int milli) noexcept {
    return AddRealmTechPoints(character, kRealmMilitaryTechpointsOffset, milli);
}

unsigned char __cdecl CharacterAddEconomyTechPoints(void* character, int milli) noexcept {
    return AddRealmTechPoints(character, kRealmEconomyTechpointsOffset, milli);
}

unsigned char __cdecl CharacterAddCultureTechPoints(void* character, int milli) noexcept {
    return AddRealmTechPoints(character, kRealmCultureTechpointsOffset, milli);
}

// `death = { death_reason = <type> killer = <character> }`: one call carries the reason. The alive
// path of the body writes the reason token at +0x1bc, the killer id at +0x1b8 and the record's dead
// bit, then raises the world's deferred-death flag (0x140591EA0#L73-L84). The reason name is interned
// exactly as the block reader does (0x140591DB0#L13-L20, 0x140C37D50): any name is accepted and the
// token table allocates a fresh id for one it does not hold, so the member does not check it is a
// death type - it should name one (a .txt type or a mod's own) for the reason to render and be
// counted. The already-dead corpse branch and the body's [birth, death) date guard are not
// reproduced. The refusals are the checked ones before the writes (not alive, no record, already
// dead, an unresolved token table = a fault); the three writes are sequential with no rollback, and
// the record's dead bit is what makes the death real.
unsigned char __cdecl CharacterDie(void* character, const char* reason, void* killer) noexcept {
    if (!Alive(character)) return 0;
    void* record = Record(character);
    if (record == nullptr) return 0;
    unsigned char flags = 0;
    if (!SafeRead(record, kRecordSecondFlagsOffset, flags)) return 0;
    if ((flags & kRecordSecondFlagBit) != 0) {
        Log(2, "death: the character already carries the dead bit - the corpse branch is not "
               "reproduced, nothing written");
        return 0;
    }
    int reasonToken = kDeathReasonNaturalToken;
    if (reason != nullptr && reason[0] != '\0') {
        if (g_engine.tokenId == nullptr) {
            Log(2, "death: the token table did not resolve - the reason cannot be interned");
            return 0;
        }
        const int interned = TokenId(reason);
        if (interned < 0) {
            // The interner allocates a fresh id for an unknown name; a negative here is a fault.
            Log(2, "death: the token table faulted interning the reason - nothing written");
            return 0;
        }
        reasonToken = interned;
    }
    int killerId = 0;
    if (killer != nullptr && !SafeRead(killer, kCharacterIdOffset, killerId)) return 0;
    if (!SafeWrite(character, kCharacterDeathReasonOffset, reasonToken)) return 0;
    if (!SafeWrite(character, kCharacterKillerOffset, killerId)) return 0;
    unsigned char dead = static_cast<unsigned char>(flags | kRecordSecondFlagBit);
    if (!SafeWrite(record, kRecordSecondFlagsOffset, dead)) return 0;
    const void* world = nullptr;
    if (CharacterWorld(world)) {
        SafeWrite(const_cast<void*>(world), kWorldDeathDeferOffset,
                  static_cast<unsigned char>(1));
    }
    return 1;
}

// `give_nickname = <name>`: the engine's own writer (0x1401BD640) queues the nickname request on the
// character at +0xc8; the bare-value effect body resolves the scope character as that target
// (0x1405A6C50#L47-L58). 0 when the writer did not resolve, the scope is not live or the name empty.
namespace {
// The __try lives here so no object with a destructor sits in it (C2712): the std::string is passed
// by reference, the way ProbeFlag guards its lookup.
bool CallNicknameSet(void* character, const std::string& key) noexcept {
    auto set = reinterpret_cast<void(__cdecl*)(void*, const std::string*, void*, unsigned char)>(
        g_engine.nicknameSet);
    __try {
        set(character, &key, character, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}
}  // namespace

unsigned char __cdecl CharacterGiveNickname(void* character, const char* name) noexcept {
    if (!Alive(character) || name == nullptr || name[0] == '\0') return 0;
    if (g_engine.nicknameSet == nullptr) {
        Log(2, "give_nickname: the nickname writer did not resolve - nothing written");
        return 0;
    }
    std::string key(name);
    return CallNicknameSet(character, key) ? 1 : 0;
}

namespace {
// A province object from the world's province table: the +0x278 array indexed by id, bounded by the
// +0x280 end (0x1405661E0#L110-L112). False for an id outside the table or an unreadable element.
bool ProvinceObject(int provinceId, void*& province) noexcept {
    province = nullptr;
    if (provinceId < 0) return false;
    const void* world = nullptr;
    if (!CharacterWorld(world)) return false;
    const void* begin = nullptr;
    const void* end = nullptr;
    if (!SafeRead(world, kWorldProvinceBeginOffset, begin)) return false;
    if (!SafeRead(world, kWorldProvinceEndOffset, end)) return false;
    if (begin == nullptr || end == nullptr) return false;
    const std::uintptr_t span = reinterpret_cast<std::uintptr_t>(end) -
                                reinterpret_cast<std::uintptr_t>(begin);
    if (static_cast<std::uintptr_t>(provinceId) >= span / sizeof(void*)) return false;
    void* entry = nullptr;
    if (!SafeRead(begin, static_cast<std::size_t>(provinceId) * sizeof(void*), entry)) return false;
    if (entry == nullptr) return false;
    province = entry;
    return true;
}

bool CallProvinceModifierAdd(void* province, const std::string& key, int days) noexcept {
    auto add = reinterpret_cast<void(__cdecl*)(void*, const std::string*, int, unsigned char)>(
        g_engine.provinceModifierAdd);
    __try {
        add(province, &key, days, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool CallProvinceModifierRemove(void* province, const std::string& key) noexcept {
    auto remove = reinterpret_cast<void(__cdecl*)(void*, const std::string*, char, void*)>(
        g_engine.provinceModifierRemove);
    __try {
        remove(province, &key, 1, nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}
}  // namespace

// `add_province_modifier = { name = X duration = Y }`: the province's own add, FUN_140927FD0, which
// resolves the name and pushes the modifier onto the province list at +0xca8..+0xcb8
// (0x1405661E0#L110-L112, 0x140928120#L56-L66). `days` is the duration; a negative value is the
// engine's own default.
unsigned char __cdecl CharacterAddProvinceModifier(int provinceId, const char* name,
                                                   int days) noexcept {
    if (name == nullptr || name[0] == '\0') return 0;
    if (g_engine.provinceModifierAdd == nullptr) {
        Log(2, "add_province_modifier: the province add body did not resolve - nothing written");
        return 0;
    }
    void* province = nullptr;
    if (!ProvinceObject(provinceId, province)) return 0;
    std::string key(name);
    return CallProvinceModifierAdd(province, key, days) ? 1 : 0;
}

// `remove_province_modifier = X`: the province's own remove, FUN_140927BD0, which walks the province
// list at +0xca8 by the modifier's own name (0x140567960#L56-L58, FUN_140927bd0#L29-L37).
unsigned char __cdecl CharacterRemoveProvinceModifier(int provinceId,
                                                      const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return 0;
    if (g_engine.provinceModifierRemove == nullptr) {
        Log(2, "remove_province_modifier: the province remove body did not resolve - nothing "
               "removed");
        return 0;
    }
    void* province = nullptr;
    if (!ProvinceObject(provinceId, province)) return 0;
    std::string key(name);
    return CallProvinceModifierRemove(province, key) ? 1 : 0;
}

// `culture` / `religion` in a province scope: the province object from the world table is handed to
// the engine's own getter (0x140930E70#L40-L44, 0x140931360#L40-L44), and its answer must pass the
// object's own IsValid (vtable +0x30) before it is reported (0x140ADDD20#L15-L20, 0x140ADF290#L33-L39).
int __cdecl CharacterProvinceCulture(int provinceId, void** outObject) noexcept {
    if (outObject != nullptr) *outObject = nullptr;
    if (outObject == nullptr || g_engine.provinceCulture == nullptr) return 0;
    if (provinceId <= 0) return 0;
    void* province = nullptr;
    if (!ProvinceObject(provinceId, province)) return 0;
    void* culture = nullptr;
    __try {
        culture = reinterpret_cast<void* (__cdecl*)(void*)>(g_engine.provinceCulture)(province);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    if (culture == nullptr || AskObject(culture, kCultureIsValidSlot) == 0) return 0;
    *outObject = culture;
    return 1;
}

int __cdecl CharacterProvinceReligion(int provinceId, int* outId, void** outObject,
                                      void** outGroup) noexcept {
    if (outId != nullptr) *outId = -1;
    if (outObject != nullptr) *outObject = nullptr;
    if (outGroup != nullptr) *outGroup = nullptr;
    if (g_engine.provinceReligion == nullptr) return 0;
    if (provinceId <= 0) return 0;
    void* province = nullptr;
    if (!ProvinceObject(provinceId, province)) return 0;
    void* religion = nullptr;
    __try {
        religion = reinterpret_cast<void* (__cdecl*)(void*)>(g_engine.provinceReligion)(province);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    if (religion == nullptr || AskObject(religion, kReligionIsValidSlot) == 0) return 0;
    void* group = nullptr;
    if (!SafeRead(religion, kReligionGroupOffset, group)) group = nullptr;
    if (outObject != nullptr) *outObject = religion;
    if (outGroup != nullptr) *outGroup = group;
    if (outId != nullptr) *outId = ReligionOrdinal(CallReligionRegistry(), religion);
    return 1;
}

// `culture = <culture>` as an effect on a character: the engine's setter 0x1401FA4A0 (0x14059F840#L45-L47),
// then the body's independent-ruler arm refreshes the realm's title names through 0x1404A53C0 when the
// liege link (+0x1a8) is self, the realm wrapper's +0xcc is not a valid character and the realm passes
// its own IsValid (0x14059F840#L48-L61).
unsigned char __cdecl CharacterSetCulture(void* character, void* culture) noexcept {
    if (!Alive(character) || culture == nullptr) return 0;
    if (AskObject(culture, kCultureIsValidSlot) == 0) return 0;
    if (g_engine.characterSetCulture == nullptr) return 0;
    auto set = reinterpret_cast<void (__cdecl*)(void*, void*, char)>(g_engine.characterSetCulture);
    __try {
        set(character, culture, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    void* liege = nullptr;
    if (SafeRead(character, kCharacterCourtLinkOffset, liege) && liege == character) {
        void* record = Record(character);
        void* wrapper = nullptr;
        void* topLiege = nullptr;
        if (record != nullptr && SafeRead(record, kRecordRealmWrapperOffset, wrapper) &&
            wrapper != nullptr) {
            SafeRead(wrapper, kRealmWrapperTopLiegeOffset, topLiege);
        }
        if (!Alive(topLiege)) {
            void* realm = RealmObject(character);
            if (realm != nullptr && AskObject(realm, kRealmIsValidSlot) != 0 &&
                g_engine.realmCulture != nullptr) {
                auto refresh =
                    reinterpret_cast<void (__cdecl*)(void*, void*, char)>(g_engine.realmCulture);
                __try {
                    refresh(realm, culture, 1);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                }
            }
        }
    }
    return 1;
}

// `religion = <religion>` as an effect on a character: the engine's setter 0x1401F90F0 with the
// body's 1, 0 arguments (0x140563970#L119-L121). A realm title carrying the holy-order bit (+0x9d3
// bit 0x40) that passes its own IsValid refuses the write before the setter, as the body's
// `clause+0xb1 == 0` branch does (0x140563970#L58-L103); `unsafe_religion` is the bypass and has no
// member here.
unsigned char __cdecl CharacterSetReligion(void* character, void* religion) noexcept {
    if (!Alive(character) || religion == nullptr) return 0;
    if (AskObject(religion, kReligionIsValidSlot) == 0) return 0;
    if (g_engine.characterSetReligion == nullptr) return 0;
    void* realm = RealmObject(character);
    if (realm != nullptr) {
        const void* begin = nullptr;
        const void* end = nullptr;
        if (SafeRead(realm, kRealmTitleBeginOffset, begin) &&
            SafeRead(realm, kRealmTitleEndOffset, end)) {
            const int count = VectorCount(begin, end);
            for (int index = 0; index < count; ++index) {
                void* title = nullptr;
                if (!SafeRead(begin, static_cast<std::size_t>(index) * sizeof(void*), title) ||
                    title == nullptr) {
                    continue;
                }
                unsigned char byte = 0;
                if (!SafeRead(title, kTitleHolyOrderOffset, byte)) return 0;
                if ((byte & kTitleHolyOrderBit) == 0) continue;
                if (AskObject(title, kTitleIsValidSlot) != 0) return 0;
                break;
            }
        }
    }
    auto set = reinterpret_cast<void (__cdecl*)(void*, void*, char, char)>(
        g_engine.characterSetReligion);
    __try {
        set(character, religion, 1, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return 1;
}

// The PRNG word the engine's evaluation context carries at +0xC8 (0x140592660#L114-L119; the
// same word create_character hands the creator as its rng). A null context leaves the caller's
// local seed alone.
namespace {
bool ReadContextRandom(int& seed) noexcept {
    void* context = character_host::CurrentBodyContext();
    if (context == nullptr) return false;
    __try {
        seed = *reinterpret_cast<int*>(static_cast<unsigned char*>(context) +
                                       kEffectContextRandomOffset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

void WriteContextRandom(int seed) noexcept {
    void* context = character_host::CurrentBodyContext();
    if (context == nullptr) return;
    __try {
        *reinterpret_cast<int*>(static_cast<unsigned char*>(context) +
                                kEffectContextRandomOffset) = seed;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}
}  // namespace

// `abdicate = yes` (value 1) or `abdicate = no` (0): the engine's own CAbdicateEffect Execute body
// (0x1405B07A0) over the effect object the parser builds. The operand is the byte at +0x60
// (ctor 0x14054D4B0 sets 1; parser 0x1405B0E90#L13 writes the yes/no boolean); the body reads the
// scope character at context+0x48 (0x1405B07A0#L36). The primary title is the realm object's first
// +0x38 title (record+0xB0 wrapper -> +8 -> realm+0x38..+0x40, #L77-L86, #L98-L100), falling back
// to the character's own +0x70/+0x78 vector then DAT_141667510 (#L87-L97); the heir is the first
// title+0x4B0 entry, or the empty-character singleton DAT_141665DA0 when the +0x4C0 count is below 1
// (#L101-L106). #L107-L108 call the successor machinery with (character, heir, title); #L109-L118
// run 0x140217F90 for a character carrying record+0xD6D bit 0; #L119-L126 set bit 0x04 on the heir's
// record+0xB0 wrapper at +0x1B3. A no-heir character skips that final write because the
// empty-character singleton's +0x28 record pointer is null (base ctor 0x1401B44E0#L20 sets
// param_1[5] = 0; singleton ctor 0x140263140#L14-L17 allocates 0x1ec and reaches 0x1401B44E0 with
// arg 1, +0x1E9 = 1). Alive() is this port boundary's +0x1E9 gate; the body's own check at #L37 is
// the script-assert arm only.
unsigned char __cdecl CharacterAbdicate(void* character, unsigned char value) noexcept {
    if (!Alive(character)) return 0;
    if (g_engine.abdicateEffect == nullptr) {
        Log(2, "abdicate: the effect body 0x1405b07a0 did not resolve in this load - nothing "
               "happened");
        return 0;
    }
    alignas(16) unsigned char effect[kAbdicateEffectSize] = {};
    effect[kAbdicateOperandOffset] = value != 0 ? 1 : 0;
    alignas(16) unsigned char context[kEffectContextSize] = {};
    *reinterpret_cast<void**>(context + kEffectContextCharacterOffset) = character;
    auto execute = reinterpret_cast<void(__cdecl*)(void*, void*)>(g_engine.abdicateEffect);
    __try {
        execute(effect, context);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "abdicate: the effect body faulted - nothing happened");
        return 0;
    }
    return 1;
}

// `banish = yes`: the engine's own CCharacterBanishEffect Execute body (0x140592660), over the
// effect bytes the parser leaves for the yes arm. The ctor 0x1405925F0 sets +0xB0 = 1 and +0xB1 to
// the class's reverse flag (0 for banish, token 0x2AC5); `banish = yes` clears +0xB0 to 0
// (0x140592630#L8-L9), which is the body's random-courtier arm: it draws the 30-bit value from the
// context's +0xC8 PRNG word with the LCG (0x140592660#L114-L119), advances that word, resolves the
// target through 0x14025E580 and calls the banish action 0x140364300 with the scope character as
// actor (0x140592660#L133). The context's random word is copied in from the live body context and
// written back after the body, so the draw advances the same sequence a native clause would. The
// operand form `banish = <scope>` (+0xB0 = 1) and reverse_banish (+0xB1 = 1) have no member.
unsigned char __cdecl CharacterBanish(void* character) noexcept {
    if (!Alive(character)) return 0;
    if (g_engine.banishEffect == nullptr) {
        Log(2, "banish: the effect body 0x140592660 did not resolve in this load - nothing "
               "happened");
        return 0;
    }
    alignas(16) unsigned char effect[kBanishEffectSize] = {};
    effect[kBanishRandomFlagOffset] = 0;
    effect[kBanishReverseFlagOffset] = 0;
    alignas(16) unsigned char context[kEffectContextSize] = {};
    *reinterpret_cast<void**>(context + kEffectContextCharacterOffset) = character;
    int seed = 0;
    const bool fromContext = ReadContextRandom(seed);
    if (!fromContext) {
        seed = static_cast<int>(::GetTickCount()) ^
               static_cast<int>(reinterpret_cast<std::uintptr_t>(character));
    }
    std::memcpy(context + kEffectContextRandomOffset, &seed, sizeof(seed));
    auto execute = reinterpret_cast<void(__cdecl*)(void*, void*)>(g_engine.banishEffect);
    bool ran = false;
    __try {
        execute(effect, context);
        ran = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "banish: the effect body faulted - nothing happened");
    }
    if (!ran) return 0;
    if (fromContext) {
        int advanced = seed;
        std::memcpy(&advanced, context + kEffectContextRandomOffset, sizeof(advanced));
        WriteContextRandom(advanced);
    }
    return 1;
}

namespace {

// The creator's sixteen parameters (0x1403629B0). The block it fills is read by 0x140362B00 at
// +0x00 employer, +0x08 father, +0x10 mother, +0x18 culture, +0x20 race, +0x28 religion, +0x30
// dynasty, +0x38 default character, +0x40 rng, +0x50 female, +0x51 reserved, +0x52 reserved,
// +0x53 random_traits, +0x54 age (0x1403629B0#L30-L56).
using CreateCharacterFn = void* (__cdecl*)(void* manager, void* employer, void* culture,
                                            void* religion, unsigned char female, void* dynasty,
                                            void* defaultCharacter, int age,
                                            unsigned char reserved9, int* rng,
                                            unsigned char randomTraits,
                                            unsigned char reserved12, void* reserved13,
                                            void* race, void* father, void* mother);

// One cell's pointer value, or null for an unresolved or unreadable cell.
void* ReadCell(const void* cell) noexcept {
    void* value = nullptr;
    if (cell == nullptr) return nullptr;
    if (!SafeRead(cell, 0, value)) return nullptr;
    return value;
}

// The engine's own numeric dynasty lookup: the +0x430000 hash over DAT_1417675b0, comparing the
// object's id at +0x14 and type 0x43 (0x1406E8DB0#L104-L120). An absent id answers NO_DYNASTY, as
// the engine's own fallback does; an unresolved cell fails (null), so the caller refuses.
void* ResolveDynasty(long long id, void*& noDynasty) noexcept {
    noDynasty = ReadCell(g_engine.noDynastyCell);
    if (id == 0) return noDynasty;
    if (id < 0 || id > INT_MAX) return noDynasty;
    if (g_engine.dynastyRegistryCell == nullptr) return nullptr;
    void* registry = ReadCell(g_engine.dynastyRegistryCell);
    if (registry == nullptr) return nullptr;
    unsigned int capacity = 0;
    if (!SafeRead(registry, 4, capacity) || capacity == 0) return nullptr;
    void* buckets = nullptr;
    if (!SafeRead(registry, 8, buckets) || buckets == nullptr) return nullptr;
    const unsigned long long index =
        (static_cast<unsigned long long>(id) + 0x430000ull) % capacity;
    void* node = nullptr;
    if (!SafeRead(buckets, static_cast<std::size_t>(index) * sizeof(void*), node)) return nullptr;
    for (int step = 0; step < 4096 && node != nullptr; ++step) {
        void* object = nullptr;
        if (!SafeRead(node, 0, object) || object == nullptr) return nullptr;
        int objectId = 0;
        int type = 0;
        if (!SafeRead(object, 0x14, objectId) || !SafeRead(object, 0x10, type)) return nullptr;
        if (objectId == static_cast<int>(id) && type == 0x43) return object;
        void* next = nullptr;
        if (!SafeRead(node, 8, next)) return nullptr;
        node = next;
    }
    return noDynasty;
}

bool AssignName(void* character, const char* name) noexcept {
    auto assign = reinterpret_cast<void* (__cdecl*)(void*, const void*, std::size_t)>(
        g_engine.stringAssign);
    if (assign == nullptr || character == nullptr || name == nullptr) return false;
    __try {
        assign(static_cast<unsigned char*>(character) + 0x38, name, std::strlen(name));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

struct DnaVector {
    void* begin;
    void* end;
    void* capacity;
};

// The parsed `dna` bytes go into the character's own byte vector at +0x178, the way the execute body
// moves the parsed +0x80 vector (0x1405C1940#L436-L441). The engine's insert allocates and the
// engine's move takes the buffer, so the character owns memory this CRT never frees.
bool ApplyDna(void* character, const char* dna) noexcept {
    if (g_engine.dnaInsert == nullptr || g_engine.dnaMove == nullptr) return false;
    DnaVector vector{nullptr, nullptr, nullptr};
    auto insert = reinterpret_cast<void (__cdecl*)(void*, void*, const void*, const void*)>(
        g_engine.dnaInsert);
    auto move = reinterpret_cast<void* (__cdecl*)(void*, void*)>(g_engine.dnaMove);
    const char* end = dna + std::strlen(dna);
    __try {
        insert(&vector, nullptr, dna, end);
        move(static_cast<unsigned char*>(character) + 0x178, &vector);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (g_engine.vectorFree != nullptr && vector.begin != vector.capacity) {
            auto release = reinterpret_cast<void (__cdecl*)(void*, void*, std::size_t)>(
                g_engine.vectorFree);
            release(&vector, vector.begin,
                    static_cast<std::size_t>(static_cast<unsigned char*>(vector.capacity) -
                                             static_cast<unsigned char*>(vector.begin)));
        }
        return false;
    }
    return true;
}

// The five attribute bytes the execute body writes at +0x1e1..+0x1e5 (0x1405C1940#L457-L465): a
// value 1..100 lands, 0 is skipped exactly as the body's `0 < byte` test skips it.
void ApplyAttributes(void* character, const CreateCharacterSpec& spec) noexcept {
    const int values[5] = {spec.diplomacy, spec.martial, spec.stewardship, spec.intrigue,
                           spec.learning};
    for (int index = 0; index < 5; ++index) {
        int value = values[index];
        if (value <= 0) continue;
        if (value > 100) value = 100;
        SafeWrite(character, kCharacterDiplomacyOffset + static_cast<std::size_t>(index),
                  static_cast<unsigned char>(value));
    }
}

}  // namespace

// `create_character = { ... }`: ONE engine call (0x1403629B0) builds and registers the character;
// 0x140362B00 inserts it into the world's character vector and assigns its id, so the world owns it
// and the returned pointer outlives this call. The fields the execute body applies after creation -
// the explicit name, the dynasty, dna and the five attributes - are applied here in the same order,
// and the engine finalise 0x1401B9300 runs last so the record is a complete character.
//
// Two arguments are not the scope: the employer is the scope's court head (FUN_1405C1800 at
// 0x1405C1940#L176, self for a ruler and the host for a courtier, 0x1405C1800#L12-L19), and the
// seventh slot is the province slot, which the body passes as 0 (0x1405C1940#L183-L184, read as
// param_3[7] at 0x140362B00#L62 and resolved from the employer at #L67-L83).
void* __cdecl CharacterCreate(void* scope, const CreateCharacterSpec* spec) noexcept {
    if (spec == nullptr || !Alive(scope)) {
        if (spec == nullptr) Log(2, "create_character: no spec - nothing created");
        return nullptr;
    }
    if (g_engine.createCharacter == nullptr || g_engine.dynastySet == nullptr ||
        g_engine.characterFinalise == nullptr) {
        Log(2, "create_character: the creator, dynasty writer or finalise did not resolve - "
               "nothing created");
        return nullptr;
    }
    const void* world = nullptr;
    if (!CharacterWorld(world) || world == nullptr) {
        Log(2, "create_character: the world pointer did not resolve - nothing created");
        return nullptr;
    }
    void* employer = nullptr;
    if (!SafeRead(scope, kCharacterCourtHeadOffset, employer) || employer == nullptr) {
        Log(2, "create_character: the scope's court head did not resolve - nothing created");
        return nullptr;
    }
    void* culture = nullptr;
    if (spec->culture != nullptr && spec->culture[0] != '\0') {
        if (CharacterCultureNamed(spec->culture, &culture) == 0 || culture == nullptr) {
            Log(2, "create_character: the culture name did not resolve - nothing created");
            return nullptr;
        }
    } else if (!SafeRead(scope, kCharacterCultureOffset, culture) || culture == nullptr ||
               AskObject(culture, kCultureIsValidSlot) == 0) {
        Log(2, "create_character: the scope has no valid culture and none was named - nothing "
               "created");
        return nullptr;
    }
    void* religion = nullptr;
    if (spec->religion != nullptr && spec->religion[0] != '\0') {
        if (CharacterReligionNamed(spec->religion, kReligionNameReligion, &religion) == 0 ||
            religion == nullptr) {
            Log(2, "create_character: the religion name did not resolve - nothing created");
            return nullptr;
        }
    } else if (!SafeRead(scope, kCharacterReligionOffset, religion) || religion == nullptr ||
               AskObject(religion, kReligionIsValidSlot) == 0) {
        Log(2, "create_character: the scope has no valid religion and none was named - nothing "
               "created");
        return nullptr;
    }
    void* noDynasty = nullptr;
    void* dynasty = ResolveDynasty(spec->dynasty, noDynasty);
    if (dynasty == nullptr || noDynasty == nullptr) {
        Log(2, "create_character: the dynasty registry cell did not resolve (the pinned image is "
               "required) - nothing created");
        return nullptr;
    }
    void* race = nullptr;
    if (!SafeRead(scope, kCharacterRaceOffset, race)) race = nullptr;
    void* father = spec->father;
    void* mother = spec->mother;
    if (father != nullptr && !Alive(father)) father = nullptr;
    if (mother != nullptr && !Alive(mother)) mother = nullptr;

    int localSeed = static_cast<int>(::GetTickCount()) ^
                    static_cast<int>(reinterpret_cast<std::uintptr_t>(scope));
    int* rng = &localSeed;
    if (void* context = character_host::CurrentBodyContext()) {
        int* candidate = reinterpret_cast<int*>(static_cast<unsigned char*>(context) + 200);
        __try {
            volatile int probe = *candidate;
            (void)probe;
            rng = candidate;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            rng = &localSeed;
        }
    }

    const unsigned char female = spec->female != 0 ? 1 : 0;
    const unsigned char randomTraits = spec->randomTraits != 0 ? 1 : 0;
    const unsigned char reserved = 0;
    void* character = nullptr;
    auto create = reinterpret_cast<CreateCharacterFn>(g_engine.createCharacter);
    __try {
        character = create(static_cast<unsigned char*>(const_cast<void*>(world)) + 0xf0, employer,
                           culture, religion, female, noDynasty, nullptr, spec->age, reserved, rng,
                           randomTraits, reserved, nullptr, race, father, mother);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        character = nullptr;
    }
    if (character == nullptr) {
        Log(2, "create_character: the engine creator returned no character - nothing created");
        return nullptr;
    }

    if (spec->name != nullptr && spec->name[0] != '\0' && !AssignName(character, spec->name)) {
        Log(2, "create_character: the name writer faulted - the created character keeps the "
               "engine's own name");
    }
    if (spec->dynasty != 0 && dynasty != noDynasty) {
        auto setDynasty = reinterpret_cast<void (__cdecl*)(void*, void*, char)>(
            g_engine.dynastySet);
        __try {
            setDynasty(character, dynasty, 1);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            Log(2, "create_character: the dynasty writer faulted - the character stays lowborn");
        }
    }
    if (spec->dna != nullptr && spec->dna[0] != '\0' && !ApplyDna(character, spec->dna)) {
        Log(2, "create_character: the dna parser or move did not resolve - the character has no "
               "dna string");
    }
    if (spec->hasAttributes != 0) ApplyAttributes(character, *spec);
    if (spec->traits != nullptr) {
        for (int index = 0; index < spec->traitCount; ++index) {
            const char* name = spec->traits[index];
            if (name != nullptr && name[0] != '\0') CharacterAddTrait(character, name);
        }
    }
    auto finalise = reinterpret_cast<void (__cdecl*)(void*)>(g_engine.characterFinalise);
    __try {
        finalise(character);
        SafeWrite(character, kCharacterInitialisedOffset, static_cast<unsigned char>(1));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "create_character: the engine finalise faulted - the character is created but not "
               "finalised");
    }
    return character;
}

}  // namespace ck2net

namespace ck2net_internal {

unsigned char __cdecl TableAddOpinion(void* character, void* other, const char* modifier,
                                      int value, int years, int months) {
    return ck2net::CharacterAddOpinion(character, other, modifier, value, years, months);
}

void __cdecl TableAddFriend(void* character, void* other) {
    ck2net::CharacterAddFriend(character, other);
}

void __cdecl TableAddRival(void* character, void* other) {
    ck2net::CharacterAddRival(character, other);
}

void __cdecl TableAddLover(void* character, void* other) {
    ck2net::CharacterAddLover(character, other);
}

void __cdecl TableAddBetrothal(void* character, void* other) {
    ck2net::CharacterAddBetrothal(character, other);
}

void __cdecl TableRevealPlot(void* character, void* discoverer) {
    ck2net::CharacterRevealPlot(character, discoverer);
}

unsigned char __cdecl TablePrisoner(void* character) {
    return ck2net::CharacterIsPrisoner(character);
}

unsigned char __cdecl TableAddFertility(void* character, int milli) {
    return ck2net::CharacterAddFertility(character, milli);
}

unsigned char __cdecl TableAddMilitaryTechPoints(void* character, int milli) {
    return ck2net::CharacterAddMilitaryTechPoints(character, milli);
}

unsigned char __cdecl TableAddEconomyTechPoints(void* character, int milli) {
    return ck2net::CharacterAddEconomyTechPoints(character, milli);
}

unsigned char __cdecl TableAddCultureTechPoints(void* character, int milli) {
    return ck2net::CharacterAddCultureTechPoints(character, milli);
}

unsigned char __cdecl TableDeath(void* character, const char* reason, void* killer) {
    return ck2net::CharacterDie(character, reason, killer);
}

unsigned char __cdecl TableGiveNickname(void* character, const char* name) {
    return ck2net::CharacterGiveNickname(character, name);
}

unsigned char __cdecl TableAddProvinceModifier(int provinceId, const char* name, int days) {
    return ck2net::CharacterAddProvinceModifier(provinceId, name, days);
}

unsigned char __cdecl TableRemoveProvinceModifier(int provinceId, const char* name) {
    return ck2net::CharacterRemoveProvinceModifier(provinceId, name);
}

unsigned char __cdecl TableTitleAddBuilding(void* title, const char* name) {
    return ck2net::CharacterTitleAddBuilding(title, name);
}

unsigned char __cdecl TableTitleRemoveBuilding(void* title, const char* name) {
    return ck2net::CharacterTitleRemoveBuilding(title, name);
}

unsigned char __cdecl TableCharacterImprison(void* character) {
    return ck2net::CharacterImprison(character);
}

unsigned char __cdecl TableScaledWealth(void* character, int thousandths) {
    return ck2net::CharacterScaledWealth(character, thousandths);
}

unsigned char __cdecl TableScaledWealthIs(void* character, int thousandths) {
    return ck2net::CharacterScaledWealthIs(character, thousandths);
}

unsigned char __cdecl TableSocietyMemberOf(void* character, const char* society) {
    return ck2net::CharacterSocietyMemberOf(character, society);
}

int __cdecl TableSocietyRank(void* character) {
    return ck2net::CharacterSocietyRank(character);
}

unsigned char __cdecl TableSocietyRankIs(void* character, const char* society, int rank) {
    return ck2net::CharacterSocietyRankIs(character, society, rank);
}

int __cdecl TableProvinceCulture(int provinceId, void** outObject) {
    return ck2net::CharacterProvinceCulture(provinceId, outObject);
}

int __cdecl TableProvinceReligion(int provinceId, int* outId, void** outObject,
                                  void** outGroup) {
    return ck2net::CharacterProvinceReligion(provinceId, outId, outObject, outGroup);
}

unsigned char __cdecl TableSetCulture(void* character, void* culture) {
    return ck2net::CharacterSetCulture(character, culture);
}

unsigned char __cdecl TableSetReligion(void* character, void* religion) {
    return ck2net::CharacterSetReligion(character, religion);
}

unsigned char __cdecl TableAbdicate(void* character, unsigned char value) {
    return ck2net::CharacterAbdicate(character, value);
}

unsigned char __cdecl TableBanish(void* character) {
    return ck2net::CharacterBanish(character);
}

}  // namespace ck2net_internal
