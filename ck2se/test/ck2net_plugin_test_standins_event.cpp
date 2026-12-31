// The event manager stand-ins and the real mean-time-to-happen evaluator.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

alignas(16) unsigned char g_eventManagerStorage[0x100];

int g_eventCtors = 0;
int g_eventRegisters = 0;
int g_eventDestroys = 0;
int g_eventFrees = 0;
int g_eventOptionCtors = 0;
int g_eventOptionDestroys = 0;
int g_eventTextCtors = 0;
int g_eventTextDestroys = 0;
int g_eventPickerCtors = 0;
int g_eventPickerDestroys = 0;
int g_eventNamespaceInserts = 0;
int g_eventFireCalls = 0;
int g_immediateRuns = 0;
int g_immediateRanBeforeOptions = 0;
int g_optionEffectRunsOnFire = 0;
int g_runOptionEffectsOnFire = 0;
bool g_eventRefuseRegister = false;
void* g_firedEvent = nullptr;
void* g_firedContext = nullptr;
void* g_firedScope = nullptr;
void* g_firedRoot = nullptr;
void* g_firedFrom = nullptr;
void* g_firedPrev = nullptr;
void* g_firedRootCharacter = nullptr;
void* g_firedFromCharacter = nullptr;
void* g_firedPrevCharacter = nullptr;
void* g_firedContextTable = nullptr;
void* g_firedFromTable = nullptr;
int g_firedId = -1;
int g_firedContextSeed = -1;
int g_firedContextWordD4 = -1;
void* g_firedContextField58 = nullptr;
void* g_firedContextField20 = nullptr;
void* g_firedContextField28 = nullptr;
void* g_firedContextFieldA0 = nullptr;
void* g_firedContextCharacter = nullptr;
void* g_firedHumanRecord = nullptr;
int g_testEventCounter = 1000000;
int (*g_reentrantFire)(const char*, void*) = nullptr;


void* __cdecl StandInEventCtor(void* self) {
    ++g_eventCtors;
    std::memset(self, 0, 0x2C8);
    *static_cast<void**>(self) = g_eventVtableStandIn;
    *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(self) + 0x08) = 0x18E;
    *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(self) + 0x14) = 0;
    g_eventUnderConstruction = self;
    *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(self) + 0x2B8) = 0xAAAAAAAAu;
    *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(self) + 0x2BC) = 0x02AA6AAAu;
    return self;
}

unsigned char __cdecl StandInEventRegister(void* self, void* pair, int) {
    ++g_eventRegisters;
    if (g_eventRefuseRegister) return 0;  // the engine rejected the id: leave the pair alone
    if (self != nullptr && pair != nullptr) {
        *reinterpret_cast<std::uint64_t*>(static_cast<unsigned char*>(self) + 0x10) =
            *static_cast<std::uint64_t*>(pair);
    }
    return 0;
}

void FreeVectorArray(void* vector) {
    auto* fields = static_cast<void***>(vector);
    if (fields[0] != nullptr) ::operator delete(fields[0]);
    fields[0] = nullptr;
    fields[1] = nullptr;
    fields[2] = nullptr;
}

unsigned char __cdecl StandInEventDestroy(void* self, int flags) {
    ++g_eventDestroys;
    auto* bytes = static_cast<unsigned char*>(self);
    void* trigger = *reinterpret_cast<void**>(bytes + 0xF8);
    if (trigger != nullptr) {
        DestroyBlockChildren(static_cast<unsigned char*>(trigger));
        ::operator delete(trigger);
        *reinterpret_cast<void**>(bytes + 0xF8) = nullptr;
    }
    {
        void* immediate = *reinterpret_cast<void**>(bytes + 0xE0);
        if (immediate != nullptr) {
            auto destroy = reinterpret_cast<unsigned char(__cdecl*)(void*, int)>(
                (*static_cast<void***>(immediate))[0]);
            destroy(immediate, 1);
            *reinterpret_cast<void**>(bytes + 0xE0) = nullptr;
        }
    }
    auto** begin = *reinterpret_cast<void***>(bytes + 0x150);
    auto** end = *reinterpret_cast<void***>(bytes + 0x158);
    for (auto** option = begin; begin != nullptr && option < end; ++option) {
        if (*option == nullptr) continue;
        auto destroy =
            reinterpret_cast<unsigned char(__cdecl*)(void*, int)>((*static_cast<void***>(*option))[0]);
        destroy(*option, 1);
    }
    auto** modifierBegin = *reinterpret_cast<void***>(bytes + 0x168 + 0x10);
    auto** modifierEnd = *reinterpret_cast<void***>(bytes + 0x168 + 0x18);
    for (auto** entry = modifierBegin; modifierBegin != nullptr && entry < modifierEnd;
         ++entry) {
        if (*entry == nullptr) continue;
        auto destroy = reinterpret_cast<unsigned char(__cdecl*)(void*, int)>(
            (*static_cast<void***>(*entry))[0]);
        destroy(*entry, 1);
    }
    DestroyBlockChildren(bytes + 0x190);
    FreeVectorArray(bytes + 0x168 + 0x10);
    FreeVectorArray(bytes + 0x108);
    FreeVectorArray(bytes + 0x120);
    FreeVectorArray(bytes + 0x150);
    if ((flags & 1) != 0) {
        ::operator delete(self);
        ++g_eventFrees;
    }
    return 0;
}

