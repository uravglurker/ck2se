// Game-free core tests for CK2KEYBIND: chord grammar, action table shape, effective
// chords, override/persistence model, conflicts, custom actions, capture and dispatch.
#include "ck2keybind_abi.h"
#include "ck2keybind_core.h"
#include "ck2keybind_store.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <set>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace ck2keybind;

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const char* description) {
    ++g_checks;
    if (condition) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s\n", description);
    }
}

std::vector<std::string> g_logs;

void TestLogSink(std::uint32_t, const char* text) {
    if (text != nullptr) g_logs.emplace_back(text);
}

void ClearLogs() { g_logs.clear(); }

bool HasLog(const std::string& needle) {
    for (const std::string& line : g_logs) {
        if (line.find(needle) != std::string::npos) return true;
    }
    return false;
}

int CountLogs(const std::string& needle) {
    int count = 0;
    for (const std::string& line : g_logs) {
        if (line.find(needle) != std::string::npos) ++count;
    }
    return count;
}

KeyChord ChordOf(const char* text) {
    const ParseResult parsed = ParseChord(text);
    Check(parsed.result == kCk2KeybindResult_Ok, (std::string("chord parses: ") + text).c_str());
    return parsed.chord;
}

void ExpectChordError(const char* text, const char* expected, const char* description) {
    const ParseResult parsed = ParseChord(text);
    Check(parsed.result == kCk2KeybindResult_InvalidChord && parsed.error == expected,
          description);
    if (!(parsed.result == kCk2KeybindResult_InvalidChord && parsed.error == expected)) {
        std::printf("       got result %u error '%s'\n", parsed.result, parsed.error.c_str());
    }
}

void TestChordGrammar() {
    ClearLogs();
    {
        const ParseResult empty = ParseChord("");
        Check(empty.result == kCk2KeybindResult_Ok && empty.chord.IsEmpty() &&
                  empty.canonical.empty(),
              "grammar: empty string is a valid unbound chord");
    }
    const char* canonical[] = {
        "A",          "Z",          "0",        "9",          "ESCAPE",      "ENTER",
        "SPACE",      "TAB",        "BACKSPACE", "DEL",       "INSERT",      "HOME",
        "END",        "PAGE_UP",    "PAGE_DOWN", "LEFT",      "RIGHT",       "UP",
        "DOWN",       "F1",         "F12",      "KP_ENTER",   "MINUS",       "EQUALS",
        "LEFT_BRACKET", "RIGHT_BRACKET", "BACKSLASH", "SEMICOLON", "APOSTROPHE", "GRAVE",
        "COMMA",      "PERIOD",     "SLASH",    "SHIFT+V",    "CTRL+V",      "ALT+Q",
        "CTRL+ALT+SHIFT+W", "CTRL+SHIFT+X", "ALT+SHIFT+F5",
    };
    bool allRoundTrip = true;
    for (const char* text : canonical) {
        const ParseResult parsed = ParseChord(text);
        if (parsed.result != kCk2KeybindResult_Ok || parsed.canonical != text ||
            FormatChord(parsed.chord) != text) {
            allRoundTrip = false;
            std::printf("       round-trip failed for '%s' -> '%s'\n", text,
                        parsed.canonical.c_str());
        }
        std::string error;
        if (ValidateChord(parsed.chord, &error) != kCk2KeybindResult_Ok) allRoundTrip = false;
    }
    Check(allRoundTrip, "grammar: every canonical form round-trips and validates");

    const ParseResult v = ParseChord("V");
    const ParseResult shiftV = ParseChord("SHIFT+V");
    Check(v.result == kCk2KeybindResult_Ok && shiftV.result == kCk2KeybindResult_Ok &&
              v.chord != shiftV.chord && v.canonical != shiftV.canonical,
          "grammar: SHIFT+V != V");

    Check(ChordOf("ESCAPE").scancode == 41, "grammar: ESCAPE is scancode 41");
    Check(ChordOf("ENTER").scancode == 40, "grammar: ENTER is scancode 40");
    Check(ChordOf("TAB").scancode == 43, "grammar: TAB is scancode 43");
    Check(ChordOf("BACKSPACE").scancode == 42, "grammar: BACKSPACE is scancode 42");
    Check(ChordOf("SPACE").scancode == 44, "grammar: SPACE is scancode 44");
    Check(ChordOf("F1").scancode == 58 && ChordOf("F12").scancode == 69,
          "grammar: F1..F12 are scancodes 58..69");
    Check(ChordOf("F10").scancode == 67, "grammar: F10 is scancode 67");
    Check(ChordOf("RIGHT").scancode == 79 && ChordOf("LEFT").scancode == 80 &&
              ChordOf("DOWN").scancode == 81 && ChordOf("UP").scancode == 82,
          "grammar: arrows are scancodes 79..82");
    Check(ChordOf("A").scancode == 4 && ChordOf("D").scancode == 7 &&
              ChordOf("W").scancode == 26 && ChordOf("S").scancode == 22,
          "grammar: letter scancodes match the wasd table");
    Check(ChordOf("CTRL+ALT+SHIFT+W").modifiers ==
              (kModCtrl | kModAlt | kModShift),
          "grammar: modifiers fold into bits");

    ExpectChordError("CTRL+CTRL+V", "invalid chord: modifier 'CTRL' repeated",
                     "grammar: repeated modifier is refused");
    ExpectChordError("SHIFT+CTRL+V", "invalid chord: expected order CTRL+ALT+SHIFT+KEY",
                     "grammar: modifier order is enforced");
    ExpectChordError("ALT+CTRL+V", "invalid chord: expected order CTRL+ALT+SHIFT+KEY",
                     "grammar: ALT before CTRL is refused");
    ExpectChordError("WIN+V", "invalid chord: unknown modifier 'WIN'",
                     "grammar: WIN modifier is unknown");
    ExpectChordError("META+V", "invalid chord: unknown modifier 'META'",
                     "grammar: META modifier is unknown");
    ExpectChordError("CTRL+", "invalid chord: a key is required after the modifiers",
                     "grammar: missing key after modifiers is refused");
    ExpectChordError("FOO", "invalid chord: unknown key 'FOO'",
                     "grammar: unknown key name is refused");
    ExpectChordError("SUPER", "invalid chord: unknown key 'SUPER'",
                     "grammar: SUPER key is refused");
    ExpectChordError("PAGEUP", "invalid chord: unknown key 'PAGEUP'",
                     "grammar: census aliases are not chord names");
    ExpectChordError("v", "invalid chord: unknown key 'v' (key names are uppercase; SHIFT+V is "
                          "a chord)",
                     "grammar: lower-case key name explains the upper-case rule");
    ExpectChordError("ctrl+ALT+V", "invalid chord: unknown modifier 'ctrl'",
                     "grammar: modifier names are case-sensitive");

    const std::string tooLong(49, 'A');
    ExpectChordError(tooLong.c_str(), "invalid chord: too long (max 48 bytes)",
                     "grammar: chords longer than 48 bytes are refused");

    {
        std::string error;
        const KeyChord gui{41, kModGui};
        const std::uint32_t result = ValidateChord(gui, &error);
        Check(result == kCk2KeybindResult_InvalidChord &&
                  error == "invalid chord: the Windows key cannot be used",
              "grammar: a GUI modifier is refused with the Windows key error");
    }
    {
        std::string error;
        const KeyChord unsupported{84, 0};
        const std::uint32_t result = ValidateChord(unsupported, &error);
        Check(result == kCk2KeybindResult_InvalidChord &&
                  error == "invalid chord: key 'KP_DIVIDE' is not supported in a chord",
              "grammar: an unsupported scancode names the key");
    }
    {
        std::string error;
        const KeyChord unknown{250, 0};
        const std::uint32_t result = ValidateChord(unknown, &error);
        Check(result == kCk2KeybindResult_InvalidChord &&
                  error.find("is not supported in a chord") != std::string::npos,
              "grammar: a scancode outside the vocabulary is refused");
    }
    {
        std::string error;
        const KeyChord modifiersOnly{0, kModCtrl};
        const std::uint32_t result = ValidateChord(modifiersOnly, &error);
        Check(result == kCk2KeybindResult_InvalidChord &&
                  error == "invalid chord: a key is required after the modifiers",
              "grammar: modifiers alone are not a chord");
    }
    {
        const KeyChord empty{};
        std::string error;
        Check(ValidateChord(empty, &error) == kCk2KeybindResult_Ok,
              "grammar: an empty chord validates as unbound");
    }
}

