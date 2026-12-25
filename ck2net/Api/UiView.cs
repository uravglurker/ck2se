using System;
using System.Collections.Generic;
using System.Text;
using System.Text.Json;

namespace Ck2Net.Api
{
    /// <summary>One registered web page and its mod-facing control surface.</summary>
    public sealed class UiView
    {
        private readonly object _gate = new();
        private readonly object _logGate = new();
        private readonly object _backendGate = new();
        private readonly UiApi _owner;
        private readonly long _createSeq;
        private readonly HashSet<string> _logged = new(StringComparer.Ordinal);
        private readonly List<(string Type, string Json)> _pendingMessages = new();

        private volatile bool _configuring;
        private UiViewState _state;
        private string? _lastError;
        private string _source = "index.html";
        private string _liveSource = "index.html";

        private bool _hasExplicitRect;
        private bool _hasGeometrySeed;
        private UiRect _requestedRect = UiRect.Empty;
        private UiRect _currentRect = UiRect.Empty;

        private int _minWidth = UiRuntime.MinViewSide;
        private int _minHeight = UiRuntime.MinViewSide;
        private int _maxWidth = UiRuntime.MaxViewSide;
        private int _maxHeight = UiRuntime.MaxViewSide;
        private bool _resizable;
        private bool _movable;
        private bool _draggable;
        private bool _tossable;
        private double _opacity = 1.0;
        private bool _clickThrough;
        private UiZMode _zMode = UiZMode.Auto;
        private int _z;
        private bool _bounceoff;
        private bool _keyboardCapture = true;
        private bool _pinned;
        private bool _visibleOnStart;
        private bool _audioEnabled = true;
        private UiHorizontalAnchor _horizontalAnchor = UiHorizontalAnchor.None;
        private UiVerticalAnchor _verticalAnchor = UiVerticalAnchor.None;

        private bool _isReady;
        private bool _readyFired;
        private bool _closeEventPending;
        private volatile bool _applyingClientArea;
        private long _documentGeneration;
        private int _pendingCloseNotifications;
        private bool _pendingRuntimeAnchorCapture;

        private bool _hasAnchorSeed;
        private UiRect _anchorSeedRect = UiRect.Empty;
        private bool _anchorMarginsReady;
        private int _leftMargin;
        private int _rightMargin;
        private int _topMargin;
        private int _bottomMargin;

        private Action<UiView>? _ready;
        private Action<UiView, UiMessage>? _message;
        private Action<UiView, UiCloseReason>? _closed;
        private Action<UiView, bool>? _keyboardChanged;

        internal UiView(UiApi owner, string id, long createSeq)
        {
            _owner = owner;
            Id = id;
            _createSeq = createSeq;
            _state = UiViewState.Registered;
        }

        private UiView(UiApi owner, string id, UiViewState state, string? lastError)
        {
            _owner = owner;
            Id = id;
            _state = state;
            _lastError = lastError;
        }

        internal static UiView Rejected(UiApi owner, string id, string error) =>
            new UiView(owner, id, UiViewState.RegistrationFailed, error);

        public string Id { get; }

        public string Source
        {
            get
            {
                lock (_gate)
                    return _source;
            }
            set
            {
                EnsureConfiguring();
                if (value is null)
                    throw new ArgumentNullException(nameof(value));
                if (!UiRuntime.IsValidSource(_owner, value, out string reason))
                {
                    LogOnce("config:Source", $"source '{value}' refused - {reason}");
                    return;
                }
                lock (_gate)
                {
                    _source = value;
                    _liveSource = value;
                }
            }
        }

        public UiRect Rect
        {
            get
            {
                lock (_gate)
                {
                    return _hasExplicitRect || _hasGeometrySeed
                        ? _requestedRect
                        : DefaultRectLocked(_owner.ClientArea);
                }
            }
            set
            {
                EnsureConfiguring();
                if (value.IsEmpty)
                    return;
                lock (_gate)
                {
                    _hasExplicitRect = true;
                    _hasGeometrySeed = true;
                    _requestedRect = value;
                }
            }
        }

        public int MinWidth
        {
            get
            {
                lock (_gate)
                    return _minWidth;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                {
                    int clamped = ClampInt(value, UiRuntime.MinViewSide, UiRuntime.MaxViewSide);
                    if (clamped > _maxWidth)
                        clamped = _maxWidth;
                    if (clamped != value)
                        LogClampLocked("MinWidth", value, clamped);
                    _minWidth = clamped;
                }
            }
        }

        public int MinHeight
        {
            get
            {
                lock (_gate)
                    return _minHeight;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                {
                    int clamped = ClampInt(value, UiRuntime.MinViewSide, UiRuntime.MaxViewSide);
                    if (clamped > _maxHeight)
                        clamped = _maxHeight;
                    if (clamped != value)
                        LogClampLocked("MinHeight", value, clamped);
                    _minHeight = clamped;
                }
            }
        }

