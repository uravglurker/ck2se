// Game-free core tests for CK2KEYBIND: chord grammar, action table shape, effective
// chords, override/persistence model, conflicts, custom actions, capture and dispatch.
#include "ck2keybind_abi.h"
#include "ck2keybind_core.h"
#include "ck2keybind_input.h"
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
        callbacks.version = CK2KEYBIND_CALLBACKS_VERSION;
        callbacks.structSize = sizeof(callbacks);
        callbacks.actionTriggered = [](void*, const char*) {};
        Check(core.SetCallbacks(&callbacks), "persistence: callbacks accepted for custom");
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
    const std::wstring expectedSuffix = L"ck2se\\config\\keybinds.json";
    Check(configPath.size() >= expectedSuffix.size() &&
              configPath.compare(configPath.size() - expectedSuffix.size(),
                                 expectedSuffix.size(), expectedSuffix) == 0,
          "store: config path ends in ck2se\\config\\keybinds.json");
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
          "store: atomic write creates the ck2se\\config directory and the config");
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
    int bindingsChangedCount = 0;
};

struct CallbacksV2 {
    std::uint32_t version;
    std::uint32_t structSize;
    void* user;
    Ck2KeybindToggleRequestedFn toggleRequested;
    Ck2KeybindCaptureCompletedFn captureCompleted;
    Ck2KeybindActionTriggeredFn actionTriggered;
};
static_assert(sizeof(CallbacksV2) == 40, "callbacks version 2 prefix size");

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

void CK2KEYBIND_CALL OnBindingsChanged(void* user) {
    ++static_cast<CallbackState*>(user)->bindingsChangedCount;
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
    callbacks.bindingsChanged = &OnBindingsChanged;
    return callbacks;
}

void TestCallbacks() {
    CallbackState state;
    {
        Core core;
        core.NotifyBindingsChanged();
        Ck2KeybindCallbacks v1{};
        v1.version = 1;
        v1.structSize = 32;
        v1.user = &state;
        Check(core.SetCallbacks(&v1), "callbacks: version 1 accepted");
        core.NotifyBindingsChanged();
        Check(state.bindingsChangedCount == 0,
              "callbacks: version 1 has no bindingsChanged callback");

        CallbacksV2 v2{};
        v2.version = 2;
        v2.structSize = sizeof(CallbacksV2);
        v2.user = &state;
        v2.actionTriggered = &OnAction;
        Check(core.SetCallbacks(reinterpret_cast<const Ck2KeybindCallbacks*>(&v2)) &&
                  core.CallbacksReadyForCustom(),
              "callbacks: version 2 prefix accepted for custom actions");
        core.NotifyBindingsChanged();
        Check(state.bindingsChangedCount == 0,
              "callbacks: version 2 has no bindingsChanged callback");

        Ck2KeybindCallbacks v3 = MakeCallbacks(&state, true, true, true);
        Check(core.SetCallbacks(&v3) && core.CallbacksReadyForCustom(),
              "callbacks: version 3 accepted");
        core.NotifyBindingsChanged();
        Check(state.bindingsChangedCount == 1,
              "callbacks: version 3 fires bindingsChanged");
        {
            CallbacksV2 shortV2 = v2;
            shortV2.structSize = sizeof(CallbacksV2) - 1;
            Check(!core.SetCallbacks(reinterpret_cast<const Ck2KeybindCallbacks*>(&shortV2)),
                  "callbacks: a short version 2 struct is refused");
            Ck2KeybindCallbacks shortV3 = v3;
            shortV3.structSize = sizeof(Ck2KeybindCallbacks) - 1;
            Check(!core.SetCallbacks(&shortV3),
                  "callbacks: a short version 3 struct is refused");
            Ck2KeybindCallbacks badVersion = v3;
            badVersion.version = CK2KEYBIND_CALLBACKS_VERSION + 1;
            Check(!core.SetCallbacks(&badVersion),
                  "callbacks: an unknown callbacks version is refused");
            core.NotifyBindingsChanged();
            Check(state.bindingsChangedCount == 2,
                  "callbacks: a refused SetCallbacks keeps the installed callback");
        }
    }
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
              "custom: callbacks with actionTriggered are ready");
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
        Ck2KeybindCallbacks callbacksNoToggle = MakeCallbacks(&other, false, true, true);
        Check(noToggle.SetCallbacks(&callbacksNoToggle),
              "dispatch: callbacks without toggle accepted");
        ClearLogs();
        out = noToggle.DispatchKeyDown(ChordOf("F10"), false, &error);
        Check(out.primary == DispatchPrimary::Toggle && out.toggleUnconsumed && !out.consumed &&
                  CountLogs("no toggle callback") == 1,
              "dispatch: without a toggle callback the toggle is not consumed and logs once");
        out = noToggle.DispatchKeyDown(ChordOf("F10"), false, &error);
        Check(out.toggleUnconsumed && CountLogs("no toggle callback") == 1,
              "dispatch: the missing toggle callback is logged only once");
        out = noToggle.DispatchKeyDown(ChordOf("F10"), true, &error);
        Check(out.toggleUnconsumed && !out.consumed,
              "dispatch: a repeat of the unhandled toggle is not consumed either");
    }
}

std::uint32_t UsCharScancode(std::uint32_t ch) {
    if (ch >= 'a' && ch <= 'z') return 4u + (ch - 'a');
    if (ch >= 'A' && ch <= 'Z') return 4u + (ch - 'A');
    if (ch >= '1' && ch <= '9') return 30u + (ch - '1');
    if (ch == '0') return 39u;
    switch (ch) {
        case ' ': return 44;
        case '-': return 45;
        case '=': return 46;
        case '[': return 47;
        case ']': return 48;
        case '\\': return 49;
        case ';': return 51;
        case '\'': return 52;
        case '`': return 53;
        case ',': return 54;
        case '.': return 55;
        case '/': return 56;
        default: return 0;
    }
}

KeyDescriptor Desc(std::int32_t code, std::uint8_t isCharacter) {
    KeyDescriptor d;
    d.code = code;
    d.isCharacter = isCharacter;
    return d;
}

RawKeyEvent KeyDown(std::uint32_t scancode, std::uint16_t mod, bool repeat = false) {
    RawKeyEvent e;
    e.kind = RawEventKind::KeyDown;
    e.scancode = scancode;
    e.mod = mod;
    e.repeat = repeat;
    return e;
}

RawKeyEvent KeyUp(std::uint32_t scancode, std::uint16_t mod = 0) {
    RawKeyEvent e;
    e.kind = RawEventKind::KeyUp;
    e.scancode = scancode;
    e.mod = mod;
    return e;
}

RawKeyEvent TextEvent(RawEventKind kind = RawEventKind::TextInput) {
    RawKeyEvent e;
    e.kind = kind;
    return e;
}

// Writes an MSVC std::string image (data at +0, size at +0x10, capacity at
// +0x18) the way the live element and its definition object hold their names.
void WriteMsString(unsigned char* base, const std::string& text, bool heap,
                   std::string* storage) {
    std::memset(base, 0, 0x20);
    std::uint64_t size = text.size();
    std::uint64_t capacity = 15;
    if (heap) {
        *storage = text;
        const char* data = storage->c_str();
        std::memcpy(base, &data, sizeof(data));
        capacity = std::max<std::uint64_t>(16, size + 1);
    } else if (!text.empty()) {
        std::memcpy(base, text.data(), text.size());
    }
    std::memcpy(base + 0x10, &size, sizeof(size));
    std::memcpy(base + 0x18, &capacity, sizeof(capacity));
}

// Live shortcut control image: std::string name at +0x10, definition pointer
// at +0x30, guiButton descriptors at +0x9C/+0xA0 (plain) and +0xA4/+0xA8.
struct ControlFixture {
    alignas(8) unsigned char bytes[0x1c0] = {};
    alignas(8) unsigned char definition[0x50] = {};
    std::string heapStorage;

    void SetDefinitionName(const std::string& name, bool heap) {
        std::memset(definition, 0, sizeof(definition));
        WriteMsString(definition + 0x10, name, heap, &heapStorage);
        const std::uint64_t pointer = reinterpret_cast<std::uint64_t>(definition);
        std::memcpy(bytes + 0x30, &pointer, sizeof(pointer));
    }

    void SetLiveName(const std::string& name, bool heap) {
        WriteMsString(bytes + 0x10, name, heap, &heapStorage);
    }

