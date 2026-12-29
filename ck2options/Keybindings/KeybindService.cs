using System;
using System.Collections.Generic;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace CK2Options.Keybindings
{
    /// <summary>Wires the keybindings view, toggle, native capture bridge, presets/labels and /ck2options routes.</summary>
    public sealed class KeybindService
    {
        private readonly KeybindApi _keybinds;
        private readonly UiView _view;
        private readonly IReadOnlyList<PresetDefinition> _presets;
        private readonly LabelOverlay _labels;

        public KeybindService(ICk2Net net)
        {
            ArgumentNullException.ThrowIfNull(net);
            _keybinds = net.Keybinds;

            if (!_keybinds.Available)
                net.Log("ck2options: CK2KEYBIND is not available; the keybindings menu and routes answer the unavailable state");

            var directories = new List<string>();
            directories.AddRange(PresetFiles.ModPresetDirectories(typeof(KeybindService).Assembly.Location));
            directories.AddRange(PresetFiles.UserPresetDirectories());

            IReadOnlySet<string>? knownActionIds = null;
            string toggleChord = "F10";
            if (_keybinds.Available)
            {
                var ids = new HashSet<string>(StringComparer.Ordinal);
                foreach (KeybindAction action in _keybinds.Actions)
                    ids.Add(action.Id);
                knownActionIds = ids;
                if (!string.IsNullOrWhiteSpace(_keybinds.ToggleChord))
                    toggleChord = _keybinds.ToggleChord;
            }
            Action<string> log = line => net.Log(line);
            _presets = PresetFiles.LoadPresets(directories, knownActionIds, toggleChord, log);
            _labels = PresetFiles.LoadLabels(directories, log);

            _view = net.Ui.View("keybindings", view =>
            {
                view.Source = "index.html";
                UiRect centered = net.Ui.Layout.Center(1180, 760);
                view.Rect = centered.IsEmpty ? new UiRect(0, 0, 1180, 760) : centered;
                view.HorizontalAnchor = UiHorizontalAnchor.Center;
                view.VerticalAnchor = UiVerticalAnchor.Center;
                view.MinWidth = 820;
                view.MinHeight = 480;
                view.Resizable = true;
                view.Movable = true;
                view.Draggable = true;
                view.ZMode = UiZMode.Auto;
                // Only the page's search box needs typing while the menu is open; chord capture is native.
                view.KeyboardCapture = true;
                view.VisibleOnStart = false;
                view.Ready = v => v.Send(KeybindMessages.BootstrapType, KeybindMessages.BootstrapPayload());
                view.Message = OnViewMessage;
                view.Closed = (v, reason) => ClearMenuOpen();
                view.KeyboardChanged = (v, captured) => SyncMenuOpen();
            });

            _keybinds.ToggleRequested += OnToggleRequested;
            _keybinds.CaptureCompleted += OnCaptureCompleted;

            HttpApi http = net.HttpApi;
            http.MapGetAsync("/ck2options/status", HandleStatus);
            http.MapGetAsync("/ck2options/actions", HandleActions);
            http.MapPostAsync<ChordRequest>("/ck2options/actions/{id}/chord", HandleSetChord);
            http.MapPostAsync("/ck2options/actions/{id}/reset", HandleResetAction);
            http.MapPostAsync("/ck2options/reset", HandleResetAll);
            http.MapGet("/ck2options/presets", HandlePresets);
            http.MapPostAsync("/ck2options/presets/{id}/apply", HandleApplyPreset);
            http.MapGet("/ck2options/labels", HandleLabels);
        }

        private void OnToggleRequested()
        {
            if (_view.Visible)
            {
                _view.Hide();
                ClearMenuOpen();
                return;
            }
            if (_view.Show())
            {
                _view.Focus();
                SetMenuOpen(true);
            }
            else
            {
                ClearMenuOpen();
            }
        }

        private void OnCaptureCompleted(KeybindCapture capture)
        {
            CaptureReplyDto reply = KeybindMessages.CaptureReply(
                capture.ActionId, capture.Chord, capture.Result, _keybinds.LastError);
            _view.Send(KeybindMessages.CaptureType, reply);
        }

        private void OnViewMessage(UiView view, UiMessage message)
        {
            switch (message.Type)
            {
                case KeybindMessages.CaptureType:
                case KeybindMessages.BeginCaptureType:
                    BeginCaptureFromPage(view, message.Json);
                    break;
                case KeybindMessages.CancelCaptureType:
                    if (_keybinds.Available)
                        _keybinds.CancelCapture();
                    break;
                case "close":
                case "hide":
                    view.Hide();
                    ClearMenuOpen();
                    break;
                case "request-actions":
                case "refresh":
                    view.Send(KeybindMessages.RefreshType, KeybindMessages.BootstrapPayload());
                    break;
            }
        }

        private void BeginCaptureFromPage(UiView view, string json)
        {
            if (!KeybindMessages.TryParseCaptureRequest(json, out string actionId))
                return;
            if (!_keybinds.Available)
            {
                view.Send(KeybindMessages.CaptureType,
                    KeybindMessages.CaptureFailure(actionId, KeybindErrors.ErrorText(_keybinds.LastError)));
                return;
            }
            // Native capture only arms while the menu-open flag is set.
            if (view.Visible && !_keybinds.MenuOpen)
                _keybinds.MenuOpen = true;
            KeybindResult result = _keybinds.BeginCapture(actionId);
            if (result == KeybindResult.Ok)
                return;
            view.Send(KeybindMessages.CaptureType,
                KeybindMessages.CaptureFailure(actionId, KeybindMessages.CaptureStartError(result, _keybinds.LastError)));
        }

        private void SetMenuOpen(bool open)
        {
            if (_keybinds.Available)
                _keybinds.MenuOpen = open;
        }

        private void ClearMenuOpen() => SetMenuOpen(false);

        /// <summary>Keeps the native menu-open flag in step with the view; a page-initiated hide leaves no C# event.</summary>
        private void SyncMenuOpen()
        {
            if (!_keybinds.Available)
                return;
            bool wanted = _view.Visible;
            if (_keybinds.MenuOpen != wanted)
                _keybinds.MenuOpen = wanted;
        }

        private async Task<HttpResult> HandleStatus(HttpRequest request)
        {
            try
            {
                return await request.OnGameThread(StatusOnGameThread);
            }
            catch (GameThreadUnavailableException exception)
            {
                return HttpResult.Unavailable(exception.Message);
            }
            catch (Exception)
            {
                return HttpResult.Error("the keybind status request failed");
            }
        }

        private HttpResult StatusOnGameThread()
        {
            SyncMenuOpen();
            bool available = _keybinds.Available;
            string? lastError = available ? null : KeybindErrors.ErrorText(_keybinds.LastError);
            return HttpResult.Ok(KeybindResponses.BuildStatus(
                available,
                lastError,
                available && _keybinds.MenuOpen,
                available ? _keybinds.ToggleChord : string.Empty,
                available ? _keybinds.Actions.Count : 0,
                _presets.Count));
        }

        private async Task<HttpResult> HandleActions(HttpRequest request)
        {
            try
            {
                bool compact = IsCompact(request.QueryValue("compact"));
                return await request.OnGameThread(() => ActionsOnGameThread(compact));
            }
            catch (GameThreadUnavailableException exception)
            {
                return HttpResult.Unavailable(exception.Message);
            }
            catch (Exception)
            {
                return HttpResult.Error("the keybind actions request failed");
            }
        }

        private HttpResult ActionsOnGameThread(bool compact)
        {
            SyncMenuOpen();
            if (!_keybinds.Available)
                return HttpResult.Unavailable(KeybindErrors.ErrorText(_keybinds.LastError));
            IReadOnlyList<KeybindAction> actions = _keybinds.Actions;
            return HttpResult.Ok(KeybindResponses.BuildActions(
                _keybinds.MenuOpen, _keybinds.ToggleChord, actions, _labels, compact));
        }

        private async Task<HttpResult> HandleSetChord(HttpRequest request, ChordRequest body)
        {
            try
            {
                string actionId = request.RouteValue("id") ?? string.Empty;
                if (!RouteIds.IsValidActionId(actionId))
                    return HttpResult.BadRequest($"invalid action id '{actionId}'");
                if (body is null || body.Chord is null)
                    return HttpResult.BadRequest("chord is required");
                string chord = body.Chord;
                return await request.OnGameThread(() => SetChordOnGameThread(actionId, chord));
            }
            catch (GameThreadUnavailableException exception)
            {
                return HttpResult.Unavailable(exception.Message);
            }
            catch (Exception)
            {
                return HttpResult.Error("the keybind change request failed");
            }
        }

        private HttpResult SetChordOnGameThread(string actionId, string chord)
        {
            SyncMenuOpen();
            if (!_keybinds.Available)
                return HttpResult.Unavailable(KeybindErrors.ErrorText(_keybinds.LastError));
            KeybindResult result = _keybinds.SetChord(actionId, chord);
            if (result != KeybindResult.Ok)
                return KeybindErrors.FromResult(result, _keybinds.LastError, actionId);
            IReadOnlyList<KeybindAction> actions = _keybinds.Actions;
            return HttpResult.Ok(KeybindResponses.BuildActionReply(actions, actionId, _labels, false));
        }

        private async Task<HttpResult> HandleResetAction(HttpRequest request)
        {
            try
            {
                string actionId = request.RouteValue("id") ?? string.Empty;
                if (!RouteIds.IsValidActionId(actionId))
                    return HttpResult.BadRequest($"invalid action id '{actionId}'");
                return await request.OnGameThread(() => ResetActionOnGameThread(actionId));
            }
            catch (GameThreadUnavailableException exception)
            {
                return HttpResult.Unavailable(exception.Message);
            }
            catch (Exception)
            {
                return HttpResult.Error("the keybind reset request failed");
            }
        }

        private HttpResult ResetActionOnGameThread(string actionId)
        {
            SyncMenuOpen();
            if (!_keybinds.Available)
                return HttpResult.Unavailable(KeybindErrors.ErrorText(_keybinds.LastError));
            KeybindResult result = _keybinds.ResetChord(actionId);
            if (result != KeybindResult.Ok)
                return KeybindErrors.FromResult(result, _keybinds.LastError, actionId);
            IReadOnlyList<KeybindAction> actions = _keybinds.Actions;
            return HttpResult.Ok(KeybindResponses.BuildActionReply(actions, actionId, _labels, false));
        }

        private async Task<HttpResult> HandleResetAll(HttpRequest request)
        {
            try
            {
                return await request.OnGameThread(ResetAllOnGameThread);
            }
            catch (GameThreadUnavailableException exception)
            {
                return HttpResult.Unavailable(exception.Message);
            }
            catch (Exception)
            {
                return HttpResult.Error("the keybind reset request failed");
            }
        }

        private HttpResult ResetAllOnGameThread()
        {
            SyncMenuOpen();
            if (!_keybinds.Available)
                return HttpResult.Unavailable(KeybindErrors.ErrorText(_keybinds.LastError));
            KeybindResult result = _keybinds.ResetAll();
            if (result != KeybindResult.Ok)
                return KeybindErrors.FromResult(result, _keybinds.LastError, string.Empty);
            IReadOnlyList<KeybindAction> actions = _keybinds.Actions;
            return HttpResult.Ok(KeybindResponses.BuildActionsReply(actions, _labels, false));
        }

        private HttpResult HandlePresets(HttpRequest request) =>
            HttpResult.Ok(KeybindResponses.BuildPresets(_presets));

        private HttpResult HandleLabels(HttpRequest request) =>
            HttpResult.Ok(KeybindResponses.BuildLabels(_labels));

        private async Task<HttpResult> HandleApplyPreset(HttpRequest request)
        {
            try
            {
                string presetId = request.RouteValue("id") ?? string.Empty;
                if (!RouteIds.IsValidPresetId(presetId))
                    return HttpResult.BadRequest($"invalid preset id '{presetId}'");
                PresetDefinition? preset = FindPreset(presetId);
                if (preset is null)
                    return HttpResult.NotFound($"unknown preset '{presetId}'");
                return await request.OnGameThread(() => ApplyPresetOnGameThread(preset));
            }
            catch (GameThreadUnavailableException exception)
            {
                return HttpResult.Unavailable(exception.Message);
            }
            catch (Exception)
            {
                return HttpResult.Error("the preset apply request failed");
            }
        }

        private PresetDefinition? FindPreset(string presetId)
        {
            foreach (PresetDefinition preset in _presets)
            {
                if (string.Equals(preset.Id, presetId, StringComparison.Ordinal))
                    return preset;
            }
            return null;
        }

        private HttpResult ApplyPresetOnGameThread(PresetDefinition preset)
        {
            SyncMenuOpen();
            if (!_keybinds.Available)
                return HttpResult.Unavailable(KeybindErrors.ErrorText(_keybinds.LastError));
            IReadOnlyList<KeybindAction> before = _keybinds.Actions;
            if (!PresetApply.Validate(preset, before, _keybinds.ToggleChord, out string error))
                return HttpResult.BadRequest(error);

            var previous = new List<KeyValuePair<string, string>>();
            foreach (KeybindAction action in before)
            {
                if (action.IsOverride)
                    previous.Add(new KeyValuePair<string, string>(action.Id, action.CurrentChord));
            }

            KeybindResult result = _keybinds.ResetAll();
            if (result != KeybindResult.Ok)
                return KeybindErrors.FromResult(result, _keybinds.LastError, string.Empty);
            foreach (KeyValuePair<string, string> binding in preset.Bindings)
            {
                result = _keybinds.SetChord(binding.Key, binding.Value);
                if (result == KeybindResult.Ok)
                    continue;
                string? lastError = _keybinds.LastError;
                RestoreOverrides(previous);
                return KeybindErrors.FromResult(result, lastError, binding.Key);
            }
            IReadOnlyList<KeybindAction> after = _keybinds.Actions;
            return HttpResult.Ok(KeybindResponses.BuildActionsReply(after, _labels, false));
        }

        private void RestoreOverrides(IReadOnlyList<KeyValuePair<string, string>> previous)
        {
            if (_keybinds.ResetAll() != KeybindResult.Ok)
                return;
            foreach (KeyValuePair<string, string> entry in previous)
                _keybinds.SetChord(entry.Key, entry.Value);
        }

        private static bool IsCompact(string? value) =>
            string.Equals(value, "1", StringComparison.OrdinalIgnoreCase) ||
            string.Equals(value, "true", StringComparison.OrdinalIgnoreCase);
    }
}