void TestActionTable() {
    Core core;
    Check(action_table::kActionCount == 107, "table: 107 actions total");
    Check(action_table::kGuiActionCount == 101, "table: 101 GUI actions");
    Check(action_table::kEngineActionCount == 6, "table: 6 engine actions");
    Check(action_table::kDeclarationCount == 224, "table: 224 declarations");
    Check(action_table::kGroupPathCount == 230, "table: 230 group-path rows");
    Check(action_table::kDivergentActionCount == 6, "table: 6 divergent groups");
    Check(core.ActionCount() == 107, "table: core loads 107 built-in actions");

    std::set<std::string> idsLower;
    bool unique = true;
    for (std::size_t i = 0; i < core.ActionCount(); ++i) {
        std::string lower = core.ActionAt(i).id;
        for (char& c : lower) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        if (!idsLower.insert(lower).second) unique = false;
    }
    Check(unique, "table: action ids are unique case-insensitively");

    int singleRow = 0;
    int multiRow = 0;
    int declarationSum = 0;
    int divergentCount = 0;
    int guiCount = 0;
    int engineCount = 0;
    for (std::size_t i = 0; i < core.ActionCount(); ++i) {
        const ActionRecord& action = core.ActionAt(i);
        if (action.kind == kCk2KeybindKind_Gui) {
            ++guiCount;
            if (action.declarationCount == 1) {
                ++singleRow;
            } else if (action.declarationCount > 1) {
                ++multiRow;
            }
            declarationSum += action.declarationCount;
        } else {
            ++engineCount;
        }
        if (action.divergent) ++divergentCount;
    }
    Check(guiCount == 101 && engineCount == 6, "table: kinds split 101 GUI + 6 engine");
    Check(singleRow == 77 && multiRow == 24, "table: 77 single-row and 24 multi-row groups");
    Check(declarationSum == 224, "table: declarations fold into the 101 GUI groups");
    Check(divergentCount == 6, "table: six actions carry divergent = true");

    int unboundDeclarations = 0;
    bool unboundAllTutorial = true;
    for (int i = 0; i < action_table::kDeclarationCount; ++i) {
        const auto& declaration = action_table::kDeclarations[i];
        if (!declaration.bound) {
            ++unboundDeclarations;
            if (std::strcmp(declaration.file, "tutorial.gui") != 0) unboundAllTutorial = false;
        }
    }
    Check(unboundDeclarations == 7 && unboundAllTutorial,
          "table: the seven unbound declarations are all in tutorial.gui");

    struct ExpectedDefault {
        const char* id;
        const char* chord;
    };
    const ExpectedDefault divergent[] = {
        {"AgreeButton.shortcut", "ENTER"},       {"close_button.shortcut", "ESCAPE"},
        {"Exit.shortcut", "ESCAPE"},             {"loadtoshipbutton.shortcut", "V"},
        {"next.shortcut", "2"},                  {"prev.shortcut", "1"},
    };
    bool divergentOk = true;
    for (const auto& item : divergent) {
        const int index = core.FindAction(item.id);
        if (index < 0 || !core.ActionAt(static_cast<std::size_t>(index)).divergent ||
            core.ActionAt(static_cast<std::size_t>(index)).defaultChord != item.chord) {
            divergentOk = false;
        }
    }
    Check(divergentOk, "table: the six divergent defaults match the design");

    const int splitPriority = core.FindAction("splitinhalfbutton.priority_shortcut");
    const int splitPlain = core.FindAction("splitinhalfbutton.shortcut");
    Check(splitPriority >= 0 && splitPlain >= 0 && splitPriority != splitPlain &&
              core.ActionAt(static_cast<std::size_t>(splitPriority)).property ==
                  "priority_shortcut" &&
              core.ActionAt(static_cast<std::size_t>(splitPlain)).property == "shortcut",
          "table: splitinhalfbutton is two exact element.property actions");

    struct EngineExpect {
        const char* id;
        std::uint32_t kind;
        const char* chord;
    };
    const EngineExpect engines[] = {
        {"engine.camera.up", kCk2KeybindKind_EngineHold, ""},
        {"engine.camera.down", kCk2KeybindKind_EngineHold, ""},
        {"engine.camera.left", kCk2KeybindKind_EngineHold, ""},
        {"engine.camera.right", kCk2KeybindKind_EngineHold, ""},
        {"engine.screenshot", kCk2KeybindKind_EngineTap, "F11"},
        {"engine.map_export", kCk2KeybindKind_EngineTap, ""},
    };
    bool engineOk = true;
    for (const auto& item : engines) {
        const int index = core.FindAction(item.id);
        if (index < 0) {
            engineOk = false;
            continue;
        }
        const ActionRecord& action = core.ActionAt(static_cast<std::size_t>(index));
        if (action.kind != item.kind || action.defaultChord != item.chord ||
            action.source != "ck2keybind" || action.group != "Engine" ||
            !action.property.empty() || action.declarationCount != 0) {
            engineOk = false;
        }
        const std::vector<std::string> paths = core.GroupPaths(static_cast<std::size_t>(index));
        if (paths.size() != 1 || paths[0] != "Engine") engineOk = false;
    }
    Check(engineOk, "table: engine actions carry fixed ids, kinds, defaults and source");

    const int findprov = core.FindAction("minimap_findprov.shortcut");
    const int ledger = core.FindAction("minimap_ledger.shortcut");
    const int zoomin = core.FindAction("minimap_zoomin.shortcut");
    const int zoomout = core.FindAction("minimap_zoomout.shortcut");
    const int nudgeSave = core.FindAction("nudge_save.shortcut");
    const int minimapChars = core.FindAction("minimap_characters.shortcut");
    bool canonicalOk =
        findprov >= 0 && ledger >= 0 && zoomin >= 0 && zoomout >= 0 && nudgeSave >= 0 &&
        minimapChars >= 0 &&
        std::strcmp(core.DeclarationAt(static_cast<std::size_t>(findprov), 0).chord,
                    "SHIFT+SLASH") == 0 &&
        std::strcmp(core.DeclarationAt(static_cast<std::size_t>(findprov), 0).key, "?") == 0 &&
        std::strcmp(core.DeclarationAt(static_cast<std::size_t>(ledger), 0).chord, "COMMA") ==
            0 &&
        std::strcmp(core.DeclarationAt(static_cast<std::size_t>(zoomin), 0).chord, "PAGE_UP") ==
            0 &&
        std::strcmp(core.DeclarationAt(static_cast<std::size_t>(zoomout), 0).chord,
                    "PAGE_DOWN") == 0 &&
        std::strcmp(core.DeclarationAt(static_cast<std::size_t>(nudgeSave), 0).chord,
                    "MINUS") == 0 &&
        std::strcmp(core.DeclarationAt(static_cast<std::size_t>(minimapChars), 0).chord,
                    "PERIOD") == 0;
    Check(canonicalOk, "table: census key text maps to the canonical chord");

    const int loadToShip = core.FindAction("loadtoshipbutton.shortcut");
    int loadV = 0;
    int loadShiftV = 0;
    if (loadToShip >= 0) {
        for (std::size_t i = 0; i < core.DeclarationCount(static_cast<std::size_t>(loadToShip));
             ++i) {
            const std::string chord =
                core.EffectiveDeclarationChordString(static_cast<std::size_t>(loadToShip), i);
            if (chord == "V") ++loadV;
            if (chord == "SHIFT+V") ++loadShiftV;
        }
    }
    Check(loadToShip >= 0 && loadV == 2 && loadShiftV == 1,
          "table: loadtoshipbutton keeps V (2) and SHIFT+V (1) declarations");

    const int realms = core.FindAction("mapmode_realms.shortcut");
    Check(realms >= 0 && core.GroupPaths(static_cast<std::size_t>(realms)).size() == 2 &&
              core.ActionAt(static_cast<std::size_t>(realms)).group == "multiple",
          "table: mapmode_realms carries its two window paths and group multiple");

    Check(core.FindAction("MAPMODE_REALMS.SHORTCUT") == realms,
          "table: action lookup is case-insensitive");
    Check(core.FindAction("does_not_exist") < 0, "table: unknown id is not found");

    Ck2KeybindActionInfo info{};
    info.structSize = sizeof(info);
    const int agree = core.FindAction("AgreeButton.shortcut");
    core.FillActionInfo(static_cast<std::size_t>(agree), &info);
    bool reservedZero = true;
    for (std::uint8_t byte : info.reserved) {
        if (byte != 0) reservedZero = false;
    }
    Check(info.structSize == sizeof(Ck2KeybindActionInfo) &&
              info.kind == kCk2KeybindKind_Gui && std::strcmp(info.id, "AgreeButton.shortcut") == 0 &&
              std::strcmp(info.group, "multiple") == 0 &&
              std::strcmp(info.label, "Agree Button") == 0 &&
              std::strcmp(info.defaultChord, "ENTER") == 0 &&
              std::strcmp(info.currentChord, "ENTER") == 0 && info.isOverride == 0 &&
              info.divergent == 1 && info.declarationCount == 18 &&
              std::strcmp(info.property, "shortcut") == 0 &&
              std::strcmp(info.source, "vanilla") == 0 && reservedZero,
          "table: FillActionInfo fills the flat POD fields");
}