    void SetPlainDescriptor(std::int32_t code, std::uint8_t isCharacter) {
        std::memcpy(bytes + 0x9c, &code, sizeof(code));
        bytes[0xa0] = isCharacter;
    }
};

void TestDescriptorAndMatcher() {
    ClearLogs();
    {
        KeyChord chord{};
        Check(DescriptorToChord(Desc(0x1b, 0), &UsCharScancode, &chord) &&
                  chord == ChordOf("ESCAPE"),
              "descriptor: named ESCAPE maps to the ESCAPE chord");
        Check(DescriptorToChord(Desc(0x0d, 0), &UsCharScancode, &chord) &&
                  chord == ChordOf("ENTER"),
              "descriptor: named ENTER maps to the ENTER chord");
        Check(DescriptorToChord(Desc(0x43, 0), &UsCharScancode, &chord) &&
                  chord == ChordOf("F10"),
              "descriptor: named F10 maps to F10");
        Check(DescriptorToChord(Desc(0x52, 0), &UsCharScancode, &chord) &&
                  chord == ChordOf("UP") && DescriptorToChord(Desc(0x4f, 0), &UsCharScancode, &chord) &&
                  chord == ChordOf("RIGHT") &&
                  DescriptorToChord(Desc(0x4b, 0), &UsCharScancode, &chord) &&
                  chord == ChordOf("PAGE_UP") &&
                  DescriptorToChord(Desc(0x7f, 0), &UsCharScancode, &chord) &&
                  chord == ChordOf("DEL"),
              "descriptor: named arrows, PAGE_UP and DEL map to chords");
        Check(DescriptorToChord(Desc('w', 1), &UsCharScancode, &chord) && chord == ChordOf("W") &&
                  DescriptorToChord(Desc('V', 1), &UsCharScancode, &chord) &&
                  chord == ChordOf("SHIFT+V") &&
                  DescriptorToChord(Desc('z', 1), &UsCharScancode, &chord) &&
                  chord == ChordOf("Z") &&
                  DescriptorToChord(Desc('?', 1), &UsCharScancode, &chord) &&
                  chord == ChordOf("SHIFT+SLASH") &&
                  DescriptorToChord(Desc('"', 1), &UsCharScancode, &chord) &&
                  chord == ChordOf("SHIFT+APOSTROPHE") &&
                  DescriptorToChord(Desc('1', 1), &UsCharScancode, &chord) &&
                  chord == ChordOf("1") &&
                  DescriptorToChord(Desc(',', 1), &UsCharScancode, &chord) &&
                  chord == ChordOf("COMMA") &&
                  DescriptorToChord(Desc('.', 1), &UsCharScancode, &chord) &&
                  chord == ChordOf("PERIOD") &&
                  DescriptorToChord(Desc('-', 1), &UsCharScancode, &chord) &&
                  chord == ChordOf("MINUS"),
              "descriptor: character codes map through the census rules and layout resolver");
        Check(!DescriptorToChord(Desc(0, 0), &UsCharScancode, &chord) &&
                  !DescriptorToChord(Desc('w', 1), nullptr, &chord) &&
                  !DescriptorToChord(Desc(0x99, 0), &UsCharScancode, &chord),
              "descriptor: unbound, unresolvable and unknown codes are refused");
    }
    {
        Core core;
        GuiNameMap names;
        names.Build(core);
        Check(names.Contains("AgreeButton") && names.Contains("agreebutton") &&
                  names.Contains("MAPMODE_REALMS") && !names.Contains("not_in_table") &&
                  !names.Contains(""),
              "matcher: element names are found case-insensitively and non-table names fail");
        Check(names.Find("mapmode_realms", "shortcut") == core.FindAction("mapmode_realms.shortcut") &&
                  names.Find("splitinhalfbutton", "priority_shortcut") ==
                      core.FindAction("splitinhalfbutton.priority_shortcut") &&
                  names.Find("splitinhalfbutton", "shortcut") ==
                      core.FindAction("splitinhalfbutton.shortcut"),
              "matcher: the name map splits shortcut and priority_shortcut actions");

        const KeyChord enter = ChordOf("ENTER");
        const KeyChord escape = ChordOf("ESCAPE");
        MatcherDecision d = DecideCarrierMatch(core, names, "AgreeButton", Desc(0x0d, 0),
                                               Desc(0, 0), enter, false, false, &UsCharScancode);
        Check(d.match && d.actionIndex == core.FindAction("AgreeButton.shortcut") &&
                  d.synthetic.code == 0x0d && d.synthetic.isCharacter == 0,
              "matcher: AgreeButton with ENTER matches ENTER in the plain pass");
        d = DecideCarrierMatch(core, names, "agreementbutton", Desc(0x0d, 0), Desc(0, 0), enter,
                               false, false, &UsCharScancode);
        Check(!d.match, "matcher: a different element name does not match a table name");
        d = DecideCarrierMatch(core, names, "AGREEBUTTON", Desc(0x0d, 0), Desc(0, 0), enter,
                               false, false, &UsCharScancode);
        Check(d.match, "matcher: live element-name lookup is case-insensitive");
        d = DecideCarrierMatch(core, names, "AgreeButton", Desc(0x1b, 0), Desc(0, 0), escape,
                               false, false, &UsCharScancode);
        Check(d.match && d.synthetic.code == 0x1b,
              "matcher: a divergent AgreeButton declaration matches its own ESCAPE descriptor");
        d = DecideCarrierMatch(core, names, "AgreeButton", Desc(0x1b, 0), Desc(0, 0), enter,
                               false, false, &UsCharScancode);
        Check(!d.match,
              "matcher: the group defaultChord does not make ESCAPE match ENTER");
        d = DecideCarrierMatch(core, names, "close_button", Desc('z', 1), Desc(0, 0),
                               ChordOf("Z"), false, false, &UsCharScancode);
        Check(d.match && d.synthetic.code == 'z' && d.synthetic.isCharacter == 1,
              "matcher: close_button keeps its Z character declaration");
        d = DecideCarrierMatch(core, names, "loadtoshipbutton", Desc('v', 1), Desc(0, 0),
                               ChordOf("SHIFT+V"), false, false, &UsCharScancode);
        Check(!d.match, "matcher: SHIFT+V does not match a lowercase v descriptor");
        d = DecideCarrierMatch(core, names, "loadtoshipbutton", Desc('V', 1), Desc(0, 0),
                               ChordOf("SHIFT+V"), false, false, &UsCharScancode);
        Check(d.match, "matcher: SHIFT+V matches the uppercase V descriptor");

        const KeyChord n = ChordOf("N");
        const KeyChord s = ChordOf("S");
        d = DecideCarrierMatch(core, names, "splitinhalfbutton", Desc('n', 1), Desc('s', 1), s,
                               true, false, &UsCharScancode);
        Check(d.match && d.actionIndex == core.FindAction("splitinhalfbutton.priority_shortcut") &&
                  d.synthetic.code == 's',
              "matcher: priority pass selects the priority descriptor");
        d = DecideCarrierMatch(core, names, "splitinhalfbutton", Desc('n', 1), Desc('s', 1), n,
                               true, false, &UsCharScancode);
        Check(!d.match, "matcher: priority pass ignores the plain descriptor");
        d = DecideCarrierMatch(core, names, "splitinhalfbutton", Desc('n', 1), Desc('s', 1), n,
                               false, false, &UsCharScancode);
        Check(d.match && d.actionIndex == core.FindAction("splitinhalfbutton.shortcut") &&
                  d.synthetic.code == 'n',
              "matcher: plain pass selects the plain descriptor first");
        d = DecideCarrierMatch(core, names, "splitinhalfbutton", Desc('n', 1), Desc('s', 1), s,
                               false, false, &UsCharScancode);
        Check(d.match && d.actionIndex == core.FindAction("splitinhalfbutton.priority_shortcut"),
              "matcher: plain pass falls back to the priority descriptor");
        d = DecideCarrierMatch(core, names, "splitinhalfbutton", Desc('n', 1), Desc('s', 1), s,
                               false, true, &UsCharScancode);
        Check(d.match && d.synthetic.code == 's',
              "matcher: checkbox order matches plain then priority without a pass flag");

        Check(DecideMatcherMode(false, false, true, false) == MatcherMode::kPassOriginal &&
                  DecideMatcherMode(false, true, true, false) == MatcherMode::kSuppress &&
                  DecideMatcherMode(false, true, false, false) == MatcherMode::kPassOriginal &&
                  DecideMatcherMode(true, true, true, false) == MatcherMode::kCarrier &&
                  DecideMatcherMode(true, true, false, false) == MatcherMode::kSuppress &&
                  DecideMatcherMode(false, true, true, true) == MatcherMode::kSuppress &&
                  DecideMatcherMode(false, false, true, true) == MatcherMode::kPassOriginal &&
                  DecideMatcherMode(true, true, true, true) == MatcherMode::kSuppress,
              "matcher: mode keeps clicks vanilla, blocks raw keys on table controls, routes "
              "the carrier and gates keys while the menu is open");

        std::string error;
        Check(core.SetChord("AgreeButton.shortcut", "CTRL+ALT+A", &error) ==
                  kCk2KeybindResult_Ok,
              "matcher: AgreeButton override set");
        d = DecideCarrierMatch(core, names, "AgreeButton", Desc(0x1b, 0), Desc(0, 0),
                               ChordOf("CTRL+ALT+A"), false, false, &UsCharScancode);
        Check(d.match && d.synthetic.code == 0x1b,
              "matcher: with an override every declaration matches the override");
        d = DecideCarrierMatch(core, names, "AgreeButton", Desc(0x1b, 0), Desc(0, 0), escape,
                               false, false, &UsCharScancode);
        Check(!d.match, "matcher: an overridden declaration no longer matches its vanilla chord");
        Check(core.SetChord("splitinhalfbutton.shortcut", "", &error) == kCk2KeybindResult_Ok,
              "matcher: shortcut override to unbound");
        d = DecideCarrierMatch(core, names, "splitinhalfbutton", Desc('n', 1), Desc('s', 1), n,
                               false, false, &UsCharScancode);
        Check(!d.match &&
                  DecideCarrierMatch(core, names, "splitinhalfbutton", Desc('n', 1), Desc('s', 1),
                                     s, false, false, &UsCharScancode)
                      .match,
              "matcher: an unbound override disables that property only");
    }
}