        public int MaxWidth
        {
            get
            {
                lock (_gate)
                    return _maxWidth;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                {
                    int clamped = ClampInt(value, UiRuntime.MinViewSide, UiRuntime.MaxViewSide);
                    if (clamped < _minWidth)
                        clamped = _minWidth;
                    if (clamped != value)
                        LogClampLocked("MaxWidth", value, clamped);
                    _maxWidth = clamped;
                }
            }
        }

        public int MaxHeight
        {
            get
            {
                lock (_gate)
                    return _maxHeight;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                {
                    int clamped = ClampInt(value, UiRuntime.MinViewSide, UiRuntime.MaxViewSide);
                    if (clamped < _minHeight)
                        clamped = _minHeight;
                    if (clamped != value)
                        LogClampLocked("MaxHeight", value, clamped);
                    _maxHeight = clamped;
                }
            }
        }

        public bool Resizable
        {
            get
            {
                lock (_gate)
                    return _resizable;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _resizable = value;
            }
        }

        public bool Movable
        {
            get
            {
                lock (_gate)
                    return _movable || _draggable || _tossable;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _movable = value;
            }
        }

        public bool Draggable
        {
            get
            {
                lock (_gate)
                    return _draggable || _tossable;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _draggable = value;
            }
        }

        public bool Tossable
        {
            get
            {
                lock (_gate)
                    return _tossable;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _tossable = value;
            }
        }

        public double Opacity
        {
            get
            {
                lock (_gate)
                    return _opacity;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                {
                    double clamped = double.IsNaN(value) ? 0.0 : value < 0.0 ? 0.0 : value > 1.0 ? 1.0 : value;
                    if (clamped != value)
                        LogClampLocked("Opacity", value, clamped);
                    _opacity = clamped;
                }
            }
        }

        public bool ClickThrough
        {
            get
            {
                lock (_gate)
                    return _clickThrough;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _clickThrough = value;
            }
        }

        public UiZMode ZMode
        {
            get
            {
                lock (_gate)
                    return _zMode;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                {
                    UiZMode clamped = Enum.IsDefined(value) ? value : UiZMode.Auto;
                    if (clamped != value)
                        LogClampLocked("ZMode", value, clamped);
                    _zMode = clamped;
                }
            }
        }

        public int Z
        {
            get
            {
                lock (_gate)
                    return _z;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _z = value;
            }
        }

        public bool Bounceoff
        {
            get
            {
                lock (_gate)
                    return _bounceoff;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _bounceoff = value;
            }
        }

        public bool KeyboardCapture
        {
            get
            {
                lock (_gate)
                    return _keyboardCapture;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _keyboardCapture = value;
            }
        }

        public bool Pinned
        {
            get
            {
                lock (_gate)
                    return _pinned;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _pinned = value;
            }
        }

        public bool VisibleOnStart
        {
            get
            {
                lock (_gate)
                    return _visibleOnStart;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _visibleOnStart = value;
            }
        }

        public bool AudioEnabled
        {
            get
            {
                lock (_gate)
                    return _audioEnabled;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _audioEnabled = value;
            }
        }

        public UiHorizontalAnchor HorizontalAnchor
        {
            get
            {
                lock (_gate)
                    return _horizontalAnchor;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                {
                    UiHorizontalAnchor clamped = Enum.IsDefined(value) ? value : UiHorizontalAnchor.None;
                    if (clamped != value)
                        LogClampLocked("HorizontalAnchor", value, clamped);
                    _horizontalAnchor = clamped;
                }
            }
        }

        public UiVerticalAnchor VerticalAnchor
        {
            get
            {
                lock (_gate)
                    return _verticalAnchor;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                {
                    UiVerticalAnchor clamped = Enum.IsDefined(value) ? value : UiVerticalAnchor.None;
                    if (clamped != value)
                        LogClampLocked("VerticalAnchor", value, clamped);
                    _verticalAnchor = clamped;
                }
            }
        }

        public Action<UiView>? Ready
        {
            get
            {
                lock (_gate)
                    return _ready;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _ready = value;
            }
        }

        public Action<UiView, UiMessage>? Message
        {
            get
            {
                lock (_gate)
                    return _message;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _message = value;
            }
        }

        public Action<UiView, UiCloseReason>? Closed
        {
            get
            {
                lock (_gate)
                    return _closed;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _closed = value;
            }
        }

        public Action<UiView, bool>? KeyboardChanged
        {
            get
            {
                lock (_gate)
                    return _keyboardChanged;
            }
            set
            {
                EnsureConfiguring();
                lock (_gate)
                    _keyboardChanged = value;
            }
        }

        public UiViewState State
        {
            get
            {
                lock (_gate)
                    return _state;
            }
        }

        public bool Visible
        {
            get
            {
                lock (_gate)
                    return _state == UiViewState.Loading || _state == UiViewState.Shown;
            }
        }

        public bool IsReady
        {
            get
            {
                lock (_gate)
                    return _isReady;
            }
        }

        public UiRect CurrentRect
        {
            get
            {
                lock (_gate)
                    return _currentRect;
            }
        }

        public string? LastError
        {
            get
            {
                lock (_gate)
                    return _lastError;
            }
        }