void TestEffectiveChords() {
    Core core;
    const int agree = core.FindAction("AgreeButton.shortcut");
    Core* p = &core;
    int enterRows = 0;
    int escapeRows = 0;
    bool chronicleEscape = false;
    bool infoEscape = false;
    for (std::size_t i = 0; i < p->DeclarationCount(static_cast<std::size_t>(agree)); ++i) {
        const std::string chord =
            p->EffectiveDeclarationChordString(static_cast<std::size_t>(agree), i);
        if (chord == "ENTER") ++enterRows;
        if (chord == "ESCAPE") {
            ++escapeRows;
            const char* window =
                p->DeclarationAt(static_cast<std::size_t>(agree), i).windowPath;
            if (window != nullptr && std::strcmp(window, "ChronicleDialog") == 0) {
                chronicleEscape = true;
            }
            if (window != nullptr && std::strcmp(window, "DefaultInfoDialog") == 0) {
                infoEscape = true;
            }
        }
    }
    Check(agree >= 0 && !p->IsOverride(static_cast<std::size_t>(agree)) &&
              p->CurrentChordString(static_cast<std::size_t>(agree)) == "ENTER" &&
              enterRows == 16 && escapeRows == 2 && chronicleEscape && infoEscape,
          "effective: AgreeButton keeps 16 ENTER and 2 ESCAPE declarations with no override");
    Check(p->ActionAt(static_cast<std::size_t>(agree)).defaultChord == "ENTER",
          "effective: divergent default stays the representative ENTER");

    const int closeButton = p->FindAction("close_button.shortcut");
    int closeEscape = 0;
    int closeZ = 0;
    for (std::size_t i = 0; i < p->DeclarationCount(static_cast<std::size_t>(closeButton)); ++i) {
        const std::string chord =
            p->EffectiveDeclarationChordString(static_cast<std::size_t>(closeButton), i);
        if (chord == "ESCAPE") ++closeEscape;
        if (chord == "Z") ++closeZ;
    }
    Check(closeEscape == 3 && closeZ == 1,
          "effective: close_button keeps three ESCAPE rows and one Z row");

    const int exitAction = p->FindAction("Exit.shortcut");
    int exitEscape = 0;
    int exitUnbound = 0;
    for (std::size_t i = 0; i < p->DeclarationCount(static_cast<std::size_t>(exitAction)); ++i) {
        const std::string chord =
            p->EffectiveDeclarationChordString(static_cast<std::size_t>(exitAction), i);
        if (chord == "ESCAPE") ++exitEscape;
        if (chord.empty()) ++exitUnbound;
    }
    Check(exitEscape == 4 && exitUnbound == 3,
          "effective: Exit keeps four ESCAPE and three unbound declarations");

    std::string error;
    Check(p->SetChord("AgreeButton.shortcut", "CTRL+E", &error) == kCk2KeybindResult_Ok &&
              error.empty(),
          "effective: setting an override succeeds");
    bool allOverride = p->IsOverride(static_cast<std::size_t>(agree)) &&
                       p->CurrentChordString(static_cast<std::size_t>(agree)) == "CTRL+E" &&
                       p->ActionAt(static_cast<std::size_t>(agree)).defaultChord == "ENTER";
    for (std::size_t i = 0; i < p->DeclarationCount(static_cast<std::size_t>(agree)); ++i) {
        if (p->EffectiveDeclarationChordString(static_cast<std::size_t>(agree), i) !=
            "CTRL+E") {
            allOverride = false;
        }
    }
    Check(allOverride, "effective: an override replaces every declaration chord");
    Check(p->ResetChord("AgreeButton.shortcut", &error) == kCk2KeybindResult_Ok &&
              !p->IsOverride(static_cast<std::size_t>(agree)),
          "effective: reset removes the override");
    bool restoreOk = true;
    for (std::size_t i = 0; i < p->DeclarationCount(static_cast<std::size_t>(agree)); ++i) {
        if (p->EffectiveDeclarationChordString(static_cast<std::size_t>(agree), i) == "CTRL+E") {
            restoreOk = false;
        }
    }
    Check(restoreOk, "effective: reset restores per-declaration vanilla chords");

    Check(p->SetChord("mapmode_realms.shortcut", "", &error) == kCk2KeybindResult_Ok &&
              p->CurrentChordString(static_cast<std::size_t>(p->FindAction(
                  "mapmode_realms.shortcut"))) == "" &&
              p->IsOverride(static_cast<std::size_t>(p->FindAction("mapmode_realms.shortcut"))) ==
                  true,
          "effective: an empty override unbinds the action");
    p->ResetChord("mapmode_realms.shortcut", &error);
    Check(p->SetChord("mapmode_realms.shortcut", "W", &error) == kCk2KeybindResult_Ok &&
              !p->IsOverride(static_cast<std::size_t>(p->FindAction(
                  "mapmode_realms.shortcut"))),
          "effective: setting the default chord removes the override");

    const int cameraUp = p->FindAction("engine.camera.up");
    Check(p->SetChord("engine.camera.up", "W", &error) == kCk2KeybindResult_Ok &&
              p->CurrentChordString(static_cast<std::size_t>(cameraUp)) == "W" &&
              p->IsOverride(static_cast<std::size_t>(cameraUp)),
          "effective: engine action override replaces its unbound default");
    p->ResetChord("engine.camera.up", &error);
    Check(p->CurrentChordString(static_cast<std::size_t>(cameraUp)).empty() &&
              !p->IsOverride(static_cast<std::size_t>(cameraUp)),
          "effective: engine action reset returns to unbound");

    error.clear();
    Check(p->SetChord("nope", "A", &error) == kCk2KeybindResult_NotFound &&
              error == "unknown action 'nope'",
          "effective: SetChord refuses an unknown action with the exact error");
    error.clear();
    Check(p->ResetChord("nope", &error) == kCk2KeybindResult_NotFound &&
              error == "unknown action 'nope'",
          "effective: ResetChord refuses an unknown action");
    error.clear();
    Check(p->SetChord("mapmode_realms.shortcut", "WIN+V", &error) ==
                  kCk2KeybindResult_InvalidChord &&
              error == "invalid chord: unknown modifier 'WIN'",
          "effective: SetChord reports the chord validation error");
    error.clear();
    Check(p->SetChord("mapmode_realms.shortcut", "F10", &error) == kCk2KeybindResult_Reserved &&
              error == "reserved: 'F10' is the menu toggle",
          "effective: SetChord refuses the reserved toggle chord");

    Core conflicts;
    const std::vector<ConflictGroup> initial = conflicts.Conflicts();
    bool shapeOk = !initial.empty();
    bool hasEscape = false;
    bool hasEnter = false;
    for (const auto& group : initial) {
        if (group.chord.empty() || group.actionIds.size() < 2) shapeOk = false;
        if (group.chord == "ESCAPE") {
            hasEscape = std::find(group.actionIds.begin(), group.actionIds.end(),
                                  "button_close.shortcut") != group.actionIds.end() &&
                        std::find(group.actionIds.begin(), group.actionIds.end(),
                                  "DeclineButton.shortcut") != group.actionIds.end();
        }
        if (group.chord == "ENTER") {
            hasEnter = std::find(group.actionIds.begin(), group.actionIds.end(),
                                 "AgreeButton.shortcut") != group.actionIds.end();
        }
    }
    Check(shapeOk && hasEscape && hasEnter,
          "conflicts: groups non-empty chords shared by at least two actions");
    conflicts.SetChord("mapmode_realms.shortcut", "CTRL+ALT+F9", &error);
    conflicts.SetChord("mapmode_dynasties.shortcut", "CTRL+ALT+F9", &error);
    conflicts.SetChord("engine.screenshot", "W", &error);
    const std::vector<ConflictGroup> after = conflicts.Conflicts();
    bool realmsAlone = true;
    bool newGroup = false;
    bool engineW = false;
    for (const auto& group : after) {
        if (std::find(group.actionIds.begin(), group.actionIds.end(),
                      "mapmode_realms.shortcut") != group.actionIds.end() &&
            group.chord != "CTRL+ALT+F9") {
            realmsAlone = false;
        }
        if (group.chord == "CTRL+ALT+F9" && group.actionIds.size() == 2 &&
            std::find(group.actionIds.begin(), group.actionIds.end(),
                      "mapmode_realms.shortcut") != group.actionIds.end() &&
            std::find(group.actionIds.begin(), group.actionIds.end(),
                      "mapmode_dynasties.shortcut") != group.actionIds.end()) {
            newGroup = true;
        }
        if (group.chord == "W" &&
            std::find(group.actionIds.begin(), group.actionIds.end(), "engine.screenshot") !=
                group.actionIds.end()) {
            engineW = true;
        }
    }
    Check(realmsAlone && newGroup && engineW,
          "conflicts: overrides recompute groups across GUI, engine and custom actions");
}