void TestFrontEndDispatchAndGates() {
    ClearLogs();
    Core core;
    CallbackState state;
    Ck2KeybindCallbacks callbacks = MakeCallbacks(&state, true, true, true);
    core.SetCallbacks(&callbacks);
    std::string error;
    Check(core.RegisterCustomAction("mod_fire", "mod", "Fire", "CTRL+ALT+K", &error) ==
              kCk2KeybindResult_Ok,
          "front: custom action registered");
    Check(core.SetChord("engine.map_export", "CTRL+ALT+M", &error) == kCk2KeybindResult_Ok,
          "front: map export bound to CTRL+ALT+M");
    InputFrontEnd front(&core);

    {
        const EventOutcome out = front.ProcessEvent(KeyDown(6, 0));  // claimed C
        Check(out.swallow && out.pushCarrier && out.carrierChord == ChordOf("C") &&
                  out.primary == DispatchPrimary::Gui && front.Counters().gui == 1 &&
                  front.Counters().carriers == 1 && front.IsKeyHidden(6),
              "front: a claimed GUI letter consumes the key, hides it and queues a carrier");
        const EventOutcome text = front.ProcessEvent(TextEvent());
        Check(text.swallow && front.Counters().textSwallowed == 1,
              "front: the paired TEXTINPUT of a claimed key is swallowed");
        const EventOutcome up = front.ProcessEvent(KeyUp(6));
        Check(up.swallow && !front.IsKeyHidden(6), "front: the claimed key-up is swallowed");
        const EventOutcome after = front.ProcessEvent(TextEvent());
        Check(!after.swallow, "front: unclaimed text passes after the key-up");
    }
    {
        const EventOutcome w = front.ProcessEvent(KeyDown(26, 0));
        Check(w.swallow && w.pushCarrier && w.carrierChord == ChordOf("W"),
              "front: plain W is claimed as the GUI mapmode chord");
        front.ProcessEvent(KeyUp(26));
        const EventOutcome ctrlW = front.ProcessEvent(KeyDown(26, 0x0040));
        Check(!ctrlW.swallow && !ctrlW.pushCarrier && ctrlW.primary == DispatchPrimary::Unclaimed,
              "front: CTRL+W is a different exact-set chord and passes unclaimed");
        front.ProcessEvent(KeyUp(26));
        const EventOutcome shiftV = front.ProcessEvent(KeyDown(25, 0x0001));
        Check(shiftV.swallow && shiftV.pushCarrier && shiftV.carrierChord == ChordOf("SHIFT+V"),
              "front: SHIFT+V resolves the shifted declaration");
        front.ProcessEvent(KeyUp(25));
        const EventOutcome ctrlV = front.ProcessEvent(KeyDown(25, 0x0040));
        Check(!ctrlV.swallow, "front: CTRL+V does not fire a V binding");
        front.ProcessEvent(KeyUp(25));
    }
    {
        const int triggersBefore = state.triggerCount;
        const EventOutcome custom = front.ProcessEvent(KeyDown(14, 0x0040 | 0x0100));
        Check(custom.swallow && !custom.pushCarrier && custom.primary == DispatchPrimary::Custom &&
                  state.triggerCount == triggersBefore + 1 &&
                  state.triggeredIds.back() == "mod_fire" && front.Counters().custom == 1 &&
                  front.IsKeyHidden(14),
              "front: a custom chord fires actionTriggered, consumes with no carrier and hides "
              "its key");
        const EventOutcome repeat =
            front.ProcessEvent(KeyDown(14, 0x0040 | 0x0100, true));
        Check(repeat.swallow && !repeat.pushCarrier && state.triggerCount == triggersBefore + 1 &&
                  front.Counters().repeatIgnored == 1,
              "front: a custom chord repeat is swallowed without firing again");
        const EventOutcome customUp = front.ProcessEvent(KeyUp(14));
        Check(customUp.swallow && !front.IsKeyHidden(14),
              "front: the custom chord key-up is swallowed and stops hiding the key");
    }
    {
        const EventOutcome shot = front.ProcessEvent(KeyDown(68, 0));  // F11
        Check(shot.swallow && front.HasScreenshotTap() && front.Counters().engineTaps == 1,
              "front: F11 claims the screenshot tap");
        Check(front.ConsumeScreenshotTap() && !front.ConsumeScreenshotTap(),
              "front: the screenshot tap is a one-shot latch");
        front.ProcessEvent(KeyUp(68));
        const EventOutcome mapTap = front.ProcessEvent(KeyDown(16, 0x0040 | 0x0100));  // M
        Check(mapTap.swallow && front.HasMapExportTap() && front.ConsumeMapExportTap(),
              "front: the map-export tap is claimed and latched");
        front.ProcessEvent(KeyUp(16));
    }
    {
        const int togglesBefore = state.toggleCount;
        const EventOutcome f10 = front.ProcessEvent(KeyDown(67, 0));
        Check(f10.swallow && f10.primary == DispatchPrimary::Toggle &&
                  state.toggleCount == togglesBefore + 1 && front.IsKeyHidden(67),
              "front: the toggle chord fires toggleRequested and is consumed");
        const EventOutcome f10Repeat = front.ProcessEvent(KeyDown(67, 0, true));
        Check(f10Repeat.swallow && state.toggleCount == togglesBefore + 1,
              "front: toggle repeat is swallowed and does not fire again");
        const EventOutcome f10Up = front.ProcessEvent(KeyUp(67));
        Check(f10Up.swallow && !front.IsKeyHidden(67),
              "front: the toggle key-up is swallowed so the poll never sees it");
    }
    {
        core.SetMenuOpen(true);
        front.OnMenuOpenChanged(true);
        const int triggersBefore = state.triggerCount;
        const EventOutcome swallowed = front.ProcessEvent(KeyDown(14, 0x0040 | 0x0100));
        Check(swallowed.swallow && swallowed.primary == DispatchPrimary::MenuSwallowed &&
                  state.triggerCount == triggersBefore && front.Counters().menuSwallowed > 0,
              "front: the open menu swallows claimed chords before dispatch");
        const EventOutcome menuText = front.ProcessEvent(TextEvent());
        Check(menuText.swallow, "front: the open menu swallows text input");
        front.ProcessEvent(KeyUp(14));
        const int togglesBefore = state.toggleCount;
        const EventOutcome toggleWhileOpen = front.ProcessEvent(KeyDown(67, 0));
        Check(toggleWhileOpen.swallow && state.toggleCount == togglesBefore + 1,
              "front: the toggle still fires while the menu is open");
        front.ProcessEvent(KeyUp(67));
        std::uint8_t real[kSdlScancodeCount] = {};
        real[14] = 1;
        real[30] = 1;
        std::uint8_t view[kSdlScancodeCount] = {};
        front.BuildView(real, true, view);
        bool allZero = true;
        for (std::uint8_t value : view) {
            if (value != 0) allZero = false;
        }
        Check(allZero, "front: the keyboard-state view is all zeros while the menu is open");
        core.SetMenuOpen(false);
        front.OnMenuOpenChanged(false);
        const EventOutcome afterMenu = front.ProcessEvent(KeyDown(6, 0));
        Check(afterMenu.swallow && afterMenu.pushCarrier,
              "front: chords dispatch again after the menu closes");
        front.ProcessEvent(KeyUp(6));
    }
    {
        Core noCallbacksCore;
        InputFrontEnd noCallbacks(&noCallbacksCore);
        ClearLogs();
        const EventOutcome out = noCallbacks.ProcessEvent(KeyDown(67, 0));
        Check(!out.swallow && out.primary == DispatchPrimary::Toggle &&
                  CountLogs("no toggle callback") == 1,
              "front: without a toggle callback F10 is not consumed");
        const EventOutcome repeat = noCallbacks.ProcessEvent(KeyDown(67, 0, true));
        Check(!repeat.swallow && repeat.primary == DispatchPrimary::Toggle,
              "front: without a callback an F10 repeat passes through too");
    }
    {
        Core logCore;
        CallbackState logState;
        Ck2KeybindCallbacks logCallbacks = MakeCallbacks(&logState, true, true, true);
        logCore.SetCallbacks(&logCallbacks);
        std::string logError;
        logCore.RegisterCustomAction("mod_log", "mod", "Log", "CTRL+ALT+J", &logError);
        InputFrontEnd logFront(&logCore);
        ClearLogs();
        logFront.ProcessEvent(KeyDown(13, 0x0040 | 0x0100));  // J
        logFront.ProcessEvent(KeyUp(13));
        logFront.ProcessEvent(KeyDown(13, 0x0040 | 0x0100));
        logFront.ProcessEvent(KeyUp(13));
        Check(logState.triggerCount == 2 && CountLogs("mod_log (custom)") == 1,
              "front: action log lines are deduplicated while the callback still fires");
    }
}

