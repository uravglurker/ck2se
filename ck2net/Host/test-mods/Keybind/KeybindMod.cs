using System;
using Ck2Net.Api;

namespace TestMods.Keybind
{
    [Ck2NetMod("keybindtest")]
    public sealed class KeybindMod : Ck2NetMod
    {
        private static int s_configureThreadId;
        private KeybindApi _kb = null!;

        private static string ThreadLabel() =>
            Environment.CurrentManagedThreadId == s_configureThreadId ? "game" : "other";

        private static string FindChord(KeybindApi kb, string id)
        {
            foreach (KeybindAction action in kb.Actions)
                if (action.Id == id)
                    return action.CurrentChord;
            return "?";
        }

        private static string FindOverride(KeybindApi kb, string id)
        {
            foreach (KeybindAction action in kb.Actions)
                if (action.Id == id)
                    return action.IsOverride ? "True" : "False";
            return "?";
        }

        public override void Configure(ICk2Net net)
        {
            s_configureThreadId = Environment.CurrentManagedThreadId;
            KeybindApi kb = net.Keybinds;
            _kb = kb;
            net.Log("keybindtest: configure available=" + kb.Available +
                " error=" + (kb.LastError ?? "") +
                " toggle='" + kb.ToggleChord + "'" +
                " actions=" + kb.Actions.Count);

            kb.ToggleRequested += () => net.Log("keybindtest: toggle requested thread=" + ThreadLabel());
            kb.CaptureCompleted += capture => net.Log("keybindtest: capture " + capture.ActionId +
                " chord='" + capture.Chord + "' " + capture.Result + " thread=" + ThreadLabel());
            kb.BindingsChanged += () => net.Log("keybindtest: bindings changed thread=" + ThreadLabel());

            KeybindActionHandle? fire = kb.RegisterAction(
                "keybindtest_fire",
                "Fire test action",
                "CTRL+ALT+K",
                () => net.Log("keybindtest: custom handler keybindtest_fire fired thread=" + ThreadLabel()));
            net.Log("keybindtest: register keybindtest_fire " +
                (fire is null ? "refused error=" + (kb.LastError ?? "") : "ok id=" + fire.Id));

            KeybindActionHandle? duplicate = kb.RegisterAction(
                "keybindtest_fire",
                "Duplicate action",
                "CTRL+ALT+D",
                () => net.Log("keybindtest: duplicate handler fired"));
            net.Log("keybindtest: duplicate refused=" + (duplicate is null) +
                " error=" + (kb.LastError ?? ""));

            KeybindActionHandle? badPrefix = kb.RegisterAction(
                "other_action",
                "Bad prefix",
                "CTRL+ALT+P",
                () => { });
            net.Log("keybindtest: badprefix refused=" + (badPrefix is null) +
                " error=" + (kb.LastError ?? ""));

            KeybindActionHandle? badChord = kb.RegisterAction(
                "keybindtest_badchord",
                "Bad chord",
                "SHIFT+CTRL+Q",
                () => { });
            net.Log("keybindtest: badchord refused=" + (badChord is null) +
                " error=" + (kb.LastError ?? ""));

            KeybindActionHandle? throwing = kb.RegisterAction(
                "keybindtest_throw",
                "Throwing action",
                "CTRL+ALT+T",
                () =>
                {
                    net.Log("keybindtest: throw handler entered thread=" + ThreadLabel());
                    throw new InvalidOperationException("keybindtest handler exploded");
                });
            net.Log("keybindtest: register keybindtest_throw " +
                (throwing is null ? "refused error=" + (kb.LastError ?? "") : "ok id=" + throwing.Id));

            bool emptyThrew = false;
            try
            {
                kb.RegisterAction("", "Empty id", "CTRL+ALT+E", () => { });
            }
            catch (ArgumentNullException)
            {
                emptyThrew = true;
            }
            net.Log("keybindtest: empty id threw=" + emptyThrew);

            bool nullHandlerThrew = false;
            try
            {
                kb.RegisterAction("keybindtest_null", "Null handler", "CTRL+ALT+N", null!);
            }
            catch (ArgumentNullException)
            {
                nullHandlerThrew = true;
            }
            net.Log("keybindtest: null handler threw=" + nullHandlerThrew);

            net.Effect("keybind_report", me =>
            {
                KeybindApi current = _kb;
                net.Log("keybindtest: report count=" + current.Actions.Count +
                    " available=" + current.Available +
                    " menuOpen=" + current.MenuOpen +
                    " toggle='" + current.ToggleChord + "'");
                foreach (KeybindAction action in current.Actions)
                {
                    net.Log("keybindtest: action " + action.Id +
                        " kind=" + action.Kind +
                        " source=" + action.Source +
                        " group=" + action.Group +
                        " label=" + action.Label +
                        " property=" + action.Property +
                        " default='" + action.DefaultChord + "'" +
                        " current='" + action.CurrentChord + "'" +
                        " override=" + action.IsOverride +
                        " divergent=" + action.Divergent +
                        " declarations=" + action.DeclarationCount);
                }
            });

            net.Effect("keybind_chords", me =>
            {
                KeybindApi current = _kb;
                KeybindResult set = current.SetChord("mapmode_realms.shortcut", "CTRL+SHIFT+W");
                net.Log("keybindtest: setchord " + set +
                    " current='" + FindChord(current, "mapmode_realms.shortcut") + "'" +
                    " override=" + FindOverride(current, "mapmode_realms.shortcut") +
                    " error=" + (current.LastError ?? ""));
                KeybindResult invalid = current.SetChord("mapmode_realms.shortcut", "SHIFT+CTRL+Q");
                net.Log("keybindtest: setchord invalid=" + invalid +
                    " error=" + (current.LastError ?? ""));
                KeybindResult unknown = current.SetChord("no_such_action", "Y");
                net.Log("keybindtest: setchord unknown=" + unknown +
                    " error=" + (current.LastError ?? ""));
                KeybindResult reserved = current.SetChord("mapmode_realms.shortcut", "F10");
                net.Log("keybindtest: setchord reserved=" + reserved +
                    " error=" + (current.LastError ?? ""));
                KeybindResult unbound = current.SetChord("mapmode_realms.shortcut", "");
                net.Log("keybindtest: setchord unbound=" + unbound +
                    " current='" + FindChord(current, "mapmode_realms.shortcut") + "'" +
                    " override=" + FindOverride(current, "mapmode_realms.shortcut"));
                KeybindResult reset = current.ResetChord("mapmode_realms.shortcut");
                net.Log("keybindtest: reset " + reset +
                    " current='" + FindChord(current, "mapmode_realms.shortcut") + "'" +
                    " override=" + FindOverride(current, "mapmode_realms.shortcut"));
                KeybindResult again = current.SetChord("mapmode_realms.shortcut", "Y");
                net.Log("keybindtest: setchord again=" + again +
                    " current='" + FindChord(current, "mapmode_realms.shortcut") + "'");
                KeybindResult resetAll = current.ResetAll();
                net.Log("keybindtest: resetall " + resetAll +
                    " current='" + FindChord(current, "mapmode_realms.shortcut") + "'" +
                    " override=" + FindOverride(current, "mapmode_realms.shortcut") +
                    " error=" + (current.LastError ?? ""));
            });

            net.Effect("keybind_menu", me =>
            {
                KeybindApi current = _kb;
                current.MenuOpen = true;
                net.Log("keybindtest: menu open=" + current.MenuOpen);
                current.MenuOpen = false;
                net.Log("keybindtest: menu closed=" + current.MenuOpen);
            });

            net.Effect("keybind_capture", me =>
            {
                KeybindApi current = _kb;
                KeybindResult closed = current.BeginCapture("mapmode_realms.shortcut");
                net.Log("keybindtest: capture closed=" + closed +
                    " error=" + (current.LastError ?? ""));
                current.MenuOpen = true;
                KeybindResult armed = current.BeginCapture("mapmode_realms.shortcut");
                net.Log("keybindtest: capture armed=" + armed +
                    " error=" + (current.LastError ?? ""));
                KeybindResult busy = current.BeginCapture("mapmode_realms.shortcut");
                net.Log("keybindtest: capture busy=" + busy +
                    " error=" + (current.LastError ?? ""));
            });

            net.Effect("keybind_capture_rearm", me =>
            {
                KeybindApi current = _kb;
                KeybindResult armed = current.BeginCapture("mapmode_realms.shortcut");
                net.Log("keybindtest: capture rearm=" + armed +
                    " error=" + (current.LastError ?? ""));
            });

            net.Effect("keybind_cancel", me =>
            {
                KeybindApi current = _kb;
                current.CancelCapture();
                net.Log("keybindtest: cancel called");
                current.MenuOpen = false;
            });

            net.Effect("keybind_custom", me =>
            {
                KeybindApi current = _kb;
                KeybindResult set = current.SetChord("keybindtest_fire", "CTRL+ALT+J");
                net.Log("keybindtest: custom setchord " + set +
                    " current='" + FindChord(current, "keybindtest_fire") + "'" +
                    " override=" + FindOverride(current, "keybindtest_fire"));
                KeybindResult reset = current.ResetChord("keybindtest_fire");
                net.Log("keybindtest: custom reset " + reset +
                    " current='" + FindChord(current, "keybindtest_fire") + "'" +
                    " override=" + FindOverride(current, "keybindtest_fire"));
            });

            net.Effect("keybind_late", me =>
            {
                KeybindActionHandle? late = _kb.RegisterAction(
                    "keybindtest_late",
                    "Late action",
                    "CTRL+ALT+L",
                    () => net.Log("keybindtest: late handler fired"));
                net.Log("keybindtest: late refused=" + (late is null) +
                    " error=" + (_kb.LastError ?? ""));
            });

            net.Effect("keybind_unavailable_ops", me =>
            {
                KeybindApi current = _kb;
                KeybindResult set = current.SetChord("mapmode_realms.shortcut", "Y");
                net.Log("keybindtest: unavailable setchord=" + set +
                    " error=" + (current.LastError ?? ""));
                KeybindResult reset = current.ResetChord("mapmode_realms.shortcut");
                KeybindResult resetAll = current.ResetAll();
                KeybindResult begin = current.BeginCapture("mapmode_realms.shortcut");
                net.Log("keybindtest: unavailable reset=" + reset +
                    " resetall=" + resetAll +
                    " begin=" + begin +
                    " menuOpen=" + current.MenuOpen +
                    " actions=" + current.Actions.Count +
                    " toggle='" + current.ToggleChord + "'");
                current.CancelCapture();
                current.MenuOpen = true;
                current.MenuOpen = false;
                net.Log("keybindtest: unavailable menu=" + current.MenuOpen);
            });
        }
    }
}
