using System;

namespace Ck2Net.Api
{
    /// <summary>A rectangle in game UI units (logical pixels, one CSS pixel in the page): the top-left corner and the width and height.</summary>
    public readonly struct UiRect : IEquatable<UiRect>
    {
        public UiRect(int x, int y, int width, int height)
        {
            X = x;
            Y = y;
            Width = width;
            Height = height;
        }

        public static UiRect Empty => new UiRect(0, 0, 0, 0);

        public int X { get; }

        public int Y { get; }

        public int Width { get; }

        public int Height { get; }

        public bool IsEmpty => Width <= 0 || Height <= 0;

        public bool Equals(UiRect other) =>
            X == other.X && Y == other.Y && Width == other.Width && Height == other.Height;

        public override bool Equals(object? obj) => obj is UiRect other && Equals(other);

        public override int GetHashCode() => HashCode.Combine(X, Y, Width, Height);

        public static bool operator ==(UiRect left, UiRect right) => left.Equals(right);

        public static bool operator !=(UiRect left, UiRect right) => !left.Equals(right);
    }
}
