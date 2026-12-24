using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal static unsafe partial class ScopeSelfTest
{
    private const nint EventCharacterPointer = 0x1100;
    private const nint EventTitlePointer = 0x1200;
    private const nint EventProvinceId = 7;
    private static int _eventTargetResolves;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint StandInResolveEventTarget(nint character, nint name, nint kindPointer)
    {
        _ = character;
        ++_eventTargetResolves;
        *(int*)kindPointer = (int)ScopeKind.None;
        if (KeyEquals(name, "target_character"))
        {
            *(int*)kindPointer = (int)ScopeKind.Character;
            return EventCharacterPointer;
        }
        if (KeyEquals(name, "target_title"))
        {
            *(int*)kindPointer = (int)ScopeKind.Title;
            return EventTitlePointer;
        }
        if (KeyEquals(name, "target_province"))
        {
            *(int*)kindPointer = (int)ScopeKind.Province;
            return EventProvinceId;
        }
        if (KeyEquals(name, "target_object"))
        {
            *(int*)kindPointer = (int)ScopeKind.Object;
            return 0;
        }
        return 0;
    }

    private static void RunEventTargetCases(Character me)
    {
        EventTarget characterTarget = EventTarget.Declare("target_character");
        EventTarget titleTarget = EventTarget.Declare("target_title");
        EventTarget provinceTarget = EventTarget.Declare("target_province");
        EventTarget objectTarget = EventTarget.Declare("target_object");
        EventTarget neverTarget = EventTarget.Declare("target_never");

        int before = Lines.Count;

        Character character = me.Target<Character>(characterTarget);
        Check(character.Pointer == (IntPtr)EventCharacterPointer,
            "Target<Character> answers the character an event target holds");
        Check(me.Target<Title>(characterTarget).Pointer == IntPtr.Zero,
            "a character target asked for as a Title is the empty handle");
        Title title = me.Target<Title>(titleTarget);
        Check(title.Pointer == (IntPtr)EventTitlePointer,
            "Target<Title> answers the title an event target holds");
        Province province = me.Target<Province>(provinceTarget);
        Check(province.Id == (int)EventProvinceId && province.Pointer == (IntPtr)EventProvinceId,
            "Target<Province> answers the province id an event target holds");
        Check(me.Target<Character>(provinceTarget).Pointer == IntPtr.Zero,
            "a province target asked for as a Character is the empty handle");
        Check(Lines.Count == before, "a kind mismatch writes no line");

        Scope erasedCharacter = me.Target(characterTarget);
        Check(erasedCharacter.Kind == ScopeKind.Character &&
              erasedCharacter.Pointer == (IntPtr)EventCharacterPointer,
            "the erased read answers the same character with its kind");
        Scope erasedTitle = me.Target(titleTarget);
        Check(erasedTitle.Kind == ScopeKind.Title &&
              erasedTitle.Pointer == (IntPtr)EventTitlePointer,
            "the erased read answers the same title with its kind");
        Scope erasedProvince = me.Target(provinceTarget);
        Check(erasedProvince.Kind == ScopeKind.Province &&
              erasedProvince.Pointer == (IntPtr)EventProvinceId,
            "the erased read answers the same province with its kind");
        Scope erasedNever = me.Target(neverTarget);
        Check(erasedNever.Kind == ScopeKind.None && !erasedNever.IsValid,
            "an unset name erases to the default scope");

        Scope erasedObject = me.Target(objectTarget);
        Check(erasedObject.Kind == ScopeKind.Object && !erasedObject.IsValid,
            "kind 5 is named and has no handle: the erased read reports it invalid");
        Check(me.Target<Character>(objectTarget).Pointer == IntPtr.Zero,
            "and the generic read answers the empty handle for it");
        Check(Lines.Count == before, "an unwrapped kind writes no line either");

        int resolves = _eventTargetResolves;
        _ = me.Target<Character>(characterTarget);
        Check(_eventTargetResolves == resolves + 1, "the generic read resolves once per fetch");
        resolves = _eventTargetResolves;
        _ = me.Target(characterTarget);
        Check(_eventTargetResolves == resolves + 1, "the erased read resolves once per fetch");

        // Both forms are handles and a compare: the read itself allocates nothing.
        for (int index = 0; index < 16; ++index)
            _ = me.Target(provinceTarget);
        _ = GC.GetAllocatedBytesForCurrentThread();
        long beforeBytes = GC.GetAllocatedBytesForCurrentThread();
        for (int index = 0; index < 1000; ++index)
        {
            Character each = me.Target<Character>(characterTarget);
            Scope erased = me.Target(provinceTarget);
            if (each.Pointer == IntPtr.Zero || erased.Kind != ScopeKind.Province)
                Check(false, "a read in the allocation loop answered wrong");
        }
        long afterBytes = GC.GetAllocatedBytesForCurrentThread();
        Check(afterBytes == beforeBytes,
            $"Target<Character> and Target allocate nothing per call ({afterBytes - beforeBytes} bytes in 2000)");
    }
}