void TestPersistence() {
    ClearLogs();
    {
        Core core;
        std::string error;
        core.SetChord("mapmode_realms.shortcut", "Y", &error);
        core.SetChord("engine.camera.up", "W", &error);
        const std::string text = core.SerializeConfig();
        Check(text.find("\"version\": 1") != std::string::npos &&
                  text.find("\"toggle\": \"F10\"") != std::string::npos &&
                  text.find("\"mapmode_realms.shortcut\": \"Y\"") != std::string::npos &&
                  text.find("\"engine.camera.up\": \"W\"") != std::string::npos &&
                  text.find("mapmode_dynasties.shortcut") == std::string::npos,
              "persistence: serialized JSON holds version, toggle and overrides only");

        Core loaded;
        ClearLogs();
        bool leave = true;
        loaded.LoadConfigText(text, true, false, &leave);
        Check(!leave && g_logs.empty() &&
                  loaded.ToggleChordString() == "F10" &&
                  loaded.CurrentChordString(static_cast<std::size_t>(
                      loaded.FindAction("mapmode_realms.shortcut"))) == "Y" &&
                  loaded.CurrentChordString(
                      static_cast<std::size_t>(loaded.FindAction("engine.camera.up"))) == "W" &&
                  loaded.IsOverride(
                      static_cast<std::size_t>(loaded.FindAction("mapmode_realms.shortcut"))),
              "persistence: round-trip loads the same overrides");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText(
            "{\"version\":1,\"toggle\":\"CTRL+F10\",\"overrides\":{}}", true, false, &leave);
        Check(core.ToggleChordString() == "CTRL+F10" && !leave && g_logs.empty(),
              "persistence: a valid toggle chord is loaded");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText("{\"version\":1,\"toggle\":\"WIN+F10\",\"overrides\":{}}", true,
                            false, &leave);
        Check(core.ToggleChordString() == "F10" && HasLog("toggle"),
              "persistence: an invalid toggle falls back to F10 with a log line");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText("{\"version\":1,\"toggle\":\"\",\"overrides\":{}}", true, false,
                            &leave);
        Check(core.ToggleChordString() == "F10" && HasLog("toggle"),
              "persistence: an empty toggle falls back to F10");
    }
    {
        Core core;
        std::string error;
        core.SetChord("mapmode_realms.shortcut", "Y", &error);
        ClearLogs();
        bool leave = false;
        core.LoadConfigText("{not json", true, false, &leave);
        Check(core.ToggleChordString() == "F10" &&
                  !core.IsOverride(static_cast<std::size_t>(
                      core.FindAction("mapmode_realms.shortcut"))) &&
                  CountLogs("malformed") == 1 && !leave,
              "persistence: malformed JSON falls back to defaults with one log line");
    }
    {
        Core core;
        std::string error;
        core.SetChord("mapmode_realms.shortcut", "Y", &error);
        ClearLogs();
        bool leave = false;
        core.LoadConfigText("garbage loaded but ignored", false, false, &leave);
        Check(core.ToggleChordString() == "F10" &&
                  !core.IsOverride(static_cast<std::size_t>(
                      core.FindAction("mapmode_realms.shortcut"))) &&
                  g_logs.empty(),
              "persistence: a missing file is an empty config without a warning");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText("", true, true, &leave);
        Check(core.ToggleChordString() == "F10" && CountLogs("64 KiB") == 1,
              "persistence: an oversize config falls back to defaults with one log line");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText(
            "{\"version\":2,\"toggle\":\"CTRL+X\",\"overrides\":{\"mapmode_realms.shortcut\":"
            "\"Y\"}}",
            true, false, &leave);
        Check(leave && core.ToggleChordString() == "F10" &&
                  !core.IsOverride(static_cast<std::size_t>(
                      core.FindAction("mapmode_realms.shortcut"))) &&
                  HasLog("newer than 1"),
              "persistence: a future version leaves defaults and marks the file untouched");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText("{\"overrides\":{\"mapmode_realms.shortcut\":\"Y\"}}", true, false,
                            &leave);
        Check(core.CurrentChordString(static_cast<std::size_t>(
                  core.FindAction("mapmode_realms.shortcut"))) == "Y" &&
                  HasLog("version"),
              "persistence: a missing version is treated as version 1 with a warning");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText(
            "{\"version\":0,\"overrides\":{\"mapmode_realms.shortcut\":\"Y\"}}", true, false,
            &leave);
        Check(core.CurrentChordString(static_cast<std::size_t>(
                  core.FindAction("mapmode_realms.shortcut"))) == "Y" &&
                  HasLog("version"),
              "persistence: version 0 is treated as version 1 with a warning");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText(
            "{\"version\":1,\"overrides\":{\"mapmode_realms.shortcut\":\"WIN+Y\","
            "\"mapmode_dynasties.shortcut\":\"K\",\"mapmode_opinions.shortcut\":\"F10\"}}",
            true, false, &leave);
        Check(!core.IsOverride(static_cast<std::size_t>(
                  core.FindAction("mapmode_realms.shortcut"))) &&
                  core.CurrentChordString(static_cast<std::size_t>(
                      core.FindAction("mapmode_dynasties.shortcut"))) == "K" &&
                  !core.IsOverride(static_cast<std::size_t>(
                      core.FindAction("mapmode_opinions.shortcut"))) &&
                  CountLogs("dropping override") == 2,
              "persistence: invalid and reserved override entries are dropped individually");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText(
            "{\"version\":1,\"overrides\":{\"mapmode_realms.shortcut\":123,"
            "\"mapmode_dynasties.shortcut\":\"K\"}}",
            true, false, &leave);
        Check(!core.IsOverride(static_cast<std::size_t>(
                  core.FindAction("mapmode_realms.shortcut"))) &&
                  core.CurrentChordString(static_cast<std::size_t>(
                      core.FindAction("mapmode_dynasties.shortcut"))) == "K" &&
                  HasLog("not a string"),
              "persistence: a non-string override is dropped and the rest kept");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText("{\"version\":1,\"overrides\":[]}", true, false, &leave);
        Check(HasLog("not an object") && core.Overrides().empty(),
              "persistence: a non-object overrides member is ignored with a log line");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText(
            "{\"version\":1,\"overrides\":{\"mapmode_realms.shortcut\":\"\"}}", true, false,
            &leave);
        const std::size_t index =
            static_cast<std::size_t>(core.FindAction("mapmode_realms.shortcut"));
        Check(core.IsOverride(index) && core.CurrentChordString(index).empty(),
              "persistence: an empty override value is a valid unbound override");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText(
            "\xEF\xBB\xBF{\r\n  \"version\": 1,\r\n  \"overrides\": {\"mapmode_realms.shortcut\": "
            "\"Y\"}\r\n}\r\n",
            true, false, &leave);
        Check(core.CurrentChordString(static_cast<std::size_t>(
                  core.FindAction("mapmode_realms.shortcut"))) == "Y" &&
                  g_logs.empty(),
              "persistence: a UTF-8 BOM and CRLF are accepted");
    }
    {
        Core core;
        ClearLogs();
        bool leave = false;
        core.LoadConfigText(
            "{\"version\":1,\"overrides\":{\"mymod_custom\":\"CTRL+ALT+P\","
            "\"removed.action\":\"Q\"}}",
            true, false, &leave);
        Check(core.ActionCount() == 107 && core.Overrides().size() == 2 &&
                  HasLog("keeping override for unregistered action 'mymod_custom'") &&
                  HasLog("keeping override for unregistered action 'removed.action'"),
              "persistence: overrides for unregistered ids are kept with one log line each");
        const std::string serialized = core.SerializeConfig();
        Check(serialized.find("\"mymod_custom\": \"CTRL+ALT+P\"") != std::string::npos &&
                  serialized.find("\"removed.action\": \"Q\"") != std::string::npos,
              "persistence: dormant overrides are written back unchanged");

        Ck2KeybindCallbacks callbacks{};
        callbacks.version = 2;
        callbacks.structSize = sizeof(callbacks);
        callbacks.actionTriggered = [](void*, const char*) {};
        Check(core.SetCallbacks(&callbacks), "persistence: callbacks v2 accepted for custom");
        std::string error;
        Check(core.RegisterCustomAction("mymod_custom", "mymod", "Custom", "CTRL+ALT+K",
                                        &error) == kCk2KeybindResult_Ok,
              "persistence: registering the custom action succeeds");
        const int index = core.FindAction("mymod_custom");
        Check(index >= 0 &&
                  core.IsOverride(static_cast<std::size_t>(index)) &&
                  core.CurrentChordString(static_cast<std::size_t>(index)) == "CTRL+ALT+P" &&
                  core.ActionAt(static_cast<std::size_t>(index)).defaultChord ==
                      "CTRL+ALT+K",
              "persistence: a kept override binds when the custom action registers");
        Check(core.ResetChord("mymod_custom", &error) == kCk2KeybindResult_Ok &&
                  !core.IsOverride(static_cast<std::size_t>(index)) &&
                  core.CurrentChordString(static_cast<std::size_t>(index)) == "CTRL+ALT+K" &&
                  core.Overrides().find("removed.action") != core.Overrides().end() &&
                  core.Overrides().find("mymod_custom") == core.Overrides().end(),
              "persistence: ResetChord returns the custom action to its registered default");
        Check(core.ResetChord("removed.action", &error) == kCk2KeybindResult_NotFound &&
                  core.Overrides().find("removed.action") != core.Overrides().end(),
              "persistence: ResetChord cannot remove a dormant override");
        Check(core.ResetAll(&error) == kCk2KeybindResult_Ok && core.Overrides().empty() &&
                  core.ToggleChordString() == "F10" &&
                  core.SerializeConfig().find("\"overrides\": {}") != std::string::npos,
              "persistence: ResetAll clears every override but not the toggle");
    }
}