        public bool Show()
        {
            if (RefuseWhileConfiguring("Show") || RefuseFailed("Show"))
                return false;
            lock (_backendGate)
            {
                if (_owner.Availability != UiAvailability.Available)
                {
                    Refusal("Show:unavailable", "Show refused - the web UI runtime is not available");
                    return false;
                }

                var queued = new List<(string Type, string Json)>();
                lock (_gate)
                {
                    if (_state == UiViewState.Loading || _state == UiViewState.Shown)
                        return true;
                    if (_state == UiViewState.Hidden)
                    {
                        PrepareShowLocked();
                        _state = UiViewState.Shown;
                        queued.AddRange(_pendingMessages);
                        _pendingMessages.Clear();
                    }
                    else if (_state == UiViewState.Registered || _state == UiViewState.Closed ||
                             _state == UiViewState.RuntimeFailed)
                    {
                        PrepareShowLocked();
                        _state = UiViewState.Loading;
                        _lastError = null;
                        _isReady = false;
                        _readyFired = false;
                        _closeEventPending = false;
                        _pendingMessages.Clear();
                        _documentGeneration++;
                    }
                    else
                    {
                        return false;
                    }
                }

                UiBackend.Current.Show(_owner, this);
                foreach ((string type, string json) in queued)
                    UiBackend.Current.Send(_owner, this, type, json);
                return true;
            }
        }

        public bool Hide()
        {
            if (RefuseWhileConfiguring("Hide") || RefuseFailed("Hide"))
                return false;
            lock (_backendGate)
            {
                bool notify = false;
                lock (_gate)
                {
                    if (_state == UiViewState.Shown || _state == UiViewState.Loading)
                    {
                        _state = UiViewState.Hidden;
                        notify = true;
                    }
                }
                if (notify)
                    UiBackend.Current.Hide(_owner, this);
                return true;
            }
        }

        public bool Close()
        {
            if (RefuseWhileConfiguring("Close") || RefuseFailed("Close"))
                return false;
            lock (_backendGate)
            {
                bool notify = false;
                lock (_gate)
                {
                    switch (_state)
                    {
                        case UiViewState.Shown:
                        case UiViewState.Hidden:
                        case UiViewState.Loading:
                            _state = UiViewState.Closed;
                            _isReady = false;
                            _readyFired = false;
                            _closeEventPending = true;
                            _pendingCloseNotifications++;
                            _pendingMessages.Clear();
                            notify = true;
                            break;
                        case UiViewState.RuntimeFailed:
                            _state = UiViewState.Closed;
                            _lastError = null;
                            _isReady = false;
                            _readyFired = false;
                            _closeEventPending = false;
                            _pendingMessages.Clear();
                            break;
                        case UiViewState.Registered:
                        case UiViewState.Closed:
                            return true;
                        default:
                            return false;
                    }
                }
                if (notify)
                    UiBackend.Current.Close(_owner, this);
                return true;
            }
        }

        public bool Reload()
        {
            if (RefuseWhileConfiguring("Reload") || RefuseFailed("Reload"))
                return false;
            lock (_backendGate)
            {
                lock (_gate)
                {
                    if (_state != UiViewState.Shown && _state != UiViewState.Hidden)
                    {
                        Refusal("Reload:state", "Reload refused - the view has no live document");
                        return false;
                    }
                    _isReady = false;
                    _readyFired = false;
                    _documentGeneration++;
                }
                UiBackend.Current.Reload(_owner, this);
                return true;
            }
        }

        public bool Navigate(string source)
        {
            if (RefuseWhileConfiguring("Navigate") || RefuseFailed("Navigate"))
                return false;
            lock (_backendGate)
            {
                bool live;
                lock (_gate)
                    live = _state == UiViewState.Shown || _state == UiViewState.Hidden;
                if (!live)
                {
                    Refusal("Navigate:state", "Navigate refused - the view has no live document");
                    return false;
                }
                if (!UiRuntime.IsValidSource(_owner, source, out string reason))
                {
                    Refusal("Navigate:source", $"Navigate refused - source '{source}' {reason}");
                    return false;
                }
                lock (_gate)
                {
                    _liveSource = source;
                    _isReady = false;
                    _readyFired = false;
                    _documentGeneration++;
                }
                UiBackend.Current.Navigate(_owner, this, source);
                return true;
            }
        }

        public bool SetRect(UiRect rect)
        {
            if (RefuseWhileConfiguring("SetRect") || RefuseFailed("SetRect"))
                return false;
            if (rect.IsEmpty)
                return false;
            lock (_backendGate)
            {
                UiRect resolved;
                lock (_gate)
                {
                    RecordGeometryLocked(rect);
                    resolved = _currentRect;
                }
                UiBackend.Current.SetRect(_owner, this, resolved);
                return true;
            }
        }

