// The modifier invalidation fixture: a stand-in character record and dirty flush that prove
// the stale bit, the companion byte and the flush call without the game.

#ifndef CK2NET_MODIFIER_INVALIDATE_FIXTURE_H
#define CK2NET_MODIFIER_INVALIDATE_FIXTURE_H

#include "ck2net_modifier_invalidate.h"

namespace ck2net
{
    // Runs every case and answers the number that failed.
    int RunModifierInvalidateFixtureCheck(void (*report)(const char* what, int ok));
}

#endif // CK2NET_MODIFIER_INVALIDATE_FIXTURE_H