void TestArrowPassThrough() {
    ClearLogs();
    Core core;
    InputFrontEnd front(&core);

    const EventOutcome leftDown = front.ProcessEvent(KeyDown(80, 0));  // ledger prev
    Check(!leftDown.swallow && leftDown.pushCarrier &&
              leftDown.carrierChord == ChordOf("LEFT") &&
              leftDown.primary == DispatchPrimary::Gui && !front.IsKeyHidden(80),
          "arrow front: a GUI-claimed arrow passes raw to the camera and still queues its "
          "carrier");
    const EventOutcome leftRepeat = front.ProcessEvent(KeyDown(80, 0, true));
    Check(!leftRepeat.swallow && !leftRepeat.pushCarrier,
          "arrow front: an arrow repeat passes without another carrier");
    std::uint8_t arrowKeys[kSdlScancodeCount] = {};
    arrowKeys[80] = 1;
    std::uint8_t arrowView[kSdlScancodeCount] = {};
    front.BuildView(arrowKeys, false, arrowView);
    Check(arrowView[80] == 1, "arrow front: a GUI-claimed arrow stays held in the state view");
    const EventOutcome leftUp = front.ProcessEvent(KeyUp(80));
    Check(!leftUp.swallow, "arrow front: the GUI-claimed arrow key-up passes");
    Check(DecideMatcherMode(false, true, true, false) == MatcherMode::kSuppress,
          "arrow front: raw arrow events never reach a table control; the carrier fires "
          "ledger prev/next once");

    const EventOutcome rightDown = front.ProcessEvent(KeyDown(79, 0));  // ledger next
    Check(!rightDown.swallow && rightDown.pushCarrier &&
              rightDown.carrierChord == ChordOf("RIGHT") && !front.IsKeyHidden(79),
          "arrow front: RIGHT is passed through with its carrier too");
    front.ProcessEvent(KeyUp(79));

    core.SetMenuOpen(true);
    front.OnMenuOpenChanged(true);
    const EventOutcome menuLeft = front.ProcessEvent(KeyDown(80, 0));
    Check(menuLeft.swallow && front.IsKeyHidden(80),
          "arrow front: the open menu still swallows arrow keys");
    front.ProcessEvent(KeyUp(80));
    std::string error;
    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "arrow front: capture armed");
    const EventOutcome captureLeft = front.ProcessEvent(KeyDown(80, 0));
    Check(captureLeft.swallow && captureLeft.primary == DispatchPrimary::Capture &&
              !core.Capturing(),
          "arrow front: capture still swallows an arrow chord");
    front.ProcessEvent(KeyUp(80));
    core.SetMenuOpen(false);
    front.OnMenuOpenChanged(false);
}

void TestFrontEndCapture() {
    ClearLogs();
    Core core;
    CallbackState state;
    Ck2KeybindCallbacks callbacks = MakeCallbacks(&state, true, true, true);
    core.SetCallbacks(&callbacks);
    InputFrontEnd front(&core);
    core.SetMenuOpen(true);
    front.OnMenuOpenChanged(true);
    std::string error;

    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "capture-front: BeginCapture arms capture");
    const EventOutcome modDown = front.ProcessEvent(KeyDown(224, 0x0040));
    Check(modDown.swallow && core.Capturing() && state.captureCount == 0,
          "capture-front: a lone modifier keydown stays armed and is swallowed");
    const EventOutcome modUp = front.ProcessEvent(KeyUp(224));
    Check(modUp.swallow && core.Capturing(), "capture-front: the modifier key-up is swallowed");
    const EventOutcome modR = front.ProcessEvent(KeyDown(231, 0x0800));
    Check(modR.swallow && core.Capturing() && state.captureCount == 0,
          "capture-front: a lone right GUI modifier also stays armed");
    front.ProcessEvent(KeyUp(231));
    const EventOutcome chosen = front.ProcessEvent(KeyDown(14, 0x0001 | 0x0040));
    Check(chosen.swallow && !core.Capturing() && state.captureCount == 1 &&
                  state.captureChord == "CTRL+SHIFT+K" &&
                  state.captureResult == kCk2KeybindCapture_Chosen,
          "capture-front: the first non-modifier key composes and reports Chosen");
    Check(core.Overrides().empty() && core.CurrentChordString(core.FindAction("mapmode_realms.shortcut")) == "W",
          "capture-front: capture never auto-applies the chosen chord");
    front.ProcessEvent(KeyUp(14));

    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "capture-front: capture armed for ESCAPE");
    const EventOutcome escape = front.ProcessEvent(KeyDown(41, 0));
    Check(escape.swallow && !core.Capturing() && state.captureCount == 2 &&
              state.captureResult == kCk2KeybindCapture_Cancelled && state.captureChord.empty(),
          "capture-front: ESCAPE cancels capture with an empty chord");
    front.ProcessEvent(KeyUp(41));

    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "capture-front: capture armed for reserved chord");
    const EventOutcome reserved = front.ProcessEvent(KeyDown(67, 0));
    Check(reserved.swallow && !core.Capturing() && state.captureCount == 3 &&
              state.captureResult == kCk2KeybindCapture_Invalid,
          "capture-front: the reserved toggle chord reports Invalid");
    front.ProcessEvent(KeyUp(67));

    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "capture-front: capture armed for Windows key chord");
    const EventOutcome gui = front.ProcessEvent(KeyDown(14, 0x0400));
    Check(gui.swallow && !core.Capturing() && state.captureCount == 4 &&
              state.captureResult == kCk2KeybindCapture_Invalid,
          "capture-front: a Windows-modifier chord reports Invalid");
    front.ProcessEvent(KeyUp(14));

    Check(core.BeginCapture("mapmode_realms.shortcut", &error) == kCk2KeybindResult_Ok,
          "capture-front: capture armed for repeat");
    const EventOutcome repeat = front.ProcessEvent(KeyDown(14, 0, true));
    Check(repeat.swallow && core.Capturing() && state.captureCount == 4,
          "capture-front: a repeat keydown stays armed during capture");
    front.ProcessEvent(KeyUp(14));

    core.SetMenuOpen(false);
    front.OnMenuOpenChanged(false);
    Check(!core.Capturing() && state.captureCount == 5 &&
              state.captureResult == kCk2KeybindCapture_Cancelled,
          "capture-front: closing the menu cancels an armed capture");
}

