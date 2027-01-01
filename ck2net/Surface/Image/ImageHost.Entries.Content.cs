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
    private static byte HasModifierEntry(nint character, nint name) =>
        RefuseByte("HasModifier", "the modifier list and its registry are live engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddModifierEntry(nint character, nint name, int days, byte hidden) =>
        RefuseByte("AddModifier", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RemoveModifierEntry(nint character, nint name) =>
        RefuseByte("RemoveModifier", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RemoveModifiersEntry(nint character) =>
        RefuseByte("RemoveModifiers", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ModifierDaysLeftEntry(nint character, nint name, int* outDays)
    {
        if (outDays != null) *outDays = -2;
        return RefuseByte("ModifierDaysLeft", "the modifier list is live engine state");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ModifierReduceDaysEntry(nint character, nint name, int days,
        int* outDays) =>
        RefuseInt("ModifierReduceDays", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ModifierExtendDaysEntry(nint character, nint name, int days,
        int* outDays) =>
        RefuseInt("ModifierExtendDays", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte FlagDaysLeftEntry(nint character, nint name, int* outDays)
    {
        if (outDays != null) *outDays = -2;
        return RefuseByte("FlagDaysLeft", "the flag store is live engine state");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void SetTimedFlagEntry(nint character, nint name, int days) =>
        RefuseVoid("SetTimedFlag", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ReduceFlagDaysEntry(nint character, nint name, int days,
        int* outDays) =>
        RefuseInt("ReduceFlagDays", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ExtendFlagDaysEntry(nint character, nint name, int days,
        int* outDays) =>
        RefuseInt("ExtendFlagDays", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasArtifactEntry(nint character, nint name) =>
        RefuseByte("HasArtifact", "the artifact registry and owned list are live engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddArtifactEntry(nint character, nint name) =>
        RefuseByte("AddArtifact", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte DestroyArtifactEntry(nint character, nint name) =>
        RefuseByte("DestroyArtifact", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ArtifactSetEntry(nint character, int index, int* outId, nint outName,
        int nameCapacity, nint outActive, nint outEquipped)
    {
        if (outId != null) *outId = -1;
        if (outName != 0 && nameCapacity > 0) ((byte*)outName)[0] = 0;
        if (outActive != 0) ((byte*)outActive)[0] = 0;
        if (outEquipped != 0) ((byte*)outEquipped)[0] = 0;
        return RefuseInt("ArtifactSet", "the artifact registry and owned list are live engine state");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte InvalidateModifiersEntry(nint character) =>
        RefuseByte("InvalidateModifiers",
            "a frozen image has no recalculation to run and a write to it would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int DeclareContentEntry(nint kind, nint modId, nint name, int order,
        int hasOrder, nint fields, int fieldCount) =>
        RefuseInt("DeclareContent", "an image has no engine registry to append to");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte DeclareSpriteEntry(nint modId, nint name, nint sourceUtf8, nint options) =>
        RefuseByte("DeclareSprite", "a frozen image has no sprite-type registry to declare into");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasSpriteEntry(nint name) =>
        RefuseByte("HasSprite", "the sprite-type registry is live plugin state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadSpriteOptionsEntry(nint nameUtf8, int* outPlayOnShow,
        int* outLoopCount)
    {
        RefuseByte("ReadSpriteOptions",
            "a frozen image has no live sprite-type registry to read a previous definition from");
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterDefinedTextEntry(nint kind, nint modId, nint name, nint entries,
        int entryCount, nint fallbackKey, byte random) =>
        RefuseByte("RegisterDefinedText",
            "a defined_text provider is appended to the engine's live localisation vector, which a frozen image does not own");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterDefinedTextV2Entry(nint kind, nint modId, nint name, nint entries,
        int entryCount, nint fallbackText, nint fallbackBody, nint fallbackState, byte random) =>
        RefuseByte("RegisterDefinedTextV2",
            "a defined_text provider is appended to the engine's live localisation vector, which a frozen image does not own");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadContentFieldsEntry(nint kindUtf8, nint nameUtf8, nint outBuffer,
        int outCapacity, int* outWrittenBytes)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        RefuseByte("ReadContentFields",
            "a frozen image has no live engine registry to read an existing definition from");
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadContentEntry(nint kindUtf8, nint outBuffer, int outCapacity,
        int* outWrittenBytes)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        RefuseInt("ReadContent",
            "a frozen image has no plugin registration ledger or live game thread");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ContentLookupEntry(nint kindUtf8, nint nameUtf8, int* outId)
    {
        if (outId != null) *outId = -1;
        RefuseByte("ContentLookup",
            "a frozen image has no plugin content ledger or content window");
        return 2;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadGameRulesEntry(nint nameUtf8, nint outBuffer, int outCapacity,
        int* outWrittenBytes)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        RefuseInt("ReadGameRules",
            "a frozen image has no live game-rule selection state or game thread");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadDlcEntry(nint nameUtf8, nint outBuffer, int outCapacity,
        int* outWrittenBytes)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        RefuseInt("ReadDlc", "a frozen image has no engine DLC registry or game thread");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ConsoleCommandEntry(nint commandUtf8, nint outputUtf8, int outputCapacity,
        int* outOutputBytes)
    {
        if (outOutputBytes != null) *outOutputBytes = 0;
        RefuseInt("ConsoleCommand", "a frozen image has no live game thread or console window");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte MinorTitleRouteEntry(int operation, int characterId, nint titleUtf8,
        int grant, nint outBuffer, int outCapacity, int* outWrittenBytes, int* outOrdinal,
        int* outHeld)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        if (outOrdinal != null) *outOrdinal = 0;
        if (outHeld != null) *outHeld = 0;
        RefuseInt("MinorTitleRoute",
            "a frozen image has no live game thread, title database or character records");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadCharacterOpinionEntry(int characterId, int otherId, nint outBuffer,
        int outCapacity, int* outWrittenBytes)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        RefuseInt("ReadCharacterOpinion",
            "a frozen image has no live game thread or opinion rows");
        return 5;
    }
}