namespace {

std::uint64_t LoadEventStringWord(const unsigned char* at) {
    std::uint64_t value = 0;
    std::memcpy(&value, at, sizeof(value));
    return value;
}

void StoreEventStringWord(unsigned char* at, std::uint64_t value) {
    std::memcpy(at, &value, sizeof(value));
}

// The engine's std::string is 0x20 bytes: data at +0, size at +0x10, capacity at +0x18.
void ReleaseEventString(unsigned char* at) {
    if (LoadEventStringWord(at + 0x18) >= 16) {
        void* data = nullptr;
        std::memcpy(&data, at, sizeof(data));
        if (data != nullptr) ::operator delete(data);
    }
    std::memset(at, 0, 0x20);
    StoreEventStringWord(at + 0x18, 15);
}

// FUN_1400b1240: copy the source content into the destination string.
void CopyEventString(unsigned char* dest, const unsigned char* source) {
    if (dest == source) return;
    const std::uint64_t size = LoadEventStringWord(source + 0x10);
    const std::uint64_t capacity = LoadEventStringWord(source + 0x18);
    ReleaseEventString(dest);
    if (size == 0) return;
    if (capacity >= 16) {
        const char* from = nullptr;
        std::memcpy(&from, source, sizeof(from));
        char* data = static_cast<char*>(::operator new(static_cast<std::size_t>(size) + 1));
        if (from != nullptr) std::memcpy(data, from, static_cast<std::size_t>(size));
        data[size] = '\0';
        std::memcpy(dest, &data, sizeof(data));
        StoreEventStringWord(dest + 0x10, size);
        StoreEventStringWord(dest + 0x18, capacity);
        return;
    }
    std::memcpy(dest, source, static_cast<std::size_t>(size));
    StoreEventStringWord(dest + 0x10, size);
    StoreEventStringWord(dest + 0x18, 15);
}

// FUN_1400b1720 through FUN_1400ce660: move the source string and leave the source empty.
void MoveEventString(unsigned char* dest, unsigned char* source) {
    if (dest == source) return;
    ReleaseEventString(dest);
    const std::uint64_t capacity = LoadEventStringWord(source + 0x18);
    if (capacity >= 16) {
        std::memcpy(dest, source, 0x18);
    } else {
        std::memcpy(dest, source, 0x20);
    }
    std::memset(source, 0, 0x20);
    StoreEventStringWord(source + 0x18, 15);
}

// FUN_1406cdfc0: the 0x50-byte prefix blocks at event+0x40 and event+0x90.
void CopyEventPrefix(unsigned char* dest, const unsigned char* source) {
    if (dest == source) return;
    std::memcpy(dest, source, 8);
    CopyEventString(dest + 8, source + 8);
    std::memcpy(dest + 0x28, source + 0x28, 4);
    std::memcpy(dest + 0x30, source + 0x30, 8);
    std::memcpy(dest + 0x38, source + 0x38, 4);
    std::memcpy(dest + 0x40, source + 0x40, 8);
    dest[0x48] = static_cast<unsigned char>((dest[0x48] & 0xC0) | (source[0x48] & 0x3F));
}

}  // namespace

