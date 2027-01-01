// The modifier provider entry (ABI 214): one provider a mod registers at Configure, filed in
// the registry ck2net_modifier_provider.h keeps for the character recalculation.

#include "ck2net_internal.h"

namespace ck2net_internal {

unsigned char __cdecl TableRegisterModifierProvider(const char* id, void* body, void* state) {
    if (g_currentMod[0] == '\0') {
        Log(2, "modifier provider '%s' registered outside a mod's Configure - refused",
            id != nullptr ? id : "?");
        return 0;
    }
    const char* problem = ck2net::KeyTextProblem(id);
    if (problem != nullptr) {
        Log(2, "modifier provider '%s' (mod '%s') is not a usable provider id: it %s", id,
            g_currentMod, problem);
        return 0;
    }
    if (body == nullptr) {
        Log(2, "modifier provider '%s' (mod '%s') has no body - refused", id, g_currentMod);
        return 0;
    }

    const int registered = Ck2NetModifierProvider_Register(g_currentMod, id, body, state);
    if (registered == CK2NET_MODIFIER_PROVIDER_DUPLICATE) {
        Log(2, "modifier provider '%s' (mod '%s') refused: this mod already registered a "
               "provider under that id - the first registration wins",
            id, g_currentMod);
        return 0;
    }
    if (registered != CK2NET_MODIFIER_PROVIDER_REGISTERED) {
        Log(2, "modifier provider '%s' (mod '%s') refused: the provider table is full (%d)",
            id, g_currentMod, CK2NET_MODIFIER_PROVIDER_MAX);
        return 0;
    }
    Log(0, "modifier provider '%s' registered (mod '%s')", id, g_currentMod);
    return 1;
}

}  // namespace ck2net_internal
