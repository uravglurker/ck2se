// The modifier fixture: a stand-in character and engine that prove the four modifier entries
// without the game.

#ifndef CK2NET_MODIFIER_FIXTURE_H
#define CK2NET_MODIFIER_FIXTURE_H

#include "ck2net_modifier.h"

namespace ck2net
{
    // Runs every case and answers the number that failed; binds the stand-in engine on success.
    int RunModifierFixtureCheck(void (*report)(const char* what, int ok));

    // The stand-in character the run left in place; the harness passes it as its handle.
    void* ModifierFixtureCharacter();
}

#endif