void* __cdecl StandInEventCopyOver(void* survivorVoid, void* sourceVoid) {
    auto* survivor = static_cast<unsigned char*>(survivorVoid);
    auto* source = static_cast<unsigned char*>(sourceVoid);
    if (survivor == nullptr || source == nullptr || survivor == source) return survivor;
    std::memcpy(survivor + 8, source + 8, 0x38);
    CopyEventPrefix(survivor + 0x40, source + 0x40);
    CopyEventPrefix(survivor + 0x90, source + 0x90);
    auto destroyObject = [](void* object) {
        auto destroy =
            reinterpret_cast<void* (__cdecl*)(void*, int)>((*static_cast<void***>(object))[0]);
        destroy(object, 1);
    };
    auto movePointer = [&](std::size_t offset) {
        void* incoming = *reinterpret_cast<void**>(source + offset);
        void* previous = *reinterpret_cast<void**>(survivor + offset);
        if (previous != nullptr) {
            if (offset == 0xF8) {
                DestroyBlockChildren(static_cast<unsigned char*>(previous));
                ::operator delete(previous);
            } else {
                destroyObject(previous);
            }
        }
        *reinterpret_cast<void**>(survivor + offset) = incoming;
        *reinterpret_cast<void**>(source + offset) = nullptr;
    };
    movePointer(0xE0);
    movePointer(0xE8);
    movePointer(0xF0);
    movePointer(0xF8);
    movePointer(0x100);
    const std::size_t arrayVectors[] = {0x108, 0x120, 0x138};
    for (std::size_t offset : arrayVectors) {
        FreeVectorArray(survivor + offset);
        std::memcpy(survivor + offset, source + offset, 3 * sizeof(void*));
        std::memset(source + offset, 0, 3 * sizeof(void*));
    }
    {
        auto** begin = *reinterpret_cast<void***>(survivor + 0x150);
        auto** end = *reinterpret_cast<void***>(survivor + 0x158);
        for (auto** option = begin; begin != nullptr && option < end; ++option) {
            if (*option != nullptr) destroyObject(*option);
        }
        FreeVectorArray(survivor + 0x150);
        std::memcpy(survivor + 0x150, source + 0x150, 3 * sizeof(void*));
        std::memset(source + 0x150, 0, 3 * sizeof(void*));
    }
    std::memcpy(survivor + 0x170, source + 0x170, 4);
    {
        // FUN_1406cd890 copies the embedded MTTH modifier block at +0x168: the entries vector at
        // +0x178 and the base trigger block at +0x190. The surviving block's old entries are
        // released first; the source entries move because the caller destroys the source after.
        auto** entries = *reinterpret_cast<void***>(survivor + 0x178);
        auto** entriesEnd = *reinterpret_cast<void***>(survivor + 0x180);
        for (auto** entry = entries; entries != nullptr && entry < entriesEnd; ++entry) {
            if (*entry == nullptr) continue;
            auto destroy = reinterpret_cast<unsigned char(__cdecl*)(void*, int)>(
                (*static_cast<void***>(*entry))[0]);
            destroy(*entry, 1);
        }
        FreeVectorArray(survivor + 0x178);
        std::memcpy(survivor + 0x178, source + 0x178, 3 * sizeof(void*));
        std::memset(source + 0x178, 0, 3 * sizeof(void*));

        DestroyBlockChildren(survivor + 0x190);
        std::memcpy(survivor + 0x190 + 0x08, source + 0x190 + 0x08, 4);
        std::memcpy(survivor + 0x190 + 0x10, source + 0x190 + 0x10, 3 * sizeof(void*));
        std::memset(source + 0x190 + 0x10, 0, 3 * sizeof(void*));
        std::memcpy(survivor + 0x190 + 0x28, source + 0x190 + 0x28, 4);
        survivor[0x190 + 0x2C] = source[0x190 + 0x2C];
        CopyEventString(survivor + 0x190 + 0x30, source + 0x190 + 0x30);
        std::memcpy(survivor + 0x190 + 0x50, source + 0x190 + 0x50, 4);
        std::memcpy(survivor + 0x190 + 0x58, source + 0x190 + 0x58, 8);
    }
    std::memcpy(survivor + 0x1F0, source + 0x1F0, 4);
    std::memcpy(survivor + 0x1F8, source + 0x1F8, 4);
    for (std::size_t offset = 0x200; offset <= 0x280; offset += 0x20)
        MoveEventString(survivor + offset, source + offset);
    std::memcpy(survivor + 0x2A0, source + 0x2A0, 0x23);
    return survivor;
}

void* __cdecl StandInOptionCtor(void* self, void*, void*, void*) {
    ++g_eventOptionCtors;
    std::memset(self, 0, 0x1B8);
    auto* bytes = static_cast<unsigned char*>(self);
    *reinterpret_cast<void**>(bytes) = g_eventOptionVtableStandIn;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x08) = 0x18E;
    if (g_optionTriggerWordMode == 1)
        *reinterpret_cast<void**>(bytes + 0xA0) = g_effectVtable;
    else if (g_optionTriggerWordMode == 2)
        *reinterpret_cast<void**>(bytes + 0xA0) = nullptr;
    else
        *reinterpret_cast<void**>(bytes + 0xA0) = g_allowBlockVtable;
    *reinterpret_cast<void**>(bytes + 0x100) = g_effectVtable;
    auto* score = bytes + 0x10;
    *reinterpret_cast<void**>(score) = g_decisionScoreVtable;
    *reinterpret_cast<std::uint32_t*>(score + 0x88) = 0x3f800000u;
    *reinterpret_cast<void**>(score + 0x28) = g_allowBlockVtable;
    return self;
}

