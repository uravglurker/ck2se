// ck2net fixture: a stand-in for a native NuGet dependency (e_sqlite3 and friends). Not
// shipped anywhere. One process-wide counter is the proof of one copy: a second loaded
// image has its own, so the count would fall short.
#include <windows.h>

namespace
{
    volatile LONG g_calls = 0;
}

extern "C" __declspec(dllexport) int __cdecl ck2net_standin_bump(void)
{
    return static_cast<int>(InterlockedIncrement(&g_calls));
}

extern "C" __declspec(dllexport) int __cdecl ck2net_standin_calls(void)
{
    return static_cast<int>(InterlockedCompareExchange(&g_calls, 0, 0));
}
