using System;
using System.Globalization;

namespace Ck2Net.Api
{
    /// <summary>The game-free harnesses shorten the route timeout bounds with CK2NET_TEST_TIMEOUT_SCALE so the timeout paths are proven without real-time waits; the game leaves it unset and uses the real bounds.</summary>
    internal static class TestTimeoutScale
    {
        // A scaled bound is still a real deadline: below this the pump thread and the awaited
        // completion race the OS timer tick and lose whenever the runner is loaded.
        private const double MinimumMilliseconds = 75.0;

        private static readonly double s_scale = ReadScale();

        internal static double Value => s_scale;

        internal static TimeSpan Scale(TimeSpan value)
        {
            if (s_scale == 1.0)
                return value;
            double milliseconds = value.TotalMilliseconds * s_scale;
            if (milliseconds < MinimumMilliseconds)
                milliseconds = MinimumMilliseconds;
            return TimeSpan.FromMilliseconds(milliseconds);
        }

        internal static int ScaleMilliseconds(int milliseconds)
        {
            if (s_scale == 1.0)
                return milliseconds;
            double scaled = milliseconds * s_scale;
            if (scaled < MinimumMilliseconds)
                scaled = MinimumMilliseconds;
            return (int)Math.Round(scaled);
        }

        private static double ReadScale()
        {
            string? text = Environment.GetEnvironmentVariable("CK2NET_TEST_TIMEOUT_SCALE");
            if (string.IsNullOrEmpty(text))
                return 1.0;
            if (!double.TryParse(text, NumberStyles.Float, CultureInfo.InvariantCulture, out double value) ||
                value <= 0.0 || value > 1.0)
                return 1.0;
            return value;
        }
    }
}