        public bool MoveTo(int x, int y)
        {
            if (RefuseWhileConfiguring("MoveTo") || RefuseFailed("MoveTo"))
                return false;
            lock (_backendGate)
            {
                lock (_gate)
                {
                    UiRect baseRect = BaseGeometryLocked();
                    int width = baseRect.Width > 0 ? baseRect.Width : 320;
                    int height = baseRect.Height > 0 ? baseRect.Height : 240;
                    RecordGeometryLocked(new UiRect(x, y, width, height));
                }
                UiBackend.Current.MoveTo(_owner, this, x, y);
                return true;
            }
        }

        public bool Resize(int width, int height)
        {
            if (RefuseWhileConfiguring("Resize") || RefuseFailed("Resize"))
                return false;
            if (width <= 0 || height <= 0)
                return false;
            lock (_backendGate)
            {
                lock (_gate)
                {
                    UiRect baseRect = BaseGeometryLocked();
                    RecordGeometryLocked(new UiRect(baseRect.X, baseRect.Y, width, height));
                }
                UiBackend.Current.Resize(_owner, this, width, height);
                return true;
            }
        }

        public bool Focus()
        {
            if (RefuseWhileConfiguring("Focus") || RefuseFailed("Focus"))
                return false;
            lock (_backendGate)
            {
                bool clickThrough;
                lock (_gate)
                    clickThrough = _clickThrough;
                if (clickThrough)
                {
                    Refusal("Focus:clickthrough", "Focus refused - a ClickThrough view cannot become active");
                    return false;
                }
                UiBackend.Current.Focus(_owner, this);
                return true;
            }
        }

        public bool ReleaseKeyboard()
        {
            if (RefuseWhileConfiguring("ReleaseKeyboard") || RefuseFailed("ReleaseKeyboard"))
                return false;
            lock (_backendGate)
            {
                UiBackend.Current.ReleaseKeyboard(_owner, this);
                return true;
            }
        }

        public bool Send(string type, object? data = null)
        {
            if (RefuseWhileConfiguring("Send") || RefuseFailed("Send"))
                return false;
            if (string.IsNullOrEmpty(type) || type.Length > UiRuntime.MaxMessageTypeLength)
            {
                Refusal("Send:type",
                    $"Send refused - the message type must be 1 to {UiRuntime.MaxMessageTypeLength} characters");
                return false;
            }
            string json;
            try
            {
                json = JsonSerializer.Serialize(data, HttpJson.Options);
            }
            catch (Exception exception)
            {
                Refusal("Send:json",
                    $"Send refused - the data could not be serialized: {exception.Message}");
                return false;
            }
            if (json is null)
                json = "null";
            int bytes = Encoding.UTF8.GetByteCount(type) + Encoding.UTF8.GetByteCount(json);
            if (bytes > UiRuntime.MaxMessageBytes)
            {
                Refusal("Send:size",
                    $"Send refused - the message payload exceeds {UiRuntime.MaxMessageBytes} bytes");
                return false;
            }

            lock (_backendGate)
            {
                bool delivered = false;
                bool queueFull = false;
                bool noDocument = false;
                lock (_gate)
                {
                    if (_state == UiViewState.Shown || _state == UiViewState.Loading)
                    {
                        delivered = true;
                    }
                    else if (_state == UiViewState.Hidden)
                    {
                        if (_pendingMessages.Count >= UiRuntime.MaxOutgoingQueue)
                            queueFull = true;
                        else
                            _pendingMessages.Add((type, json));
                    }
                    else
                    {
                        noDocument = true;
                    }
                }

                if (queueFull)
                {
                    Refusal("Send:queue",
                        $"Send refused - the hidden view's outgoing message queue " +
                        $"({UiRuntime.MaxOutgoingQueue}) is full");
                    return false;
                }
                if (noDocument)
                {
                    Refusal("Send:nodoc", "Send refused - the view has no live document");
                    return false;
                }
                if (delivered)
                    UiBackend.Current.Send(_owner, this, type, json);
                return true;
            }
        }

        public bool SetAudioEnabled(bool enabled)
        {
            if (RefuseWhileConfiguring("SetAudioEnabled") || RefuseFailed("SetAudioEnabled"))
                return false;
            lock (_backendGate)
            {
                lock (_gate)
                    _audioEnabled = enabled;
                UiBackend.Current.SetAudioEnabled(_owner, this, enabled);
                return true;
            }
        }

        public bool OpenDevTools()
        {
            if (RefuseWhileConfiguring("OpenDevTools") || RefuseFailed("OpenDevTools"))
                return false;
            lock (_backendGate)
            {
                if (!UiBackend.Current.DevToolsEnabled)
                {
                    Refusal("OpenDevTools:flag",
                        "OpenDevTools refused - the host developer flag is disabled");
                    return false;
                }
                bool live;
                lock (_gate)
                {
                    live = _state == UiViewState.Loading || _state == UiViewState.Shown ||
                           _state == UiViewState.Hidden;
                }
                if (!live)
                {
                    Refusal("OpenDevTools:state",
                        "OpenDevTools refused - the view has no live document");
                    return false;
                }
                UiBackend.Current.OpenDevTools(_owner, this);
                return true;
            }
        }

