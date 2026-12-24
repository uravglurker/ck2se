#include "registry_gate.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const char* what) {
    ++g_checks;
    if (condition) {
        std::printf("  ok    %s\n", what);
    } else {
        ++g_failures;
        std::printf("  FAIL  %s\n", what);
    }
}

using ck2se::RegistrySignal;

RegistrySignal ReadySignal() {
    RegistrySignal signal;
    signal.lock = 0;
    signal.ready = 1;
    signal.mainCall = 1;
    signal.bucketA = 0x1000;
    signal.bucketB = 0x2000;
    signal.nameMap = 0x3000;
    return signal;
}

void RunSignalTests() {
    std::printf("\n[signal: all six conditions]\n");

    Check(ck2se::RegistrySignalReady(ReadySignal()), "all six conditions hold -> ready");
    Check(std::strcmp(ck2se::RegistrySignalUnmet(ReadySignal()), "ready") == 0,
          "a ready signal names no unmet condition");

    struct Case {
        const char* name;
        RegistrySignal signal;
        const char* unmet;
    };

    RegistrySignal lockHeld = ReadySignal();
    lockHeld.lock = 1;
    RegistrySignal notReady = ReadySignal();
    notReady.ready = 0;
    RegistrySignal notMain = ReadySignal();
    notMain.mainCall = 0;
    RegistrySignal noBucketA = ReadySignal();
    noBucketA.bucketA = 0;
    RegistrySignal noBucketB = ReadySignal();
    noBucketB.bucketB = 0;
    RegistrySignal noNameMap = ReadySignal();
    noNameMap.nameMap = 0;

    const Case cases[] = {
        {"the spinlock is held", lockHeld, "spinlock is held"},
        {"the ready flag is clear", notReady, "ready flag is clear"},
        {"the main-call marker is not 1", notMain, "main-call marker"},
        {"the first bucket array is null", noBucketA, "first bucket array"},
        {"the second bucket array is null", noBucketB, "second bucket array"},
        {"the name map is null", noNameMap, "name map"},
    };

    for (const Case& item : cases) {
        Check(!ck2se::RegistrySignalReady(item.signal), item.name);
        Check(std::strstr(ck2se::RegistrySignalUnmet(item.signal), item.unmet) != nullptr,
              "the unmet condition names the right field");
    }

    RegistrySignal held = ReadySignal();
    held.lock = 1;
    Check(std::strstr(ck2se::RegistrySignalUnmet(held), "spinlock") != nullptr,
          "a held lock is the first unmet condition even with the tables published");
}

void RunProductionReadTests() {
    std::printf("\n[production read: this image has no game globals]\n");

    const RegistrySignal signal = ck2se::ReadGameRegistrySignal(nullptr);
    Check(!ck2se::RegistrySignalReady(signal),
          "this process is not the game: the signal reads not ready");
    Check(!ck2se::RegistryTableReadyNow(), "the one-shot read agrees, and does not fault");
    Check(std::strcmp(ck2se::RegistrySignalUnmet(signal), "ready") != 0,
          "the unmet condition is available for the core's one line");
}

}  // namespace

int wmain() {
    RunSignalTests();
    RunProductionReadTests();

    std::printf("\n%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 6;
}
