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
    private static byte RegisterTriggerEntry(nint name, int kind, nint body, nint state)
    {
        Current?.Refuse("RegisterTrigger", "a registration needs the parser the engine runs bodies from");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterEffectEntry(nint name, int kind, nint body, nint state)
    {
        Current?.Refuse("RegisterEffect", "a registration needs the parser the engine runs bodies from");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterTriggerOverrideEntry(nint name, int wrap, nint body, nint state)
    {
        Current?.Refuse("RegisterTriggerOverride", "an override patches a live clause class; a frozen image owns none");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterEffectOverrideEntry(nint name, int wrap, nint body, nint state)
    {
        Current?.Refuse("RegisterEffectOverride", "an override patches a live clause class; a frozen image owns none");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterScoreValueEntry(nint name, int mode, nint body, nint state) =>
        RefuseByte("RegisterScoreValue", "a score-value registration writes an engine modifier object's vptr; a frozen image owns none");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasScoreValueEntry(nint name) =>
        RefuseByte("HasScoreValue", "the score-value name map is live engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterModifierProviderEntry(nint id, nint body, nint state) =>
        RefuseByte("RegisterModifierProvider", "a provider body is a managed callback the character recalculation calls; a frozen image runs none");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte CallOriginalTriggerEntry() => 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void CallOriginalEffectEntry()
    {
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetIdEntry(nint character)
    {
        try { return Current?.Id(character) ?? 0; }
        catch (Exception error) { Current?.Write(2, "GetId threw: " + error.Message); return 0; }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsValidEntry(nint character) =>
        RefuseByte("IsValid", "the engine's validity call is a method, not a field read");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetAgeEntry(nint character)
    {
        try { return Current?.Age(character) ?? 0; }
        catch (Exception error) { Current?.Write(2, "GetAge threw: " + error.Message); return 0; }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetPietyEntry(nint character)
    {
        try { return Current?.Piety(character) ?? 0; }
        catch (Exception error) { Current?.Write(2, "GetPiety threw: " + error.Message); return 0; }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static long GetWealthEntry(nint character)
    {
        try { return Current?.Wealth(character) ?? 0; }
        catch (Exception error) { Current?.Write(2, "GetWealth threw: " + error.Message); return 0; }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetPrestigeEntry(nint character)
    {
        try { return Current?.Prestige(character) ?? 0; }
        catch (Exception error) { Current?.Write(2, "GetPrestige threw: " + error.Message); return 0; }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsLandedEntry(nint character) =>
        RefuseByte("IsLanded", "the land test calls the engine's primary-title function");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte InCommandEntry(nint character) =>
        RefuseByte("InCommand", "the command test calls the engine");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasTraitEntry(nint character, nint name) =>
        RefuseByte("HasTrait", "the trait set is a live container");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int TraitNamedEntry(nint name, int* outId, nint* outObject)
    {
        if (outId != null) *outId = -1;
        if (outObject != null) *outObject = 0;
        Current?.Refuse("TraitNamed", "the trait registry is not in an image");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasTraitIdEntry(nint character, int id) =>
        RefuseByte("HasTraitId", "the trait set is a live container");

    // -1 is the entry's own "no ordinal" answer, so a refusal cannot read as a real one.
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ReligionIdEntry(nint objectPointer)
    {
        Current?.Refuse("ReligionId", "the religion registry is not in an image");
        return -1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int WorldSourceCountEntry(int source, nint caller)
    {
        Current?.Refuse("WorldSourceCount", "the world id set is a live container");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int WorldSourceStepEntry(int source, int index, int* outId)
    {
        if (outId != null) *outId = -1;
        Current?.Refuse("WorldSourceStep", "the world id set is a live container");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int CharacterByIdEntry(int id, nint* outCharacter)
    {
        if (outCharacter != null) *outCharacter = 0;
        Current?.Refuse("CharacterById", "the character registry is a live container");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasFlagEntry(nint character, nint name) =>
        RefuseByte("HasFlag", "the flag store is a live container");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasGlobalFlagEntry(nint name) =>
        RefuseByte("HasGlobalFlag", "the world flag store is a live container");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void SetGlobalFlagEntry(nint name) =>
        RefuseVoid("SetGlobalFlag", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void ClearGlobalFlagEntry(nint name) =>
        RefuseVoid("ClearGlobalFlag", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasVariableEntry(nint character, nint name) =>
        RefuseByte("HasVariable", "the variable store is a live container");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetVariableEntry(nint character, nint name) =>
        RefuseInt("GetVariable", "the variable store is a live container");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void AddVariableEntry(nint character, nint name, int value) =>
        RefuseVoid("AddVariable", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void SetVariableEntry(nint character, nint name, int value) =>
        RefuseVoid("SetVariable", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void AddTraitEntry(nint character, nint name) =>
        RefuseVoid("AddTrait", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void SetFlagEntry(nint character, nint name) =>
        RefuseVoid("SetFlag", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void SetWealthEntry(nint character, double value) =>
        RefuseVoid("SetWealth", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int OpinionOfEntry(nint character, nint other)
    {
        Current?.Refuse("OpinionOf", "the opinion table is engine state");
        return int.MinValue;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RandomEntry(nint character, int min, int max) =>
        RefuseInt("Random", "the engine's random stream is not in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte CheckEntry(nint character, nint text) =>
        RefuseByte("Check", "the script parser and the trigger compiler are not in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void DoEntry(nint character, nint text) =>
        RefuseVoid("Do", "the script parser and the effect compiler are not in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint RootEntry(nint character) => RefuseHandle("Root", "the evaluation context is engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint FromEntry(nint character) => RefuseHandle("From", "the evaluation context is engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint PrevEntry(nint character) => RefuseHandle("Prev", "the evaluation context is engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void LogEntry(int level, byte* utf8, int length)
    {
        Current?.Write(level, Text(utf8, length));
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterDecisionEntry(nint name, nint potentialBody, nint potentialState,
        nint allowBody, nint allowState, nint effectBody, nint effectState) =>
        RefuseByte("RegisterDecision", "a decision needs the engine's clause factory");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterDecisionScopedEntry(nint name, nint potentialBody,
        nint potentialState, nint allowBody, nint allowState, nint effectBody, nint effectState,
        nint spec) =>
        RefuseByte("RegisterDecisionScoped",
            "a targeted decision needs the engine's clause factory and the live manager's section list");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddActionEventEntry(nint actionName, nint eventName) =>
        RefuseByte("AddActionEvent",
            "appending to an on_action's list writes the live manager's vector; the image is evidence, not a target");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterEventEntry(nint name, nint titleKey, nint descKey,
        nint triggerBody, nint triggerState, int hideWindow, nint options, int optionCount) =>
        RefuseByte("RegisterEvent", "an event needs the engine's clause factory");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RegisterEventNamespaceEntry(nint name) =>
        RefuseInt("RegisterEventNamespace", "a namespace range needs the live engine's namespace counter");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterEventAtEntry(nint name, nint namespaceName, int ordinal,
        nint titleKey, nint descKey, nint triggerBody, nint triggerState, int hideWindow,
        nint options, int optionCount) =>
        RefuseByte("RegisterEventAt", "an event needs the engine's clause factory");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetEffectTooltipEntry(nint name, int optionIndex, int shape, nint textKey) =>
        RefuseByte("SetEffectTooltip", "a tooltip wrapper is an engine class the image cannot build");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetDecisionConditionTooltipEntry(nint name, nint textKey) =>
        RefuseByte("SetDecisionConditionTooltip", "a tooltip wrapper is an engine class the image cannot build");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetEffectStatementsEntry(nint name, int optionIndex, nint statements,
        int count) =>
        RefuseByte("SetEffectStatements", "an effect statement tree is an engine clause and tooltip wrapper classes the image cannot build");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte TitleHasBuildingEntry(nint title, nint name) =>
        RefuseByte("TitleHasBuilding", "the building vector is live container state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte MarriedEntry(nint character) =>
        RefuseByte("Married", "the spouse pair is live character state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SameSexEntry(nint character, nint other) =>
        RefuseByte("SameSex", "the sex bit is live character state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte OppositeSexEntry(nint character, nint other) =>
        RefuseByte("OppositeSex", "the sex bit is live character state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AiEntry(nint character) =>
        RefuseByte("Ai", "the record's player flag is live character state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetEventTimeEntry(nint name, int timeKind, int timeDays) =>
        RefuseByte("SetEventTime", "the MTTH fields are written on a live event object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetEventTriggeredOnlyEntry(nint name, int triggeredOnly) =>
        RefuseByte("SetEventTriggeredOnly", "the triggered-only bit is written on a live event object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetEventTimeModifiersEntry(nint name, nint specs, int count) =>
        RefuseByte("SetEventTimeModifiers", "the MTTH entries are built on a live event object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetDecisionExtraEntry(nint name, int slotKind, float factor, nint body,
        nint state, nint specs, int count) =>
        RefuseByte("SetDecisionExtra", "the decision blocks are built on a live decision object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetEventOptionScoreEntry(nint name, int optionIndex, float factor, nint body,
        nint state, nint specs, int count) =>
        RefuseByte("SetEventOptionScore", "the option ai_chance block is built on a live event object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterActionEntry(nint name, nint body, nint state) =>
        RefuseByte("RegisterAction", "an on_action listener needs the live engine's action table");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetDecisionIconEntry(nint name, nint icon) =>
        RefuseByte("SetDecisionIcon", "the icon is written on a live decision object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetDecisionFieldsEntry(nint name, nint filter, nint aiTargetFilter,
        nint buttonName) =>
        RefuseByte("SetDecisionFields", "the decision fields are written on a live decision object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetDecisionHighPriorityEntry(nint name, int highPriority) =>
        RefuseByte("SetDecisionHighPriority", "is_high_prio is written on a live decision object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddOpinionEntry(nint character, nint other, nint modifier, int value,
                                        int years, int months) =>
        RefuseByte("AddOpinion", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void AddFriendEntry(nint character, nint other) =>
        RefuseVoid("AddFriend", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void AddRivalEntry(nint character, nint other) =>
        RefuseVoid("AddRival", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void AddLoverEntry(nint character, nint other) =>
        RefuseVoid("AddLover", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasHeresiesEntry(nint character) =>
        RefuseByte("HasHeresies", "the religion registry is live process state, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasDlcEntry(nint character, nint name) =>
        RefuseByte("HasDlc", "the DLC list is launcher state the image does not carry");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasGameRuleEntry(nint character, nint rule, nint option) =>
        RefuseByte("HasGameRule", "the selected game-rule option is session state, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsFriendEntry(nint character, nint other) =>
        RefuseByte("IsFriend", "the pair's relation rows are live manager state, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsRivalEntry(nint character, nint other) =>
        RefuseByte("IsRival", "the pair's relation rows are live manager state, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsSiblingEntry(nint character, nint other) =>
        RefuseByte("IsSibling", "the parent links are live character objects, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsLiegeOrAboveEntry(nint character, nint other) =>
        RefuseByte("IsLiegeOrAbove", "the liege chain is walked through live character objects");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsAtLocationEntry(nint character, int province) =>
        RefuseByte("IsAtLocation", "the location province lives behind the world's province table");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsAliveEntry(nint character) =>
        RefuseByte("IsAlive", "the death bit and the campaign clock are live process state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsPowerfulVassalEntry(nint character) =>
        RefuseByte("IsPowerfulVassal", "the comparison walks the liege's realm and its strength");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int LocationProvinceEntry(nint character) =>
        RefuseInt("LocationProvince", "the location province lives behind the world's province table");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsLoverEntry(nint character, nint other) =>
        RefuseByte("IsLover", "the lover set is live manager state, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsFemaleEntry(nint character) =>
        RefuseByte("IsFemale", "the character object is live process state, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsPatricianEntry(nint character) =>
        RefuseByte("IsPatrician", "the family-palace title is reached through the live realm objects");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsHereticEntry(nint character) =>
        RefuseByte("IsHeretic", "the religion registry is live process state, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsCloseRelativeEntry(nint character, nint other) =>
        RefuseByte("IsCloseRelative", "the relation walk is live character state, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte IsMotherOfEntry(nint character, nint other) =>
        RefuseByte("IsMotherOf", "the parent links are live character objects, not a field in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void AddBetrothalEntry(nint character, nint other) =>
        RefuseVoid("AddBetrothal", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void RevealPlotEntry(nint character, nint discoverer) =>
        RefuseVoid("RevealPlot", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetEventVisualsEntry(nint name, nint picture, nint border) =>
        RefuseByte("SetEventVisuals", "the picture list and the border are written on a live event object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetEventKindEntry(nint name, int kind) =>
        RefuseByte("SetEventKind", "the kind is written on a live event object");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetEventImmediateEntry(nint name, nint body, nint state) =>
        RefuseByte("SetEventImmediate", "attaching an immediate builds a container the image does not own");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterBuildingEntry(nint kind, nint modId, nint name, int order,
                                              int hasOrder, nint fields, int fieldCount,
                                              nint potentialBody, nint potentialState,
                                              nint triggerBody, nint triggerState) =>
        RefuseByte("RegisterBuilding",
            "a building registration inserts into the live registry and attaches two clauses; an image owns neither");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterMinorTitleEntry(nint kind, nint modId, nint name, int order,
                                                int hasOrder, nint fields, int fieldCount,
                                                nint holdBody, nint holdState, nint grantBody,
                                                nint grantState, nint gainBody, nint gainState,
                                                nint loseBody, nint loseState) =>
        RefuseByte("RegisterMinorTitle",
            "a minor-title registration inserts into the title database and attaches four clauses; an image owns neither");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RegisterJobTitleEntry(nint kind, nint modId, nint name, int order,
                                              int hasOrder, nint fields, int fieldCount,
                                              nint allowBody, nint allowState, nint dismissBody,
                                              nint dismissState, nint gainBody, nint gainState,
                                              nint loseBody, nint loseState, nint retireBody,
                                              nint retireState, nint deathBody, nint deathState) =>
        RefuseByte("RegisterJobTitle",
            "a job-title registration inserts into the title database and attaches six clauses; an image owns neither");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetDefinitionClauseEntry(nint kind, nint modId, nint name, nint field,
                                                 int mode, nint body, nint state) =>
        RefuseByte("SetDefinitionClause",
            "installing a clause writes a live definition object; an image owns none");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetLawClauseEntry(nint modId, nint name, int slot, float factor, nint body,
                                          nint state, nint specs, int count, int yesThreshold,
                                          int showMaybe) =>
        RefuseByte("SetLawClause",
            "installing a law clause or weighted block writes a live definition object; an image owns none");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetSuccessionVotingBlockEntry(nint modId, nint name, int slot, int factor,
                                                      int hasMaxAmount, int maxAmount, nint body,
                                                      nint state, nint specs, int count) =>
        RefuseByte("SetSuccessionVotingBlock",
            "installing a succession voting weighted block writes a live definition object; an image owns none");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetSuccessionVotingStancesEntry(nint modId, nint name, nint stances,
                                                        int count) =>
        RefuseByte("SetSuccessionVotingStances",
            "installing succession voting stances allocates and frees live definition objects; an image owns none");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetContentWeightedBlockEntry(nint kind, nint modId, nint name, nint field,
                                                     int factor, nint body, nint state, nint specs,
                                                     int count) =>
        RefuseByte("SetContentWeightedBlock",
            "installing a weighted block writes a live definition object; an image owns none");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetContentWeightedBlockFloatEntry(nint kind, nint modId, nint name,
                                                          nint field, float factor, nint body,
                                                          nint state, nint specs, int count) =>
        RefuseByte("SetContentWeightedBlockFloat",
            "installing a weighted block writes a live definition object; an image owns none");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasMinorTitleEntry(nint character, nint name) =>
        RefuseByte("HasMinorTitle", "the title database's name hash is built at load, and the record's byte array is live state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasJobTitleEntry(nint character, nint name) =>
        RefuseByte("HasJobTitle", "the job-title hash and the held object's vtable call are live engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte HasPlotEntry(nint character, nint name) =>
        RefuseByte("HasPlot", "the plot manager's map is live engine state");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int NumOfCountTitlesEntry(nint character) =>
        RefuseInt("NumOfCountTitles", "the realm title vector is live state reached through the record's realm wrapper");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte PrisonerEntry(nint character)
    {
        try { return (byte)(Current?.Prisoner(character) ?? 0); }
        catch (Exception error) { Current?.Write(2, "Prisoner threw: " + error.Message); return 0; }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddFertilityEntry(nint character, int milli) =>
        RefuseByte("AddFertility", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddMilitaryTechPointsEntry(nint character, int milli) =>
        RefuseByte("AddMilitaryTechPoints", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddEconomyTechPointsEntry(nint character, int milli) =>
        RefuseByte("AddEconomyTechPoints", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddCultureTechPointsEntry(nint character, int milli) =>
        RefuseByte("AddCultureTechPoints", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte DeathEntry(nint character, nint reason, nint killer) =>
        RefuseByte("Death", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte GiveNicknameEntry(nint character, nint name) =>
        RefuseByte("GiveNickname", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddProvinceModifierEntry(int provinceId, nint name, int days) =>
        RefuseByte("AddProvinceModifier", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RemoveProvinceModifierEntry(int provinceId, nint name) =>
        RefuseByte("RemoveProvinceModifier", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint CreateCharacterEntry(nint character, Ck2NetRuntime.CreateCharacterSpecNative* spec) =>
        RefuseHandle("CreateCharacter", "the creator allocates and registers a world character, and a frozen image carries no allocator");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte TitleAddBuildingEntry(nint title, nint name) =>
        RefuseByte("TitleAddBuilding", "the settlement write touches the holding's building vector, and a frozen image carries no writer");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte TitleRemoveBuildingEntry(nint title, nint name) =>
        RefuseByte("TitleRemoveBuilding", "the settlement write touches the holding's building vector, and a frozen image carries no writer");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte CharacterImprisonEntry(nint character) =>
        RefuseByte("CharacterImprison", "the prison action moves a character between courts, and a frozen image carries no world");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ScaledWealthEntry(nint character, int thousandths) =>
        RefuseByte("ScaledWealth", "the treasury write runs the engine's income mutation, and a frozen image carries no economy");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ScaledWealthIsEntry(nint character, int thousandths) =>
        RefuseByte("ScaledWealthIs", "the trigger reads the live yearly income and the validity bit, and a frozen image carries no economy");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte AddModifierInheritEntry(nint character, nint name, int days, byte hidden, byte inherit) =>
        RefuseByte("AddModifierInherit", "the modifier store is engine state, and a frozen image carries none");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SocietyMemberOfEntry(nint character, nint society) =>
        RefuseByte("SocietyMemberOf", "the society pool and the token -> name array are live manager state, not fields in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int SocietyRankEntry(nint character) =>
        RefuseInt("SocietyRank", "the society pool and its member lists are live manager state, not fields in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SocietyRankIsEntry(nint character, nint society, int rank) =>
        RefuseByte("SocietyRankIs", "the society pool and the token -> name array are live manager state, not fields in the image");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ProvinceTechLevelEntry(int provinceId, nint name) =>
        RefuseInt("ProvinceTechLevel", "the province record's level array and the technology table are engine state, and a frozen image carries neither");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte FireEventEntry(nint name, nint character) =>
        RefuseByte("FireEvent", "firing runs the engine's event path");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte FireEventFromEntry(nint name, nint character, nint from) =>
        RefuseByte("FireEventFrom", "firing runs the engine's event path");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte FireEventDelayedEntry(nint name, nint character, int days, int random) =>
        RefuseByte("FireEventDelayed", "a delayed fire queues a record on the character's pending list");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SaveEventTargetEntry(nint objectPointer, nint name, int kind) =>
        RefuseByte("SaveEventTarget",
            "an event target is written into the live evaluation context's own table, which a frozen image does not carry");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint ResolveEventTargetEntry(nint character, nint name, nint outKind)
    {
        if (outKind != 0) *(int*)outKind = 0;
        RefuseInt("ResolveEventTarget",
            "a target is resolved through the live evaluation-context chain, which a frozen image does not carry");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ScopeLinkEntry(nint scope, nint keyUtf8, nint outObject, nint outKind)
    {
        if (outObject != 0) *(nint*)outObject = 0;
        if (outKind != 0) *(int*)outKind = 0;
        return RefuseInt("ScopeLink", "a link is a table of engine arms, not a field");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void ClearFlagEntry(nint character, nint name) =>
        RefuseVoid("ClearFlag", "a write to a frozen image would corrupt the evidence");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ContainerCountEntry(nint character, int container) =>
        RefuseInt("ContainerCount", "a container's {begin, end} pair is walked live, and a walk is code");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ContainerStepEntry(nint character, int container, int index, nint outElement)
    {
        if (outElement != 0) *(nint*)outElement = 0;
        return RefuseInt("ContainerStep", "a container walk is code, not a field");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void SetGameThreadExecutorEntry(nint executor) =>
        RefuseVoid("SetGameThreadExecutor", "a frozen image has no pump tick to drain a work queue");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int QueueGameThreadWorkEntry(nint item) =>
        RefuseInt("QueueGameThreadWork", "a frozen image has no pump tick to drain a work queue");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void SetSaveEventObserverEntry(nint observer) =>
        RefuseVoid("SetSaveEventObserver", "a frozen image has no live game thread to deliver save events");

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadGameStatusEntry(int* values, byte* nameUtf8, int nameCapacity)
    {
        if (values != null)
        {
            for (int slot = 0; slot < 10; ++slot)
                values[slot] = 0;
        }
        if (nameUtf8 != null && nameCapacity > 0)
            nameUtf8[0] = 0;
        RefuseInt("ReadGameStatus", "a frozen image has no live game thread");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte FireEventForPlayerEntry(nint name, int* outEventId, int* outCharacterId)
    {
        if (outEventId != null) *outEventId = 0;
        if (outCharacterId != null) *outCharacterId = 0;
        RefuseInt("FireEventForPlayer", "a frozen image has no live game thread");
        return 6;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte GameTimeWriteEntry(int* request, int* reply)
    {
        if (reply != null)
        {
            reply[0] = 0;
            reply[1] = 0;
            reply[2] = 0;
        }
        RefuseInt("GameTimeWrite", "a frozen image has no live game thread");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int GetSaveDirectoryEntry(nint buffer, int capacity)
    {
        byte* bytes = (byte*)buffer;
        if (bytes != null && capacity > 0) bytes[0] = 0;
        RefuseInt("GetSaveDirectory", "a frozen image carries no CK2SE user directory");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int ReadActiveSaveDirectoryEntry(nint buffer, int capacity)
    {
        byte* bytes = (byte*)buffer;
        if (bytes != null && capacity > 0) bytes[0] = 0;
        RefuseInt("ReadActiveSaveDirectory", "a frozen image has no live game thread or CK2SE user directory");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte LoadSaveEntry(nint relativePathUtf8, int* outPhase)
    {
        if (outPhase != null) *outPhase = 0;
        RefuseInt("LoadSave", "a frozen image has no live game thread");
        return 4;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte LoadSaveWithPlayerEntry(nint relativePathUtf8, int playerType, int playerId, int* outPhase)
    {
        if (outPhase != null) *outPhase = 0;
        RefuseInt("LoadSaveWithPlayer", "a frozen image has no live game thread");
        return 4;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte LauncherPlayEntry()
    {
        RefuseInt("LauncherPlay", "a frozen image has no live launcher UI");
        return 4;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ArmFrontendLaunchEntry()
    {
        RefuseInt("ArmFrontendLaunch", "a frozen image has no live main-menu frontend");
        return 3;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte CaptureScreenshotEntry(int op, int jobId, int mode, nint pathUtf8, int* outValues)
    {
        if (outValues != null)
        {
            for (int index = 0; index < 8; ++index)
                outValues[index] = 0;
        }
        RefuseInt("CaptureScreenshot", "a frozen image has no live game thread or renderer");
        return op == 0 ? (byte)4 : (byte)2;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadActiveEventsEntry(nint outBuffer, int outCapacity, int* outWrittenBytes,
        int* outEventCount)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        if (outEventCount != null) *outEventCount = 0;
        RefuseInt("ReadActiveEvents", "a frozen image has no live game thread or event windows");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadActiveEventsWithTooltipsEntry(nint outBuffer, int outCapacity,
        int* outWrittenBytes, int* outEventCount)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        if (outEventCount != null) *outEventCount = 0;
        RefuseInt("ReadActiveEventsWithTooltips",
            "a frozen image has no live game thread or event windows");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SelectActiveEventOptionEntry(nint tokenUtf8, int displayOptionIndex)
    {
        RefuseInt("SelectActiveEventOption", "a frozen image has no live game thread or event windows");
        return 6;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadDecisionsEntry(nint outBuffer, int outCapacity, int* outWrittenBytes,
        int* outDecisionCount, int characterId)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        if (outDecisionCount != null) *outDecisionCount = 0;
        RefuseInt("ReadDecisions", "a frozen image has no live game thread or decision evaluation");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadDecisionsWithTooltipsEntry(nint outBuffer, int outCapacity,
        int* outWrittenBytes, int* outDecisionCount, int characterId)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        if (outDecisionCount != null) *outDecisionCount = 0;
        RefuseInt("ReadDecisionsWithTooltips",
            "a frozen image has no live game thread or decision tooltip evaluation");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte TakeDecisionEntry(nint nameUtf8, int targetCharacterId, int* outCharacterId,
        int* outTargetId)
    {
        if (outCharacterId != null) *outCharacterId = 0;
        if (outTargetId != null) *outTargetId = 0;
        RefuseInt("TakeDecision", "a frozen image has no live game thread or session command queue");
        return 7;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadCharacterEntry(int characterId, nint outBuffer, int outCapacity,
        int* outWrittenBytes)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        RefuseInt("ReadCharacter", "a frozen image has no live game thread or character state");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadTitleEntry(int titleId, int capital, nint outBuffer, int outCapacity,
        int* outWrittenBytes)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        RefuseInt("ReadTitle", "a frozen image has no live game thread or title state");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte SetTitleBuildingEntry(int titleId, int capital, nint buildingUtf8, int add,
        int* outTitleId, int* outPresent)
    {
        if (outTitleId != null) *outTitleId = 0;
        if (outPresent != null) *outPresent = 0;
        RefuseInt("SetTitleBuilding", "a frozen image has no live game thread or title state");
        return 6;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReadRulersEntry(nint governmentUtf8, int independent, int limit,
        nint outBuffer, int outCapacity, int* outWrittenBytes)
    {
        if (outWrittenBytes != null) *outWrittenBytes = 0;
        RefuseInt("ReadRulers", "a frozen image has no live game thread or ruler state");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte PlayCharacterEntry(int characterId, int* outCharacterId)
    {
        if (outCharacterId != null) *outCharacterId = 0;
        RefuseInt("PlayCharacter", "a frozen image has no live game thread or player switch");
        return 5;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte FireEventForCharacterEntry(nint name, int characterId, int* outEventId,
        int* outCharacterId)
    {
        if (outEventId != null) *outEventId = 0;
        if (outCharacterId != null) *outCharacterId = 0;
        RefuseInt("FireEventForCharacter", "a frozen image has no live game thread");
        return 6;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte FireEventWithControllerEntry(nint name, int characterId, int controller,
        int* outEventId, int* outCharacterId)
    {
        if (outEventId != null) *outEventId = 0;
        if (outCharacterId != null) *outCharacterId = 0;
        RefuseInt("FireEventWithController", "a frozen image has no live game thread");
        return 6;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte QuitGameEntry(int op)
    {
        RefuseInt("QuitGame", "a frozen image has no live game thread or SDL event queue");
        return 3;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte ReturnToMenuEntry()
    {
        RefuseInt("ReturnToMenu", "a frozen image has no live game thread or session idler");
        return 4;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint PushCharacterScopeEntry(nint character, nint modId)
    {
        RefuseVoid("PushCharacterScope", "a frozen image has no live game thread");
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void PopCharacterScopeEntry(nint token)
    {
        RefuseVoid("PopCharacterScope", "a frozen image has no live game thread");
    }
}
