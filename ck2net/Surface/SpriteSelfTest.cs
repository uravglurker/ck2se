using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The sprite surface: the two overloads, the builder defaults and options block, the
/// sprite-name and source-path rules, the LoopCount rule and the HasSprite answer.</summary>
internal static unsafe class SpriteSelfTest
{
    private static int _failures;

    private static bool _accept = true;
    private static int _declareCalls;
    private static string _declaredMod = "";
    private static string _declaredName = "";
    private static string _declaredSource = "";
    private static Ck2NetRuntime.SpriteOptionsNative _declaredOptions;
    private static readonly HashSet<string> Pending = new(StringComparer.Ordinal);
    private static readonly List<string> LogLines = new();
    private static int _readCalls;
    private static string _readName = "";
    private static byte _readStatus = 1;
    private static int _readPlayOnShow = 1;
    private static int _readLoopCount = -1;

    internal static int Run()
    {
        Ck2NetRuntime.Table previous = default;
        bool hadPrevious = false;
        try
        {
            previous = Ck2NetRuntime.Host;
            hadPrevious = true;
        }
        catch (InvalidOperationException)
        {
        }

        try
        {
            var table = new Ck2NetRuntime.Table
            {
                Version = Ck2NetRuntime.Version,
                Log = (delegate* unmanaged[Cdecl]<int, byte*, int, void>)&StandInLog,
                DeclareSprite =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, byte>)&StandInDeclareSprite,
                HasSprite = (delegate* unmanaged[Cdecl]<nint, byte>)&StandInHasSprite,
                ReadSpriteOptions =
                    (delegate* unmanaged[Cdecl]<nint, int*, int*, byte>)&StandInReadSpriteOptions,
            };
            Ck2NetRuntime.FillUnsetTableWords(ref table);
            Check(Ck2NetRuntime.AllWordsFilled(table), "every word of the bound stand-in table is non-null");
            int bound = Ck2NetRuntime.Rebind((nint)(&table));
            Check(bound == Ck2NetRuntime.BindOk, $"the stand-in table binds (result {bound})");
            if (bound == Ck2NetRuntime.BindOk)
                RunChecks();
        }
        finally
        {
            if (hadPrevious)
            {
                Ck2NetRuntime.Table restored = previous;
                Ck2NetRuntime.Rebind((nint)(&restored));
            }
        }