        public bool SetAnchors(UiHorizontalAnchor horizontal, UiVerticalAnchor vertical)
        {
            if (RefuseWhileConfiguring("SetAnchors") || RefuseFailed("SetAnchors"))
                return false;
            UiHorizontalAnchor h = Enum.IsDefined(horizontal) ? horizontal : UiHorizontalAnchor.None;
            UiVerticalAnchor v = Enum.IsDefined(vertical) ? vertical : UiVerticalAnchor.None;
            lock (_backendGate)
            {
                lock (_gate)
                {
                    if (h != horizontal)
                        LogClampLocked("SetAnchors.Horizontal", horizontal, h);
                    if (v != vertical)
                        LogClampLocked("SetAnchors.Vertical", vertical, v);
                    _horizontalAnchor = h;
                    _verticalAnchor = v;
                    if (HasActiveAnchorsLocked())
                    {
                        UiSize client = _owner.ClientArea;
                        UiRect seed = !_currentRect.IsEmpty ? _currentRect
                            : !_requestedRect.IsEmpty ? _requestedRect
                            : DefaultRectLocked(client);
                        seed = ClampSizeToBoundsLocked(seed);
                        if (!seed.IsEmpty)
                        {
                            _hasAnchorSeed = true;
                            _anchorSeedRect = seed;
                            _hasGeometrySeed = true;
                            _requestedRect = seed;
                            _anchorMarginsReady = false;
                            _pendingRuntimeAnchorCapture = false;
                            if (!client.IsEmpty)
                                CaptureMarginsLocked(seed, client);
                        }
                        else
                        {
                            _hasAnchorSeed = false;
                            _anchorMarginsReady = false;
                            _pendingRuntimeAnchorCapture = true;
                        }
                    }
                    else
                    {
                        _hasAnchorSeed = false;
                        _anchorMarginsReady = false;
                        _pendingRuntimeAnchorCapture = false;
                    }
                }
                UiBackend.Current.SetAnchors(_owner, this, h, v);
                return true;
            }
        }

        internal long CreateSeq => _createSeq;

        internal bool HasExplicitGeometry
        {
            get
            {
                lock (_gate)
                    return _hasExplicitRect || _hasGeometrySeed;
            }
        }

        internal bool IsApplyingClientArea => _applyingClientArea;

        internal long DocumentGeneration
        {
            get
            {
                lock (_gate)
                    return _documentGeneration;
            }
        }

        internal string CurrentDocumentSource
        {
            get
            {
                lock (_gate)
                    return _liveSource;
            }
        }

        internal void BeginConfigure()
        {
            _configuring = true;
        }

        internal void EndConfigure(Exception? failure)
        {
            lock (_gate)
            {
                _configuring = false;
                if (failure is not null)
                {
                    _state = UiViewState.RegistrationFailed;
                    _lastError = $"configure callback threw: {failure.Message}";
                    _currentRect = UiRect.Empty;
                    _hasAnchorSeed = false;
                    _anchorMarginsReady = false;
                    _pendingRuntimeAnchorCapture = false;
                    return;
                }

                _state = UiViewState.Registered;
                _lastError = null;
                UiSize client = _owner.ClientArea;
                UiRect seed;
                if (_hasExplicitRect)
                {
                    UiRect clamped = ClampSizeToBoundsLocked(_requestedRect);
                    if (clamped != _requestedRect)
                        LogClampLocked("Rect", FormatRect(_requestedRect), FormatRect(clamped));
                    _requestedRect = clamped;
                    seed = clamped;
                }
                else
                {
                    seed = DefaultRectLocked(client);
                    _requestedRect = ClampSizeToBoundsLocked(seed);
                }
                _currentRect = ClampToClientAndBoundsLocked(seed, client);
                if (HasActiveAnchorsLocked() && _hasExplicitRect)
                {
                    _hasAnchorSeed = true;
                    _anchorSeedRect = _requestedRect;
                    _anchorMarginsReady = false;
                    _pendingRuntimeAnchorCapture = false;
                    if (!client.IsEmpty)
                        CaptureMarginsLocked(_anchorSeedRect, client);
                }
            }
        }

