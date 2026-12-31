using System;
using System.Runtime.InteropServices;

namespace Ck2Net.Api
{
    internal static unsafe partial class Ck2NetRuntime
    {
        internal const int SpriteOptionsVersion = 1;
        internal const int SpriteFlagPlayOnShow = 1;
        internal const int SpriteFlagLoopCount = 2;

        /// <summary>Mirrors ck2net::SpriteOptions (ck2net_sprite.h): the size/version prefix then
        /// the option words. 32 bytes on x64, ints only so it crosses the ABI the same way
        /// EventTimeModifierSpec does.</summary>
        [StructLayout(LayoutKind.Sequential)]
        internal struct SpriteOptionsNative
        {
            public int Size;
            public int Version;
            public int Flags;
            public int LoopCount;
            public int TransformKind;
            public int TransformA;
            public int TransformB;
            public int Reserved;
        }

        /// <summary>The sprite-name rule: 1..511 printable ASCII bytes (0x21..0x7E) with no path
        /// separator. Mixed case is allowed and expected (GFX_evt_* names); this is not the
        /// lowercase script-key rule.</summary>
        internal static string? SpriteNameProblem(string? text)
        {
            if (text == null)
                return "is null";
            if (text.Length == 0)
                return "is empty";
            if (text.Length > 511)
                return "is longer than 511 bytes";
            foreach (char ch in text)
            {
                if (ch == '/' || ch == '\\')
                    return "contains a path separator (it is a map key, not a path)";
                if (ch < 0x21 || ch > 0x7E)
                    return "has a character outside printable ASCII 0x21..0x7E";
            }
            return null;
        }

        /// <summary>The sprite source rule: a path relative to the mod root, 1..512 Unicode
        /// scalar values (counted like the native CodePointCount, so a surrogate pair is one),
        /// not rooted, no '..' segment and no control characters.</summary>
        internal static string? SpriteSourceProblem(string? text)
        {
            if (text == null)
                return "is null";
            if (text.Length == 0)
                return "is empty";
            if (ScalarCount(text) > 512)
                return "is longer than 512 characters";
            if (text.Length >= 2 && text[1] == ':' &&
                ((text[0] >= 'A' && text[0] <= 'Z') || (text[0] >= 'a' && text[0] <= 'z')))
                return "is rooted (drive letter) - it must be relative to the mod root";
            if (text[0] == '/' || text[0] == '\\')
                return "is rooted (leading separator) - it must be relative to the mod root";
            foreach (char ch in text)
            {
                if (ch < 0x20 || ch == 0x7F)
                    return "has a control character";
            }
            int start = 0;
            while (start <= text.Length)
            {
                int end = start;
                while (end < text.Length && text[end] != '/' && text[end] != '\\')
                    end++;
                if (end - start == 2 && text[start] == '.' && text[start + 1] == '.')
                    return "has a '..' segment - it must stay under the mod root";
                if (end >= text.Length)
                    break;
                start = end + 1;
            }
            return null;
        }

        private static int ScalarCount(string text)
        {
            int count = 0;
            for (int index = 0; index < text.Length; ++index)
            {
                if (char.IsHighSurrogate(text[index]) && index + 1 < text.Length &&
                    char.IsLowSurrogate(text[index + 1]))
                    ++index;
                ++count;
            }
            return count;
        }

        /// <summary>Fills the builder with the previous definition's builder options (ABI
        /// ReadSpriteOptions) before the body runs, so an override starts from the existing
        /// definition's state. Status 1 (no previous definition) or any other non-zero answer
        /// leaves the builder defaults.</summary>
        internal static unsafe void PrefillSprite(string name, Sprite sprite)
        {
            if (!_bound || string.IsNullOrEmpty(name))
                return;
            int playOnShow = 1;
            int loopCount = -1;
            byte status;
            fixed (byte* nameUtf8 = Utf8Z(name))
            {
                status = Host.ReadSpriteOptions((nint)nameUtf8, &playOnShow, &loopCount);
            }
            if (status != 0)
                return;
            sprite.PlayOnShow = playOnShow != 0;
            if (loopCount >= -1)
                sprite.LoopCount = loopCount;
        }

        /// <summary>Hands one sprite declaration to the native pending queue (ABI DeclareSprite);
        /// 0 when the host refused it.</summary>
        internal static int DeclareSprite(string name, string source, Sprite sprite)
        {
            if (!_bound)
                return 0;
            string modId = CurrentModId;
            if (modId.Length == 0)
            {
                LogLine(LogLevelError,
                    $"ck2net: sprite '{name}' registered outside a mod's Configure - refused");
                return 0;
            }

            int flags = (sprite.PlayOnShow ? SpriteFlagPlayOnShow : 0) |
                (sprite.LoopCount >= 0 ? SpriteFlagLoopCount : 0);
            var options = new SpriteOptionsNative
            {
                Size = sizeof(SpriteOptionsNative),
                Version = SpriteOptionsVersion,
                Flags = flags,
                LoopCount = sprite.LoopCount,
                TransformKind = 0,
                TransformA = 0,
                TransformB = 0,
                Reserved = 0,
            };

            fixed (byte* modUtf8 = Utf8Z(modId))
            fixed (byte* nameUtf8 = Utf8Z(name))
            fixed (byte* sourceUtf8 = Utf8Z(source))
            {
                byte recorded = Host.DeclareSprite((nint)modUtf8, (nint)nameUtf8, (nint)sourceUtf8,
                    (nint)(&options));
                return recorded != 0 ? 1 : 0;
            }
        }
    }
}
