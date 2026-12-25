using System;

namespace Ck2Net.Api
{
    /// <summary>Per-mod master mute and volume controls for web view audio.</summary>
    public sealed class UiAudio
    {
        private readonly UiApi _owner;
        private readonly object _gate = new();
        private bool _muted;
        private double _volume = 1.0;

        internal UiAudio(UiApi owner)
        {
            _owner = owner;
        }

        public bool Muted
        {
            get
            {
                lock (_gate)
                    return _muted;
            }
        }

        /// <summary>Master volume in the range 0.0 to 1.0.</summary>
        public double Volume
        {
            get
            {
                lock (_gate)
                    return _volume;
            }
        }

        public void SetMuted(bool muted)
        {
            bool currentMuted;
            double currentVolume;
            lock (_gate)
            {
                _muted = muted;
                currentMuted = _muted;
                currentVolume = _volume;
            }
            UiBackend.Current.SetAudio(_owner, currentMuted, currentVolume);
        }

        public void SetVolume(double volume)
        {
            double clamped = double.IsNaN(volume) ? 0.0 : volume < 0.0 ? 0.0 : volume > 1.0 ? 1.0 : volume;
            bool currentMuted;
            lock (_gate)
            {
                _volume = clamped;
                currentMuted = _muted;
            }
            UiBackend.Current.SetAudio(_owner, currentMuted, clamped);
        }
    }
}