bool FailReplace(const std::wstring&, const std::wstring&, void*) { return false; }
bool PassReplace(const std::wstring& from, const std::wstring& to, void*) {
    return MoveFileExW(from.c_str(), to.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

void TestStore() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path root = fs::current_path() / L"ck2keybind_core_test_tmp";
    fs::remove_all(root, ec);
    const fs::path userDir = root / L"user";
    const std::wstring configPath = store::ConfigPathForUserDir(userDir.wstring());
    const std::wstring expectedSuffix = L"ck2options\\keybinds.json";
    Check(configPath.size() >= expectedSuffix.size() &&
              configPath.compare(configPath.size() - expectedSuffix.size(),
                                 expectedSuffix.size(), expectedSuffix) == 0,
          "store: config path ends in ck2options\\keybinds.json");
    Check(configPath.find(L"keybind.txt") == std::wstring::npos,
          "store: config path never resolves to keybind.txt");
    const std::wstring legacy = store::LegacyKeybindPathForUserDir(userDir.wstring());
    const std::wstring legacySuffix = L"keybind.txt";
    Check(legacy.size() >= legacySuffix.size() &&
              legacy.compare(legacy.size() - legacySuffix.size(), legacySuffix.size(),
                             legacySuffix) == 0,
          "store: the legacy path is reported separately and only for the log line");

    std::string contents;
    bool exists = true;
    bool oversize = true;
    std::string error = "x";
    Check(store::ReadConfigFile(configPath, &contents, &exists, &oversize, &error) &&
              !exists && !oversize && contents.empty() && error.empty(),
          "store: a missing config file is an empty config without an error");

    const std::string original = "{\"version\":1,\"overrides\":{}}\n";
    Check(store::WriteConfigFileAtomic(configPath, original, &error) && error.empty(),
          "store: atomic write creates the ck2options directory and the config");
    const std::wstring tempPath = configPath + L".tmp";
    Check(!store::FileExists(tempPath), "store: the temp file is gone after a successful write");
    Check(store::ReadConfigFile(configPath, &contents, &exists, &oversize, &error) &&
              exists && !oversize && contents == original,
          "store: the written file reads back byte-for-byte");

    const std::string big(64u * 1024u + 1u, 'a');
    Check(store::WriteConfigFileAtomic(configPath, big, &error), "store: oversize fixture written");
    Check(store::ReadConfigFile(configPath, &contents, &exists, &oversize, &error) &&
              exists && oversize && contents.empty(),
          "store: a file above 64 KiB is reported oversize without reading it");

    Check(store::WriteConfigFileAtomic(configPath, "old", &error), "store: old content written");
    store::SetReplaceHookForTest(&FailReplace, nullptr);
    error.clear();
    const bool failed = store::WriteConfigFileAtomic(configPath, "new", &error);
    store::SetReplaceHookForTest(nullptr, nullptr);
    Check(!failed && !error.empty() && !store::FileExists(tempPath),
          "store: an injected replace failure reports the error and cleans the temp file");
    Check(store::ReadConfigFile(configPath, &contents, &exists, &oversize, &error) &&
              exists && contents == "old",
          "store: an injected replace failure leaves the old file intact");
    store::SetReplaceHookForTest(&PassReplace, nullptr);
    Check(store::WriteConfigFileAtomic(configPath, "new", &error), "store: retry succeeds");
    store::SetReplaceHookForTest(nullptr, nullptr);
    Check(store::ReadConfigFile(configPath, &contents, &exists, &oversize, &error) &&
              contents == "new",
          "store: retry replaces the file");

    fs::remove_all(root, ec);
}

struct CallbackState {
    int toggleCount = 0;
    int triggerCount = 0;
    std::vector<std::string> triggeredIds;
    int captureCount = 0;
    std::string captureAction;
    std::string captureChord;
    std::uint32_t captureResult = 99;
};

void CK2KEYBIND_CALL OnToggle(void* user) {
    ++static_cast<CallbackState*>(user)->toggleCount;
}

void CK2KEYBIND_CALL OnCapture(void* user, const char* actionId, const char* chord,
                               std::uint32_t result) {
    CallbackState* state = static_cast<CallbackState*>(user);
    ++state->captureCount;
    state->captureAction = actionId != nullptr ? actionId : "";
    state->captureChord = chord != nullptr ? chord : "";
    state->captureResult = result;
}

void CK2KEYBIND_CALL OnAction(void* user, const char* actionId) {
    CallbackState* state = static_cast<CallbackState*>(user);
    ++state->triggerCount;
    state->triggeredIds.emplace_back(actionId != nullptr ? actionId : "");
}

Ck2KeybindCallbacks MakeCallbacks(CallbackState* state, bool withToggle, bool withCapture,
                                  bool withAction) {
    Ck2KeybindCallbacks callbacks{};
    callbacks.version = CK2KEYBIND_CALLBACKS_VERSION;
    callbacks.structSize = sizeof(Ck2KeybindCallbacks);
    callbacks.user = state;
    callbacks.toggleRequested = withToggle ? &OnToggle : nullptr;
    callbacks.captureCompleted = withCapture ? &OnCapture : nullptr;
    callbacks.actionTriggered = withAction ? &OnAction : nullptr;
    return callbacks;
}

void TestCustomActions() {
    ClearLogs();
    const auto checkAction = [](const ActionRecord& record, const char* id, const char* mod,
                                const char* label, const char* chord) {
        return record.id == id && record.group == mod && record.label == label &&
               record.defaultChord == chord && record.property == "custom" &&
               record.source == mod && record.kind == kCk2KeybindKind_Mod &&
               !record.divergent && record.declarationCount == 0;
    };
    {
        Core core;
        std::string error;
        Check(core.RegisterCustomAction("mymod_open_panel", "mymod", "Open my panel",
                                        "CTRL+ALT+P", &error) == kCk2KeybindResult_NotAllowed &&
                  !error.empty() && core.FindAction("mymod_open_panel") < 0,
              "custom: registration is refused before callbacks are set");
        Ck2KeybindCallbacks v1{};
        v1.version = 1;
        v1.structSize = 32;
        Check(core.SetCallbacks(&v1) && !core.CallbacksReadyForCustom(),
              "custom: callbacks version 1 is accepted but has no dispatch callback");
        error.clear();
        Check(core.RegisterCustomAction("mymod_open_panel", "mymod", "Open my panel",
                                        "CTRL+ALT+P", &error) == kCk2KeybindResult_NotAllowed,
              "custom: callbacks version 1 refuses custom registration");
        CallbackState state;
        Ck2KeybindCallbacks v2 = MakeCallbacks(&state, true, true, true);
        Check(core.SetCallbacks(&v2) && core.CallbacksReadyForCustom(),
              "custom: callbacks version 2 with actionTriggered is ready");
        {
            Ck2KeybindCallbacks badVersion = v2;
            badVersion.version = CK2KEYBIND_CALLBACKS_VERSION + 1;
            Ck2KeybindCallbacks shortV2 = v2;
            shortV2.structSize = sizeof(shortV2) - 1;
            Check(!core.SetCallbacks(&badVersion) && !core.SetCallbacks(&shortV2) &&
                      core.CallbacksReadyForCustom(),
                  "custom: a rejected SetCallbacks keeps the installed callbacks");
        }
        ClearLogs();
        error.clear();
        Check(core.RegisterCustomAction("engine.screenshot", "mymod", "Screenshot",
                                        "CTRL+ALT+S", &error) == kCk2KeybindResult_Duplicate &&
                  error.find("first owner 'ck2keybind'") != std::string::npos &&
                  CountLogs("duplicate") == 1 && core.ActionCount() == 107,
              "custom: a built-in engine id collision is refused Duplicate and first wins");
        ClearLogs();
        error.clear();
        Check(core.RegisterCustomAction("AgreeButton.shortcut", "mymod", "Agree",
                                        "CTRL+ALT+A", &error) == kCk2KeybindResult_Duplicate &&
                  error.find("first owner 'vanilla'") != std::string::npos &&
                  core.ActionCount() == 107,
              "custom: a built-in GUI id collision is refused Duplicate and first wins");
        ClearLogs();
        error.clear();
        Check(core.RegisterCustomAction("mymod_open_panel", "mymod", "Open my panel",
                                        "CTRL+ALT+P", &error) == kCk2KeybindResult_Ok &&
                  error.empty() && core.ActionCount() == 108 &&
                  checkAction(core.ActionAt(107), "mymod_open_panel", "mymod", "Open my panel",
                              "CTRL+ALT+P"),
              "custom: a valid registration appends a Mod action");
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        core.FillActionInfo(107, &info);
        Check(info.kind == kCk2KeybindKind_Mod && std::strcmp(info.source, "mymod") == 0 &&
                  std::strcmp(info.group, "mymod") == 0 &&
                  std::strcmp(info.property, "custom") == 0 && info.declarationCount == 0,
              "custom: ActionInfo reports kind Mod, source and group modId");

        ClearLogs();
        error.clear();
        Check(core.RegisterCustomAction("mymod_open_panel", "mymod", "Other", "CTRL+ALT+J",
                                        &error) == kCk2KeybindResult_Duplicate &&
                  error.find("duplicate action 'mymod_open_panel'") != std::string::npos &&
                  error.find("first owner 'mymod'") != std::string::npos &&
                  core.ActionCount() == 108 && CountLogs("duplicate") == 1 &&
                  core.ActionAt(107).defaultChord == "CTRL+ALT+P",
              "custom: a duplicate is refused Duplicate with one log line and the first wins");

        const std::string longId = std::string("mymod_") + std::string(58, 'a');
        const std::string longLabel(96, 'x');
        struct BadId {
            const char* id;
            const char* modId;
        };
        const BadId badIds[] = {
            {"Mymod_X", "mymod"},
            {"other_x", "mymod"},
            {"mymod_", "mymod"},
            {"mymod_bad-id", "mymod"},
            {"", "mymod"},
            {"x", ""},
        };
        bool allRejected = true;
        for (const auto& item : badIds) {
            error.clear();
            if (core.RegisterCustomAction(item.id, item.modId, "x", "", &error) !=
                kCk2KeybindResult_NotAllowed) {
                allRejected = false;
            }
        }
        error.clear();
        if (core.RegisterCustomAction(longId, "mymod", "x", "", &error) !=
            kCk2KeybindResult_NotAllowed) {
            allRejected = false;
        }
        error.clear();
        if (core.RegisterCustomAction("mymod_longlabel", "mymod", longLabel, "", &error) !=
            kCk2KeybindResult_NotAllowed) {
            allRejected = false;
        }
        Check(allRejected && core.ActionCount() == 108,
              "custom: bad ids, missing prefix, long id and long label are NotAllowed");

        error.clear();
        Check(core.RegisterCustomAction("mymod_badchord", "mymod", "x", "FOO", &error) ==
                      kCk2KeybindResult_InvalidChord &&
                  error == "invalid chord: unknown key 'FOO'",
              "custom: an invalid default chord is InvalidChord with the grammar error");
        error.clear();
        Check(core.RegisterCustomAction("mymod_reserved", "mymod", "x", "F10", &error) ==
                      kCk2KeybindResult_Reserved &&
                  error == "reserved: 'F10' is the menu toggle",
              "custom: a default chord equal to the toggle is Reserved");
        error.clear();
        Check(core.RegisterCustomAction("mymod_unbound", "mymod", "x", "", &error) ==
                      kCk2KeybindResult_Ok &&
                  core.ActionAt(108).defaultChord.empty(),
              "custom: an empty default chord registers the action unbound");
    }
    {
        Core core;
        CallbackState state;
        Ck2KeybindCallbacks callbacks = MakeCallbacks(&state, true, true, true);
        core.SetCallbacks(&callbacks);
        ClearLogs();
        bool leave = false;
        core.LoadConfigText(
            "{\"version\":1,\"overrides\":{\"mod_late\":\"CTRL+ALT+L\"}}", true, false, &leave);
        std::string error;
        Check(core.RegisterCustomAction("mod_late", "mod", "Late", "CTRL+ALT+K", &error) ==
                  kCk2KeybindResult_Ok,
              "custom: dormant override registration succeeds");
        const int index = core.FindAction("mod_late");
        Check(index >= 0 && core.IsOverride(static_cast<std::size_t>(index)) &&
                  core.CurrentChordString(static_cast<std::size_t>(index)) == "CTRL+ALT+L" &&
                  core.ActionAt(static_cast<std::size_t>(index)).defaultChord == "CTRL+ALT+K",
              "custom: a dormant override is applied at registration");
        Check(core.ResetChord("mod_late", &error) == kCk2KeybindResult_Ok &&
                  core.CurrentChordString(static_cast<std::size_t>(index)) == "CTRL+ALT+K",
              "custom: reset returns the action to the newly registered default");
    }
    {
        Core core;
        CallbackState state;
        Ck2KeybindCallbacks callbacks = MakeCallbacks(&state, true, true, true);
        core.SetCallbacks(&callbacks);
        std::string error;
        Check(core.RegisterCustomAction("mod_a", "mod", "A", "CTRL+ALT+J", &error) ==
                  kCk2KeybindResult_Ok &&
                  core.RegisterCustomAction("mod_b", "mod", "B", "CTRL+ALT+J", &error) ==
                      kCk2KeybindResult_Ok,
              "custom: two custom actions on one chord register");
        bool customConflict = false;
        for (const ConflictGroup& group : core.Conflicts()) {
            if (group.chord == "CTRL+ALT+J" && group.actionIds.size() == 2 &&
                std::find(group.actionIds.begin(), group.actionIds.end(), "mod_a") !=
                    group.actionIds.end() &&
                std::find(group.actionIds.begin(), group.actionIds.end(), "mod_b") !=
                    group.actionIds.end()) {
                customConflict = true;
            }
        }
        Check(customConflict, "conflicts: custom actions are grouped by their current chord");
    }
    {
        Core core;
        CallbackState state;
        Ck2KeybindCallbacks callbacks = MakeCallbacks(&state, true, true, true);
        core.SetCallbacks(&callbacks);
        bool allOk = true;
        std::string error;
        for (int i = 0; i < 64; ++i) {
            const std::string id = "mod_a" + std::to_string(i);
            if (core.RegisterCustomAction(id, "mod", "Action", "", &error) !=
                kCk2KeybindResult_Ok) {
                allOk = false;
            }
        }
        ClearLogs();
        Check(allOk && core.ActionCount() == 107 + 64,
              "custom: the registry accepts up to 64 custom actions");
        error.clear();
        const std::uint32_t result =
            core.RegisterCustomAction("mod_a64", "mod", "Action", "", &error);
        Check(result == kCk2KeybindResult_Full && !error.empty() && CountLogs("refused") == 1 &&
                  core.ActionCount() == 107 + 64,
              "custom: the 65th registration is refused Full with one log line");
        Check(std::string(core.ActionAt(0).id) == "AgreeButton.shortcut" &&
                  std::string(core.ActionAt(106).id) == "engine.map_export",
              "custom: appended actions never displace the built-in rows");
    }
}

void TestDispatch() {
    ClearLogs();
    CallbackState state;
    Core core;
    Ck2KeybindCallbacks callbacks = MakeCallbacks(&state, true, true, true);
    core.SetCallbacks(&callbacks);
    std::string error;
    Check(core.RegisterCustomAction("mod_fire", "mod", "Fire", "CTRL+ALT+K", &error) ==
              kCk2KeybindResult_Ok,
          "dispatch: custom action registered");
    const KeyChord customChord = ChordOf("CTRL+ALT+K");

    DispatchOutcome out = core.DispatchKeyDown(customChord, false, &error);
    Check(out.primary == DispatchPrimary::Custom && out.consumed && !out.needsCarrier &&
              !out.swallowed && out.customActionIds.size() == 1 &&
              out.customActionIds[0] == "mod_fire" && state.triggerCount == 1 &&
              state.triggeredIds.back() == "mod_fire",
          "dispatch: a custom chord fires actionTriggered with no carrier");
    out = core.DispatchKeyDown(customChord, true, &error);
    Check(out.repeatIgnored && out.consumed && state.triggerCount == 1,
          "dispatch: a repeat event does not fire the custom action again");

    const KeyChord unclaimed = ChordOf("CTRL+ALT+F12");
    out = core.DispatchKeyDown(unclaimed, false, &error);
    Check(out.primary == DispatchPrimary::Unclaimed && !out.consumed &&
              !out.toggle && !out.needsCarrier,
          "dispatch: an unclaimed chord passes through");

    Check(core.SetChord("engine.camera.up", "W", &error) == kCk2KeybindResult_Ok,
          "dispatch: engine camera bound to W");
    Check(core.RegisterCustomAction("mod_w", "mod", "W action", "W", &error) ==
              kCk2KeybindResult_Ok,
          "dispatch: custom action bound to W");
    const int triggerBefore = state.triggerCount;
    out = core.DispatchKeyDown(ChordOf("W"), false, &error);
    Check(out.primary == DispatchPrimary::Engine && out.consumed && out.needsCarrier &&
              std::find(out.engineActionIds.begin(), out.engineActionIds.end(),
                        "engine.camera.up") != out.engineActionIds.end() &&
              std::find(out.customActionIds.begin(), out.customActionIds.end(), "mod_w") !=
                  out.customActionIds.end() &&
              std::find(out.guiActionIds.begin(), out.guiActionIds.end(),
                        "mapmode_realms.shortcut") != out.guiActionIds.end() &&
              state.triggerCount == triggerBefore + 1,
          "dispatch: multiple claims trigger together with engine > custom > gui order");
    out = core.DispatchKeyDown(ChordOf("W"), true, &error);
    Check(out.repeatIgnored && out.consumed && state.triggerCount == triggerBefore + 1,
          "dispatch: repeat of a multi-claim chord fires nothing");

    const int togglesBefore = state.toggleCount;
    out = core.DispatchKeyDown(ChordOf("F10"), false, &error);
    Check(out.primary == DispatchPrimary::Toggle && out.toggle && out.consumed &&
              state.toggleCount == togglesBefore + 1 && !out.toggleUnconsumed,
          "dispatch: the toggle chord invokes toggleRequested and is consumed");
    out = core.DispatchKeyDown(ChordOf("F10"), true, &error);
    Check(out.repeatIgnored && out.consumed && state.toggleCount == togglesBefore + 1,
          "dispatch: toggle key repeat is ignored");

    Check(core.SetMenuOpen(true) == 1 && core.MenuOpen() == 1,
          "dispatch: SetMenuOpen returns the accepted state");
    const int beforeMenuTrigger = state.triggerCount;
    out = core.DispatchKeyDown(customChord, false, &error);
    Check(out.primary == DispatchPrimary::MenuSwallowed && out.consumed && out.swallowed &&
              out.customActionIds.empty() && state.triggerCount == beforeMenuTrigger,
          "dispatch: the open menu swallows custom chords");
    out = core.DispatchKeyDown(ChordOf("F10"), false, &error);
    Check(out.primary == DispatchPrimary::Toggle && out.consumed &&
              state.toggleCount == togglesBefore + 2,
          "dispatch: the toggle still works while the menu is open");
    Check(core.SetMenuOpen(false) == 0 && core.MenuOpen() == 0,
          "dispatch: closing the menu is accepted");
    out = core.DispatchKeyDown(customChord, false, &error);
    Check(out.primary == DispatchPrimary::Custom && state.triggerCount == beforeMenuTrigger + 1,
          "dispatch: custom actions fire again after the menu closes");

    error.clear();
    Check(core.BeginCapture("mapmode_realms.shortcut", &error) ==
                  kCk2KeybindResult_NotAllowed &&
              !error.empty() && !core.Capturing(),
          "dispatch: capture is refused while the menu is closed");
    core.SetMenuOpen(true);
    error.clear();
    Check(core.BeginCapture("nope", &error) == kCk2KeybindResult_NotFound &&
              error == "unknown action 'nope'",
          "dispatch: BeginCapture refuses an unknown action");
    error.clear();
    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok &&
              core.Capturing() && core.CapturingActionId() == "mapmode_realms.shortcut",
          "dispatch: BeginCapture arms capture while the menu is open");
    error.clear();
    Check(core.BeginCapture("mapmode_dynasties.shortcut", &error) ==
                  kCk2KeybindResult_CaptureBusy &&
              !error.empty(),
          "dispatch: a second BeginCapture is CaptureBusy");

    state = CallbackState{};
    const int triggerAtCapture = state.triggerCount;
    out = core.DispatchKeyDown(customChord, false, &error);
    Check(out.primary == DispatchPrimary::Capture && out.captureHandled && out.consumed &&
              out.captureResult == kCk2KeybindCapture_Chosen && state.captureCount == 1 &&
              state.captureAction == "mapmode_realms.shortcut" &&
              state.captureChord == "CTRL+ALT+K" &&
              state.triggerCount == triggerAtCapture && !core.Capturing(),
          "dispatch: capture swallows the key, reports Chosen and does not fire the action");

    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "dispatch: capture armed again");
    out = core.DispatchKeyDown(ChordOf("ESCAPE"), false, &error);
    Check(out.captureHandled && out.captureResult == kCk2KeybindCapture_Cancelled &&
              state.captureCount == 2 && state.captureChord.empty() && !core.Capturing(),
          "dispatch: ESCAPE cancels capture with an empty chord");

    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "dispatch: capture armed for cancel");
    core.CancelCapture();
    Check(!core.Capturing() && state.captureCount == 3 &&
              state.captureResult == kCk2KeybindCapture_Cancelled && state.captureChord.empty(),
          "dispatch: CancelCapture reports Cancelled once");
    core.CancelCapture();
    Check(state.captureCount == 3, "dispatch: CancelCapture without capture is a no-op");

    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "dispatch: capture armed for invalid chord");
    error.clear();
    const KeyChord guiChord{41, kModGui};
    out = core.DispatchKeyDown(guiChord, false, &error);
    Check(out.captureHandled && out.captureResult == kCk2KeybindCapture_Invalid &&
              state.captureCount == 4 && state.captureChord.empty() &&
              error == "invalid chord: the Windows key cannot be used" && !core.Capturing(),
          "dispatch: an invalid capture chord reports Invalid with the grammar error");

    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "dispatch: capture armed for reserved chord");
    error.clear();
    const int togglesAtReserved = state.toggleCount;
    out = core.DispatchKeyDown(ChordOf("F10"), false, &error);
    Check(out.captureHandled && out.captureResult == kCk2KeybindCapture_Invalid &&
              state.captureCount == 5 && state.toggleCount == togglesAtReserved &&
              error == "reserved: 'F10' is the menu toggle" && !core.Capturing(),
          "dispatch: the reserved toggle chord is refused inside capture");
    core.SetMenuOpen(false);

    {
        Core noToggle;
        CallbackState other;
        Ck2KeybindCallbacks callbacksV2 = MakeCallbacks(&other, false, true, true);
        Check(noToggle.SetCallbacks(&callbacksV2), "dispatch: callbacks without toggle accepted");
        ClearLogs();
        out = noToggle.DispatchKeyDown(ChordOf("F10"), false, &error);
        Check(out.primary == DispatchPrimary::Toggle && out.toggleUnconsumed && !out.consumed &&
                  CountLogs("no toggle callback") == 1,
              "dispatch: without a toggle callback the toggle is not consumed and logs once");
        out = noToggle.DispatchKeyDown(ChordOf("F10"), false, &error);
        Check(out.toggleUnconsumed && CountLogs("no toggle callback") == 1,
              "dispatch: the missing toggle callback is logged only once");
    }
}

