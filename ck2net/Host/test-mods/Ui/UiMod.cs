using System;
using Ck2Net.Api;

namespace TestMods.Ui
{
    [Ck2NetMod("uitest")]
    public sealed class UiMod : Ck2NetMod
    {
        private UiView _main = null!;
        private UiView _saved = null!;
        private UiView _off = null!;
        private UiView _anchored = null!;
        private UiView _plain = null!;

        private static string Fmt(UiRect rect) =>
            rect.X + "," + rect.Y + "," + rect.Width + "," + rect.Height;

        public override void Configure(ICk2Net net)
        {
            UiApi ui = net.Ui;
            net.Log("uitest: configure availability=" + ui.Availability +
                " origin=" + ui.Origin +
                " base=" + ui.BaseUrl +
                " client=" + ui.ClientArea.Width + "x" + ui.ClientArea.Height +
                " phase=" + ui.Phase +
                " error=" + (ui.LastError ?? ""));

            ui.AvailabilityChanged += () =>
                net.Log("uitest: availability " + ui.Availability +
                    " error=" + (ui.LastError ?? ""));
            ui.ClientAreaChanged += area =>
                net.Log("uitest: area " + area.Width + "x" + area.Height +
                    " anchored=" + Fmt(_anchored.CurrentRect));

            _main = ui.View("main", view =>
            {
                view.Source = ui.BaseUrl + "panel/index.html";
                view.Rect = new UiRect(100, 120, 400, 300);
                view.MinWidth = 64;
                view.MinHeight = 48;
                view.MaxWidth = 800;
                view.MaxHeight = 600;
                view.Resizable = true;
                view.Tossable = true;
                view.Opacity = 0.75;
                view.ZMode = UiZMode.HardcodedTop;
                view.Z = 50;
                view.Bounceoff = true;
                view.Pinned = true;
                view.VisibleOnStart = true;
                view.AudioEnabled = false;
                view.Ready = v =>
                {
                    net.Log("uitest: ready " + v.Id);
                    v.Send("ready", new { id = v.Id });
                };
                view.Message = (v, message) =>
                {
                    net.Log("uitest: message " + message.Type + " " + message.Json);
                    if (message.Type == "throw")
                        throw new InvalidOperationException("ui fixture message throws");
                };
                view.Closed = (v, reason) =>
                    net.Log("uitest: closed " + v.Id + " " + reason);
                view.KeyboardChanged = (v, captured) =>
                    net.Log("uitest: keyboard " + v.Id + " " + (captured ? "1" : "0"));
            });

            _saved = ui.View("saved", view =>
            {
                view.Source = "saved.html";
                view.Rect = new UiRect(10, 20, 300, 200);
                view.MaxWidth = 600;
                view.MaxHeight = 500;
            });

            _off = ui.View("off", view =>
            {
                view.Source = "off.html";
                view.Rect = new UiRect(20, 30, 200, 150);
                view.MinWidth = 100;
                view.MaxWidth = 300;
            });

            _anchored = ui.View("anchored", view =>
            {
                view.Source = "anchored.html";
                view.Rect = new UiRect(1400, 800, 300, 200);
                view.HorizontalAnchor = UiHorizontalAnchor.Right;
                view.VerticalAnchor = UiVerticalAnchor.Bottom;
            });

            _plain = ui.View("plain", view => { });

            ui.AllowRemoteOrigin("https://cdn.example.com");
            ui.Audio.SetMuted(true);
            ui.Audio.SetVolume(0.5);

            net.Effect("ui_try_show", me =>
            {
                bool ok = _main.Show();
                net.Log("uitest: tryshow " + ok + " state " + _main.State);
            });

            net.Effect("ui_report_rects", me =>
            {
                net.Log("uitest: rects main=" + Fmt(_main.CurrentRect) +
                    " saved=" + Fmt(_saved.CurrentRect) +
                    " savedRect=" + Fmt(_saved.Rect) +
                    " off=" + Fmt(_off.CurrentRect) +
                    " anchored=" + Fmt(_anchored.CurrentRect) +
                    " plain=" + Fmt(_plain.CurrentRect));
            });

            net.Effect("ui_state", me =>
            {
                net.Log("uitest: state " + _main.State + " ready=" + _main.IsReady +
                    " visible=" + _main.Visible +
                    " error=" + (_main.LastError ?? ""));
            });

            net.Effect("ui_ops", me =>
            {
                bool hide = _main.Hide();
                bool show = _main.Show();
                bool reload = _main.Reload();
                bool navigate = _main.Navigate("panel/page2.html");
                bool navigateAbsolute = _main.Navigate(ui.BaseUrl + "panel/page3.html");
                bool focus = _main.Focus();
                bool release = _main.ReleaseKeyboard();
                bool send = _main.Send("ping", new { n = 1 });
                bool audio = _main.SetAudioEnabled(true);
                bool devtools = _main.OpenDevTools();
                net.Log("uitest: ops hide=" + hide + " show=" + show +
                    " reload=" + reload + " nav=" + navigate +
                    " navabs=" + navigateAbsolute + " focus=" + focus +
                    " release=" + release + " send=" + send +
                    " audio=" + audio + " devtools=" + devtools);
            });

            net.Effect("ui_setrect", me =>
            {
                bool saved = _saved.SetRect(new UiRect(100, 120, 340, 250));
                bool moved = _off.MoveTo(33, 44);
                bool resized = _plain.Resize(180, 140);
                net.Log("uitest: setrect " + saved + " " + moved + " " + resized +
                    " saved=" + Fmt(_saved.CurrentRect) +
                    " off=" + Fmt(_off.CurrentRect) +
                    " plain=" + Fmt(_plain.CurrentRect));
            });

            net.Effect("ui_anchor_off", me =>
            {
                bool ok = _anchored.SetAnchors(UiHorizontalAnchor.None, UiVerticalAnchor.None);
                net.Log("uitest: anchoroff " + ok + " anchored=" + Fmt(_anchored.CurrentRect));
            });

            net.Effect("ui_audio", me =>
            {
                ui.Audio.SetMuted(false);
                ui.Audio.SetVolume(0.25);
                net.Log("uitest: audio muted=" + ui.Audio.Muted +
                    " volume=" + ui.Audio.Volume);
            });

            net.Effect("ui_close", me =>
            {
                bool ok = _main.Close();
                net.Log("uitest: close " + ok + " state " + _main.State);
            });

            net.Effect("ui_show", me =>
            {
                bool ok = _main.Show();
                net.Log("uitest: show " + ok + " state " + _main.State);
            });
        }
    }
}