unsigned char __cdecl StandInOptionDestroy(void* self, int flags) {
    ++g_eventOptionDestroys;
    auto* bytes = static_cast<unsigned char*>(self);
    DestroyBlockChildren(bytes + 0xA0);
    DestroyBlockChildren(bytes + 0x10 + 0x28);
    auto** scoreEntries = *reinterpret_cast<void***>(bytes + 0x10 + 0x10);
    auto** scoreEntriesEnd = *reinterpret_cast<void***>(bytes + 0x10 + 0x18);
    for (auto** entry = scoreEntries; scoreEntries != nullptr && entry < scoreEntriesEnd;
         ++entry) {
        if (*entry == nullptr) continue;
        auto destroy = reinterpret_cast<unsigned char(__cdecl*)(void*, int)>(
            (*static_cast<void***>(*entry))[0]);
        destroy(*entry, 1);
    }
    if (scoreEntries != nullptr) ::operator delete(scoreEntries);
    *reinterpret_cast<void***>(bytes + 0x10 + 0x10) = nullptr;
    *reinterpret_cast<void***>(bytes + 0x10 + 0x18) = nullptr;
    *reinterpret_cast<void***>(bytes + 0x10 + 0x20) = nullptr;
    auto** begin = *reinterpret_cast<void***>(bytes + 0x100 + 0x10);
    auto** end = *reinterpret_cast<void***>(bytes + 0x100 + 0x18);
    for (auto** child = begin; begin != nullptr && child < end; ++child) {
        if (*child == nullptr) continue;
        auto destroy =
            reinterpret_cast<unsigned char(__cdecl*)(void*, int)>((*static_cast<void***>(*child))[0]);
        destroy(*child, 1);
    }
    FreeVectorArray(bytes + 0x100 + 0x10);
    FreeVectorArray(bytes + 0x160);
    if ((flags & 1) != 0) ::operator delete(self);
    return 0;
}

void* __cdecl StandInTextCtor(void* self, void*, void*, void*) {
    ++g_eventTextCtors;
    std::memset(self, 0, 0x90);
    auto* bytes = static_cast<unsigned char*>(self);
    *reinterpret_cast<void**>(bytes) = g_eventTextVtableStandIn;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x08) = 0x18E;
    new (bytes + 0x10) std::string();
    return self;
}

unsigned char __cdecl StandInTextDestroy(void* self, int flags) {
    ++g_eventTextDestroys;
    auto* bytes = static_cast<unsigned char*>(self);
    reinterpret_cast<std::string*>(bytes + 0x10)->~basic_string();
    if ((flags & 1) != 0) ::operator delete(self);
    return 0;
}

void* __cdecl StandInPickerCtor(void* self, void* key) {
    ++g_eventPickerCtors;
    std::memset(self, 0, 0xD0);
    auto* bytes = static_cast<unsigned char*>(self);
    *reinterpret_cast<void**>(bytes) = g_eventPickerVtableStandIn;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x08) = 0x18E;
    new (bytes + 0x10) std::string(*static_cast<std::string*>(key));
    return self;
}

unsigned char __cdecl StandInPickerDestroy(void* self, int flags) {
    ++g_eventPickerDestroys;
    auto* bytes = static_cast<unsigned char*>(self);
    reinterpret_cast<std::string*>(bytes + 0x10)->~basic_string();
    if ((flags & 1) != 0) ::operator delete(self);
    return 0;
}

void* __cdecl StandInEventManager(void*, void*, void*, void*) { return g_eventManagerStorage; }

void* __cdecl TestNamespaceFind(void* manager, void* name) {
    auto* vector = static_cast<unsigned char*>(manager) + 0x10;
    auto** begin = *reinterpret_cast<void***>(vector);
    auto** end = *reinterpret_cast<void***>(vector + 8);
    const auto* wanted = static_cast<std::string*>(name);
    for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
        if (*entry == nullptr) continue;
        if (*reinterpret_cast<std::string*>(*entry) == *wanted) return *entry;
    }
    return nullptr;
}

void __cdecl TestNamespaceInsert(void*, void*) { ++g_eventNamespaceInserts; }

void* __cdecl StandInEventLookup(void* manager, int id) {
    auto* vector = static_cast<unsigned char*>(manager) + 0xD8;
    auto** begin = *reinterpret_cast<void***>(vector);
    auto** end = *reinterpret_cast<void***>(vector + 8);
    for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
        if (*entry == nullptr) continue;
        auto* bytes = static_cast<unsigned char*>(*entry);
        if (*reinterpret_cast<int*>(bytes + 0x14) == id &&
            *reinterpret_cast<int*>(bytes + 0x10) == 0x3D)
            return *entry;
    }
    return nullptr;
}

int g_scheduledCalls = 0;
void* g_scheduledCharacter = nullptr;
void* g_scheduledEvent = nullptr;
void* g_scheduledContext = nullptr;
int g_scheduledDays = -1;

void __cdecl StandInEventSchedule(void* character, void* event, void* context, int days) {
    ++g_scheduledCalls;
    g_scheduledCharacter = character;
    g_scheduledEvent = event;
    g_scheduledContext = context;
    g_scheduledDays = days;
}

