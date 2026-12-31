// The sprite declaration queue: record/refuse/rollback, HasSprite, the one-line refusals and
// the content-window handoff that runs even for a sprite-only mod.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

bool LoggedLine(const std::string& needle) {
    for (const std::string& line : g_pluginLog) {
        if (line.find(needle) != std::string::npos) return true;
    }
    return false;
}

}  // namespace

void RunSpriteTests(HMODULE module) {
    std::printf("\n[sprites: declaration queue, rules, rollback and the worker handoff]\n");

    using DeclareSpriteFn = int (*)(const char*, const char*, const char*, int, int, int, int, int,
                                    int, int, int, int);
    using NameFn = int (*)(const char*);
    using CountFn = int (*)();

    auto declareSprite = reinterpret_cast<DeclareSpriteFn>(
        GetProcAddress(module, "Ck2NetTest_DeclareSprite"));
    auto hasSprite = reinterpret_cast<NameFn>(GetProcAddress(module, "Ck2NetTest_HasSprite"));
    auto pendingCount = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_SpritePendingCount"));
    auto workerCount = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_SpriteWorkerCount"));
    auto markSprites = reinterpret_cast<CountFn>(
        GetProcAddress(module, "Ck2NetTest_ContentMarkSprites"));
    auto rollbackTo = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_SpriteRollbackTo"));
    auto applyContent = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    auto resetApplied = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetContentApplied"));
    auto clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    Check(declareSprite != nullptr && hasSprite != nullptr && pendingCount != nullptr &&
              workerCount != nullptr && markSprites != nullptr && rollbackTo != nullptr &&
              applyContent != nullptr && resetApplied != nullptr && clearPending != nullptr,
          "the sprite seams are exported");
    if (declareSprite == nullptr || hasSprite == nullptr || pendingCount == nullptr ||
        workerCount == nullptr || markSprites == nullptr || rollbackTo == nullptr ||
        applyContent == nullptr || resetApplied == nullptr || clearPending == nullptr)
        return;

    const int size = 32;
    const int version = 1;
    auto declare = [&](const char* modId, const char* name, const char* source, int optionsSize,
                       int optionsVersion, int flags, int loopCount, int transformKind,
                       int reserved, int inConfigure) {
        return declareSprite(modId, name, source, optionsSize, optionsVersion, flags, loopCount,
                             transformKind, 0, 0, reserved, inConfigure);
    };
    auto declareValid = [&](const char* modId, const char* name, const char* source) {
        return declare(modId, name, source, size, version, 1, -1, 0, 0, 1);
    };

    clearPending();
    resetApplied();

    // ---- record: mixed-case GFX names and the backslash normalisation ----
    {
        const std::size_t beforeLog = g_pluginLog.size();
        Check(declareValid("spritemod", "GFX_evt_Test", "gfx/event/test.png") == 1,
              "GFX_evt_Test records a declaration");
        Check(pendingCount() == 1 && markSprites() == 1,
              "the pending queue and the content mark carry the sprite");
        Check(hasSprite("GFX_evt_Test") == 1, "HasSprite answers 1 while pending");
        Check(hasSprite("GFX_absent") == 0, "HasSprite answers 0 for an absent name");
        Check(g_pluginLog.size() == beforeLog + 1 &&
                  LoggedLine("sprite 'GFX_evt_Test' (mod 'spritemod'): recorded for the content "
                             "window (source 'gfx/event/test.png')"),
              "a recorded declaration logs one line");

        Check(declareValid("spritemod", "evt_plain", "gfx\\event\\plain.png") == 1,
              "a second sprite records");
        Check(LoggedLine("sprite 'evt_plain' (mod 'spritemod'): recorded for the content window "
                         "(source 'gfx/event/plain.png')"),
              "the source backslash is normalised to a forward slash in the log");
        Check(hasSprite("evt_plain") == 1, "HasSprite answers 1 for the second pending sprite");

        std::string longest(511, 'a');
        Check(declareValid("spritemod", longest.c_str(), "gfx/a.png") == 1,
              "a 511-byte name records");
        std::string tooLong(512, 'a');
        const std::size_t refusedLog = g_pluginLog.size();
        Check(declareValid("spritemod", tooLong.c_str(), "gfx/a.png") == 0,
              "a 512-byte name is refused");
        Check(g_pluginLog.size() == refusedLog + 1 && hasSprite(tooLong.c_str()) == 0,
              "the 512-byte name refusal is one line and the name is not pending");
    }

    // ---- refusals: every one is 0, one log line, and nothing queued ----
    auto expectRefusal = [&](const char* name, const char* needled, auto&& call, const char* what) {
        const int before = pendingCount();
        const std::size_t beforeLog = g_pluginLog.size();
        const int result = call();
        Check(result == 0 && pendingCount() == before,
              (std::string(what) + " is refused with nothing queued").c_str());
        Check(g_pluginLog.size() == beforeLog + 1 && LoggedLine(needled),
              (std::string(what) + " logs one line: " + needled).c_str());
        if (name != nullptr && name[0] != '\0')
            Check(hasSprite(name) == 0,
                  (std::string(what) + " leaves HasSprite at 0").c_str());
    };

    expectRefusal("GFX_bad_space", "the name has a character outside printable ASCII",
                  [&] { return declareValid("spritemod", "GFX bad", "gfx/a.png"); },
                  "a name with a space");
    expectRefusal("GFX_bad_slash", "the name contains a path separator",
                  [&] { return declareValid("spritemod", "a/b", "gfx/a.png"); },
                  "a name with '/'");
    expectRefusal("GFX_bad_backslash", "the name contains a path separator",
                  [&] { return declareValid("spritemod", "a\\b", "gfx/a.png"); },
                  "a name with '\\'");
    expectRefusal("GFX_bad_source", "the source is missing",
                  [&] { return declareValid("spritemod", "GFX_bad_source", ""); },
                  "an empty source");
    expectRefusal("GFX_bad_drive", "is rooted (drive letter)",
                  [&] { return declareValid("spritemod", "GFX_bad_drive", "C:/x.png"); },
                  "a drive-rooted source");
    expectRefusal("GFX_bad_absolute", "is rooted (leading separator)",
                  [&] { return declareValid("spritemod", "GFX_bad_absolute", "/abs.png"); },
                  "a leading-separator source");
    expectRefusal("GFX_bad_parent", "has a '..' segment",
                  [&] { return declareValid("spritemod", "GFX_bad_parent", "a/../b.png"); },
                  "a '..' source");
    expectRefusal("GFX_bad_control", "has a control character",
                  [&] { return declareValid("spritemod", "GFX_bad_control", "a\nb.png"); },
                  "a control-character source");

    expectRefusal("GFX_outside", "declared outside a mod's Configure",
                  [&] {
                      return declare("spritemod", "GFX_outside", "gfx/a.png", size, version, 1, -1,
                                     0, 0, 0);
                  },
                  "a declaration outside Configure");
    expectRefusal("GFX_nomod", "without a mod",
                  [&] { return declareValid("", "GFX_nomod", "gfx/a.png"); },
                  "a declaration without a mod");
    expectRefusal("", "without a name",
                  [&] { return declareValid("spritemod", "", "gfx/a.png"); },
                  "a declaration without a name");
    expectRefusal("GFX_nullopts", "the options block is missing",
                  [&] {
                      return declare("spritemod", "GFX_nullopts", "gfx/a.png", -1, version, 1, -1,
                                     0, 0, 1);
                  },
                  "a null options block");
    expectRefusal("GFX_shortopts", "the options block is 16 bytes, need at least 32",
                  [&] {
                      return declare("spritemod", "GFX_shortopts", "gfx/a.png", 16, version, 1, -1,
                                     0, 0, 1);
                  },
                  "a short options block");
    expectRefusal("GFX_badversion", "options version 2 is not supported",
                  [&] {
                      return declare("spritemod", "GFX_badversion", "gfx/a.png", size, 2, 1, -1,
                                     0, 0, 1);
                  },
                  "an unknown options version");
    expectRefusal("GFX_badtransform", "transformKind 1 is not carried",
                  [&] {
                      return declare("spritemod", "GFX_badtransform", "gfx/a.png", size, version, 1,
                                     -1, 1, 0, 1);
                  },
                  "an unknown transformKind");
    expectRefusal("GFX_badloop", "loop count -2 is below -1",
                  [&] {
                      return declare("spritemod", "GFX_badloop", "gfx/a.png", size, version, 1, -2,
                                     0, 0, 1);
                  },
                  "a loop count below -1");
    expectRefusal("GFX_badflags", "is negative with the loop flag set",
                  [&] {
                      return declare("spritemod", "GFX_badflags", "gfx/a.png", size, version, 3, -1,
                                     0, 0, 1);
                  },
                  "a negative loop count with the loop flag");
    expectRefusal("GFX_badreserved", "the options reserved word is not zero",
                  [&] {
                      return declare("spritemod", "GFX_badreserved", "gfx/a.png", size, version, 1,
                                     -1, 0, 1, 1);
                  },
                  "a non-zero reserved word");

    // ---- rollback through the ContentPendingMark hook ----
    {
        clearPending();
        resetApplied();
        Check(declareValid("spritemod", "GFX_roll_one", "gfx/one.png") == 1 &&
                  declareValid("spritemod", "GFX_roll_two", "gfx/two.png") == 1,
              "two sprites record for the rollback check");
        Check(pendingCount() == 2 && markSprites() == 2,
              "the content mark carries both sprites");
        Check(rollbackTo(0) == 2, "ContentPendingRollback drops both sprite records");
        Check(pendingCount() == 0 && markSprites() == 0 && hasSprite("GFX_roll_one") == 0 &&
                  hasSprite("GFX_roll_two") == 0,
              "a rolled-back declaration is gone and HasSprite answers 0");
    }

    // ---- apply gating: a sprite-only mod runs the content window and hands to the worker ----
    {
        clearPending();
        resetApplied();
        Check(declareValid("spritemod", "GFX_worker_one", "gfx/event/one.png") == 1,
              "a sprite-only mod records its declaration");
        Check(workerCount() == 0, "nothing is handed to the worker before the content window");
        const std::size_t beforeLog = g_pluginLog.size();
        applyContent();
        Check(workerCount() == 1,
              "the sprite-only content window runs and hands the declaration to the worker");
        Check(g_pluginLog.size() >= beforeLog + 1 &&
                  LoggedLine("sprite 'GFX_worker_one' (mod 'spritemod'): handed to the worker "
                             "(source 'gfx/event/one.png')"),
              "the worker handoff logs one line per declaration");
        Check(hasSprite("GFX_worker_one") == 1,
              "HasSprite still answers 1 once the declaration is queued for the worker");
    }

    clearPending();
    resetApplied();
}

}  // namespace ck2net_test