        internal void ApplyClientArea(UiSize client)
        {
            lock (_backendGate)
            {
                UiRect? changed = null;
                lock (_gate)
                {
                    if (_state == UiViewState.RegistrationFailed || client.IsEmpty)
                        return;
                    UiRect before = _currentRect;
                    if (HasActiveAnchorsLocked() && !_hasAnchorSeed && _pendingRuntimeAnchorCapture)
                    {
                        UiRect defaultSeed = ClampSizeToBoundsLocked(DefaultRectLocked(client));
                        if (!defaultSeed.IsEmpty)
                        {
                            _hasAnchorSeed = true;
                            _anchorSeedRect = defaultSeed;
                            _hasGeometrySeed = true;
                            _requestedRect = defaultSeed;
                            _anchorMarginsReady = false;
                            _pendingRuntimeAnchorCapture = false;
                        }
                    }
                    UiRect after;
                    if (HasActiveAnchorsLocked() && _hasAnchorSeed)
                    {
                        if (!_anchorMarginsReady)
                            CaptureMarginsLocked(_anchorSeedRect, client);
                        after = ComputeAnchoredLocked(client);
                        _requestedRect = after;
                        _currentRect = after;
                        _hasGeometrySeed = true;
                    }
                    else
                    {
                        UiRect baseRect = _hasExplicitRect || _hasGeometrySeed
                            ? _requestedRect
                            : DefaultRectLocked(client);
                        after = ClampToClientAndBoundsLocked(baseRect, client);
                        _requestedRect = after;
                        _currentRect = after;
                    }
                    if (after != before)
                        changed = after;
                }
                if (changed.HasValue)
                {
                    _applyingClientArea = true;
                    try
                    {
                        UiBackend.Current.SetRect(_owner, this, changed.Value);
                    }
                    finally
                    {
                        _applyingClientArea = false;
                    }
                }
            }
        }

        internal void NotifyShown(long document = 0)
        {
            lock (_gate)
            {
                if (document != 0 && document != _documentGeneration)
                    return;
                if (_state == UiViewState.Loading)
                    _state = UiViewState.Shown;
            }
        }

        internal void NotifyReady(long document = 0)
        {
            Action<UiView>? handler;
            lock (_gate)
            {
                if (document != 0 && document != _documentGeneration)
                    return;
                if (_state != UiViewState.Loading && _state != UiViewState.Shown &&
                    _state != UiViewState.Hidden)
                    return;
                if (_readyFired)
                    return;
                _isReady = true;
                _readyFired = true;
                handler = _ready;
            }
            if (handler is null)
                return;
            try
            {
                handler(this);
            }
            catch (Exception exception)
            {
                LogCallbackFailure("Ready", exception);
            }
        }

        internal void NotifyMessage(string type, string json, long document = 0)
        {
            Action<UiView, UiMessage>? handler;
            lock (_gate)
            {
                if (document != 0 && document != _documentGeneration)
                    return;
                if (_state != UiViewState.Loading && _state != UiViewState.Shown &&
                    _state != UiViewState.Hidden)
                    return;
                handler = _message;
            }
            if (handler is null)
                return;
            var message = new UiMessage(type, json);
            try
            {
                handler(this, message);
            }
            catch (Exception exception)
            {
                LogCallbackFailure("Message", exception);
            }
        }

        internal void NotifyClosed(UiCloseReason reason, long document = 0)
        {
            if (reason == UiCloseReason.Failed)
            {
                NotifyFailed("the web UI view failed", document);
                return;
            }
            Action<UiView, UiCloseReason>? handler = null;
            bool deliver = false;
            lock (_gate)
            {
                if (_state == UiViewState.RegistrationFailed)
                    return;
                bool staleToken = document != 0 && document != _documentGeneration;
                bool staleNoToken = document == 0 && _pendingCloseNotifications > 0 &&
                    !(_state == UiViewState.Closed && _closeEventPending);
                if (staleToken || staleNoToken)
                {
                    if (_pendingCloseNotifications == 0)
                        return;
                    _pendingCloseNotifications--;
                    handler = _closed;
                    deliver = true;
                }
                else
                {
                    if (_state == UiViewState.RuntimeFailed)
                        return;
                    if (_state == UiViewState.Closed && !_closeEventPending)
                        return;
                    if (_state != UiViewState.Closed)
                    {
                        _state = UiViewState.Closed;
                        _isReady = false;
                        _readyFired = false;
                    }
                    _closeEventPending = false;
                    if (_pendingCloseNotifications > 0)
                        _pendingCloseNotifications--;
                    _pendingMessages.Clear();
                    handler = _closed;
                    deliver = true;
                }
            }
            if (deliver)
                DeliverClosed(handler, reason);
        }

        internal void NotifyFailed(string error, long document = 0)
        {
            Action<UiView, UiCloseReason>? handler = null;
            bool deliver = false;
            lock (_gate)
            {
                if (_state == UiViewState.RegistrationFailed || _state == UiViewState.RuntimeFailed)
                    return;
                bool staleToken = document != 0 && document != _documentGeneration;
                bool staleNoToken = document == 0 && _pendingCloseNotifications > 0 &&
                    (_state == UiViewState.Loading || _state == UiViewState.Shown ||
                     _state == UiViewState.Hidden || _state == UiViewState.Registered);
                if (staleToken || staleNoToken)
                {
                    if (_pendingCloseNotifications == 0)
                        return;
                    _pendingCloseNotifications--;
                    handler = _closed;
                    deliver = true;
                }
                else
                {
                    _state = UiViewState.RuntimeFailed;
                    _lastError = string.IsNullOrEmpty(error) ? "the web UI view failed" : error;
                    _isReady = false;
                    _readyFired = false;
                    _closeEventPending = false;
                    _pendingMessages.Clear();
                    handler = _closed;
                    deliver = true;
                }
            }
            if (deliver)
                DeliverClosed(handler, UiCloseReason.Failed);
        }

