using System;

namespace Ck2Net.Api
{
    /// <summary>Pure rectangle calculator bound to one client-area size.</summary>
    public sealed class UiLayout
    {
        private readonly int _width;
        private readonly int _height;

        private UiLayout(UiSize clientArea)
        {
            ClientArea = clientArea;
            _width = clientArea.Width;
            _height = clientArea.Height;
        }

        public UiSize ClientArea { get; }

        public static UiLayout For(UiSize clientArea) => new UiLayout(clientArea);

        public UiRect Fill(int margin = 0)
        {
            int m = NonNegative(margin);
            return Fill(new UiInsets(m, m, m, m));
        }

        public UiRect Fill(UiInsets insets)
        {
            if (!TryAvailable(insets, out int l, out int t, out int aw, out int ah))
                return UiRect.Empty;
            return new UiRect(l, t, aw, ah);
        }

        public UiRect TopBar(int height, int margin = 0) =>
            EdgeBar(height, NonNegative(margin), top: true);

        public UiRect BottomBar(int height, int margin = 0) =>
            EdgeBar(height, NonNegative(margin), top: false);

        public UiRect LeftDrawer(int width, int margin = 0) =>
            EdgeDrawer(width, NonNegative(margin), left: true);

        public UiRect RightDrawer(int width, int margin = 0) =>
            EdgeDrawer(width, NonNegative(margin), left: false);

        public UiRect Center(int width, int height, int offsetX = 0, int offsetY = 0)
        {
            if (_width <= 0 || _height <= 0)
                return UiRect.Empty;
            int w = ClampInt(width, 0, _width);
            int h = ClampInt(height, 0, _height);
            if (w <= 0 || h <= 0)
                return UiRect.Empty;
            long x = (_width - w) / 2 + (long)offsetX;
            long y = (_height - h) / 2 + (long)offsetY;
            return new UiRect(
                ClampToRange(x, 0, _width - w),
                ClampToRange(y, 0, _height - h),
                w,
                h);
        }

        public UiRect Center(UiSize size, int offsetX = 0, int offsetY = 0) =>
            Center(size.Width, size.Height, offsetX, offsetY);

        public UiRect Anchored(UiAnchor anchor, int width, int height, int margin = 0)
        {
            int m = NonNegative(margin);
            return Anchored(anchor, width, height, new UiInsets(m, m, m, m));
        }

        public UiRect Anchored(UiAnchor anchor, int width, int height, UiInsets margin)
        {
            if (anchor < UiAnchor.TopLeft || anchor > UiAnchor.BottomRight)
                return UiRect.Empty;
            if (!TryAvailable(margin, out int l, out int t, out int aw, out int ah))
                return UiRect.Empty;
            int w = ClampInt(width, 0, aw);
            int h = ClampInt(height, 0, ah);
            if (w <= 0 || h <= 0)
                return UiRect.Empty;

            int column = (int)anchor % 3;
            int row = (int)anchor / 3;
            int x = column switch
            {
                0 => l,
                1 => l + (aw - w) / 2,
                _ => _width - NonNegative(margin.Right) - w,
            };
            int y = row switch
            {
                0 => t,
                1 => t + (ah - h) / 2,
                _ => _height - NonNegative(margin.Bottom) - h,
            };
            return new UiRect(x, y, w, h);
        }

        public UiRect Fraction(double left, double top, double width, double height)
        {
            if (_width <= 0 || _height <= 0)
                return UiRect.Empty;
            double fl = ClampUnit(left);
            double ft = ClampUnit(top);
            double fw = ClampUnit(width);
            double fh = ClampUnit(height);

            long x0 = Math.Clamp(RoundScaled(_width, fl), 0, _width);
            long x1 = Math.Clamp(RoundScaled(_width, fl + fw), 0, _width);
            long y0 = Math.Clamp(RoundScaled(_height, ft), 0, _height);
            long y1 = Math.Clamp(RoundScaled(_height, ft + fh), 0, _height);
            long w = Math.Max(0, x1 - x0);
            long h = Math.Max(0, y1 - y0);
            if (w <= 0 || h <= 0)
                return UiRect.Empty;
            return new UiRect((int)x0, (int)y0, (int)w, (int)h);
        }

        public UiRect Percent(double left, double top, double width, double height) =>
            Fraction(left / 100.0, top / 100.0, width / 100.0, height / 100.0);

        public UiRect Clamp(UiRect rect, int margin = 0)
        {
            int m = NonNegative(margin);
            return Clamp(rect, new UiInsets(m, m, m, m));
        }

        public UiRect Clamp(UiRect rect, UiInsets insets)
        {
            if (!TryAvailable(insets, out int l, out int t, out int aw, out int ah))
                return UiRect.Empty;
            int rw = ClampInt(rect.Width, 0, aw);
            int rh = ClampInt(rect.Height, 0, ah);
            if (rw <= 0 || rh <= 0)
                return UiRect.Empty;
            int rx = ClampInt(rect.X, l, l + aw - rw);
            int ry = ClampInt(rect.Y, t, t + ah - rh);
            return new UiRect(rx, ry, rw, rh);
        }

        private UiRect EdgeBar(int height, int margin, bool top)
        {
            if (!TryAvailable(new UiInsets(margin, margin, margin, margin),
                    out int _, out int _, out int aw, out int ah))
                return UiRect.Empty;
            int h = ClampInt(height, 0, ah);
            if (h <= 0)
                return UiRect.Empty;
            int y = top ? margin : _height - margin - h;
            return new UiRect(margin, y, aw, h);
        }

        private UiRect EdgeDrawer(int width, int margin, bool left)
        {
            if (!TryAvailable(new UiInsets(margin, margin, margin, margin),
                    out int _, out int _, out int aw, out int ah))
                return UiRect.Empty;
            int w = ClampInt(width, 0, aw);
            if (w <= 0)
                return UiRect.Empty;
            int x = left ? margin : _width - margin - w;
            return new UiRect(x, margin, w, ah);
        }

        private bool TryAvailable(UiInsets insets, out int l, out int t, out int aw, out int ah)
        {
            l = NonNegative(insets.Left);
            t = NonNegative(insets.Top);
            int r = NonNegative(insets.Right);
            int b = NonNegative(insets.Bottom);
            long availableWidth = (long)_width - l - r;
            long availableHeight = (long)_height - t - b;
            if (availableWidth <= 0 || availableHeight <= 0)
            {
                aw = 0;
                ah = 0;
                return false;
            }
            aw = (int)availableWidth;
            ah = (int)availableHeight;
            return true;
        }

        private static int NonNegative(int value) => value < 0 ? 0 : value;

        private static int ClampInt(int value, int min, int max) =>
            value < min ? min : value > max ? max : value;

        private static int ClampToRange(long value, long min, long max) =>
            (int)(value < min ? min : value > max ? max : value);

        private static double ClampUnit(double value)
        {
            if (double.IsNaN(value) || value <= 0.0)
                return 0.0;
            return value >= 1.0 ? 1.0 : value;
        }

        private static long RoundScaled(int extent, double fraction) =>
            (long)Math.Round(extent * fraction, MidpointRounding.AwayFromZero);
    }
}
