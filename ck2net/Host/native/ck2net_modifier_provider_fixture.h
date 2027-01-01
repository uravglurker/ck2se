// The modifier provider fixture: the provider registry, enumerated and called the way the
// character recalculation will call it, without the game.

#ifndef CK2NET_MODIFIER_PROVIDER_FIXTURE_H
#define CK2NET_MODIFIER_PROVIDER_FIXTURE_H

namespace ck2net
{
    // Runs every case and answers the number that failed.
    int RunModifierProviderFixtureCheck(void (*report)(const char* what, int ok));
}

#endif // CK2NET_MODIFIER_PROVIDER_FIXTURE_H
