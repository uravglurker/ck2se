using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The scope-navigation harness: a stand-in host table plus a small fake engine, driven through the public handles.</summary>
internal static unsafe partial class ScopeSelfTest
{
    private const nint MePointer = 0x100;
    private const nint LiegePointer = 0x200;
    private const nint GrandLiegePointer = 0x300;
    private const nint TitlePointer = 0x400;
    private const nint KingdomPointer = 0x408;
    private const nint EmpirePointer = 0x410;
    private const nint NullCharacterPointer = 0x500;
    private const nint ProvincePointer = 0x580;
    private const nint EmptyProvincePointer = 0x588;
    private const nint BloodlinePointer = 0x590;
    private const nint VassalPointer = 0x600;
    private const nint VassalPointer2 = 0x608;
    private const nint ChildPointer = 0x700;
    private const nint HolderPointer = 0x900;
    private const nint OwnerPointer = 0x908;
    private const nint FromfromPointer = 0x910;
    private const nint PublicOnlyPointer = 0x780;
    private const nint NoGroupPointer = 0x781;
    private const nint NoCulturePointer = 0x788;
    private const nint NoCulturePointer2 = 0x790;
    private const nint NoDynastyPointer = 0x798;
    private const nint NoDynastyPointer2 = 0x7A0;
    private const nint DestroyedPointer = 0x7A8;
    private const nint SunniCharacterPointer = 0x7D0;

    private const nint CatholicPointer = 0xC00;
    private const nint SunniPointer = 0xC08;
    private const nint GrouplessFaithPointer = 0xC10;
    private const nint ChristianGroupPointer = 0xD00;
    private const nint MuslimGroupPointer = 0xD08;

    private const nint NorthGermanicGroupPointer = 0xE00;
    private const nint LatinGroupPointer = 0xE08;
    private const nint NorthGermanicGroupPointer2 = 0xE10;
    private const nint SameNameGroupPointer = 0x7B0;

    private const long CultureA = 0x7FF600001000;
    private const long CultureB = 0x7FF600002000;
    private const long CultureC = 0x7FF600007000;
    private const long DynastyA = 0x7FF600003000;
    private const long DynastyB = 0x7FF600004000;
    private const long NoCultureObject = 0x7FF600005000;
    private const long NoDynastyObject = 0x7FF600006000;

    private const int MeId = 11;
    private const int LiegeId = 12;
    private const int GrandLiegeId = 13;

    private static readonly List<string> Lines = new();
    private static int _failures;
    private static int _getIdCalls;

    private static unsafe string Text(nint utf8)
    {
        if (utf8 == 0)
            return string.Empty;
        byte* text = (byte*)utf8;
        int length = 0;
        while (text[length] != 0)
            ++length;
        return Encoding.UTF8.GetString(text, length);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInIsValid(nint pointer) =>
        pointer == MePointer || pointer == LiegePointer || pointer == GrandLiegePointer ||
        pointer == PublicOnlyPointer || pointer == TitlePointer || pointer == HolderPointer ||
        pointer == SameNameGroupPointer ||
        pointer == NoCulturePointer || pointer == NoCulturePointer2 ||
        pointer == NoDynastyPointer || pointer == NoDynastyPointer2
            ? (byte)1
            : (byte)0;

    private static void Check(bool condition, string what)
    {
        if (condition)
        {
            Console.WriteLine($"[scope] ok   {what}");
        }
        else
        {
            ++_failures;
            Console.WriteLine($"[scope] FAIL {what}");
        }
    }

    private static int Finish()
    {
        Console.WriteLine(_failures == 0 ? "[scope] passed" : $"[scope] {_failures} failure(s)");
        return _failures == 0 ? 0 : 1;
    }

    public static int Run() => MainRun();
}