void TestAbiLayout() {
    static_assert(sizeof(Ck2KeybindActionInfo) == 520, "Ck2KeybindActionInfo size");
    static_assert(sizeof(Ck2KeybindCallbacks) == 40, "Ck2KeybindCallbacks size");
    static_assert(sizeof(Ck2KeybindCustomAction) == 40, "Ck2KeybindCustomAction size");
    static_assert(sizeof(Ck2KeybindApi) == 120, "Ck2KeybindApi size");
    static_assert(offsetof(Ck2KeybindActionInfo, source) == 488, "source offset");
    static_assert(offsetof(Ck2KeybindCallbacks, actionTriggered) == 32,
                  "actionTriggered offset");
    static_assert(CK2KEYBIND_ABI_VERSION == 1u, "ABI version");
    static_assert(CK2KEYBIND_CALLBACKS_VERSION == 2u, "callbacks version");
    Check(sizeof(Ck2KeybindActionInfo) == 520 && sizeof(Ck2KeybindCustomAction) == 40 &&
              sizeof(Ck2KeybindCallbacks) == 40 && sizeof(Ck2KeybindApi) == 120 &&
              offsetof(Ck2KeybindActionInfo, source) == 488 &&
              offsetof(Ck2KeybindCallbacks, actionTriggered) == 32 &&
              CK2KEYBIND_ABI_VERSION == 1u && CK2KEYBIND_CALLBACKS_VERSION == 2u,
          "abi: pinned struct sizes, offsets and versions match the header");
}

}  // namespace

int main() {
    SetLogSink(&TestLogSink);
    TestChordGrammar();
    TestActionTable();
    TestEffectiveChords();
    TestPersistence();
    TestStore();
    TestCustomActions();
    TestDispatch();
    TestAbiLayout();
    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
