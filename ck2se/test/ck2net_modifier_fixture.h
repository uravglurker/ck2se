
#ifndef CK2NET_MODIFIER_FIXTURE_H
#define CK2NET_MODIFIER_FIXTURE_H

namespace ck2net_test
{
    void* ModifierFixtureCharacter();

    void ModifierFixtureReset();
    int ModifierFixtureCount();

    void* ModifierFixtureManager();
    void* ModifierFixtureFind();
    void* ModifierFixtureAdd();
    void* ModifierFixtureRemove();

    void* ModifierFixtureAddVtable();
    void* ModifierFixtureRemoveVtable();

    void ModifierFixtureSetManagerMissing(bool missing);
    bool ModifierFixtureManagerMissing();

    void ModifierFixtureSetVtableMismatch(bool mismatch);

    // The character dirty flush (0x1401B8100) the faulted modifier invalidation entry calls.
    void* ModifierFixtureFlush();
    void ModifierFixtureSetFlushMissing(bool missing);
    bool ModifierFixtureFlushMissing();
    void ModifierFixtureResetFlush();
    int ModifierFixtureFlushCalls();
    void* ModifierFixtureFlushCharacter();

    // The two bytes InvalidateModifiers writes: record+0xd6d and character+0x1c8.
    unsigned char ModifierFixtureStaleByte();
    void ModifierFixtureSetStaleByte(unsigned char value);
    unsigned char ModifierFixtureCompanionByte();
}

#endif