void __cdecl StandInEventFire(void* /*manager*/, void* event, void* context, char runImmediate,
                              void* humanRecord, char, unsigned char) {
    ++g_eventFireCalls;
    g_firedEvent = event;
    g_firedContext = context;
    g_firedHumanRecord = humanRecord;
    g_firedScope = context != nullptr
                       ? *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + 0x48)
                       : nullptr;
    auto slot = [context](std::size_t offset) {
        return context != nullptr
                   ? *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + offset)
                   : nullptr;
    };
    g_firedRoot = slot(0xb0);
    g_firedFrom = slot(0xb8);
    g_firedPrev = slot(0xc0);
    auto character = [](void* chain) {
        return chain != nullptr
                   ? *reinterpret_cast<void**>(static_cast<unsigned char*>(chain) + 0x48)
                   : nullptr;
    };
    g_firedRootCharacter = character(g_firedRoot);
    g_firedFromCharacter = character(g_firedFrom);
    g_firedPrevCharacter = character(g_firedPrev);
    g_firedContextTable = slot(0xe8);
    if (context != nullptr) {
        auto* contextBytes = static_cast<unsigned char*>(context);
        g_firedContextSeed = *reinterpret_cast<int*>(contextBytes + 0xd0);
        g_firedContextWordD4 =
            static_cast<int>(*reinterpret_cast<std::uint16_t*>(contextBytes + 0xd4));
        g_firedContextField20 = *reinterpret_cast<void**>(contextBytes + 0x20);
        g_firedContextField28 = *reinterpret_cast<void**>(contextBytes + 0x28);
        g_firedContextField58 = *reinterpret_cast<void**>(contextBytes + 0x58);
        g_firedContextFieldA0 = *reinterpret_cast<void**>(contextBytes + 0xa0);
        g_firedContextCharacter = *reinterpret_cast<void**>(contextBytes + 0x48);
    } else {
        g_firedContextSeed = -1;
        g_firedContextWordD4 = -1;
        g_firedContextField20 = nullptr;
        g_firedContextField28 = nullptr;
        g_firedContextField58 = nullptr;
        g_firedContextFieldA0 = nullptr;
        g_firedContextCharacter = nullptr;
    }
    g_firedFromTable =
        g_firedFrom != nullptr
            ? *reinterpret_cast<void**>(static_cast<unsigned char*>(g_firedFrom) + 0xe8)
            : nullptr;
    g_firedId = event != nullptr ? *reinterpret_cast<int*>(static_cast<unsigned char*>(event) + 0x14)
                                 : -1;

    if (runImmediate != 0 && event != nullptr) {
        auto* immediate = *reinterpret_cast<unsigned char**>(
            static_cast<unsigned char*>(event) + 0xE0);
        if (immediate != nullptr) {
            ++g_immediateRuns;
            if (g_optionEffectRunsOnFire == 0) ++g_immediateRanBeforeOptions;
            auto* block = immediate + 0x100;
            auto walk = reinterpret_cast<void(__cdecl*)(void*, void*)>(
                (*reinterpret_cast<void***>(block))[12]);
            walk(block, context);
        }
    }

    if (g_runOptionEffectsOnFire != 0 && event != nullptr) {
        auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(event) + 0x150);
        auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(event) + 0x158);
        if (begin != nullptr) {
            for (auto** option = begin; option < end; ++option) {
                if (*option == nullptr) continue;
                auto* block = static_cast<unsigned char*>(*option) + 0x100;
                auto walk = reinterpret_cast<void(__cdecl*)(void*, void*)>(
                    (*reinterpret_cast<void***>(block))[12]);
                walk(block, context);
                ++g_optionEffectRunsOnFire;
            }
        }
    }

    if (g_reentrantFire != nullptr) {
        int (*fire)(const char*, void*) = g_reentrantFire;
        fire("good.1", g_firedScope);
    }
}

std::uintptr_t g_mtthEntryVtable[24];
// One stand-in table per scripted_score_value entry class so a wrong per-class vtable id cannot
// silently resolve to the event-time entry table.
std::uintptr_t g_scoreValueEntryVtables[6][24];

void InitMtthEntryVtable(std::uintptr_t (&table)[24]) {
    for (std::uintptr_t& slot : table)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    table[0] = reinterpret_cast<std::uintptr_t>(&StandInMtthEntryDestroy);
    table[6] = reinterpret_cast<std::uintptr_t>(&StandInMtthEntryTrigger);
    table[20] = reinterpret_cast<std::uintptr_t>(&StandInMtthEntryApply);
}

void BuildStandInEventEngine() {
    std::memset(g_eventManagerStorage, 0, sizeof(g_eventManagerStorage));
    for (std::uintptr_t& slot : g_eventVtableStandIn)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_eventVtableStandIn[0] = reinterpret_cast<std::uintptr_t>(&StandInEventDestroy);
    g_eventVtableStandIn[6] = reinterpret_cast<std::uintptr_t>(&StandInEventRegister);
    for (std::uintptr_t& slot : g_eventOptionVtableStandIn)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_eventOptionVtableStandIn[0] = reinterpret_cast<std::uintptr_t>(&StandInOptionDestroy);
    for (std::uintptr_t& slot : g_eventTextVtableStandIn)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_eventTextVtableStandIn[0] = reinterpret_cast<std::uintptr_t>(&StandInTextDestroy);
    for (std::uintptr_t& slot : g_eventPickerVtableStandIn)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_eventPickerVtableStandIn[0] = reinterpret_cast<std::uintptr_t>(&StandInPickerDestroy);
    InitMtthEntryVtable(g_mtthEntryVtable);
    for (auto& table : g_scoreValueEntryVtables) InitMtthEntryVtable(table);
}

int EventVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_eventManagerStorage + 0xD8);
    auto** end = *reinterpret_cast<void***>(g_eventManagerStorage + 0xE0);
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

void* EventVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_eventManagerStorage + 0xD8);
    auto** end = *reinterpret_cast<void***>(g_eventManagerStorage + 0xE0);
    if (begin == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int NamespaceVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_eventManagerStorage + 0x10);
    auto** end = *reinterpret_cast<void***>(g_eventManagerStorage + 0x18);
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

std::string NamespaceNameForId(int id, int& picked) {
    picked = -1;
    auto** begin = *reinterpret_cast<void***>(g_eventManagerStorage + 0x10);
    auto** end = *reinterpret_cast<void***>(g_eventManagerStorage + 0x18);
    if (begin == nullptr) return std::string();
    const int count = static_cast<int>(end - begin);
    for (int index = 0; index < count; ++index) {
        if (begin[index] == nullptr) continue;
        const int base =
            *reinterpret_cast<int*>(static_cast<unsigned char*>(begin[index]) + 0x20);
        if (index < count - 1) {
            const int nextBase = begin[index + 1] != nullptr
                                     ? *reinterpret_cast<int*>(
                                           static_cast<unsigned char*>(begin[index + 1]) + 0x20)
                                     : 0;
            if (base <= id && id < nextBase) {
                picked = index;
                return *reinterpret_cast<std::string*>(begin[index]);
            }
        } else if (base <= id) {
            picked = index;
            return *reinterpret_cast<std::string*>(begin[index]);
        }
    }
    return std::string();
}

int BucketCount(std::size_t offset) {
    auto** begin = *reinterpret_cast<void***>(g_eventManagerStorage + offset);
    auto** end = *reinterpret_cast<void***>(g_eventManagerStorage + offset + 8);
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

void* BucketAt(std::size_t offset, int index) {
    auto** begin = *reinterpret_cast<void***>(g_eventManagerStorage + offset);
    auto** end = *reinterpret_cast<void***>(g_eventManagerStorage + offset + 8);
    if (begin == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int g_eventIndexBuildCalls = 0;

int g_testEventAvailable = 1;
unsigned char __cdecl StandInEventAvailable(void*) { return g_testEventAvailable ? 1 : 0; }
int g_testCourtiersMtthEvents = 1;

void __cdecl StandInEventIndexBuild(void* manager) {
    ++g_eventIndexBuildCalls;
    auto* base = static_cast<unsigned char*>(manager);
    const std::size_t views[] = {0x28, 0x40, 0x58, 0x70, 0x88, 0xA0};
    for (std::size_t offset : views) {
        auto** vector = reinterpret_cast<void***>(base + offset);
        vector[1] = vector[0];  // clear: end = begin
    }
    auto** begin = *reinterpret_cast<void***>(base + 0xD8);
    auto** end = *reinterpret_cast<void***>(base + 0xE0);
    if (begin == nullptr) return;
    for (auto** entry = begin; entry < end;) {
        void* event = *entry;
        if (event == nullptr) {
            ++entry;
            continue;
        }
        auto* bytes = static_cast<unsigned char*>(event);
        if (StandInEventAvailable(event) == 0) {
            ++entry;
            continue;
        }
        if (g_testCourtiersMtthEvents == 0 && (bytes[0x2C1] & 0x01) == 0 &&
            *reinterpret_cast<void**>(bytes + 0x20) == nullptr &&
            *reinterpret_cast<void**>(bytes + 0x28) == nullptr) {
            // Unlink from the manager's owning vector before the destroy: EventShutdown walks the
            // vector and would otherwise destroy the freed object a second time.
            for (auto** move = entry; move + 1 < end; ++move) *move = *(move + 1);
            --end;
            *reinterpret_cast<void***>(base + 0xE0) = end;
            auto destroy = reinterpret_cast<unsigned char(__cdecl*)(void*, int)>(
                (*static_cast<void***>(event))[0]);
            destroy(event, 1);
            continue;  // the shifted slot now holds the next event
        }
        std::size_t bucket = 0;
        if ((bytes[0x2C1] & 0x01) != 0)
            bucket = 0x88;
        else if (*reinterpret_cast<std::int32_t*>(bytes + 0x1F8) == 4)
            bucket = 0x28;
        else if ((bytes[0x2C1] & 0x80) != 0)
            bucket = 0x70;
        else if ((bytes[0x2C2] & 0x08) != 0)
            bucket = 0xA0;
        else if ((bytes[0x2C1] & 0x20) != 0)
            bucket = 0x58;
        else if (*reinterpret_cast<void**>(bytes + 0x20) == nullptr &&
                 *reinterpret_cast<void**>(bytes + 0x28) == nullptr)
            bucket = 0x40;
        else {
            ++entry;
            continue;
        }
        void* value = event;
        TestPushBack(base + bucket, &value);
        ++entry;
    }
}

int g_mtthEntryTriggerCalls = 0;
int g_mtthEntryApplyCalls = 0;

unsigned char __cdecl StandInMtthEntryDestroy(void* self, int flags) {
    auto* bytes = static_cast<unsigned char*>(self);
    DestroyBlockChildren(bytes);
    if ((flags & 1) != 0) ::operator delete(self);
    return 0;
}

unsigned char __cdecl StandInMtthEntryTrigger(void* self, void* context) {
    if (g_tier2FaultScriptedEvaluate) {
        g_tier2FaultScriptedEvaluate = false;
        *reinterpret_cast<volatile int*>(16) = 1;
    }
    ++g_mtthEntryTriggerCalls;
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x18);
    if (begin == nullptr) return 1;
    for (auto** child = begin; child < end; ++child) {
        if (*child == nullptr) continue;
        auto evaluate = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*static_cast<void***>(*child))[6]);
        if (evaluate(*child, context) == 0) return 0;
    }
    return 1;
}