        internal void NotifyKeyboardChanged(bool captured, long document = 0)
        {
            Action<UiView, bool>? handler;
            lock (_gate)
            {
                if (document != 0 && document != _documentGeneration)
                    return;
                if (_state != UiViewState.Loading && _state != UiViewState.Shown &&
                    _state != UiViewState.Hidden)
                    return;
                handler = _keyboardChanged;
            }
            if (handler is null)
                return;
            try
            {
                handler(this, captured);
            }
            catch (Exception exception)
            {
                LogCallbackFailure("KeyboardChanged", exception);
            }
        }

        internal bool NotifyGeometryChanged(UiRect rect, UiGeometrySource source, long document = 0)
        {
            lock (_gate)
            {
                if (_state == UiViewState.RegistrationFailed || _state == UiViewState.Closed ||
                    _state == UiViewState.RuntimeFailed)
                    return false;
                if (document != 0 && document != _documentGeneration)
                    return false;
                UiRect clamped = ClampToClientAndBoundsLocked(rect, _owner.ClientArea);
                if (clamped.IsEmpty)
                    return false;
                _currentRect = clamped;
                _requestedRect = clamped;
                _hasGeometrySeed = true;
                if (source == UiGeometrySource.Player || source == UiGeometrySource.Explicit)
                {
                    if (HasActiveAnchorsLocked())
                    {
                        _hasAnchorSeed = true;
                        _anchorSeedRect = clamped;
                        _anchorMarginsReady = false;
                        _pendingRuntimeAnchorCapture = false;
                        UiSize client = _owner.ClientArea;
                        if (!client.IsEmpty)
                            CaptureMarginsLocked(_anchorSeedRect, client);
                    }
                }
                return true;
            }
        }

        private void DeliverClosed(Action<UiView, UiCloseReason>? handler, UiCloseReason reason)
        {
            if (handler is null)
                return;
            try
            {
                handler(this, reason);
            }
            catch (Exception exception)
            {
                LogCallbackFailure("Closed", exception);
            }
        }

        private void PrepareShowLocked()
        {
            UiSize client = _owner.ClientArea;
            if (client.IsEmpty)
                return;
            if (HasActiveAnchorsLocked() && _hasAnchorSeed)
            {
                if (!_anchorMarginsReady)
                    CaptureMarginsLocked(_anchorSeedRect, client);
                UiRect anchored = ComputeAnchoredLocked(client);
                _requestedRect = anchored;
                _currentRect = anchored;
            }
            else if (!_hasExplicitRect && !_hasGeometrySeed)
            {
                UiRect defaultRect = DefaultRectLocked(client);
                _requestedRect = ClampSizeToBoundsLocked(defaultRect);
                _currentRect = ClampToClientAndBoundsLocked(defaultRect, client);
            }
            else
            {
                _currentRect = ClampToClientAndBoundsLocked(_requestedRect, client);
            }
        }

        private void RecordGeometryLocked(UiRect requested)
        {
            _hasGeometrySeed = true;
            _requestedRect = ClampSizeToBoundsLocked(requested);
            UiSize client = _owner.ClientArea;
            _currentRect = ClampToClientAndBoundsLocked(_requestedRect, client);
            if (HasActiveAnchorsLocked())
            {
                _hasAnchorSeed = true;
                _anchorSeedRect = _requestedRect;
                _anchorMarginsReady = false;
                if (!client.IsEmpty)
                    CaptureMarginsLocked(_anchorSeedRect, client);
            }
        }

        private UiRect BaseGeometryLocked()
        {
            if (!_currentRect.IsEmpty)
                return _currentRect;
            if (_hasExplicitRect || _hasGeometrySeed)
                return _requestedRect;
            return DefaultRectLocked(_owner.ClientArea);
        }

        private static UiRect DefaultRectLocked(UiSize client) =>
            client.IsEmpty ? UiRect.Empty : UiLayout.For(client).Center(320, 240);

        private UiRect ClampSizeToBoundsLocked(UiRect rect)
        {
            if (rect.Width <= 0 || rect.Height <= 0)
                return UiRect.Empty;
            return new UiRect(
                rect.X,
                rect.Y,
                ClampInt(rect.Width, _minWidth, _maxWidth),
                ClampInt(rect.Height, _minHeight, _maxHeight));
        }

        private UiRect ClampToClientAndBoundsLocked(UiRect rect, UiSize client)
        {
            UiRect bounds = ClampSizeToBoundsLocked(rect);
            if (client.IsEmpty)
                return bounds;
            return UiLayout.For(client).Clamp(bounds);
        }

        private bool HasActiveAnchorsLocked() =>
            _horizontalAnchor != UiHorizontalAnchor.None || _verticalAnchor != UiVerticalAnchor.None;