void TestPanPlanner() {
    ClearLogs();
    Core core;
    std::string error;
    core.SetChord("engine.camera.up", "W", &error);
    core.SetChord("engine.camera.down", "S", &error);
    core.SetChord("engine.camera.left", "A", &error);
    core.SetChord("engine.camera.right", "D", &error);
    InputFrontEnd front(&core);

    std::uint8_t keys[kSdlScancodeCount] = {};
    PanPlan plan = front.PlanPan(keys, false);
    Check(plan.count == 0 && !front.PanActive(kPanUp),
          "pan: idle keys plan no events");
    keys[26] = 1;  // W
    plan = front.PlanPan(keys, false);
    Check(plan.count == 1 && plan.events[0].down && plan.events[0].direction == kPanUp &&
              front.PanActive(kPanUp) && front.Counters().panDown == 1,
          "pan: activation emits one arrow KEYDOWN");
    plan = front.PlanPan(keys, false);
    Check(plan.count == 0 && front.Counters().panDown == 1,
          "pan: holding emits nothing more");
    std::uint8_t view[kSdlScancodeCount] = {};
    front.BuildView(keys, false, view);
    Check(view[26] == 0 && view[82] == 1,
          "pan: the view hides the base key and presents the up arrow as held");

    keys[225] = 1;  // LSHIFT disqualifies the exact modifier set
    plan = front.PlanPan(keys, false);
    Check(plan.count == 1 && !plan.events[0].down && plan.events[0].direction == kPanUp &&
              !front.PanActive(kPanUp) && front.Counters().panUp == 1,
          "pan: a modifier change releases the held direction");
    keys[225] = 0;
    plan = front.PlanPan(keys, false);
    Check(plan.count == 1 && plan.events[0].down && front.PanActive(kPanUp),
          "pan: matching the exact set again reactivates");

    keys[7] = 1;  // D right
    plan = front.PlanPan(keys, false);
    Check(plan.count == 1 && plan.events[0].down && plan.events[0].direction == kPanRight &&
              front.PanActive(kPanUp) && front.PanActive(kPanRight),
          "pan: directions activate independently");

    plan = front.PlanPan(keys, true);
    Check(plan.count == 2 && !plan.events[0].down && !plan.events[1].down &&
              !front.PanActive(kPanUp) && !front.PanActive(kPanRight),
          "pan: opening the menu releases every held direction");
    plan = front.PlanPan(keys, false);
    Check(plan.count == 2 && plan.events[0].down && plan.events[1].down,
          "pan: directions re-arm after the menu closes");

    core.SetChord("engine.camera.up", "E", &error);  // binding change while W held
    plan = front.PlanPan(keys, false);
    Check(plan.count == 1 && !plan.events[0].down && plan.events[0].direction == kPanUp,
          "pan: a chord change releases the old held direction");
    keys[8] = 1;  // E
    plan = front.PlanPan(keys, false);
    Check(plan.count == 1 && plan.events[0].down && plan.events[0].direction == kPanUp,
          "pan: the new binding activates from the live key state");
    core.SetChord("engine.camera.right", "", &error);  // unbind
    plan = front.PlanPan(keys, false);
    Check(plan.count == 1 && !plan.events[0].down && plan.events[0].direction == kPanRight &&
              front.Counters().panUp == 5,
          "pan: unbinding a held direction releases it");

    std::uint8_t none[kSdlScancodeCount] = {};
    front.PlanPan(none, false);  // release up (E) before the next scenario
    core.SetChord("engine.camera.left", "CTRL+A", &error);
    std::uint8_t modKeys[kSdlScancodeCount] = {};
    modKeys[4] = 1;  // A
    plan = front.PlanPan(modKeys, false);
    Check(plan.count == 0 && !front.PanActive(kPanLeft),
          "pan: the base key without the chord modifier does not activate");
    modKeys[224] = 1;  // LCTRL
    plan = front.PlanPan(modKeys, false);
    Check(plan.count == 1 && plan.events[0].down && plan.events[0].direction == kPanLeft,
          "pan: the exact modifier set activates the chord");
}

void TestElementNameResolution() {
    ControlFixture fixture;
    char name[256] = {};
    fixture.SetLiveName("AgreeButton", false);
    Check(ReadElementName(fixture.bytes, name, sizeof(name)) &&
              std::string(name) == "AgreeButton",
          "name: the live element string at +0x10 is read first");
    fixture.SetDefinitionName("mapmode_realms", false);
    fixture.SetLiveName("", false);
    Check(ReadElementName(fixture.bytes, name, sizeof(name)) &&
              std::string(name) == "mapmode_realms",
          "name: an empty live string falls back to the definition name at +0x30");
    fixture.SetDefinitionName("mapmode_defacto_duchies", true);
    Check(ReadElementName(fixture.bytes, name, sizeof(name)) &&
              std::string(name) == "mapmode_defacto_duchies",
          "name: a heap-backed definition name resolves with its capacity");
    fixture.SetLiveName("live_name", false);
    Check(ReadElementName(fixture.bytes, name, sizeof(name)) &&
              std::string(name) == "live_name",
          "name: a non-empty live string still wins over the definition");
    fixture.SetLiveName("", false);
    const std::uint64_t badSize = 4096;
    std::memcpy(fixture.bytes + 0x20, &badSize, sizeof(badSize));
    Check(ReadElementName(fixture.bytes, name, sizeof(name)) &&
              std::string(name) == "mapmode_defacto_duchies",
          "name: a malformed live string falls back to the definition");
    const std::uint64_t noDefinition = 0;
    std::memcpy(fixture.bytes + 0x30, &noDefinition, sizeof(noDefinition));
    fixture.SetLiveName("", false);
    Check(!ReadElementName(fixture.bytes, name, sizeof(name)) && name[0] == '\0',
          "name: empty live name and no definition yields an empty name");
    Check(!ReadElementName(nullptr, name, sizeof(name)) &&
              !ReadElementName(fixture.bytes, nullptr, 0),
          "name: null control and zero capacity are refused");
}

void TestCarrierPending() {
    ClearLogs();
    Core core;
    InputFrontEnd front(&core);
    Check(front.PendingCarrierCount() == 0 && front.QueuedCarrierCount() == 0 &&
              !front.HasActiveCarrier() &&
              front.BeginDispatch(true) == CarrierDispatch::kNormal &&
              !front.HasActiveCarrier(),
          "carrier: empty state has no active chord and a lone F12 is a normal event");
    front.QueueCarrier(ChordOf("CTRL+1"));
    front.QueueCarrier(ChordOf("CTRL+2"));
    Check(front.PendingCarrierCount() == 2 && !front.HasActiveCarrier() &&
              front.BeginDispatch(true) == CarrierDispatch::kNormal &&
              front.PendingCarrierCount() == 2,
          "carrier: unpolled injections do not consume pending chords on a real F12");
    front.EndDispatch();
    front.OnInjectedCarrierPolled();
    Check(front.QueuedCarrierCount() == 1 &&
              front.BeginDispatch(true) == CarrierDispatch::kCarrierWithChord &&
              front.HasActiveCarrier() && front.ActiveCarrierChord() == ChordOf("CTRL+1") &&
              front.PendingCarrierCount() == 1 && front.QueuedCarrierCount() == 0,
          "carrier: 22702 binds the oldest pending chord to the queued carrier event");
    front.EndDispatch();
    Check(!front.HasActiveCarrier(), "carrier: EndDispatch ends the dispatch window");
    front.OnInjectedCarrierPolled();
    Check(front.BeginDispatch(true) == CarrierDispatch::kCarrierWithChord &&
              front.ActiveCarrierChord() == ChordOf("CTRL+2") &&
              front.PendingCarrierCount() == 0,
          "carrier: dispatch binding is FIFO");
    front.EndDispatch();
    Check(front.BeginDispatch(true) == CarrierDispatch::kNormal,
          "carrier: a later real F12 is normal again");
    front.OnInjectedCarrierPolled();
    Check(front.BeginDispatch(true) == CarrierDispatch::kCarrierStale &&
              !front.HasActiveCarrier(),
          "carrier: a queued injection with no pending chord is dropped as stale");
    front.QueueCarrier(ChordOf("CTRL+3"));
    front.OnInjectedCarrierPolled();
    front.OnMenuOpenChanged(true);
    Check(front.PendingCarrierCount() == 0 && front.QueuedCarrierCount() == 1,
          "carrier: opening the menu clears pending chords but remembers queued carriers");
    Check(front.BeginDispatch(true) == CarrierDispatch::kCarrierStale &&
              front.QueuedCarrierCount() == 0,
          "carrier: a carrier queued before the menu opened is dropped as stale");
    front.QueueCarrier(ChordOf("CTRL+4"));
    front.OnInjectedCarrierPolled();
    front.ExpireStaleCarriers();
    Check(front.PendingCarrierCount() == 0 && front.QueuedCarrierCount() == 0 &&
              front.BeginDispatch(true) == CarrierDispatch::kCarrierStale &&
              front.BeginDispatch(true) == CarrierDispatch::kNormal,
          "carrier: undrained carriers expire safely on the next pump tick");
    front.QueueCarrier(ChordOf("CTRL+5"));
    front.DropQueuedCarrierBack();
    Check(front.PendingCarrierCount() == 0,
          "carrier: a failed push can drop the last queued chord");
}

