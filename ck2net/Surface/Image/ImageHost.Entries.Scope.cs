using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal sealed unsafe partial class ImageHost
{
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsValidScopeEntry(nint objectPointer, int kind) =>
        RefuseByte("IsValidScope", "validity is a vtable call, and an image carries data, not code");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int BaseReadEntry(nint objectPointer, int entity, int member, int witness, long* outValue)
    {
        try { return Current?.BaseRead(objectPointer, entity, member, witness, outValue) ?? -1; }
        catch (Exception error) { Current?.Write(2, "BaseRead threw: " + error.Message); return -2; }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int BaseWriteEntry(nint objectPointer, int entity, int member, int witness, long value) =>
        RefuseInt("BaseWrite", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetLearningEntry(nint character) =>
        RefuseInt("GetLearning", "the attribute total walks the trait registry and the record's modifiers");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetMartialEntry(nint character) =>
        RefuseInt("GetMartial", "the attribute total walks the trait registry and the record's modifiers");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetDiplomacyEntry(nint character) =>
        RefuseInt("GetDiplomacy", "the attribute total walks the trait registry and the record's modifiers");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetStewardshipEntry(nint character) =>
        RefuseInt("GetStewardship", "the attribute total walks the trait registry and the record's modifiers");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetIntrigueEntry(nint character) =>
        RefuseInt("GetIntrigue", "the attribute total walks the trait registry and the record's modifiers");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetTierEntry(nint character) =>
        RefuseInt("GetTier", "the top title is found through the realm's title vector");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasLawEntry(nint character, nint name) =>
        RefuseByte("HasLaw", "the law registry is engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int TraitSetEntry(nint character, int index, int* outId)
    {
        if (outId != null) *outId = -1;
        return RefuseInt("TraitSet", "the trait set is a live container");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void RemoveTraitEntry(nint character, nint name) =>
        RefuseVoid("RemoveTrait", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ReligionOfEntry(nint character, int kind, int* outId, nint* outObject, nint* outGroup)
    {
        if (outId != null) *outId = -1;
        if (outObject != null) *outObject = 0;
        if (outGroup != null) *outGroup = 0;
        return RefuseInt("ReligionOf", "the religion registry and the object's own IsValid are engine calls");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ReligionNameEntry(nint objectPointer, int kind, byte* buffer, int capacity) =>
        RefuseInt("ReligionName", "the name is an MSVC string on an engine object the image host does not walk");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ReligionNamedEntry(nint name, int kind, nint* outObject)
    {
        if (outObject != null) *outObject = 0;
        return RefuseInt("ReligionNamed", "the registry's finder is an engine hash table walk");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int CultureOfEntry(nint character, nint* outObject)
    {
        if (outObject != null) *outObject = 0;
        return RefuseInt("CultureOf", "the culture's own IsValid is a vtable call");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int CultureNameEntry(nint objectPointer, byte* buffer, int capacity) =>
        RefuseInt("CultureName", "the name is an MSVC string on an engine object the image host does not walk");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int CultureNamedEntry(nint name, nint* outObject)
    {
        if (outObject != null) *outObject = 0;
        return RefuseInt("CultureNamed", "the culture registry's finder is an engine hash table walk");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ProvinceCultureEntry(int provinceId, nint* outObject)
    {
        if (outObject != null) *outObject = 0;
        return RefuseInt("ProvinceCulture", "the province getter and the culture's own IsValid are engine calls");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ProvinceReligionEntry(int provinceId, int* outId, nint* outObject, nint* outGroup)
    {
        if (outId != null) *outId = -1;
        if (outObject != null) *outObject = 0;
        if (outGroup != null) *outGroup = 0;
        return RefuseInt("ProvinceReligion", "the province getter, the religion registry and the object's own IsValid are engine calls");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetCultureEntry(nint character, nint culture) =>
        RefuseByte("SetCulture", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetReligionEntry(nint character, nint religion) =>
        RefuseByte("SetReligion", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AbdicateEntry(nint character, byte value) =>
        RefuseByte("Abdicate", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte BanishEntry(nint character) =>
        RefuseByte("Banish", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ScopeProvinceEntry(nint character) =>
        RefuseInt("ScopeProvince", "the evaluation context is engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint ScopeFromfromTitleEntry(nint character) =>
        RefuseHandle("ScopeFromfromTitle", "the evaluation context is engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint CharacterPrimaryTitleEntry(nint character) =>
        RefuseHandle("CharacterPrimaryTitle", "the primary-title body is engine code");
}
