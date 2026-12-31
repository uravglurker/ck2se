// The daily update detour the timed flag sweep rides on (FUN_140788a10, CK2AL id 13736).
#include "ck2net_internal.h"

namespace ck2net_internal {

void __cdecl DailyUpdateDetour(void* world) {
    ck2net::SweepTimedFlags();
    using DailyUpdateFn = void(__cdecl*)(void*);
    DailyUpdateFn original = ck2se::hook_original<DailyUpdateFn>(g_dailyUpdateHook);
    if (original != nullptr) original(world);
}

bool InstallDailyUpdateHook() {
    if (ck2net::TimedFlagsHookInstalled()) return true;
    std::uintptr_t address = 0;
    if (!ResolveId(kIdDailyUpdate, "the world day update (timed character flags)", address))
        return false;
    if (g_trampoline == nullptr || g_trampoline->InstallByID == nullptr ||
        !g_trampoline->InstallByID(g_handle, kIdDailyUpdate,
                                   reinterpret_cast<void*>(&DailyUpdateDetour),
                                   &g_dailyUpdateHook)) {
        Log(2, "the daily update detour at id %llu (0x140788a10) was refused - timed character "
               "flags are inert: a future deadline would never clear",
            static_cast<unsigned long long>(kIdDailyUpdate));
        return false;
    }
    ck2net::TimedFlagsSetHookInstalled(true);
    Log(0, "detour installed: daily update 0x%llx (id %llu), trampoline %p",
        static_cast<unsigned long long>(address),
        static_cast<unsigned long long>(kIdDailyUpdate), g_dailyUpdateHook.trampoline);
    return true;
}

}  // namespace ck2net_internal