void TestCarrierDispatchOrder() {
    ClearLogs();
    Core core;
    GuiNameMap names;
    names.Build(core);
    InputFrontEnd front(&core);

    // Real pump order: a GUI chord is consumed and its F12 carrier KEYDOWN and
    // KEYUP are polled in the same pump call; the view tick drains the queued
    // GUI event through 22702 later, where the pending chord is bound.
    const EventOutcome chord = front.ProcessEvent(KeyDown(26, 0));  // W
    Check(chord.pushCarrier && chord.carrierChord == ChordOf("W"),
          "carrier-order: W is consumed and requests a carrier");
    front.QueueCarrier(chord.carrierChord);
    front.OnInjectedCarrierPolled();  // poll F12 KEYDOWN
    // F12 KEYUP is polled in the same pump call and does not touch the state.
    Check(!front.HasActiveCarrier() && front.PendingCarrierCount() == 1 &&
              front.QueuedCarrierCount() == 1,
          "carrier-order: both polls finish with the chord still pending, not active");
    const CarrierDispatch dispatch = front.BeginDispatch(true);
    Check(dispatch == CarrierDispatch::kCarrierWithChord && front.HasActiveCarrier() &&
              front.ActiveCarrierChord() == ChordOf("W") &&
              front.PendingCarrierCount() == 0 && front.QueuedCarrierCount() == 0,
          "carrier-order: 22702 drain binds the pending chord after the polls");
    // The live window-child guiButton leaves its own name string at +0x10
    // empty; the .gui name is on the definition object at +0x30. Reading only
    // the live string made the detour treat every control as non-table.
    ControlFixture control;
    control.SetDefinitionName("mapmode_realms", false);
    control.SetLiveName("", false);
    control.SetPlainDescriptor('w', 1);
    char controlName[256] = {};
    Check(ReadElementName(control.bytes, controlName, sizeof(controlName)) &&
              std::string(controlName) == "mapmode_realms",
          "carrier-order: the live control name resolves from its definition");
    const MatcherMode mode = DecideMatcherMode(front.HasActiveCarrier(), true,
                                               names.Contains(controlName), false);
    Check(mode == MatcherMode::kCarrier,
          "carrier-order: the matcher detour routes the carrier to the table control");
    const MatcherDecision decision = DecideCarrierMatch(
        core, names, controlName, Desc('w', 1), Desc(0, 0), front.ActiveCarrierChord(),
        false, false, &UsCharScancode);
    Check(decision.match && decision.synthetic.code == 'w' && decision.synthetic.isCharacter == 1 &&
              decision.actionIndex == core.FindAction("mapmode_realms.shortcut"),
          "carrier-order: the guiButton matcher fires mapmode_realms.shortcut");
    Check(DecideMatcherMode(front.HasActiveCarrier(), true, false, false) ==
              MatcherMode::kSuppress,
          "carrier-order: the carrier stays invisible to non-table controls");
    front.EndDispatch();
    Check(!front.HasActiveCarrier(), "carrier-order: the chord clears after the 22702 call");
    front.ProcessEvent(KeyUp(26));

    std::string error;
    Check(core.SetChord("AgreeButton.shortcut", "CTRL+ALT+A", &error) == kCk2KeybindResult_Ok,
          "carrier-order: AgreeButton override set");
    const EventOutcome over =
        front.ProcessEvent(KeyDown(4, 0x0040 | 0x0100));  // CTRL+ALT+A
    Check(over.pushCarrier && over.carrierChord == ChordOf("CTRL+ALT+A"),
          "carrier-order: the override chord is consumed for a carrier");
    front.QueueCarrier(over.carrierChord);
    front.OnInjectedCarrierPolled();
    Check(front.BeginDispatch(true) == CarrierDispatch::kCarrierWithChord,
          "carrier-order: second carrier bound at 22702");
    const MatcherDecision overrideMatch = DecideCarrierMatch(
        core, names, "AgreeButton", Desc(0x1b, 0), Desc(0, 0), front.ActiveCarrierChord(), false,
        false, &UsCharScancode);
    Check(overrideMatch.match && overrideMatch.synthetic.code == 0x1b &&
              overrideMatch.synthetic.isCharacter == 0 &&
              overrideMatch.actionIndex == core.FindAction("AgreeButton.shortcut"),
          "carrier-order: an ESCAPE descriptor fires on the CTRL+ALT+A override");
    const MatcherDecision oldMatch = DecideCarrierMatch(
        core, names, "AgreeButton", Desc(0x1b, 0), Desc(0, 0), ChordOf("ESCAPE"), false, false,
        &UsCharScancode);
    Check(!oldMatch.match, "carrier-order: the overridden vanilla ESCAPE no longer matches");
    front.EndDispatch();
    front.ProcessEvent(KeyUp(4));
}