        Console.WriteLine(_failures == 0
            ? "sprite self-test: ok"
            : "sprite self-test: " + _failures + " failure(s)");
        return _failures == 0 ? 0 : 1;
    }

    private static void RunChecks()
    {
        Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
        Check(table.DeclareSprite != null && table.HasSprite != null,
            "the bound table carries both sprite ABI words");
        Check(Ck2NetRuntime.SpriteNameProblem("GFX_evt_Test") == null &&
              Ck2NetRuntime.SpriteNameProblem("evt_plain") == null,
            "the sprite-name rule accepts mixed case and GFX_-style names");
        Check(Ck2NetRuntime.SpriteNameProblem("") != null &&
              Ck2NetRuntime.SpriteNameProblem("bad name") != null &&
              Ck2NetRuntime.SpriteNameProblem("a/b") != null &&
              Ck2NetRuntime.SpriteNameProblem("a\\b") != null &&
              Ck2NetRuntime.SpriteNameProblem(new string('a', 512)) != null &&
              Ck2NetRuntime.SpriteNameProblem(new string('a', 511)) == null,
            "the sprite-name rule refuses empty, space, separators and 512 bytes and accepts 511");

        Ck2NetRuntime.BeginMod("spritemod");
        try
        {
            ICk2Net net = Ck2NetRuntime.Registry;

            // Overload 1: sugar for an empty builder.
            _accept = true;
            _declareCalls = 0;
            Pending.Clear();
            _declaredOptions = default;
            string returned = net.Sprite("GFX_evt_Test", "gfx/event/test.png");
            Check(returned == "GFX_evt_Test", "the string overload answers the name");
            Check(_declareCalls == 1 && _declaredMod == "spritemod" &&
                  _declaredName == "GFX_evt_Test" && _declaredSource == "gfx/event/test.png",
                "the string overload calls DeclareSprite with the mod, name and source");
            Check(_declaredOptions.Size == 32 && _declaredOptions.Version == 1 &&
                  (_declaredOptions.Flags & 1) == 1 && (_declaredOptions.Flags & 2) == 0 &&
                  _declaredOptions.LoopCount == -1 && _declaredOptions.TransformKind == 0 &&
                  _declaredOptions.TransformA == 0 && _declaredOptions.TransformB == 0 &&
                  _declaredOptions.Reserved == 0,
                "builder defaults hand PlayOnShow true and LoopCount -1 with transformKind 0");
            Check(HasSprite("GFX_evt_Test") == 1, "HasSprite answers 1 for a pending declaration");
            Check(HasSprite("GFX_absent") == 0, "HasSprite answers 0 for an absent name");

            // Overload 2: builder with options.
            _declareCalls = 0;
            Sprite? seen = null;
            string returned2 = net.Sprite("evt_lower_ok", "gfx/event/anim.gif", s =>
            {
                seen = s;
                s.PlayOnShow = false;
                s.LoopCount = 2;
            });
            Check(returned2 == "evt_lower_ok" && seen != null,
                "the body overload answers the name and runs the builder");
            Check(seen != null && seen.Name == "evt_lower_ok" && seen.Source == "gfx/event/anim.gif" &&
                  !seen.PlayOnShow && seen.LoopCount == 2,
                "the builder exposes Name, Source, PlayOnShow and LoopCount");
            Check(_declareCalls == 1 && (_declaredOptions.Flags & 1) == 0 &&
                  (_declaredOptions.Flags & 2) == 2 && _declaredOptions.LoopCount == 2,
                "PlayOnShow false and LoopCount 2 map onto the options flags and word");

            // Prefill from the previous definition (ABI ReadSpriteOptions) runs before the body.
            _declareCalls = 0;
            _readCalls = 0;
            _readStatus = 0;
            _readName = "evt_prefill";
            _readPlayOnShow = 0;
            _readLoopCount = 2;
            Sprite? prefilled = null;
            net.Sprite("evt_prefill", "gfx/event/anim.gif", s =>
            {
                prefilled = s;
            });
            Check(_readCalls == 1 && prefilled != null && !prefilled.PlayOnShow &&
                  prefilled.LoopCount == 2,
                "the builder starts with the previous definition's PlayOnShow and LoopCount");
            Check((_declaredOptions.Flags & 1) == 0 && (_declaredOptions.Flags & 2) == 2 &&
                  _declaredOptions.LoopCount == 2,
                "unset options keep the prefilled values into DeclareSprite");
            _declareCalls = 0;
            net.Sprite("evt_prefill", "gfx/event/anim.gif", s => { s.PlayOnShow = true; });
            Check((_declaredOptions.Flags & 1) == 1 && (_declaredOptions.Flags & 2) == 2 &&
                  _declaredOptions.LoopCount == 2,
                "a prefill is a starting state the body can change while untouched options stay");
            _readStatus = 1;
            _readName = "";
            _declareCalls = 0;
            Sprite? fresh = null;
            net.Sprite("evt_no_previous", "gfx/event/anim.gif", s => { fresh = s; });
            Check(fresh != null && fresh.PlayOnShow && fresh.LoopCount == -1 &&
                  (_declaredOptions.Flags & 3) == 1 && _declaredOptions.LoopCount == -1,
                "no previous definition keeps the builder defaults");

            // Refusals: each throws before any native call and queues nothing.
            int before = _declareCalls;
            string[] badNames = { "", "bad name", "a/b", "a\\b", new string('a', 512), "evt\u00e9" };
            foreach (string bad in badNames)
            {
                Check(Throws(() => net.Sprite(bad, "gfx/a.png")), $"bad sprite name '{bad}' throws");
            }
            string[] badSources =
            {
                "", "C:/x.png", "c:\\x.png", "/x.png", "\\x.png", "a/../b.png", "a\\..\\b.png",
                "a\nb.png", new string('a', 513),
            };
            foreach (string bad in badSources)
            {
                Check(Throws(() => net.Sprite("GFX_bad_source", bad)),
                    $"bad sprite source '{bad.Replace("\n", "\\n")}' throws");
            }
            Check(Throws(() => net.Sprite("GFX_bad_loop", "gfx/a.png", s => s.LoopCount = -2)),
                "LoopCount below -1 throws");
            Check(Throws(() => net.Sprite("GFX_null_body", "gfx/a.png", null!)),
                "a null body throws ArgumentNullException");
            Check(Throws(() => net.Sprite(null!, "gfx/a.png")), "a null name throws ArgumentNullException");
            Check(Throws(() => net.Sprite("GFX_null_source", null!)),
                "a null source throws ArgumentNullException");
            Check(_declareCalls == before, "a refused declaration makes no native call");

            // A refused native declaration is not pending and HasSprite stays 0.
            _accept = false;
            string refused = net.Sprite("GFX_refused_native", "gfx/a.png");
            Check(refused == "GFX_refused_native" && _declareCalls == before + 1,
                "a host refusal still returns the name after the native call");
            Check(HasSprite("GFX_refused_native") == 0,
                "HasSprite answers 0 after a refused declaration");
            _accept = true;

            // The source length rule counts Unicode scalar values like the native CodePointCount.
            int astralBefore = _declareCalls;
            var astralBuilder = new StringBuilder();
            for (int index = 0; index < 512; ++index)
                astralBuilder.Append("\U0001F600");
            string astral512 = astralBuilder.ToString();
            Check(net.Sprite("GFX_astral_source", astral512) == "GFX_astral_source" &&
                  _declareCalls == astralBefore + 1,
                "a 512-scalar source with supplementary-plane characters is accepted");
            string astral513 = astral512 + "\U0001F600";
            Check(Throws(() => net.Sprite("GFX_bad_source", astral513)) &&
                  _declareCalls == astralBefore + 1,
                "a 513-scalar source with supplementary-plane characters throws before any native call");
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }

        // Outside Configure: refused with one line, no native call.
        _declareCalls = 0;
        LogLines.Clear();
        string outside = Ck2NetRuntime.Registry.Sprite("GFX_outside", "gfx/a.png");
        Check(outside == "GFX_outside" && _declareCalls == 0,
            "a sprite declared outside Configure makes no native call");
        Check(LogLines.Count == 1 && LogLines[0].Contains("outside a mod's Configure"),
            "the outside-Configure refusal is one line naming Configure");
    }

    private static byte HasSprite(string name)
    {
        Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
        fixed (byte* utf8 = Encoding.UTF8.GetBytes(name + "\0"))
            return table.HasSprite((nint)utf8);
    }

    private static bool Throws(Action action)
    {
        try
        {
            action();
            return false;
        }
        catch (ArgumentException)
        {
            return true;
        }
    }

    private static void Check(bool ok, string what)
    {
        Console.WriteLine("  " + (ok ? "ok   " : "FAIL ") + " " + what);
        if (!ok)
            _failures++;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInDeclareSprite(nint modId, nint name, nint sourceUtf8, nint options)
    {
        _declareCalls++;
        _declaredMod = Marshal.PtrToStringUTF8(modId) ?? "";
        _declaredName = Marshal.PtrToStringUTF8(name) ?? "";
        _declaredSource = Marshal.PtrToStringUTF8(sourceUtf8) ?? "";
        if (_accept && options != 0)
            _declaredOptions = *(Ck2NetRuntime.SpriteOptionsNative*)options;
        if (!_accept)
            return 0;
        Pending.Add(_declaredName);
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasSprite(nint name)
    {
        string text = Marshal.PtrToStringUTF8(name) ?? "";
        return Pending.Contains(text) ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInReadSpriteOptions(nint nameUtf8, int* outPlayOnShow,
        int* outLoopCount)
    {
        _readCalls++;
        string text = Marshal.PtrToStringUTF8(nameUtf8) ?? "";
        if (_readStatus != 0 || text != _readName)
            return 1;
        if (outPlayOnShow != null)
            *outPlayOnShow = _readPlayOnShow;
        if (outLoopCount != null)
            *outLoopCount = _readLoopCount;
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInLog(int level, byte* text, int length)
    {
        LogLines.Add(text != null && length > 0 ? Encoding.UTF8.GetString(text, length) : "");
    }
}