void __cdecl StandInMtthEntryApply(void* self, int* value, unsigned char* keepGoing, void*) {
    ++g_mtthEntryApplyCalls;
    const int factor = *reinterpret_cast<int*>(static_cast<unsigned char*>(self) + 0x60);
    *value = (*value * factor) / 1000;
    if (*value <= 0) *keepGoing = 0;
}

int __cdecl StandInMtthEvaluate(void* base, void* context, int roll) {
    auto* bytes = static_cast<unsigned char*>(base);
    int value = *reinterpret_cast<int*>(bytes + 0x88) * 1000;
    unsigned char keepGoing = 1;
    auto** begin = *reinterpret_cast<void***>(bytes + 0x10);
    auto** end = *reinterpret_cast<void***>(bytes + 0x18);
    if (begin != nullptr) {
        for (auto** entry = begin; entry < end && keepGoing != 0; ++entry) {
            if (*entry == nullptr) continue;
            auto evaluate = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
                (*static_cast<void***>(*entry))[6]);
            if (evaluate(*entry, context) != 0) {
                auto apply = reinterpret_cast<void(__cdecl*)(void*, int*, unsigned char*, void*)>(
                    (*static_cast<void***>(*entry))[20]);
                apply(*entry, &value, &keepGoing, context);
            }
        }
    }
    if (value < 0 && *reinterpret_cast<int*>(bytes + 0x88) > 0) return 1;
    if (value < 1001) return 1000000;
    long long threshold = static_cast<long long>(roll) * 1000000 / (value / 1000);
    if (threshold > 1000000) threshold = 1000000;
    if (threshold < 1) threshold = 1;
    return static_cast<int>(threshold);
}

bool BuildRealMtthEvaluator(void** evaluate, std::uintptr_t* trigger, std::uintptr_t* apply,
                            std::string& reason) {
    reason.clear();
    *evaluate = nullptr;
    *trigger = 0;
    *apply = 0;
    const std::uintptr_t evaluateAddress = ManifestAddress(14880);
    const std::uintptr_t triggerAddress = ManifestAddress(19149);
    const std::uintptr_t entryVtable = ManifestAddress(201101);
    if (evaluateAddress == 0) {
        reason = "id 14880 (FUN_14082E850) did not resolve";
        return false;
    }
    if (triggerAddress == 0) {
        reason = "id 19149 (0x140ACC080) did not resolve";
        return false;
    }
    if (entryVtable == 0) {
        reason = "id 201101 (vtable 0x141072330) did not resolve";
        return false;
    }
    std::uintptr_t applyAddress = 0;
    std::uintptr_t nextSlot = 0;
    if (!ImageBytes(entryVtable + 0xA0, &applyAddress, sizeof(applyAddress))) {
        reason = "vtable slot 0xA0 is not in the image";
        return false;
    }
    if (!ImageBytes(entryVtable + 0xA8, &nextSlot, sizeof(nextSlot)) ||
        nextSlot <= applyAddress) {
        reason = "vtable slot 0xA8 does not bound the apply";
        return false;
    }
    const std::size_t applyExtent = static_cast<std::size_t>(nextSlot - applyAddress);
    std::string copyReason;
    void* copiedEvaluate = CopyImageFunction(evaluateAddress, 337, 0x000, copyReason);
    if (copiedEvaluate == nullptr) {
        reason = "FUN_14082E850: " + copyReason;
        return false;
    }
    void* copiedTrigger = CopyImageFunction(triggerAddress, 256, 0x200, copyReason);
    if (copiedTrigger == nullptr) {
        reason = "0x140ACC080: " + copyReason;
        return false;
    }
    void* copiedApply = CopyImageFunction(applyAddress, applyExtent, 0x300, copyReason);
    if (copiedApply == nullptr) {
        reason = "the factor apply: " + copyReason;
        return false;
    }
    *evaluate = copiedEvaluate;
    *trigger = reinterpret_cast<std::uintptr_t>(copiedTrigger);
    *apply = reinterpret_cast<std::uintptr_t>(copiedApply);
    return true;
}