void TestSyntheticInput() {
    ClearLogs();
    {
        std::uint32_t scancode = 0;
        const auto resolves = [&](const char* name, std::uint32_t expected) {
            std::uint32_t got = 0;
            return InjectKeyNameToScancode(name, &got) && got == expected;
        };
        Check(resolves("F10", 67) && resolves("f10", 67) && resolves("ESCAPE", 41) &&
                  resolves("escape", 41) && resolves("a", 4) && resolves("A", 4) &&
                  resolves("Z", 29) && resolves("0", 39) && resolves("9", 38) &&
                  resolves("SPACE", 44) && resolves("PAGE_UP", 75) && resolves("LEFT", 80),
              "synthetic: key names resolve case-insensitively and letters name the physical key");
        Check(!InjectKeyNameToScancode("", &scancode) && !InjectKeyNameToScancode("FOO", &scancode) &&
                  !InjectKeyNameToScancode("WIN", &scancode) &&
                  !InjectKeyNameToScancode("PAGE", &scancode) &&
                  !InjectKeyNameToScancode("\xc3\xa9", &scancode) &&
                  !InjectKeyNameToScancode(std::string(33, 'a'), &scancode),
              "synthetic: empty, unknown, non-ASCII and over-long key names are refused");
    }
    {
        std::string text;
        Check(InjectKeyText(26, 0, &text) && text == "w", "synthetic: w emits character text");
        Check(InjectKeyText(4, kModShift, &text) && text == "A",
              "synthetic: SHIFT+a emits shifted text");
        Check(InjectKeyText(30, kModShift, &text) && text == "!",
              "synthetic: SHIFT+1 emits the shifted digit glyph");
        Check(InjectKeyText(56, kModShift, &text) && text == "?",
              "synthetic: SHIFT+SLASH emits question mark");
        Check(InjectKeyText(44, kModShift, &text) && text == " ",
              "synthetic: SPACE emits a space");
        Check(InjectKeyText(6, 0, &text) && text == "c",
              "synthetic: c/v/x emit text and take the code path");
        Check(!InjectKeyText(41, 0, &text) && !InjectKeyText(67, 0, &text) &&
                  !InjectKeyText(40, 0, &text),
              "synthetic: named keys do not emit text input");
        Check(!InjectKeyText(26, kModCtrl, &text) && !InjectKeyText(26, kModAlt, &text) &&
                  !InjectKeyText(26, kModCtrl | kModShift, &text),
              "synthetic: Ctrl/Alt/Gui chords emit no text input");
    }
    {
        std::vector<std::string> parts;
        Check(SplitUtf8Codepoints("a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80", &parts) &&
                  parts.size() == 4 && parts[0] == "a" && parts[1] == "\xc3\xa9" &&
                  parts[2] == "\xe2\x82\xac" && parts[3] == "\xf0\x9f\x98\x80",
              "synthetic: UTF-8 splits into one string per codepoint");
        Check(!SplitUtf8Codepoints("", &parts) && !SplitUtf8Codepoints(std::string("a\0b", 3), &parts) &&
                  !SplitUtf8Codepoints("\x80", &parts) && !SplitUtf8Codepoints("\xc0\xaf", &parts) &&
                  !SplitUtf8Codepoints("\xed\xa0\x80", &parts) &&
                  !SplitUtf8Codepoints("\xf4\x90\x80\x80", &parts) &&
                  !SplitUtf8Codepoints("\xe2\x82", &parts),
              "synthetic: empty, NUL, overlong, surrogate, out-of-range and truncated UTF-8 are refused");
    }
    {
        Core core;
        InputFrontEnd front(&core);
        std::uint8_t real[kSdlScancodeCount] = {};
        std::uint8_t view[kSdlScancodeCount] = {};
        Check(front.SyntheticKeyDown(26, 0, false), "synthetic: down records a hold");
        front.BuildView(real, false, view);
        Check(view[26] == 1 && front.IsSyntheticHeld(26) && front.SyntheticHeldCount() == 1,
              "synthetic: a held key is presented in the keyboard state view");
        Check(front.SyntheticKeyDown(30, kModCtrl | kModShift, false), "synthetic: modifier hold");
        front.BuildView(real, false, view);
        Check(view[30] == 1 && view[224] == 1 && view[225] == 1 && view[226] == 0 &&
                  front.SyntheticModifiers() == (kModCtrl | kModShift),
              "synthetic: held modifiers appear as their scancodes in the view");
        std::uint8_t heldMods = 0;
        Check(front.SyntheticHoldModifiers(30, &heldMods) && heldMods == (kModCtrl | kModShift),
              "synthetic: hold modifiers are reported for the release event");
        // A claimed synthetic key is hidden until its key-up clears the claim.
        front.ProcessEvent(KeyDown(26, 0));
        front.BuildView(real, false, view);
        Check(view[26] == 0, "synthetic: a claimed synthetic key is hidden from the state view");
        front.ProcessEvent(KeyUp(26));
        front.BuildView(real, false, view);
        Check(view[26] == 1,
              "synthetic: clearing the event claim shows the still-held synthetic key again");
        std::uint8_t merged[kSdlScancodeCount] = {};
        front.MergeSyntheticState(real, merged);
        Check(merged[26] == 1 && merged[30] == 1 && merged[224] == 1 && merged[225] == 1,
              "synthetic: merged state exposes synthetic holds to the pan planner");
        Check(front.SyntheticKeyUp(30, &heldMods) && heldMods == (kModCtrl | kModShift),
              "synthetic: up removes the hold and reports its modifiers");
        front.BuildView(real, false, view);
        Check(view[30] == 0 && view[224] == 0 && view[225] == 0 &&
                  !front.IsSyntheticHeld(30),
              "synthetic: release clears the key and its modifier scancodes");
        front.BuildView(real, true, view);
        Check(view[26] == 0, "synthetic: the open-menu view stays all zeros");
        Check(front.SyntheticKeyUp(26, nullptr) && !front.SyntheticKeyUp(26, nullptr),
              "synthetic: up reports whether the key was held");
    }
    {
        Core core;
        InputFrontEnd front(&core);
        std::uint8_t real[kSdlScancodeCount] = {};
        std::uint8_t view[kSdlScancodeCount] = {};
        Check(front.SyntheticKeyDown(44, kModAlt, true), "synthetic: tap starts held");
        front.BuildView(real, false, view);
        Check(view[44] == 1 && view[226] == 1, "synthetic: tap is held in the state view");
        std::vector<SyntheticRelease> releases;
        front.AdvanceSyntheticTick(&releases);
        Check(releases.empty() && view[44] == 1 && front.IsSyntheticHeld(44),
              "synthetic: tap is still held after the first pump tick");
        front.AdvanceSyntheticTick(&releases);
        Check(releases.size() == 1 && releases[0].scancode == 44 &&
                  releases[0].modifiers == kModAlt && !front.IsSyntheticHeld(44),
              "synthetic: tap releases on the second pump tick with its modifiers");
        front.BuildView(real, false, view);
        Check(view[44] == 0 && view[226] == 0, "synthetic: the released tap leaves the view");
    }
    {
        Core core;
        InputFrontEnd front(&core);
        bool full = true;
        for (std::size_t i = 0; i < kMaxSyntheticHolds; ++i) {
            full = front.SyntheticKeyDown(static_cast<std::uint32_t>(30 + (i % 30)), 0, false) &&
                   full;
        }
        Check(full && front.SyntheticHeldCount() >= kMaxSyntheticHolds - 30,
              "synthetic: holds up to the capacity and dedupes repeated scancodes");
        bool sawCapRefusal = false;
        for (std::uint32_t sc = 100; sc < 512; ++sc) {
            if (!front.SyntheticKeyDown(sc, 0, false)) {
                sawCapRefusal = true;
                break;
            }
        }
        Check(sawCapRefusal && front.SyntheticHeldCount() == kMaxSyntheticHolds,
              "synthetic: the hold table refuses past its cap");
    }
}

