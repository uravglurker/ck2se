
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
}

#endif
