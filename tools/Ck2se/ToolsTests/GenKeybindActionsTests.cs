using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Ck2se.Tools;

namespace Ck2se.ToolsTests;

internal static class GenKeybindActionsTests
{
    private const string BindingsHead =
        "source,file,window,window_path,container,element,element_type,property,key,bound,line\n";

    private const string EngineHead = "id,label,kind,default_chord\n";

    private static string RepoFile(string relative)
    {
        return Path.Combine(ToolCommon.FindRepoRoot(), relative.Replace('/', Path.DirectorySeparatorChar));
    }

    private static KeybindAction Find(KeybindActionTable table, string id)
    {
        return table.Actions.Single(action => action.Id == id);
    }

    private static string Row(
        string file,
        string window,
        string windowPath,
        string container,
        string element,
        string property,
        string key,
        int line,
        string source = "vanilla",
        string elementType = "guiButtonType")
    {
        string bound = key == "" ? "no" : "yes";
        string escapedKey = key == "," ? "\",\"" : key;
        return string.Join(",", source, file, window, windowPath, container, element, elementType, property,
            escapedKey, bound, line.ToString());
    }

    private static string MakeBindings(params string[] rows)
    {
        return BindingsHead + string.Join("\n", rows) + "\n";
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("keybind actions: committed table reproduces byte-identically and --check catches drift", () =>
        {
            string repo = ToolCommon.FindRepoRoot();
            string root = Temp.Dir("ck2kbactions-");
            try
            {
                foreach (string relative in new[]
                         {
                             "ck2keybind/gen/bindings.csv", "ck2keybind/gen/engine-actions.csv",
                         })
                {
                    Temp.Write(Path.Combine(root, relative.Replace('/', Path.DirectorySeparatorChar)),
                        Temp.Read(RepoFile(relative)));
                }

                Check.Equal(0, GenKeybindActions.Run(root, Array.Empty<string>()));
                string headerPath = Path.Combine(root, "ck2keybind", "src", "ck2keybind_action_table.h");
                string generated = Temp.Read(headerPath);
                Check.Equal(Temp.Read(RepoFile("ck2keybind/src/ck2keybind_action_table.h")), generated);
                Check.Equal(0, GenKeybindActions.Run(root, new[] { "--check" }));
                Check.Equal(0, GenKeybindActions.Run(repo, new[] { "--check" }));

                Temp.Write(headerPath, generated.Replace("kActionCount = 107", "kActionCount = 106", StringComparison.Ordinal));
                Check.Equal(1, GenKeybindActions.Run(root, new[] { "--check" }));
                File.Delete(headerPath);
                Check.Equal(1, GenKeybindActions.Run(root, new[] { "--check" }));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("keybind actions: committed census reconciles 224 declarations, 101 groups and 6 engine actions", () =>
        {
            KeybindActionTable table = GenKeybindActions.BuildTable(
                Temp.Read(RepoFile("ck2keybind/gen/bindings.csv")),
                Temp.Read(RepoFile("ck2keybind/gen/engine-actions.csv")));
            Check.Equal(107, table.Actions.Count);
            Check.Equal(101, table.GuiActionCount);
            Check.Equal(6, table.EngineActionCount);
            Check.Equal(224, table.DeclarationCount);
            Check.Equal(230, table.GroupPathCount);
            Check.Equal(7, table.UnboundDeclarationCount);
            Check.Equal(6, table.DivergentActionCount);

            List<KeybindAction> gui = table.Actions.Where(action => action.Kind == KeybindActionKind.Gui).ToList();
            Check.Equal(77, gui.Count(action => action.Declarations.Count == 1));
            Check.Equal(24, gui.Count(action => action.Declarations.Count > 1));
            Check.Equal(224, gui.Sum(action => action.Declarations.Count));
            Check.Equal(147, gui.Where(action => action.Declarations.Count > 1).Sum(action => action.Declarations.Count));

            var ids = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (KeybindAction action in table.Actions)
            {
                Check.True(ids.Add(action.Id), "duplicate case-insensitive id " + action.Id);
            }

            string header = Temp.Read(RepoFile("ck2keybind/src/ck2keybind_action_table.h"));
            Check.Match(header, "kActionCount = 107");
            Check.Match(header, "kGuiActionCount = 101");
            Check.Match(header, "kEngineActionCount = 6");
            Check.Match(header, "kDeclarationCount = 224");
            Check.Match(header, "kGroupPathCount = 230");
            Check.Match(header, "kDivergentActionCount = 6");
        });

        runner.Add("keybind actions: divergent defaults match the design table", () =>
        {
            KeybindActionTable table = GenKeybindActions.BuildTable(
                Temp.Read(RepoFile("ck2keybind/gen/bindings.csv")),
                Temp.Read(RepoFile("ck2keybind/gen/engine-actions.csv")));

            KeybindAction agree = Find(table, "AgreeButton.shortcut");
            Check.Equal("ENTER", agree.DefaultChord);
            Check.True(agree.Divergent);
            Check.Equal(18, agree.Declarations.Count);
            Check.Equal(16, agree.Declarations.Count(d => d.Key == "ENTER"));
            Check.Equal(2, agree.Declarations.Count(d => d.Key == "ESCAPE"));
            Check.Equal("multiple", agree.Group);
            Check.Equal("Agree Button", agree.Label);

            KeybindAction close = Find(table, "close_button.shortcut");
            Check.Equal("ESCAPE", close.DefaultChord);
            Check.True(close.Divergent);
            Check.Equal(4, close.Declarations.Count);
            Check.Equal(1, close.Declarations.Count(d => d.Key == "z" && d.Chord == "Z"));
            Check.Equal("Close button", close.Label);
            KeybindAction buttonClose = Find(table, "button_close.shortcut");
            Check.Equal("ESCAPE", buttonClose.DefaultChord);
            Check.Equal("Button close", buttonClose.Label);

            KeybindAction exit = Find(table, "Exit.shortcut");
            Check.Equal("ESCAPE", exit.DefaultChord);
            Check.True(exit.Divergent);
            Check.Equal(7, exit.Declarations.Count);
            Check.Equal(3, exit.Declarations.Count(d => !d.Bound && d.Chord == ""));

            KeybindAction load = Find(table, "loadtoshipbutton.shortcut");
            Check.Equal("V", load.DefaultChord);
            Check.True(load.Divergent);
            Check.Equal(3, load.Declarations.Count);
            Check.Equal(2, load.Declarations.Count(d => d.Key == "v" && d.Chord == "V"));
            Check.Equal(1, load.Declarations.Count(d => d.Key == "V" && d.Chord == "SHIFT+V"));

            KeybindAction next = Find(table, "next.shortcut");
            Check.Equal("2", next.DefaultChord);
            Check.True(next.Divergent);
            Check.Equal(2, next.Declarations.Count);
            Check.Equal("EU3_nudge.gui", next.Declarations[0].File);
            Check.Equal(215, next.Declarations[0].Line);
            Check.Equal("RIGHT", next.Declarations[1].Chord);

            KeybindAction prev = Find(table, "prev.shortcut");
            Check.Equal("1", prev.DefaultChord);
            Check.True(prev.Divergent);
            Check.Equal(2, prev.Declarations.Count);
            Check.Equal("EU3_nudge.gui", prev.Declarations[0].File);
            Check.Equal(228, prev.Declarations[0].Line);

            Check.Equal("", Find(table, "NextButton.shortcut").DefaultChord);
            Check.Equal(false, Find(table, "NextButton.shortcut").Divergent);
            Check.Equal(1, Find(table, "NextButton.shortcut").Declarations.Count);
            Check.Equal(2, Find(table, "NextChapter.shortcut").Declarations.Count);
            Check.Equal("", Find(table, "NextChapter.shortcut").DefaultChord);
            Check.Equal(false, Find(table, "NextChapter.shortcut").Divergent);
        });

        runner.Add("keybind actions: groups, labels, unbound rows, eu3dialogtype paths and splitinhalfbutton", () =>
        {
            KeybindActionTable table = GenKeybindActions.BuildTable(
                Temp.Read(RepoFile("ck2keybind/gen/bindings.csv")),
                Temp.Read(RepoFile("ck2keybind/gen/engine-actions.csv")));

            KeybindAction realms = Find(table, "mapmode_realms.shortcut");
            Check.Equal("multiple", realms.Group);
            Check.Equal(
                "country_selection_panel > lobby > top_window|main > minimap > mapmodes",
                string.Join("|", realms.Groups));
            Check.Equal("Mapmode realms", realms.Label);
            Check.Equal("W", realms.DefaultChord);
            Check.Equal(false, realms.Divergent);

            KeybindAction agree = Find(table, "AgreeButton.shortcut");
            KeybindActionDeclaration eu3 = agree.Declarations.Single(d => d.Container == "ChronicleDialog");
            Check.Equal("", eu3.WindowPath);
            Check.Equal("ChronicleDialog", eu3.DisplayPath);
            Check.Equal("ESCAPE", eu3.Chord);
            Check.Equal("", eu3.Window);

            KeybindAction priority = Find(table, "splitinhalfbutton.priority_shortcut");
            KeybindAction plain = Find(table, "splitinhalfbutton.shortcut");
            Check.Equal("Splitinhalfbutton (priority)", priority.Label);
            Check.Equal("priority_shortcut", priority.Property);
            Check.Equal("S", priority.DefaultChord);
            Check.Equal("unitpanel", priority.Group);
            Check.Equal("Splitinhalfbutton", plain.Label);
            Check.Equal("shortcut", plain.Property);
            Check.Equal("N", plain.DefaultChord);
            Check.Equal("short_unitpanel", plain.Group);

            int unbound = table.Actions
                .SelectMany(action => action.Declarations)
                .Count(declaration => !declaration.Bound);
            Check.Equal(7, unbound);
            Check.True(table.Actions.SelectMany(action => action.Declarations)
                .Where(declaration => !declaration.Bound)
                .All(declaration => declaration.File == "tutorial.gui" && declaration.Key == "" &&
                                    declaration.Chord == ""));
        });

        runner.Add("keybind actions: engine actions carry ids, labels, defaults, kinds and group", () =>
        {
            KeybindActionTable table = GenKeybindActions.BuildTable(
                Temp.Read(RepoFile("ck2keybind/gen/bindings.csv")),
                Temp.Read(RepoFile("ck2keybind/gen/engine-actions.csv")));
            string[] expectedIds =
            {
                "engine.camera.up", "engine.camera.down", "engine.camera.left", "engine.camera.right",
                "engine.screenshot", "engine.map_export",
            };
            List<KeybindAction> engine = table.Actions.Where(action => action.Kind != KeybindActionKind.Gui).ToList();
            Check.Equal(string.Join("|", expectedIds), string.Join("|", engine.Select(action => action.Id)));
            Check.Equal("Camera up|Camera down|Camera left|Camera right|Screenshot|Map export",
                string.Join("|", engine.Select(action => action.Label)));
            Check.Equal("||||F11|", string.Join("|", engine.Select(action => action.DefaultChord)));
            Check.Equal(
                "kEngineHold|kEngineHold|kEngineHold|kEngineHold|kEngineTap|kEngineTap",
                string.Join("|", engine.Select(action =>
                    action.Kind == KeybindActionKind.EngineHold ? "kEngineHold" : "kEngineTap")));
            foreach (KeybindAction action in engine)
            {
                Check.Equal("Engine", action.Group);
                Check.Equal("Engine", string.Join("|", action.Groups));
                Check.Equal("ck2keybind", action.Source);
                Check.Equal("", action.Property);
                Check.Equal(false, action.Divergent);
                Check.Equal(0, action.Declarations.Count);
            }
        });

        runner.Add("keybind actions: fold rule and tying defaults follow census order", () =>
        {
            string bindings = MakeBindings(
                Row("a.gui", "w1", "w1", "w1", "Close", "shortcut", "ESCAPE", 1),
                Row("b.gui", "w2", "w2", "w2", "Close", "shortcut", "ESCAPE", 50),
                Row("b.gui", "w2", "w2", "w2", "close_button", "shortcut", "z", 51),
                Row("c.gui", "w3", "w3", "w3", "splitinhalfbutton", "priority_shortcut", "s", 10),
                Row("c.gui", "w3", "w3", "w3", "splitinhalfbutton", "shortcut", "n", 20),
                Row("EU3_nudge.gui", "nudge_window", "nudge_window", "nudge_window", "next", "shortcut", "2", 215),
                Row("ledger.gui", "ledger", "ledger", "ledger", "next", "shortcut", "RIGHT", 182),
                Row("d.gui", "dw", "dw", "dw", "Exit", "shortcut", "ESCAPE", 1),
                Row("d.gui", "dw", "dw", "dw", "Exit", "shortcut", "", 2),
                Row("d.gui", "dw", "dw", "dw", "Exit", "shortcut", "", 3),
                Row("d.gui", "dw", "dw", "dw", "OnlyUnbound", "shortcut", "", 4));
            KeybindActionTable table = GenKeybindActions.BuildTable(bindings, EngineHead);

            Check.Equal(7, table.Actions.Count);
            Check.Equal(0, table.EngineActionCount);
            KeybindAction close = Find(table, "Close.shortcut");
            Check.Equal(2, close.Declarations.Count);
            Check.Equal("multiple", close.Group);
            Check.Equal(false, close.Divergent);
            Check.Equal("ESCAPE", close.DefaultChord);
            Check.Equal("Close button", Find(table, "close_button.shortcut").Label);
            Check.Equal("Close", Find(table, "Close.shortcut").Label);
            Check.Equal("Z", Find(table, "close_button.shortcut").DefaultChord);
            Check.Equal("S", Find(table, "splitinhalfbutton.priority_shortcut").DefaultChord);
            Check.Equal("N", Find(table, "splitinhalfbutton.shortcut").DefaultChord);
            Check.Equal("w3", Find(table, "splitinhalfbutton.priority_shortcut").Group);

            KeybindAction next = Find(table, "next.shortcut");
            Check.Equal("2", next.DefaultChord);
            Check.Equal("2", next.Declarations[0].Chord);

            string reversed = MakeBindings(
                Row("ledger.gui", "ledger", "ledger", "ledger", "next", "shortcut", "RIGHT", 182),
                Row("EU3_nudge.gui", "nudge_window", "nudge_window", "nudge_window", "next", "shortcut", "2", 215));
            Check.Equal("RIGHT", Find(GenKeybindActions.BuildTable(reversed, EngineHead), "next.shortcut").DefaultChord);

            KeybindAction unbound = Find(table, "OnlyUnbound.shortcut");
            Check.Equal("", unbound.DefaultChord);
            Check.Equal(false, unbound.Divergent);
            Check.Equal(1, unbound.Declarations.Count);
            Check.Equal(false, unbound.Declarations[0].Bound);

            KeybindAction exit = Find(table, "Exit.shortcut");
            Check.Equal("ESCAPE", exit.DefaultChord);
            Check.Equal(true, exit.Divergent);
            Check.Equal(3, exit.Declarations.Count);
            Check.Equal(2, exit.Declarations.Count(declaration => !declaration.Bound));
        });

        runner.Add("keybind actions: canonical chords and labels follow the grammar", () =>
        {
            var expected = new Dictionary<string, string>(StringComparer.Ordinal)
            {
                [""] = "",
                ["ESCAPE"] = "ESCAPE",
                ["ENTER"] = "ENTER",
                ["SPACE"] = "SPACE",
                ["PAGEUP"] = "PAGE_UP",
                ["PAGE_UP"] = "PAGE_UP",
                ["PAGEDOWN"] = "PAGE_DOWN",
                ["PAGE_DOWN"] = "PAGE_DOWN",
                ["END"] = "END",
                ["DEL"] = "DEL",
                ["LEFT"] = "LEFT",
                ["RIGHT"] = "RIGHT",
                ["UP"] = "UP",
                ["DOWN"] = "DOWN",
                ["F1"] = "F1",
                ["F11"] = "F11",
                ["F12"] = "F12",
                ["v"] = "V",
                ["V"] = "SHIFT+V",
                ["x"] = "X",
                ["X"] = "SHIFT+X",
                ["1"] = "1",
                ["2"] = "2",
                [","] = "COMMA",
                ["."] = "PERIOD",
                ["-"] = "MINUS",
                ["?"] = "SHIFT+SLASH",
            };
            foreach ((string key, string chord) in expected)
            {
                Check.Equal(chord, GenKeybindActions.CanonicalChord(key), "census key " + key);
            }

            Check.ThrowsContains(() => GenKeybindActions.CanonicalChord("FOO"), "not a named key");
            Check.ThrowsContains(() => GenKeybindActions.CanonicalChord("escape"), "not a named key");

            Check.Equal("Close button", GenKeybindActions.LabelFor("close_button", "shortcut"));
            Check.Equal("Button close", GenKeybindActions.LabelFor("button_close", "shortcut"));
            Check.Equal("Close", GenKeybindActions.LabelFor("close", "shortcut"));
            Check.Equal("Agree Button", GenKeybindActions.LabelFor("AgreeButton", "shortcut"));
            Check.Equal("Splitinhalfbutton (priority)",
                GenKeybindActions.LabelFor("splitinhalfbutton", "priority_shortcut"));
            Check.Equal("Message Ok", GenKeybindActions.LabelFor("Message_Ok", "shortcut"));
        });

        runner.Add("keybind actions: malformed census rows are refused", () =>
        {
            void Expect(string csv, string pattern)
            {
                Check.ThrowsMatch(() => GenKeybindActions.BuildTable(csv, EngineHead), pattern);
            }

            Expect("source,file\n", "expected header");
            Expect(MakeBindings(Row("a.gui", "w", "w", "w", "X", "shortcut", "ESCAPE", 1) + ",extra"), "expected 11 columns");
            Expect(MakeBindings(Row("a.gui", "w", "w", "w", "X", "other", "ESCAPE", 1)), "unknown property");
            Expect(MakeBindings("vanilla,a.gui,w,w,w,X,guiButtonType,shortcut,ESCAPE,no,1"), "does not match key");
            Expect(MakeBindings(Row("a.gui", "w", "w", "w", "X", "shortcut", "FOO", 1)), "not a named key");
            Expect(MakeBindings(
                Row("a.gui", "w", "w", "w", "X", "shortcut", "ESCAPE", 1),
                Row("b.gui", "w", "w", "w", "x", "shortcut", "ESCAPE", 2)), "collides case-insensitively");
            Check.ThrowsMatch(
                () => GenKeybindActions.BuildTable(
                    MakeBindings(Row("a.gui", "w", "w", "w", "X", "shortcut", "ESCAPE", 1)),
                    EngineHead + "engine.bad,Bad,engine_tap,CTRL+SHIFT+ALT+P\n"),
                "invalid modality order");
        });

        runner.Add("keybind actions: refresh parser covers windowType, eu3dialogtype, priority and empty values", () =>
        {
            string game = Temp.Dir("ck2kbgame-");
            try
            {
                string iface = Path.Combine(game, "interface");
                Temp.Write(Path.Combine(iface, "notes.txt"), "ignored");
                Temp.Write(Path.Combine(iface, "a.gui"),
                    "windowType = {\n" +
                    "\tname = \"main_window\"\n" +
                    "\tguiButtonType = {\n" +
                    "\t\tname = \"close_button\"\n" +
                    "\t\tshortcut = ESCAPE\n" +
                    "\t}\n" +
                    "\twindowType = {\n" +
                    "\t\tname = \"inner\"\n" +
                    "\t\tguiButtonType = {\n" +
                    "\t\t\tname = \"priority_button\"\n" +
                    "\t\t\tpriority_shortcut = s\n" +
                    "\t\t\tshortcut = \"\"\n" +
                    "\t\t}\n" +
                    "\t}\n" +
                    "}\n");
                Temp.Write(Path.Combine(iface, "b.gui"),
                    "eu3dialogtype = {\n" +
                    "\tname = \"MyDialog\"\n" +
                    "\tguiButtonType = {\n" +
                    "\t\tname = \"AgreeButton\"\n" +
                    "\t\tshortcut = ENTER\n" +
                    "\t}\n" +
                    "}\n" +
                    "guiTypes = {\n" +
                    "\twindowType = {\n" +
                    "\t\tname = \"second_name\"\n" +
                    "\t\tname = \"last_name\"\n" +
                    "\t\tguiButtonType = {\n" +
                    "\t\t\tname = \"last_button\"\n" +
                    "\t\t\tshortcut = \",\"\n" +
                    "\t\t}\n" +
                    "\t}\n" +
                    "}\n");

                string expected = BindingsHead +
                    "vanilla,a.gui,main_window,main_window,main_window,close_button,guiButtonType,shortcut,ESCAPE,yes,5\n" +
                    "vanilla,a.gui,inner,main_window > inner,inner,priority_button,guiButtonType,priority_shortcut,s,yes,11\n" +
                    "vanilla,a.gui,inner,main_window > inner,inner,priority_button,guiButtonType,shortcut,,no,12\n" +
                    "vanilla,b.gui,,,MyDialog,AgreeButton,guiButtonType,shortcut,ENTER,yes,5\n" +
                    "vanilla,b.gui,last_name,last_name,last_name,last_button,guiButtonType,shortcut,\",\",yes,14\n";
                BindingCensus census = GuiBindingsCensus.BuildCensusFromInterface(iface);
                Check.Equal(0, census.Issues.Count);
                Check.Equal(2, census.Files);
                Check.Equal(3, census.WindowBlocks);
                Check.Equal(1, census.Unbound);
                Check.Equal(expected, GuiBindingsCensus.BindingsToCsv(census.Bindings));
                Check.Equal(expected, GuiBindingsCensus.RefreshCensus(game));
            }
            finally
            {
                Directory.Delete(game, true);
            }
        });

        runner.Add("keybind actions: refresh keeps rows through game_rules.gui parser issues", () =>
        {
            string game = Temp.Dir("ck2kbrules-");
            try
            {
                string iface = Path.Combine(game, "interface");
                Temp.Write(Path.Combine(iface, "game_rules.gui"),
                    "windowType = {\n" +
                    "\tname = \"game_rules_window\"\n" +
                    "\tposition = { x=0 y=0 } ; 525 for right column\n" +
                    "\tsize = { x=450 y=125 }\n" +
                    "\tguiButtonType = {\n" +
                    "\t\tname = \"back_button\"\n" +
                    "\t\tshortcut = ESCAPE\n" +
                    "\t}\n" +
                    "}\n");
                BindingCensus census = GuiBindingsCensus.BuildCensusFromGame(game);
                Check.Equal(4, census.Issues.Count);
                Check.Equal(
                    "expected an operator after key \";\", found word \"525\"|" +
                    "expected an operator after key \"for\", found word \"right\"|" +
                    "expected an operator after key \"column\", found word \"size\"|" +
                    "expected a key, found operator \"=\"",
                    string.Join("|", census.Issues.Select(issue => issue.Message)));
                Check.Equal(1, census.Bindings.Count);
                CensusBinding row = census.Bindings[0];
                Check.Equal("game_rules_window", row.Window);
                Check.Equal("back_button", row.Element);
                Check.Equal("ESCAPE", row.Key);
                Check.Equal(7, row.Line);
                Check.Equal(true, row.Bound);
            }
            finally
            {
                Directory.Delete(game, true);
            }
        });

        runner.Add("keybind actions: refresh mode writes, checks and stays out of the game folder", () =>
        {
            string root = Temp.Dir("ck2kbroot-");
            string game = Temp.Dir("ck2kbrefresh-");
            try
            {
                string iface = Path.Combine(game, "interface");
                Temp.Write(Path.Combine(iface, "main.gui"),
                    "windowType = {\n" +
                    "\tname = \"main\"\n" +
                    "\tguiButtonType = {\n" +
                    "\t\tname = \"mapmode_realms\"\n" +
                    "\t\tshortcut = w\n" +
                    "\t}\n" +
                    "}\n");
                string expected = BindingsHead +
                    "vanilla,main.gui,main,main,main,mapmode_realms,guiButtonType,shortcut,w,yes,5\n";

                Check.Equal(0, GenKeybindActions.Run(root, new[] { "--refresh", "--game", game }));
                string csvPath = Path.Combine(root, "ck2keybind", "gen", "bindings.csv");
                Check.Equal(expected, Temp.Read(csvPath));
                Check.Equal(0, GenKeybindActions.Run(root, new[] { "--refresh", "--game", game, "--check" }));
                Temp.Write(csvPath, expected.Replace(",yes,5", ",yes,6"));
                Check.Equal(1, GenKeybindActions.Run(root, new[] { "--refresh", "--game", game, "--check" }));

                string insideGame = Path.Combine(game, "bindings.csv");
                Check.ThrowsContains(
                    () => GenKeybindActions.Run(root,
                        new[] { "--refresh", "--game", game, "--out", insideGame }),
                    "refusing to write");
                Check.Equal(false, File.Exists(insideGame));
                Check.ThrowsContains(
                    () => GenKeybindActions.Run(root, new[] { "--refresh" }),
                    "requires --game");
                Check.ThrowsContains(
                    () => GenKeybindActions.Run(root, new[] { "--refresh", "--game", Path.Combine(game, "missing") }),
                    "does not exist");
            }
            finally
            {
                Directory.Delete(root, true);
                Directory.Delete(game, true);
            }
        });
    }
}