void TestSyntheticMouse() {
    {
        std::string error;
        MouseInjectRequest request;
        request.x = 10;
        request.y = 20;
        request.action = 1;
        Check(ValidateMouseInject(request, &error) && error.empty(),
              "mouse: a default click request validates");
        request.action = 5;
        Check(!ValidateMouseInject(request, &error) && error == "invalid mouse action",
              "mouse: unknown actions are refused");
        request.action = 1;
        request.button = 3;
        Check(!ValidateMouseInject(request, &error) && error == "invalid mouse button",
              "mouse: unknown buttons are refused");
        request.button = 0;
        request.clicks = 0;
        Check(!ValidateMouseInject(request, &error) && error == "clicks must be between 1 and 8",
              "mouse: zero clicks are refused");
        request.clicks = 9;
        Check(!ValidateMouseInject(request, &error) && error == "clicks must be between 1 and 8",
              "mouse: more than eight clicks are refused");
        request.clicks = 1;
        request.action = 4;
        request.delta = 0;
        Check(!ValidateMouseInject(request, &error) && error == "wheel delta is required",
              "mouse: a wheel action needs a non-zero delta");
        request.delta = 33;
        Check(!ValidateMouseInject(request, &error) &&
                  error == "wheel delta is out of range (-32..32)",
              "mouse: an out-of-range wheel delta is refused");
        request.delta = -3;
        Check(ValidateMouseInject(request, &error) && error.empty(),
              "mouse: a wheel action with a delta validates");
    }
    {
        Check(SdlButtonFromOrdinal(0) == 1 && SdlButtonFromOrdinal(1) == 3 &&
                  SdlButtonFromOrdinal(2) == 2,
              "mouse: button ordinals map to SDL button numbers");
        Check(MouseMaskFromOrdinal(0) == kMouseMaskLeft &&
                  MouseMaskFromOrdinal(1) == kMouseMaskRight &&
                  MouseMaskFromOrdinal(2) == kMouseMaskMiddle,
              "mouse: button ordinals map to SDL button state bits");
        Check(MouseInRenderBounds(0, 0, 2560, 1080) &&
                  MouseInRenderBounds(2559, 1079, 2560, 1080) &&
                  !MouseInRenderBounds(2560, 0, 2560, 1080) &&
                  !MouseInRenderBounds(0, 1080, 2560, 1080) &&
                  !MouseInRenderBounds(-1, 0, 2560, 1080) &&
                  !MouseInRenderBounds(0, 0, 0, 1080),
              "mouse: bounds are the client/render grid, exclusive of the far edge");
    }
    {
        MouseInjectRequest request;
        request.x = 100;
        request.y = 200;
        request.action = 0;
        MouseEventPlan plan;
        PlanMouseEvents(request, false, 0, 0, 0, &plan);
        Check(plan.count == 1 && plan.events[0].type == kSdlMouseMotionEvent &&
                  plan.events[0].x == 100 && plan.events[0].y == 200 &&
                  plan.events[0].xrel == 0 && plan.events[0].yrel == 0 &&
                  plan.events[0].buttonsMask == 0 && plan.heldAfter == 0,
              "mouse: move from inactive plans one absolute motion event");
        PlanMouseEvents(request, true, 10, 20, kMouseMaskLeft, &plan);
        Check(plan.count == 1 && plan.events[0].xrel == 90 && plan.events[0].yrel == 180 &&
                  plan.events[0].buttonsMask == kMouseMaskLeft &&
                  plan.heldAfter == kMouseMaskLeft,
              "mouse: move from active carries relative deltas and held buttons");
    }
    {
        MouseInjectRequest request;
        request.x = 285;
        request.y = 40;
        request.action = 1;
        MouseEventPlan plan;
        PlanMouseEvents(request, false, 0, 0, 0, &plan);
        Check(plan.count == 3 && plan.events[0].type == kSdlMouseMotionEvent &&
                  plan.events[1].type == kSdlMouseButtonDownEvent &&
                  plan.events[1].sdlButton == 1 && plan.events[1].state == 1 &&
                  plan.events[1].clicks == 1 &&
                  plan.events[2].type == kSdlMouseButtonUpEvent &&
                  plan.events[2].sdlButton == 1 && plan.events[2].state == 0 &&
                  plan.events[2].clicks == 1 && plan.heldAfter == 0,
              "mouse: a left click plans motion, down and up");
        request.button = 1;
        request.clicks = 2;
        PlanMouseEvents(request, true, 285, 40, 0, &plan);
        Check(plan.count == 5 && plan.events[0].xrel == 0 && plan.events[1].clicks == 1 &&
                  plan.events[2].clicks == 1 && plan.events[3].clicks == 2 &&
                  plan.events[3].sdlButton == 3 && plan.events[3].state == 1 &&
                  plan.events[4].clicks == 2 && plan.events[4].sdlButton == 3 &&
                  plan.heldAfter == 0,
              "mouse: a right double-click plans two down/up pairs with incrementing clicks");
    }
    {
        MouseInjectRequest request;
        request.x = 5;
        request.y = 6;
        request.action = 2;
        request.button = 2;
        MouseEventPlan plan;
        PlanMouseEvents(request, false, 0, 0, 0, &plan);
        Check(plan.count == 2 && plan.events[0].type == kSdlMouseMotionEvent &&
                  plan.events[1].sdlButton == 2 && plan.events[1].state == 1 &&
                  plan.heldAfter == kMouseMaskMiddle,
              "mouse: middle down holds its button state");
        request.action = 3;
        request.button = 0;
        PlanMouseEvents(request, false, 0, 0, kMouseMaskLeft | kMouseMaskRight, &plan);
        Check(plan.count == 2 && plan.events[0].buttonsMask ==
                  (kMouseMaskLeft | kMouseMaskRight) &&
                  plan.events[1].type == kSdlMouseButtonUpEvent &&
                  plan.events[1].sdlButton == 1 && plan.events[1].state == 0 &&
                  plan.heldAfter == kMouseMaskRight,
              "mouse: up releases only its button bit");
        request.action = 4;
        request.delta = -3;
        PlanMouseEvents(request, false, 0, 0, 0, &plan);
        Check(plan.count == 2 && plan.events[1].type == kSdlMouseWheelEvent &&
                  plan.events[1].delta == -3 && plan.heldAfter == 0,
              "mouse: wheel plans motion and the wheel notch delta");
    }
    {
        SyntheticPointerState pointer;
        pointer.active = true;
        pointer.x = 10;
        pointer.y = 20;
        pointer.held = kMouseMaskLeft;
        pointer.Clear();
        Check(!pointer.active && pointer.held == 0,
              "mouse: a real mouse event clears the synthetic pointer position and holds");
    }
}

void TestAbiLayout() {
    static_assert(sizeof(Ck2KeybindActionInfo) == 520, "Ck2KeybindActionInfo size");
    static_assert(sizeof(Ck2KeybindCallbacks) == 48, "Ck2KeybindCallbacks size");
    static_assert(sizeof(Ck2KeybindCustomAction) == 40, "Ck2KeybindCustomAction size");
    static_assert(sizeof(Ck2KeybindInjectInfo) == 28, "Ck2KeybindInjectInfo size");
    static_assert(sizeof(Ck2KeybindMouseInfo) == 32, "Ck2KeybindMouseInfo size");
    static_assert(sizeof(Ck2KeybindApi) == 144, "Ck2KeybindApi size");
    static_assert(offsetof(Ck2KeybindActionInfo, source) == 488, "source offset");
    static_assert(offsetof(Ck2KeybindCallbacks, actionTriggered) == 32,
                  "actionTriggered offset");
    static_assert(offsetof(Ck2KeybindCallbacks, bindingsChanged) == 40,
                  "bindingsChanged offset");
    static_assert(offsetof(Ck2KeybindInjectInfo, isCharacter) == 24, "isCharacter offset");
    static_assert(offsetof(Ck2KeybindMouseInfo, x) == 4, "x offset");
    static_assert(offsetof(Ck2KeybindMouseInfo, renderWidth) == 12, "renderWidth offset");
    static_assert(offsetof(Ck2KeybindMouseInfo, events) == 20, "events offset");
    static_assert(offsetof(Ck2KeybindMouseInfo, scheduled) == 24, "scheduled offset");
    static_assert(offsetof(Ck2KeybindMouseInfo, pointerActive) == 28, "pointerActive offset");
    static_assert(offsetof(Ck2KeybindApi, InjectKey) == 120, "InjectKey offset");
    static_assert(offsetof(Ck2KeybindApi, InjectText) == 128, "InjectText offset");
    static_assert(offsetof(Ck2KeybindApi, InjectMouse) == 136, "InjectMouse offset");
    static_assert(CK2KEYBIND_ABI_VERSION == 1u, "ABI version");
    static_assert(CK2KEYBIND_CALLBACKS_VERSION == 3u, "callbacks version");
    Check(sizeof(Ck2KeybindActionInfo) == 520 && sizeof(Ck2KeybindCustomAction) == 40 &&
              sizeof(Ck2KeybindCallbacks) == 48 && sizeof(Ck2KeybindInjectInfo) == 28 &&
              sizeof(Ck2KeybindMouseInfo) == 32 && sizeof(Ck2KeybindApi) == 144 &&
              offsetof(Ck2KeybindActionInfo, source) == 488 &&
              offsetof(Ck2KeybindCallbacks, actionTriggered) == 32 &&
              offsetof(Ck2KeybindCallbacks, bindingsChanged) == 40 &&
              offsetof(Ck2KeybindInjectInfo, isCharacter) == 24 &&
              offsetof(Ck2KeybindMouseInfo, x) == 4 &&
              offsetof(Ck2KeybindMouseInfo, renderWidth) == 12 &&
              offsetof(Ck2KeybindMouseInfo, events) == 20 &&
              offsetof(Ck2KeybindMouseInfo, scheduled) == 24 &&
              offsetof(Ck2KeybindMouseInfo, pointerActive) == 28 &&
              offsetof(Ck2KeybindApi, InjectKey) == 120 &&
              offsetof(Ck2KeybindApi, InjectText) == 128 &&
              offsetof(Ck2KeybindApi, InjectMouse) == 136 &&
              CK2KEYBIND_ABI_VERSION == 1u && CK2KEYBIND_CALLBACKS_VERSION == 3u,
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
    TestCallbacks();
    TestCustomActions();
    TestDispatch();
    TestDescriptorAndMatcher();
    TestFrontEndDispatchAndGates();
    TestArrowPassThrough();
    TestFrontEndCapture();
    TestPanPlanner();
    TestElementNameResolution();
    TestCarrierPending();
    TestCarrierDispatchOrder();
    TestSyntheticInput();
    TestSyntheticMouse();
    TestAbiLayout();
    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