int VectorCountAt(void* base, std::size_t offset) {
    auto* bytes = static_cast<unsigned char*>(base) + offset;
    auto** begin = *reinterpret_cast<void***>(bytes);
    auto** end = *reinterpret_cast<void***>(bytes + 8);
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

int g_definedTextEvaluateInstalledId = -1;
void* g_definedTextEvaluateDetour = nullptr;
int g_definedTextEvaluateCalls = 0;
int g_definedTextTrampolineIndex = 0;
void* g_definedTextTrampolineProvider = nullptr;
void* g_definedTextTrampolineContext = nullptr;
std::string g_definedTextTrampolineKey;

namespace {
std::string StandInMsString(const void* text) {
    if (text == nullptr) return {};
    const auto* bytes = static_cast<const unsigned char*>(text);
    std::size_t size = 0;
    std::size_t capacity = 0;
    std::memcpy(&size, bytes + 0x10, sizeof(size));
    std::memcpy(&capacity, bytes + 0x18, sizeof(capacity));
    if (size > 4096) return {};
    if (capacity >= 16) {
        const char* data = nullptr;
        std::memcpy(&data, bytes, sizeof(data));
        return data != nullptr ? std::string(data, size) : std::string();
    }
    return size <= 15 ? std::string(reinterpret_cast<const char*>(bytes), size)
                      : std::string();
}
}  // namespace

// The engine's 0x140462F60 transcription for the detour tests: chooses the configured entry
// (g_definedTextTrampolineIndex -1 = fallback) and writes its key into out.
void* __cdecl StandInTrampolineDefinedText(void* provider, void* out, void* context) {
    ++g_definedTextEvaluateCalls;
    g_definedTextTrampolineProvider = provider;
    g_definedTextTrampolineContext = context;
    g_definedTextTrampolineKey.clear();
    if (provider != nullptr) {
        auto* bytes = static_cast<unsigned char*>(provider);
        void* entry = nullptr;
        if (g_definedTextTrampolineIndex < 0) {
            entry = *reinterpret_cast<void**>(bytes + 0x48);
        } else {
            auto** begin = *reinterpret_cast<void***>(bytes + 0x30);
            auto** end = *reinterpret_cast<void***>(bytes + 0x38);
            if (begin != nullptr && end != nullptr &&
                g_definedTextTrampolineIndex < end - begin) {
                entry = begin[g_definedTextTrampolineIndex];
            }
        }
        if (entry != nullptr) {
            g_definedTextTrampolineKey =
                StandInMsString(static_cast<unsigned char*>(entry) + 0x10);
        }
    }
    if (out != nullptr) *static_cast<std::string*>(out) = g_definedTextTrampolineKey;
    return out;
}

bool __cdecl StubInstallById(PluginHandle, std::uint64_t id, void* detour,
                             ck2se::HookHandle* out) {
    g_installedId = static_cast<int>(id);
    const bool creator = id == 19144;
    const bool pump = id == 24172;
    const bool worldCtor = id == 13699;
    const bool definedTextEvaluate = id == 8825;
    const bool dailyUpdate = id == 13736;
    if (dailyUpdate && g_refuseDailyUpdate) return false;
    if (creator) {
        g_creatorInstalledId = static_cast<int>(id);
        g_creatorDetour = detour;
    } else if (id == 9909) {
        g_effectInstalledId = static_cast<int>(id);
        g_effectDetour = detour;
    } else if (pump) {
        g_pumpInstalledId = static_cast<int>(id);
        g_pumpDetour = detour;
    } else if (worldCtor) {
        g_worldCtorInstalledId = static_cast<int>(id);
        g_worldCtorDetour = detour;
    } else if (definedTextEvaluate) {
        g_definedTextEvaluateInstalledId = static_cast<int>(id);
        g_definedTextEvaluateDetour = detour;
    } else if (dailyUpdate) {
        g_dailyUpdateInstalledId = static_cast<int>(id);
        g_dailyUpdateDetour = detour;
    }
    if (out != nullptr) {
        *out = ck2se::HookHandle{};
        out->target = worldCtor ? reinterpret_cast<void*>(&StandInWorldCtor)
                      : definedTextEvaluate ? reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x140462F60))
                      : dailyUpdate ? reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x140788A10))
                      : creator ? reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x140ACB4A0))
                                : reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x140544C50));
        out->detour = detour;
        out->trampoline = worldCtor ? reinterpret_cast<void*>(&StandInTrampolineWorldCtor)
                           : definedTextEvaluate ? reinterpret_cast<void*>(&StandInTrampolineDefinedText)
                           : dailyUpdate ? reinterpret_cast<void*>(&StandInTrampolineDailyUpdate)
                           : pump ? reinterpret_cast<void*>(&StandInTrampolinePump)
                                  : creator ? reinterpret_cast<void*>(&StandInTrampolineCreator)
                                            : reinterpret_cast<void*>(&StandInTrampolineEffect);
        out->id = id;
        out->token = 1;
    }
    return true;
}

bool __cdecl StubUninstall(PluginHandle, const ck2se::HookHandle*) { return true; }

bool __cdecl StubInstallByAddress(PluginHandle, void*, void*, ck2se::HookHandle*) { return false; }

}  // namespace ck2net_test
