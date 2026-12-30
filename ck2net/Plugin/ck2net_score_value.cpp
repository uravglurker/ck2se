#include "ck2net_internal.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <vector>

namespace ck2net_internal {
namespace score_value_detail {

constexpr std::size_t kModifierVtableSlots = 24;
constexpr std::size_t kModifierFactorOffset = 0x60;
constexpr std::size_t kScoreVectorOffset = 0x10;
constexpr std::size_t kScoreNameOffset = 0x28;
constexpr std::size_t kScoreTriggerOffset = 0x48;
constexpr std::size_t kScoreObjectSize = 0x50;
constexpr std::size_t kMultModifierSize = 0x68;
constexpr std::size_t kContextCharacterOffset = 0x48;
constexpr std::uint32_t kClassWord = 0x18e;

enum Mode {
    kMultiply = 0,
    kAdd = 1,
    kSet = 2,
    kWrap = 3,
    kAddModifier = 4,
    kDefine = 5,
    kNoop = 6,
};

using SingletonFn = void* (__cdecl*)();
using FindFn = void* (__cdecl*)(void*, void*);
using InsertFn = void* (__cdecl*)(void*, void*);
using AllocFn = void* (__cdecl*)(std::size_t);
using FreeFn = void (__cdecl*)(void*);
using ClauseCtorFn = void* (__cdecl*)(void*, int);
using ManagedBodyFn = double (__cdecl*)(void*, double, void*);
using SelfValueFloatFn = void (__cdecl*)(void*, float*, char*, void*);
using SelfValueIntFn = void (__cdecl*)(void*, int*, char*, void*);

struct RawString {
    alignas(8) unsigned char bytes[0x20] = {};
};

struct Record {
    void* object = nullptr;
    void* originalVtable = nullptr;
    void* hostVtable = nullptr;
    int mode = kNoop;
    int multiplicative = 0;
    void* floatOriginal = nullptr;
    void* intOriginal = nullptr;
    void* body = nullptr;
    void* state = nullptr;
    char modId[ck2net::kModIdMax + 1] = {};
    char name[ck2net::kKeyTextMax + 1] = {};
    int warnedNonFinite = 0;
    int warnedFault = 0;
    int warnedMissingScope = 0;
};

struct ClassPatch {
    void* engineVtable = nullptr;
    void* slots[kModifierVtableSlots] = {};
    bool inUse = false;
};

struct Entry {
    char name[ck2net::kKeyTextMax + 1] = {};
    char modId[ck2net::kModIdMax + 1] = {};
    std::size_t recordStart = 0;
};

std::vector<Record> g_records;
std::vector<std::unique_ptr<ClassPatch>> g_classPatches;
std::vector<Entry> g_entries;

void __cdecl FloatApplyThunk(void* self, float* value, char* keepGoing, void* context);
void __cdecl IntApplyThunk(void* self, int* value, char* keepGoing, void* context);

std::uintptr_t LookupAddress(std::uint64_t id) {
    if (g_addressLibrary == nullptr || g_addressLibrary->LookupByID == nullptr ||
        g_addressLibrary->interfaceVersion < 1)
        return 0;
    __try {
        return g_addressLibrary->LookupByID(id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

template <typename T>
T LookupFn(std::uint64_t id) {
    return reinterpret_cast<T>(LookupAddress(id));
}

void* CallSingleton(SingletonFn fn) {
    if (fn == nullptr) return nullptr;
    __try {
        return fn();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

bool CopyVtable(void* engineVtable, void* slots[kModifierVtableSlots]) {
    if (engineVtable == nullptr) return false;
    __try {
        auto* source = static_cast<void**>(engineVtable);
        for (std::size_t slot = 0; slot < kModifierVtableSlots; ++slot)
            slots[slot] = source[slot];
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void* CallFind(FindFn fn, void* singleton, void* rawString) {
    if (fn == nullptr) return nullptr;
    __try {
        return fn(singleton, rawString);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

void* CallInsert(InsertFn fn, void* map, void* rawString) {
    if (fn == nullptr) return nullptr;
    __try {
        return fn(map, rawString);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

bool ReadPointer(const void* address, void** out) {
    if (out != nullptr) *out = nullptr;
    if (address == nullptr) return false;
    __try {
        *out = *static_cast<void* const*>(address);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *out = nullptr;
        return false;
    }
}

void* ReadVtableSlot(void* vtable, std::size_t slot) {
    if (vtable == nullptr) return nullptr;
    void* value = nullptr;
    __try {
        value = static_cast<void**>(vtable)[slot];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        value = nullptr;
    }
    return value;
}

int ReadIntAt(const void* object, std::size_t offset, int fallback) {
    if (object == nullptr) return fallback;
    int value = fallback;
    __try {
        value = *reinterpret_cast<const int*>(static_cast<const unsigned char*>(object) + offset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        value = fallback;
    }
    return value;
}

double CallManaged(ManagedBodyFn fn, void* scope, double input, void* state, bool* ran) {
    if (ran != nullptr) *ran = false;
    if (fn == nullptr) return 0.0;
    __try {
        const double value = fn(scope, input, state);
        if (ran != nullptr) *ran = true;
        return value;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (ran != nullptr) *ran = false;
        return 0.0;
    }
}

const char* ModeName(int mode) {
    switch (mode) {
        case kMultiply: return "multiply override";
        case kAdd: return "add-points override";
        case kSet: return "set override";
        case kWrap: return "wrap";
        case kAddModifier: return "add-modifier";
        case kDefine: return "define";
        default: return "?";
    }
}

int Thousandths(double value) {
    if (!(value == value)) return 0;
    const double scaled = value * 1000.0;
    if (scaled >= static_cast<double>(std::numeric_limits<int>::max()))
        return std::numeric_limits<int>::max();
    if (scaled <= static_cast<double>(std::numeric_limits<int>::min()))
        return std::numeric_limits<int>::min();
    return static_cast<int>(scaled);
}

bool BuildRawString(RawString& string, const char* text, std::size_t length, AllocFn alloc) {
    std::memset(string.bytes, 0, sizeof(string.bytes));
    std::size_t capacity = 0xF;
    if (length > 15) {
        if (alloc == nullptr) return false;
        char* buffer = static_cast<char*>(alloc(length + 1));
        if (buffer == nullptr) return false;
        std::memcpy(buffer, text, length);
        buffer[length] = '\0';
        std::memcpy(string.bytes, &buffer, sizeof(buffer));
        capacity = length;
    } else {
        std::memcpy(string.bytes, text, length);
        string.bytes[length] = '\0';
    }
    std::memcpy(string.bytes + 0x10, &length, sizeof(length));
    std::memcpy(string.bytes + 0x18, &capacity, sizeof(capacity));
    return true;
}

void FreeRawString(RawString& string, FreeFn freeFn) {
    std::size_t capacity = 0;
    std::memcpy(&capacity, string.bytes + 0x18, sizeof(capacity));
    if (capacity < 0x10 || freeFn == nullptr) return;
    void* buffer = nullptr;
    std::memcpy(&buffer, string.bytes, sizeof(buffer));
    if (buffer != nullptr) freeFn(buffer);
    std::memset(string.bytes, 0, sizeof(string.bytes));
}

bool WriteVptr(void* object, void* vtable) {
    if (object == nullptr) return false;
    __try {
        *static_cast<void**>(object) = vtable;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

Record* FindRecord(void* object) {
    for (Record& record : g_records) {
        if (record.object == object) return &record;
    }
    return nullptr;
}

ClassPatch* GetClassPatch(void* engineVtable) {
    for (const std::unique_ptr<ClassPatch>& held : g_classPatches) {
        if (held->inUse && held->engineVtable == engineVtable) return held.get();
    }
    if (engineVtable == nullptr) return nullptr;
    std::unique_ptr<ClassPatch> created;
    try {
        created = std::make_unique<ClassPatch>();
    } catch (...) {
        return nullptr;
    }
    if (!CopyVtable(engineVtable, created->slots) || created->slots[19] == nullptr ||
        created->slots[20] == nullptr)
        return nullptr;

    created->engineVtable = engineVtable;
    created->inUse = true;
    created->slots[19] = reinterpret_cast<void*>(&FloatApplyThunk);
    created->slots[20] = reinterpret_cast<void*>(&IntApplyThunk);
    try {
        g_classPatches.push_back(std::move(created));
    } catch (...) {
        return nullptr;
    }
    return g_classPatches.back().get();
}

// The two managed body shapes share one native call signature: (scope, scalar in, state).
bool CallBody(Record& record, void* context, double input, double& out) {
    out = 0.0;
    if (record.body == nullptr) return false;
    void* scope = nullptr;
    if (context != nullptr) {
        ReadPointer(static_cast<unsigned char*>(context) + kContextCharacterOffset, &scope);
    }
    if (scope == nullptr) {
        if (record.warnedMissingScope == 0) {
            record.warnedMissingScope = 1;
            Log(1, "score value '%s' (mod '%s'): no scope character in the evaluation context - "
                   "the body is treated as identity",
                record.name, record.modId);
        }
        return false;
    }
    const auto body = reinterpret_cast<ManagedBodyFn>(record.body);
    bool ran = false;
    const double value = CallManaged(body, scope, input, record.state, &ran);
    if (!ran) {
        if (record.warnedFault == 0) {
            record.warnedFault = 1;
            Log(2, "score value '%s' (mod '%s'): the body faulted - treated as identity",
                record.name, record.modId);
        }
        return false;
    }
    if (!std::isfinite(value)) {
        if (record.warnedNonFinite == 0) {
            record.warnedNonFinite = 1;
            Log(1, "score value '%s' (mod '%s'): the body returned a non-finite value - treated "
                   "as identity",
                record.name, record.modId);
        }
        return false;
    }
    out = value;
    return true;
}

void ApplyFloat(Record& record, float* value, char* keepGoing, void* context) {
    if (record.mode == kNoop || value == nullptr) return;
    const float before = *value;
    const int originalThousandths = ReadIntAt(record.object, kModifierFactorOffset, 1000);
    const double original = static_cast<double>(originalThousandths) / 1000.0;
    double served = 0.0;

    if (record.mode == kAddModifier) {
        if (record.floatOriginal != nullptr) {
            reinterpret_cast<SelfValueFloatFn>(record.floatOriginal)(record.object, value,
                                                                     keepGoing, context);
        }
        const bool have = CallBody(record, context, original, served);
        const float result = *value + (have ? static_cast<float>(served) : 0.0f);
        *value = result;
        if (!(result > 0.0f) && keepGoing != nullptr) *keepGoing = 0;
        return;
    }

    const bool have = CallBody(record, context, original, served);
    float result = before;
    switch (record.mode) {
        case kMultiply:
            result = before * (have ? static_cast<float>(served) : 1.0f);
            break;
        case kAdd:
            result = before + (have ? static_cast<float>(served) : 0.0f);
            break;
        case kSet:
            if (!have) return;
            result = static_cast<float>(served);
            break;
        case kWrap: {
            const double contribution = have ? served : original;
            result = record.multiplicative ? before * static_cast<float>(contribution)
                                           : before + static_cast<float>(contribution);
            break;
        }
        default:
            return;
    }
    *value = result;
    if (!(result > 0.0f) && keepGoing != nullptr) *keepGoing = 0;
}

void ApplyInt(Record& record, int* value, char* keepGoing, void* context) {
    if (record.mode == kNoop || value == nullptr) return;
    const int before = *value;
    const int originalThousandths = ReadIntAt(record.object, kModifierFactorOffset, 1000);
    const double original = static_cast<double>(originalThousandths) / 1000.0;
    double served = 0.0;

    if (record.mode == kAddModifier) {
        if (record.intOriginal != nullptr) {
            reinterpret_cast<SelfValueIntFn>(record.intOriginal)(record.object, value, keepGoing,
                                                                 context);
        }
        const bool have = CallBody(record, context, original, served);
        const long long result = static_cast<long long>(*value) +
                                 (have ? static_cast<long long>(Thousandths(served)) : 0LL);
        const int narrowed = static_cast<int>(result);
        *value = narrowed;
        if (narrowed <= 0 && keepGoing != nullptr) *keepGoing = 0;
        return;
    }

    const bool have = CallBody(record, context, original, served);
    long long result = before;
    switch (record.mode) {
        case kMultiply: {
            const long long factor = have ? static_cast<long long>(Thousandths(served)) : 1000LL;
            result = static_cast<long long>(before) * factor / 1000;
            break;
        }
        case kAdd:
            result = static_cast<long long>(before) +
                     (have ? static_cast<long long>(Thousandths(served)) : 0LL);
            break;
        case kSet:
            if (!have) return;
            result = static_cast<long long>(Thousandths(served));
            break;
        case kWrap: {
            const double contribution = have ? served : original;
            if (record.multiplicative) {
                const long long factor = static_cast<long long>(Thousandths(contribution));
                result = static_cast<long long>(before) * factor / 1000;
            } else {
                result = static_cast<long long>(before) +
                         static_cast<long long>(Thousandths(contribution));
            }
            break;
        }
        default:
            return;
    }
    const int narrowed = static_cast<int>(result);
    *value = narrowed;
    if (narrowed <= 0 && keepGoing != nullptr) *keepGoing = 0;
}

void __cdecl FloatApplyThunk(void* self, float* value, char* keepGoing, void* context) {
    Record* record = FindRecord(self);
    if (record == nullptr) return;
    ApplyFloat(*record, value, keepGoing, context);
}

void __cdecl IntApplyThunk(void* self, int* value, char* keepGoing, void* context) {
    Record* record = FindRecord(self);
    if (record == nullptr) return;
    ApplyInt(*record, value, keepGoing, context);
}

void* FindScoreValue(const char* name, std::size_t length, FindFn find, void* singleton,
                     AllocFn alloc, FreeFn freeFn, void* scoreVtable) {
    RawString raw;
    if (!BuildRawString(raw, name, length, alloc)) return nullptr;
    void* result = CallFind(find, singleton, &raw);
    FreeRawString(raw, freeFn);
    if (result == nullptr) return nullptr;
    void* vtable = nullptr;
    if (!ReadPointer(result, &vtable)) return nullptr;
    if (vtable != scoreVtable) return nullptr;
    return result;
}

bool HasEntry(const char* name) {
    for (const Entry& entry : g_entries) {
        if (std::strcmp(entry.name, name) == 0) return true;
    }
    return false;
}

}  // namespace score_value_detail

using namespace score_value_detail;

std::size_t ScoreValueMark() { return g_records.size(); }

void ScoreValueRollback(std::size_t mark) {
    while (g_records.size() > mark) {
        const Record& record = g_records.back();
        WriteVptr(record.object, record.originalVtable);
        g_records.pop_back();
    }
    while (!g_entries.empty() && g_entries.back().recordStart >= mark) {
        g_entries.pop_back();
    }
}

unsigned char TableHasScoreValue(const char* name) {
    if (name == nullptr || name[0] == '\0') return 0;
    const auto singletonFn = LookupFn<SingletonFn>(kIdScoreValueSingleton);
    const auto findFn = LookupFn<FindFn>(kIdScoreValueFind);
    const auto allocFn = LookupFn<AllocFn>(kIdDecisionAlloc);
    const auto freeFn = LookupFn<FreeFn>(kIdDecisionFree);
    const auto scoreVtable = reinterpret_cast<void*>(LookupAddress(kIdScoreValueVtable));
    if (singletonFn == nullptr || findFn == nullptr || allocFn == nullptr ||
        freeFn == nullptr || scoreVtable == nullptr)
        return 0;
    void* singleton = CallSingleton(singletonFn);
    if (singleton == nullptr) return 0;
    return FindScoreValue(name, std::strlen(name), findFn, singleton, allocFn, freeFn,
                          scoreVtable) != nullptr
               ? 1
               : 0;
}

// mode: 0 multiply override, 1 add-points override, 2 set override, 3 wrap, 4 add-modifier
// (original then add points), 5 define a new name in the score-value map.
unsigned char TableRegisterScoreValue(const char* name, int mode, void* body, void* state) {
    const char* kind = ModeName(mode);
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a score value registration (%s) was made without a name - refused", kind);
        return 0;
    }
    if (mode < kMultiply || mode > kDefine) {
        Log(2, "score value '%s' was registered with unknown mode %d - refused", name, mode);
        return 0;
    }
    if (g_currentMod[0] == '\0') {
        Log(2, "score value '%s' (%s) registered outside a mod's Configure - refused", name, kind);
        return 0;
    }
    if (body == nullptr) {
        Log(2, "score value '%s' (%s, mod '%s') has no body - refused", name, kind, g_currentMod);
        return 0;
    }
    const char* problem = ck2net::KeyTextProblem(name);
    if (problem != nullptr) {
        Log(2, "score value '%s' (%s, mod '%s') is not a usable script key: '%s' %s", name, kind,
            g_currentMod, name, problem);
        return 0;
    }
    const std::size_t nameLength = std::strlen(name);
    for (const Entry& existing : g_entries) {
        if (std::strcmp(existing.name, name) != 0) continue;
        if (mode == kDefine) {
            Log(2, "score value '%s' (mod '%s') is already defined by mod '%s' - refused",
                name, g_currentMod, existing.modId);
        } else {
            Log(2, "score value '%s' (%s, mod '%s') refused: already registered by mod '%s' - "
                   "the first registration wins",
                name, kind, g_currentMod, existing.modId);
        }
        return 0;
    }

    const auto singletonFn = LookupFn<SingletonFn>(kIdScoreValueSingleton);
    const auto findFn = LookupFn<FindFn>(kIdScoreValueFind);
    const auto allocFn = LookupFn<AllocFn>(kIdDecisionAlloc);
    const auto freeFn = LookupFn<FreeFn>(kIdDecisionFree);
    const auto multVtable = reinterpret_cast<void*>(LookupAddress(kIdScoreValueMultVtable));
    const auto scoreVtable = reinterpret_cast<void*>(LookupAddress(kIdScoreValueVtable));
    if (singletonFn == nullptr || findFn == nullptr || allocFn == nullptr ||
        freeFn == nullptr || multVtable == nullptr || scoreVtable == nullptr) {
        Log(2, "score value '%s' (%s, mod '%s') refused: the score-value engine addresses did not "
               "resolve in this build",
            name, kind, g_currentMod);
        return 0;
    }
    void* singleton = CallSingleton(singletonFn);
    if (singleton == nullptr) {
        Log(2, "score value '%s' (%s, mod '%s') refused: the score-value singleton is unavailable",
            name, kind, g_currentMod);
        return 0;
    }

    void* object =
        FindScoreValue(name, nameLength, findFn, singleton, allocFn, freeFn, scoreVtable);
    if (mode == kDefine) {
        if (object != nullptr) {
            Log(2, "score value '%s' (mod '%s') is already defined in "
                   "common/scripted_score_values - refused; use the ScoreValue builder to change it",
                name, g_currentMod);
            return 0;
        }
        const auto insertFn = LookupFn<InsertFn>(kIdScoreValueInsert);
        const auto clauseCtor = LookupFn<ClauseCtorFn>(kIdEventTimeEntryCtor);
        if (insertFn == nullptr || clauseCtor == nullptr) {
            Log(2, "score value '%s' (mod '%s') refused: the score-value map insert or clause ctor "
                   "did not resolve in this build",
                name, g_currentMod);
            return 0;
        }
        try {
            g_records.reserve(g_records.size() + 1);
            g_entries.reserve(g_entries.size() + 1);
        } catch (...) {
            Log(2, "score value '%s' (mod '%s') refused: the score-value tables could not grow",
                name, g_currentMod);
            return 0;
        }

        auto* scoreObject = static_cast<unsigned char*>(allocFn(kScoreObjectSize));
        if (scoreObject == nullptr) {
            Log(2, "score value '%s' (mod '%s') refused: no memory for the score-value object",
                name, g_currentMod);
            return 0;
        }
        std::memset(scoreObject, 0, kScoreObjectSize);
        *reinterpret_cast<void**>(scoreObject) = scoreVtable;
        *reinterpret_cast<std::uint32_t*>(scoreObject + 0x08) = kClassWord;
        *reinterpret_cast<void**>(scoreObject + kScoreVectorOffset) = nullptr;
        *reinterpret_cast<void**>(scoreObject + kScoreVectorOffset + 8) = nullptr;
        *reinterpret_cast<void**>(scoreObject + kScoreVectorOffset + 16) = nullptr;
        std::size_t nameCapacity = 0xF;
        std::memcpy(scoreObject + kScoreNameOffset + 0x18, &nameCapacity, sizeof(nameCapacity));
        scoreObject[kScoreNameOffset] = 0;
        if (g_assign != nullptr)
            g_assign(scoreObject + kScoreNameOffset, name, nameLength);
        *reinterpret_cast<void**>(scoreObject + kScoreTriggerOffset) = nullptr;

        auto* modifier = static_cast<unsigned char*>(allocFn(kMultModifierSize));
        if (modifier == nullptr) {
            Log(2, "score value '%s' (mod '%s') refused: no memory for the score-value modifier",
                name, g_currentMod);
            return 0;
        }
        std::memset(modifier, 0, kMultModifierSize);
        clauseCtor(modifier, -1);
        *reinterpret_cast<void**>(modifier) = multVtable;
        *reinterpret_cast<int*>(modifier + kModifierFactorOffset) = 1000;

        void* pointerBuffer = allocFn(sizeof(void*));
        if (pointerBuffer == nullptr) {
            Log(2, "score value '%s' (mod '%s') refused: no memory for the modifier vector",
                name, g_currentMod);
            return 0;
        }
        *static_cast<void**>(pointerBuffer) = modifier;
        auto* bufferBytes = static_cast<unsigned char*>(pointerBuffer);
        *reinterpret_cast<void**>(scoreObject + kScoreVectorOffset) = bufferBytes;
        *reinterpret_cast<void**>(scoreObject + kScoreVectorOffset + 8) =
            bufferBytes + sizeof(void*);
        *reinterpret_cast<void**>(scoreObject + kScoreVectorOffset + 16) =
            bufferBytes + sizeof(void*);

        ClassPatch* patch = GetClassPatch(multVtable);
        if (patch == nullptr) {
            Log(2, "score value '%s' (mod '%s') refused: the modifier class vtable could not be "
                   "copied",
                name, g_currentMod);
            return 0;
        }
        const std::size_t recordStart = g_records.size();
        g_records.push_back(Record{});
        Record& record = g_records.back();
        record.object = modifier;
        record.originalVtable = multVtable;
        record.hostVtable = static_cast<void*>(&patch->slots[0]);
        record.mode = kMultiply;
        record.multiplicative = 1;
        record.floatOriginal = ReadVtableSlot(multVtable, 19);
        record.intOriginal = ReadVtableSlot(multVtable, 20);
        record.body = body;
        record.state = state;
        std::snprintf(record.modId, sizeof(record.modId), "%s", g_currentMod);
        std::snprintf(record.name, sizeof(record.name), "%s", name);
        if (!WriteVptr(modifier, record.hostVtable)) {
            g_records.pop_back();
            Log(2, "score value '%s' (mod '%s') refused: the modifier vtable pointer could not be "
                   "written",
                name, g_currentMod);
            return 0;
        }

        RawString insertName;
        if (!BuildRawString(insertName, name, nameLength, allocFn)) {
            g_records.pop_back();
            WriteVptr(modifier, multVtable);
            Log(2, "score value '%s' (mod '%s') refused: no memory for the map key",
                name, g_currentMod);
            return 0;
        }
        void** slot = static_cast<void**>(CallInsert(
            insertFn, static_cast<unsigned char*>(singleton) + 0x480, &insertName));
        if (slot != nullptr) *slot = scoreObject;
        FreeRawString(insertName, freeFn);
        if (slot == nullptr) {
            g_records.pop_back();
            WriteVptr(modifier, multVtable);
            Log(2, "score value '%s' (mod '%s') refused: the map insert returned no slot",
                name, g_currentMod);
            return 0;
        }
        Entry entry;
        std::snprintf(entry.name, sizeof(entry.name), "%s", name);
        std::snprintf(entry.modId, sizeof(entry.modId), "%s", g_currentMod);
        entry.recordStart = recordStart;
        g_entries.push_back(entry);
        Log(0, "score value '%s' defined (mod '%s'): one host modifier for blocks parsed after "
               "Configure; references in already-parsed .txt were dropped at parse",
            name, g_currentMod);
        return 1;
    }

    if (object == nullptr) {
        Log(2, "score value '%s' (%s, mod '%s') is not defined in "
               "common/scripted_score_values - refused; define it in a .txt or with ScoreValue",
            name, kind, g_currentMod);
        return 0;
    }
    void* begin = nullptr;
    void* end = nullptr;
    ReadPointer(static_cast<unsigned char*>(object) + kScoreVectorOffset, &begin);
    ReadPointer(static_cast<unsigned char*>(object) + kScoreVectorOffset + 8, &end);
    if (begin == nullptr || end == nullptr || end <= begin) {
        Log(2, "score value '%s' (%s, mod '%s') has no modifier to take over - add a placeholder "
               "modifier in its .txt definition (for example modifier = { factor = 1 }); refused",
            name, kind, g_currentMod);
        return 0;
    }
    const std::size_t count = static_cast<std::size_t>(
        (static_cast<unsigned char*>(end) - static_cast<unsigned char*>(begin)) / sizeof(void*));
    if (count > 100000) {
        Log(2, "score value '%s' (%s, mod '%s') has an unreadable modifier list - refused",
            name, kind, g_currentMod);
        return 0;
    }
    void* anchor = nullptr;
    auto** pointers = reinterpret_cast<void**>(begin);
    for (std::size_t index = 0; index < count; ++index) {
        if (pointers[index] != nullptr) {
            anchor = pointers[index];
            break;
        }
    }
    if (anchor == nullptr) {
        Log(2, "score value '%s' (%s, mod '%s') has no modifier to take over - add a placeholder "
               "modifier in its .txt definition (for example modifier = { factor = 1 }); refused",
            name, kind, g_currentMod);
        return 0;
    }

    void* anchorVtable = nullptr;
    ReadPointer(anchor, &anchorVtable);
    if (anchorVtable == nullptr) {
        Log(2, "score value '%s' (%s, mod '%s') has an unreadable anchor modifier vtable - refused",
            name, kind, g_currentMod);
        return 0;
    }
    const int multiplicative = anchorVtable == multVtable ? 1 : 0;

    try {
        g_records.reserve(g_records.size() + count + 1);
        g_entries.reserve(g_entries.size() + 1);
    } catch (...) {
        Log(2, "score value '%s' (%s, mod '%s') refused: the score-value tables could not grow",
            name, kind, g_currentMod);
        return 0;
    }
    const std::size_t recordStart = g_records.size();

    auto addRecord = [&](void* which, void* engineVtable, ClassPatch* patch, int recordMode) {
        g_records.push_back(Record{});
        Record& record = g_records.back();
        record.object = which;
        record.originalVtable = engineVtable;
        record.hostVtable = static_cast<void*>(&patch->slots[0]);
        record.mode = recordMode;
        record.multiplicative = multiplicative;
        record.floatOriginal = ReadVtableSlot(engineVtable, 19);
        record.intOriginal = ReadVtableSlot(engineVtable, 20);
        record.body = body;
        record.state = state;
        std::snprintf(record.modId, sizeof(record.modId), "%s", g_currentMod);
        std::snprintf(record.name, sizeof(record.name), "%s", name);
        return WriteVptr(which, record.hostVtable);
    };

    ClassPatch* anchorPatch = GetClassPatch(anchorVtable);
    if (anchorPatch == nullptr) {
        Log(2, "score value '%s' (%s, mod '%s') refused: the anchor modifier class vtable could "
               "not be copied",
            name, kind, g_currentMod);
        return 0;
    }
    if (!addRecord(anchor, anchorVtable, anchorPatch, mode)) {
        g_records.resize(recordStart);
        Log(2, "score value '%s' (%s, mod '%s') refused: the anchor vtable pointer could not be "
               "written",
            name, kind, g_currentMod);
        return 0;
    }
    std::size_t neutered = 0;
    if (mode == kMultiply || mode == kAdd || mode == kSet) {
        for (std::size_t index = 0; index < count; ++index) {
            void* other = pointers[index];
            if (other == nullptr || other == anchor || FindRecord(other) != nullptr) continue;
            void* otherVtable = nullptr;
            ReadPointer(other, &otherVtable);
            if (otherVtable == nullptr) continue;
            ClassPatch* otherPatch = GetClassPatch(otherVtable);
            if (otherPatch == nullptr) continue;
            if (addRecord(other, otherVtable, otherPatch, kNoop)) ++neutered;
        }
    }
    Entry entry;
    std::snprintf(entry.name, sizeof(entry.name), "%s", name);
    std::snprintf(entry.modId, sizeof(entry.modId), "%s", g_currentMod);
    entry.recordStart = recordStart;
    g_entries.push_back(entry);
    Log(0, "score value '%s' (%s, mod '%s'): anchor %p class vtable %p (%s), %zu other "
           "modifier(s) neutered",
        name, kind, g_currentMod, anchor, anchorVtable,
        multiplicative != 0 ? "multiplicative" : "additive", neutered);
    return 1;
}

}  // namespace ck2net_internal
