#include "ck2net_modifier_fixture.h"

#include "ck2net_character.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace ck2net_test
{
namespace
{
    struct ModifierFixture
    {
        void* addVtable[15];
        void* removeVtable[15];
        alignas(16) unsigned char character[0x200];
        alignas(16) unsigned char record[0x1000];
        void* entries[8];
        int flushCalls;
        void* flushCharacter;
        unsigned char manager;
        unsigned char definitionA;
        unsigned char definitionB;
        unsigned char marker;
    };

    bool g_managerMissing = false;
    bool g_vtableMismatch = false;
    bool g_flushMissing = false;

    void* const kAddExecuteAddress = reinterpret_cast<void*>(0x140566A10);
    void* const kRemoveExecuteAddress = reinterpret_cast<void*>(0x140568BB0);

    ModifierFixture* Fixture();

    int Count()
    {
        int count = 0;
        std::memcpy(&count, Fixture()->record + 0x9f0, sizeof(count));
        return count;
    }

    void SetCount(int count)
    {
        std::memcpy(Fixture()->record + 0x9f0, &count, sizeof(count));
    }

    void* __cdecl StandInManager(void*, void*, void*, void*)
    {
        return &Fixture()->manager;
    }

    void* __cdecl StandInFind(void*, const void* name)
    {
        if (name == nullptr)
            return nullptr;
        const std::string& key = *static_cast<const std::string*>(name);
        if (key == "student_of_strategy")
            return &Fixture()->definitionA;
        if (key == "planning_claimant_adventure")
            return &Fixture()->definitionB;
        return nullptr;
    }

    void __cdecl StandInAdd(void*, const void* name, int days, unsigned char hidden,
                            unsigned char inherit, unsigned char)
    {
        void* definition = StandInFind(nullptr, name);
        if (definition == nullptr)
            return;
        const int count = Count();
        for (int index = 0; index < count && index < 8; ++index)
        {
            auto* entry = static_cast<unsigned char*>(Fixture()->entries[index]);
            void* held = nullptr;
            std::memcpy(&held, entry + 0x10, sizeof(held));
            if (held == definition)
            {
                std::memcpy(entry + 0x18, &days, sizeof(days));
                return;
            }
        }
        if (count >= 8)
            return;
        auto* entry = new unsigned char[0x20];
        std::memset(entry, 0, 0x20);
        std::memcpy(entry + 0x10, &definition, sizeof(definition));
        std::memcpy(entry + 0x18, &days, sizeof(days));
        entry[0x1c] = inherit;
        entry[0x1d] = hidden;
        Fixture()->entries[count] = entry;
        SetCount(count + 1);
    }

    void __cdecl StandInRemove(void*, void* definition)
    {
        int count = Count();
        for (int index = count - 1; index >= 0 && index < 8; --index)
        {
            auto* entry = static_cast<unsigned char*>(Fixture()->entries[index]);
            void* held = nullptr;
            std::memcpy(&held, entry + 0x10, sizeof(held));
            if (held != definition)
                continue;
            Fixture()->entries[index] = Fixture()->entries[count - 1];
            Fixture()->entries[count - 1] = nullptr;
            delete[] entry;
            --count;
        }
        SetCount(count);
    }

    unsigned char __cdecl StandInFlush(void* character)
    {
        ModifierFixture* fixture = Fixture();
        ++fixture->flushCalls;
        fixture->flushCharacter = character;
        return 1;
    }

    ModifierFixture* Fixture()
    {
        static ModifierFixture* fixture = nullptr;
        if (fixture != nullptr)
            return fixture;
        fixture = new ModifierFixture();
        std::memset(fixture, 0, sizeof(*fixture));
        for (int slot = 0; slot < 15; ++slot)
        {
            fixture->addVtable[slot] = &fixture->marker;
            fixture->removeVtable[slot] = &fixture->marker;
        }
        fixture->addVtable[12] = g_vtableMismatch ? reinterpret_cast<void*>(&StandInAdd)
                                                  : kAddExecuteAddress;
        fixture->removeVtable[12] = kRemoveExecuteAddress;
        return fixture;
    }
}

void* ModifierFixtureCharacter()
{
    return Fixture()->character;
}

void ModifierFixtureReset()
{
    ModifierFixture* fixture = Fixture();
    const int count = Count();
    for (int index = 0; index < count && index < 8; ++index)
    {
        delete[] static_cast<unsigned char*>(fixture->entries[index]);
        fixture->entries[index] = nullptr;
    }
    std::memset(fixture->character, 0, sizeof(fixture->character));
    std::memset(fixture->record, 0, sizeof(fixture->record));
    fixture->character[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
    void* record = fixture->record;
    std::memcpy(fixture->character + ck2net::kCharacterRecordOffset, &record, sizeof(record));
    void* entries = fixture->entries;
    std::memcpy(fixture->record + 0x9e4, &entries, sizeof(entries));
    int capacity = 8;
    std::memcpy(fixture->record + 0x9ec, &capacity, sizeof(capacity));
    SetCount(0);
}

int ModifierFixtureCount()
{
    return Count();
}

void* ModifierFixtureManager()
{
    return reinterpret_cast<void*>(&StandInManager);
}

void* ModifierFixtureFind()
{
    return reinterpret_cast<void*>(&StandInFind);
}

void* ModifierFixtureAdd()
{
    return reinterpret_cast<void*>(&StandInAdd);
}

void* ModifierFixtureRemove()
{
    return reinterpret_cast<void*>(&StandInRemove);
}

void* ModifierFixtureAddVtable()
{
    return Fixture()->addVtable;
}

void* ModifierFixtureRemoveVtable()
{
    return Fixture()->removeVtable;
}

void ModifierFixtureSetManagerMissing(bool missing)
{
    g_managerMissing = missing;
}

bool ModifierFixtureManagerMissing()
{
    return g_managerMissing;
}

void ModifierFixtureSetVtableMismatch(bool mismatch)
{
    g_vtableMismatch = mismatch;
    Fixture()->addVtable[12] = mismatch ? reinterpret_cast<void*>(&StandInAdd) : kAddExecuteAddress;
}

void* ModifierFixtureFlush()
{
    return reinterpret_cast<void*>(&StandInFlush);
}

void ModifierFixtureSetFlushMissing(bool missing)
{
    g_flushMissing = missing;
}

bool ModifierFixtureFlushMissing()
{
    return g_flushMissing;
}

void ModifierFixtureResetFlush()
{
    Fixture()->flushCalls = 0;
    Fixture()->flushCharacter = nullptr;
}

int ModifierFixtureFlushCalls()
{
    return Fixture()->flushCalls;
}

void* ModifierFixtureFlushCharacter()
{
    return Fixture()->flushCharacter;
}

unsigned char ModifierFixtureStaleByte()
{
    return Fixture()->record[0xd6d];
}

void ModifierFixtureSetStaleByte(unsigned char value)
{
    Fixture()->record[0xd6d] = value;
}

unsigned char ModifierFixtureCompanionByte()
{
    return Fixture()->character[0x1c8];
}
}