        private void CaptureMarginsLocked(UiRect seed, UiSize client)
        {
            UiRect bounds = ClampSizeToBoundsLocked(seed);
            if (_horizontalAnchor == UiHorizontalAnchor.Left ||
                _horizontalAnchor == UiHorizontalAnchor.Right ||
                _horizontalAnchor == UiHorizontalAnchor.Stretch)
            {
                _leftMargin = Math.Max(0, bounds.X);
                _rightMargin = Math.Max(0, client.Width - bounds.X - bounds.Width);
            }
            else
            {
                _leftMargin = 0;
                _rightMargin = 0;
            }
            if (_verticalAnchor == UiVerticalAnchor.Top ||
                _verticalAnchor == UiVerticalAnchor.Bottom ||
                _verticalAnchor == UiVerticalAnchor.Stretch)
            {
                _topMargin = Math.Max(0, bounds.Y);
                _bottomMargin = Math.Max(0, client.Height - bounds.Y - bounds.Height);
            }
            else
            {
                _topMargin = 0;
                _bottomMargin = 0;
            }
            _anchorMarginsReady = true;
        }

        private UiRect ComputeAnchoredLocked(UiSize client)
        {
            UiRect baseline = _currentRect;
            if (baseline.IsEmpty)
                baseline = _anchorSeedRect;
            if (baseline.IsEmpty)
                baseline = _requestedRect;
            int width = ClampInt(baseline.Width > 0 ? baseline.Width : _maxWidth, _minWidth, _maxWidth);
            int height = ClampInt(baseline.Height > 0 ? baseline.Height : _maxHeight, _minHeight, _maxHeight);
            int x = baseline.X;
            int y = baseline.Y;

            switch (_horizontalAnchor)
            {
                case UiHorizontalAnchor.None:
                    break;
                case UiHorizontalAnchor.Left:
                    x = _leftMargin;
                    break;
                case UiHorizontalAnchor.Right:
                    x = client.Width - _rightMargin - width;
                    break;
                case UiHorizontalAnchor.Stretch:
                    width = ClampInt(Math.Max(0, client.Width - _leftMargin - _rightMargin),
                        _minWidth, _maxWidth);
                    x = _leftMargin;
                    break;
                case UiHorizontalAnchor.Center:
                    x = FloorHalf(client.Width - width);
                    break;
            }

            switch (_verticalAnchor)
            {
                case UiVerticalAnchor.None:
                    break;
                case UiVerticalAnchor.Top:
                    y = _topMargin;
                    break;
                case UiVerticalAnchor.Bottom:
                    y = client.Height - _bottomMargin - height;
                    break;
                case UiVerticalAnchor.Stretch:
                    height = ClampInt(Math.Max(0, client.Height - _topMargin - _bottomMargin),
                        _minHeight, _maxHeight);
                    y = _topMargin;
                    break;
                case UiVerticalAnchor.Center:
                    y = FloorHalf(client.Height - height);
                    break;
            }

            return ClampToClientAndBoundsLocked(new UiRect(x, y, width, height), client);
        }

        private void EnsureConfiguring()
        {
            if (!_configuring)
            {
                throw new InvalidOperationException(
                    $"UiView '{Id}' configuration can only be changed inside the UiApi.View configure callback");
            }
        }

        private bool RefuseFailed(string method)
        {
            bool failed;
            lock (_gate)
                failed = _state == UiViewState.RegistrationFailed;
            if (!failed)
                return false;
            Refusal(method + ":failed",
                $"{method} refused - the view is in the RegistrationFailed state");
            return true;
        }

        private bool RefuseWhileConfiguring(string method)
        {
            if (!_configuring)
                return false;
            Refusal(method + ":configuring",
                $"{method} refused - use the view properties inside Configure");
            return true;
        }

        private void Refusal(string key, string detail)
        {
            if (FirstLog("refuse:" + key))
                Ck2NetRuntime.WriteWarning(Prefix + detail);
        }

        private void LogClampLocked(string property, object value, object clamped)
        {
            if (FirstLog("config:" + property))
            {
                Ck2NetRuntime.WriteWarning(
                    Prefix + property + " value " + value + " clamped to " + clamped);
            }
        }

        private void LogOnce(string key, string detail)
        {
            if (FirstLog(key))
                Ck2NetRuntime.WriteWarning(Prefix + detail);
        }

        private void LogCallbackFailure(string kind, Exception exception)
        {
            if (FirstLog("callback:" + kind))
            {
                Ck2NetRuntime.WriteWarning(
                    Prefix + kind + " callback threw: " +
                    $"{exception.GetType().Name}: {exception.Message}");
            }
        }

        private bool FirstLog(string key)
        {
            lock (_logGate)
                return _logged.Add(key);
        }

        private string Prefix => $"ck2net: mod '{_owner.ModId}': view '{Id}': ";

        private static string FormatRect(UiRect rect) =>
            "(" + rect.X + ", " + rect.Y + ", " + rect.Width + ", " + rect.Height + ")";

        private static int ClampInt(int value, int min, int max) =>
            value < min ? min : value > max ? max : value;

        private static int FloorHalf(int value)
        {
            long v = value;
            long q = v / 2;
            if (v < 0 && v % 2 != 0)
                --q;
            return (int)q;
        }
    }
}
