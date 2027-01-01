// The modifier source fixture: a stand-in character record and modifier block engine that
// prove the source block materialisation without the game.

#ifndef CK2NET_MODIFIER_SOURCE_FIXTURE_H
#define CK2NET_MODIFIER_SOURCE_FIXTURE_H

#include "ck2net_modifier_source.h"

namespace ck2net
{
    // Runs every case and answers the number that failed.
    int RunModifierSourceFixtureCheck(void (*report)(const char* what, int ok));
}

#endif // CK2NET_MODIFIER_SOURCE_FIXTURE_H
