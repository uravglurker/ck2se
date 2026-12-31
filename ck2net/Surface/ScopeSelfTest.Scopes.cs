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

internal static unsafe partial class ScopeSelfTest
{
    private static int MainRun()
    {
        Check(!GlobalFlags.Has("seen") && !GlobalFlags.Has(null) &&
              !GlobalFlags.Has(string.Empty),
            "GlobalFlags.Has answers false before the table is bound");
        GlobalFlags.Set("seen");
        GlobalFlags.Clear("seen");
        Check(true, "GlobalFlags.Set and Clear are silent no-ops before the table is bound");

        var table = new Ck2NetRuntime.Table
        {
            Version = Ck2NetRuntime.Version,
            GetId = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetId,
            IsValid = (delegate* unmanaged[Cdecl]<nint, byte>)&StandInIsValid,
            Log = (delegate* unmanaged[Cdecl]<int, byte*, int, void>)&StandInLog,
            ScopeLink = (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int>)&StandInScopeLink,
            ContainerCount = (delegate* unmanaged[Cdecl]<nint, int, int>)&StandInContainerCount,
            ContainerStep = (delegate* unmanaged[Cdecl]<nint, int, int, nint, int>)&StandInContainerStep,
            TitleRank = (delegate* unmanaged[Cdecl]<nint, int>)&StandInTitleRank,
            IsValidScope = (delegate* unmanaged[Cdecl]<nint, int, byte>)&StandInIsValidScope,
            BaseRead = (delegate* unmanaged[Cdecl]<nint, int, int, int, long*, int>)&StandInBaseRead,
            GetLearning = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetLearning,
            GetMartial = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetMartial,
            GetDiplomacy = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetDiplomacy,
            GetStewardship = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetStewardship,
            GetIntrigue = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetIntrigue,
            GetTier = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetTier,
            HasLaw = (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInHasLaw,
            TraitSet = (delegate* unmanaged[Cdecl]<nint, int, int*, int>)&StandInTraitSet,
            RemoveTrait = (delegate* unmanaged[Cdecl]<nint, nint, void>)&StandInRemoveTrait,
            ReligionOf = (delegate* unmanaged[Cdecl]<nint, int, int*, nint*, nint*, int>)&StandInReligionOf,
            ReligionName = (delegate* unmanaged[Cdecl]<nint, int, byte*, int, int>)&StandInReligionName,
            ReligionNamed = (delegate* unmanaged[Cdecl]<nint, int, nint*, int>)&StandInReligionNamed,
            CultureOf = (delegate* unmanaged[Cdecl]<nint, nint*, int>)&StandInCultureOf,
            CultureName = (delegate* unmanaged[Cdecl]<nint, byte*, int, int>)&StandInCultureName,
            CultureNamed = (delegate* unmanaged[Cdecl]<nint, nint*, int>)&StandInCultureNamed,
            ProvinceCulture = (delegate* unmanaged[Cdecl]<int, nint*, int>)&StandInProvinceCulture,
            ProvinceReligion = (delegate* unmanaged[Cdecl]<int, int*, nint*, nint*, int>)&StandInProvinceReligion,
            SetCulture = (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInSetCulture,
            SetReligion = (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInSetReligion,
            Abdicate = (delegate* unmanaged[Cdecl]<nint, byte, byte>)&StandInAbdicate,
            Banish = (delegate* unmanaged[Cdecl]<nint, byte>)&StandInBanish,
            ScopeProvince = (delegate* unmanaged[Cdecl]<nint, int>)&StandInScopeProvince,
            ScopeFromfromTitle = (delegate* unmanaged[Cdecl]<nint, nint>)&StandInScopeFromfromTitle,
            CharacterPrimaryTitle = (delegate* unmanaged[Cdecl]<nint, nint>)&StandInCharacterPrimaryTitle,
            TitleGet = (delegate* unmanaged[Cdecl]<int, nint*, int>)&StandInTitleGet,
            TitleName = (delegate* unmanaged[Cdecl]<nint, byte*, int, int>)&StandInTitleName,
            CharacterName = (delegate* unmanaged[Cdecl]<nint, byte*, int, int>)&StandInCharacterName,
            TitleId = (delegate* unmanaged[Cdecl]<nint, int>)&StandInTitleId,
            TitleHolder = (delegate* unmanaged[Cdecl]<nint, nint>)&StandInTitleHolder,
            TraitNamed = (delegate* unmanaged[Cdecl]<nint, int*, nint*, int>)&StandInTraitNamed,
            HasTraitId = (delegate* unmanaged[Cdecl]<nint, int, byte>)&StandInHasTraitId,
            ReligionId = (delegate* unmanaged[Cdecl]<nint, int>)&StandInReligionId,
            HasTrait = (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInHasTrait,
            HasFlag = (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInHasFlag,
            SetFlag = (delegate* unmanaged[Cdecl]<nint, nint, void>)&StandInSetFlag,
            ClearFlag = (delegate* unmanaged[Cdecl]<nint, nint, void>)&StandInClearFlag,
            HasGlobalFlag = (delegate* unmanaged[Cdecl]<nint, byte>)&StandInHasGlobalFlag,
            SetGlobalFlag = (delegate* unmanaged[Cdecl]<nint, void>)&StandInSetGlobalFlag,
            ClearGlobalFlag = (delegate* unmanaged[Cdecl]<nint, void>)&StandInClearGlobalFlag,
            ModifierDaysLeft = (delegate* unmanaged[Cdecl]<nint, nint, int*, byte>)&StandInModifierDaysLeft,
            ModifierReduceDays = (delegate* unmanaged[Cdecl]<nint, nint, int, int*, int>)&StandInModifierReduceDays,
            ModifierExtendDays = (delegate* unmanaged[Cdecl]<nint, nint, int, int*, int>)&StandInModifierExtendDays,
            FlagDaysLeft = (delegate* unmanaged[Cdecl]<nint, nint, int*, byte>)&StandInFlagDaysLeft,
            SetTimedFlag = (delegate* unmanaged[Cdecl]<nint, nint, int, void>)&StandInSetTimedFlag,
            ReduceFlagDays = (delegate* unmanaged[Cdecl]<nint, nint, int, int*, int>)&StandInReduceFlagDays,
            ExtendFlagDays = (delegate* unmanaged[Cdecl]<nint, nint, int, int*, int>)&StandInExtendFlagDays,
            HasArtifact = (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInHasArtifact,
            AddArtifact = (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInAddArtifact,
            DestroyArtifact = (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInDestroyArtifact,
            ArtifactSet = (delegate* unmanaged[Cdecl]<nint, int, int*, nint, int, nint, nint, int>)&StandInArtifactSet,
            OpinionOf = (delegate* unmanaged[Cdecl]<nint, nint, int>)&StandInOpinionOf,
            Root = (delegate* unmanaged[Cdecl]<nint, nint>)&StandInRoot,
            From = (delegate* unmanaged[Cdecl]<nint, nint>)&StandInFrom,
            Prev = (delegate* unmanaged[Cdecl]<nint, nint>)&StandInPrev,
            ResolveEventTarget = (delegate* unmanaged[Cdecl]<nint, nint, nint, nint>)&StandInResolveEventTarget,
        };
        CheckLayout();

        int bound = Ck2NetRuntime.Bind((nint)(&table));
        Check(bound == Ck2NetRuntime.BindOk, $"the stand-in table binds (result {bound})");
        if (bound != Ck2NetRuntime.BindOk)
            return Finish();

        Character me = Ck2NetRuntime.FromPointer(MePointer);
        Check(me.IsValid && me.Id == MeId, "the starting character is a valid handle");
        Check(me.Name == "Al\u00edcia", "Character.Name reads the stand-in's UTF-8 name");
        Check(default(Character).Name == string.Empty,
            "an empty character handle has no name");
        Check(Ck2NetRuntime.FromPointer(LiegePointer).Name == string.Empty,
            "a refused name read answers the empty string");

        Character liege = me.Scope<Character>("liege");
        Check(liege.IsValid && liege.Id == LiegeId, "character -> liege resolves to the liege");

        Character grand = liege.Scope<Character>("LIEge");
        Check(grand.IsValid && grand.Id == GrandLiegeId, "liege -> liege (uppercase key) resolves and folds case");

        int idReads = _getIdCalls;
        Check(me.Id == MeId && liege.Id == LiegeId && grand.Id == GrandLiegeId,
            "Id answers the generated Id row");
        Check(_getIdCalls == idReads,
            "Id reads the descriptor row, not GetId: the handle caches no id for this member");

        int before = Lines.Count;
        Character father = me.Scope<Character>("father");
        Check(!father.IsValid, "a link that did not resolve is default");
        Check(Lines.Count == before, "a link that did not resolve writes no line");

        before = Lines.Count;
        Character typo = me.Scope<Character>("LieGEE");
        Check(!typo.IsValid, "a typo is default");
        Check(Lines.Count == before + 1, "a typo is one line");
        Check(Lines.Count > 0 && Lines[^1].Contains("'liegee'") && Lines[^1].Contains("not a navigation key"),
            "the line names the normalized key and the reason");
        before = Lines.Count;
        _ = me.Scope<Character>("LieGEE");
        Check(Lines.Count == before, "the same typo is not written twice");

        before = Lines.Count;
        Title wrong = me.Scope<Title>("liege");
        Check(!wrong.IsValid, "a character link asked for as a Title is default");
        Check(Lines.Count == before + 1, "a kind mismatch is one line");
        Check(Lines.Count > 0 && Lines[^1].Contains("'liege'") && Lines[^1].Contains("character") && Lines[^1].Contains("title"),
            "the line names the key and both kinds");

        Title primary = me.Scope<Title>("Primary_Title");
        Check(primary.IsValid && primary.Pointer == (IntPtr)TitlePointer, "a title link resolves to a Title");

        Check(primary.Id == 42, "a title link's Id is the pool slot the record carries");
        Title resolved = Title.Get(42);
        Check(resolved.Id == 42 && resolved.Pointer == (IntPtr)TitlePointer,
            "Title.Get(id) resolves the slot and keeps the id");
        Check(resolved.Name == "Mopsouest\u00eda", "Title.Name decodes the stand-in's UTF-8 name");

        Check(resolved.Holder.Pointer == (IntPtr)HolderPointer && resolved.Holder.Id == MeId,
            "Title.Holder is the character at +0x498 and its Id is that character's id");
        Check(resolved.Holder.IsValid, "a title held by a live character answers a valid handle");
        Title vacant = Title.Get(7);
        Check(vacant.Rank == TitleRank.Kingdom && vacant.Holder.Pointer == IntPtr.Zero &&
                !vacant.Holder.IsValid,
            "a vacant title has no holder: an empty handle, not a guessed character");
        Check(default(Title).Holder.Pointer == IntPtr.Zero && !default(Title).Holder.IsValid,
            "an empty title has no holder");
        Title missing = Title.Get(99);
        Check(missing.Id == -1 && !missing.IsValid && missing.Name == null,
            "an unknown id is default: no id, no name");
        Check(default(Title).Id == -1 && default(Title).Name == null,
            "an empty title has no id and no name");

        Title primaryTitle = me.PrimaryTitle;
        Check(primaryTitle.Pointer == (IntPtr)TitlePointer && primaryTitle.Id == 42 &&
              primaryTitle.Name == "Mopsouest\u00eda" && primaryTitle.Rank == TitleRank.County &&
              primaryTitle.IsValid,
            "PrimaryTitle answers the title whose Id, Name and Rank match it");
        Check(!me.Liege.PrimaryTitle.IsValid && me.Liege.PrimaryTitle.Id == -1 &&
              me.Liege.PrimaryTitle.Name == null,
            "an unlanded character answers the empty Title");
        Check(!default(Character).PrimaryTitle.IsValid && default(Character).PrimaryTitle.Id == -1,
            "an empty character handle answers the empty Title");

        Province capital = me.Scope<Province>("capital");
        Check(capital.Pointer == (IntPtr)ProvincePointer && capital.IsValid,
            "a province handle asks the entry, which answers a real province id valid");
        Check(capital.Id == (int)ProvincePointer && Provinces.ById(capital.Id).Id == capital.Id,
            "Province.Id is the id the link carried, for a linked and a ById handle");
        Check(default(Province).Id == 0,
            "an empty province handle has id 0 - the engine's placeholder, never a province");
        Province emptyProvince = me.Scope<Province>("empty_province");
        Check(emptyProvince.Pointer == (IntPtr)EmptyProvincePointer && !emptyProvince.IsValid,
            "a province handle with no slot behind its id reads invalid");
        BloodlineInstance bloodline = me.Scope<BloodlineInstance>("new_bloodline");
        Check(bloodline.Pointer == (IntPtr)BloodlinePointer && !bloodline.IsValid,
            "a bloodline handle asks the entry, which answers invalid for an unproved kind");
        Scope erasedCapital = me.Scope("capital");
        Check(erasedCapital.Kind == ScopeKind.Province && erasedCapital.IsValid,
            "the erased province handle carries its kind and reads valid through the entry");

        Check(capital.Culture.IsValid && capital.Culture.Name == "greek" &&
              capital.Culture.Pointer == unchecked((IntPtr)CultureA),
            "Province.Culture answers the engine getter's culture object with its own name");
        Check(capital.SameCultureAs(me) && !capital.SameCultureAs(grand),
            "Province.SameCultureAs compares the province's culture with another character's, both ways");
        Check(!emptyProvince.Culture.IsValid && !emptyProvince.SameCultureAs(me),
            "a province with no culture answers an empty handle and is not anyone's culture");
        Check(capital.Religion.IsValid && capital.Religion.Id == 4 &&
              capital.Religion.Name == "catholic" && capital.Religion.Group.Name == "christian",
            "Province.Religion answers the engine getter's religion with its ordinal, name and group");
        Character sunniCharacter = Ck2NetRuntime.FromPointer(SunniCharacterPointer);
        Check(capital.SameReligionAs(me) && !capital.SameReligionAs(sunniCharacter),
            "Province.SameReligionAs compares the province's faith with another character's, both ways");
        Check(!emptyProvince.Religion.IsValid && !emptyProvince.SameReligionAs(me),
            "a province with no religion answers an empty handle and is not anyone's faith");

        Check(me.SetCulture(grand.Culture) && me.Culture.Pointer == unchecked((IntPtr)CultureB) &&
              me.HasCulture("norse") && !me.HasCulture("greek"),
            "SetCulture writes the character's culture and Culture/HasCulture answer it back");
        Check(me.SetCulture("greek") && me.Culture.Name == "greek",
            "SetCulture(name) resolves the registry name and writes it, read back by Culture");
        Check(!me.SetCulture("not_a_culture_set") && me.HasCulture("greek"),
            "an unknown culture name is not written and leaves the culture alone");
        Check(!me.SetCulture(default(CultureInstance)) && me.Culture.Name == "greek",
            "an empty culture handle writes nothing");
        Check(me.SetReligion(sunniCharacter.Religion) && me.Religion.Id == 8 &&
              me.Religion.Name == "sunni" && me.HasReligion("sunni"),
            "SetReligion writes the character's public faith and Religion/HasReligion answer it back");
        Check(me.SetReligion("catholic") && me.Religion.Id == 4,
            "SetReligion(name) resolves the registry name and writes it, read back by Religion");
        Check(!me.SetReligion("not_a_religion_set") && me.Religion.Id == 4,
            "an unknown religion name is not written and leaves the faith alone");
        Check(!me.SetReligion(default(ReligionInstance)) && me.Religion.Id == 4,
            "an empty religion handle writes nothing");

        _abdicateCalls = 0;
        _abdicateValue = 255;
        Check(me.Abdicate() && _abdicateCalls == 1 && _abdicateValue == 1,
            "Abdicate() forwards the default yes operand to the table entry");
        Check(me.Abdicate(false) && _abdicateCalls == 2 && _abdicateValue == 0,
            "Abdicate(false) forwards the no operand to the table entry");
        Check(!Ck2NetRuntime.FromPointer(0).Abdicate() && _abdicateCalls == 2,
            "an empty character handle calls no abdicate entry");
        _banishCalls = 0;
        Check(me.Banish() && _banishCalls == 1,
            "Banish() forwards the handle to the table entry");
        Check(!Ck2NetRuntime.FromPointer(0).Banish() && _banishCalls == 1,
            "an empty character handle calls no banish entry");

        Scope erased = me.Scope("primary_title");
        Check(erased.Kind == ScopeKind.Title && erased.IsValid && erased.Pointer == (IntPtr)TitlePointer,
            "Scope(key) carries the pointer and the produced kind");

        Scope empty = me.Scope("father");
        Check(empty.Kind == ScopeKind.None && !empty.IsValid, "an empty link erases to the default scope");

        before = Lines.Count;
        Scope unknown = me.Scope("Unknown_Key");
        Check(unknown.Kind == ScopeKind.None && !unknown.IsValid, "an unknown key erases to the default scope");
        Check(Lines.Count == before + 1, "the erased refusal is one line");
        Check(Lines.Count > 0 && Lines[^1].Contains("'unknown_key'") && Lines[^1].Contains("not a navigation key"),
            "the erased line names the folded key and the reason");
        Check(empty.Kind == unknown.Kind && empty.Pointer == unknown.Pointer,
            "an empty link and an unknown key return the same erased value");

        Check(me.TryScope("primary_title", out Title fromTry) && fromTry.IsValid, "TryScope returns the handle");
        Check(!me.TryScope("liege", out Title notATitle) && !notATitle.IsValid, "TryScope refuses another kind");

        Character dead = me.Scope<Character>("null_character");
        Check(!dead.IsValid, "the null-character singleton reads invalid");
        Scope deadScope = me.Scope("null_character");
        Check(deadScope.Kind == ScopeKind.Character && !deadScope.IsValid,
            "the erased null character is a Character kind that reads invalid");
        Check(!default(Character).IsValid && !default(Scope).IsValid && !default(Title).IsValid,
            "the default handles read invalid");

        _ = GC.GetAllocatedBytesForCurrentThread();
        for (int index = 0; index < 100; ++index)
            _ = me.Scope<Character>("liege");
        bool wrongId = false;
        long beforeBytes = GC.GetAllocatedBytesForCurrentThread();
        for (int index = 0; index < 1000; ++index)
        {
            Character each = me.Scope<Character>("liege");
            if (each.Id != LiegeId)
                wrongId = true;
        }
        long afterBytes = GC.GetAllocatedBytesForCurrentThread();
        Check(!wrongId && afterBytes == beforeBytes,
            $"Scope<Character> allocates nothing per call ({afterBytes - beforeBytes} bytes in 1000)");

        RunContainerCases(me);
        RunEventTargetCases(me);
        RunBatchCases(me);
        RunDefinitionCases(me);

        return Finish();
    }

    private static void RunDefinitionCases(Character me)
    {
        int before = TraitNamedCalls;
        Trait brave = Trait.Get("brave");
        Check(brave.IsValid && brave.Id == 7 && TraitNamedCalls == before + 1,
            "Trait.Get resolves the name once and carries the engine id");
        Check(me.HasTrait(brave) && me.HasTrait(brave) && TraitNamedCalls == before + 1,
            "two HasTrait calls with the handle do no engine name lookup");

        Trait unknown = Trait.Get("not_a_trait");
        Check(!unknown.IsValid && unknown.Id == -1 && !me.HasTrait(unknown),
            "an unknown trait name answers an invalid handle, and testing it is false");
        Trait declared = new Trait("brave", 7);
        Check(!declared.IsValid && !me.HasTrait(declared),
            "a trait definition a mod constructs is not a resolved handle");
        Check(!me.HasTrait((Trait?)null) && !me.HasCulture((Culture?)null) &&
              !me.HasReligion((Religion?)null),
            "a null handle answers false, as the name form does for an unknown name");
        Check(!me.HasTrait((string?)null) && !me.HasCulture((string?)null) &&
              !me.HasReligion((string?)null),
            "a null name answers false, as an unknown name does");
        Check(!me.HasFlag((string?)null) && !me.HasVariable((string?)null) &&
              !me.HasLaw((string?)null) && !me.HasReligionGroup((string?)null) &&
              !me.HasSecretReligionGroup((string?)null) &&
              !me.HasTrueReligionGroup((string?)null) && !me.HasCultureGroup((string?)null) &&
              !me.HasModifier((string?)null),
            "every other name predicate answers false for a null name, and none throws");

        Culture greek = Culture.Get("greek");
        Check(greek.IsValid && me.HasCulture(greek) && !me.HasCulture(Culture.Get("norse")),
            "Culture.Get resolves once and HasCulture compares the objects by identity");
        Check(!Culture.Get("not_a_culture").IsValid,
            "an unknown culture name answers an invalid handle");

        Religion catholic = Religion.Get("catholic");
        Check(catholic.IsValid && catholic.Id == 4 && me.HasReligion(catholic),
            "Religion.Get resolves once, carries the registry ordinal and compares by identity");
        Check(!Religion.Get("not_a_religion").IsValid,
            "an unknown religion name answers an invalid handle");
    }

    private static void RunBatchCases(Character me)
    {
        Check(me.HasTrait("brave") && !me.HasTrait("craven"),
            "HasTrait (trait) asks the trait entry with the name");

        Check(me.Traits.Count == 2, "Traits.Count is the live count of the id vector");
        var walked = new List<int>();
        foreach (int traitId in me.Traits)
            walked.Add(traitId);
        Check(walked.Count == 2 && walked[0] == 7 && walked[1] == 12,
            "foreach over Traits yields the ids the vector stores");
        Check(me.Traits.ToArray().Length == 2 && me.Traits.ToArray()[1] == 12,
            "Traits.ToArray is the same two ids");
        Check(me.Traits.Where(traitId => traitId == 7).Count() == 1,
            "a LINQ query over Traits sees the same set");
        RemovedTraits.Clear();
        me.RemoveTrait("brave");
        Check(RemovedTraits.Count == 1 && RemovedTraits[0] == "brave",
            "RemoveTrait reaches the engine's remove entry with the name");
        Check(default(Character).Traits.Count == 0, "an empty handle has no traits");

        ArtifactCalls.Clear();
        Check(me.HasArtifact("iron_crown") && !me.HasArtifact("not_an_artifact"),
            "HasArtifact asks the artifact row for the name and answers false for an unknown name");
        Check(!me.HasArtifact((string?)null) && !me.HasArtifact(string.Empty) &&
                  ArtifactCalls.Count == 2,
            "a null or empty artifact name never calls the host");
        me.AddArtifact("iron_crown");
        me.DestroyArtifact("iron_crown");
        me.AddArtifact("");
        me.DestroyArtifact(null);
        Check(ArtifactCalls.Count == 4 && ArtifactCalls[2] == "add:iron_crown" &&
              ArtifactCalls[3] == "destroy:iron_crown",
            "AddArtifact and DestroyArtifact forward the exact UTF-8 name and skip empty names");
        ArtifactCalls.Clear();
        Check(me.Artifacts.Count == 3 && ArtifactCalls.Count == 1 && ArtifactCalls[0] == "set:-1",
            "Artifacts.Count is the count-only form (index -1)");
        var artifacts = new List<OwnedArtifact>();
        foreach (OwnedArtifact artifact in me.Artifacts)
            artifacts.Add(artifact);
        Check(artifacts.Count == 2 && artifacts[0].Id == 101u &&
              artifacts[0].Type == "iron_crown" && artifacts[0].IsActive &&
              artifacts[0].IsEquipped && artifacts[1].Id == 0x80000065u &&
              artifacts[1].Type == "finger_of_st_john" && !artifacts[1].IsActive &&
              artifacts[1].IsEquipped,
            "enumeration yields OwnedArtifact id, type, active and equipped and skips a dead id");
        OwnedArtifact[] snapshot = me.Artifacts.ToArray();
        Check(snapshot.Length == 2 && snapshot[0].Id == 101u &&
              snapshot[1].Type == "finger_of_st_john",
            "Artifacts.ToArray stops at the live count and keeps the live elements");
        Check(default(Character).Artifacts.Count == 0 && default(Character).Artifacts.ToArray().Length == 0,
            "an empty handle has no artifacts");

        Check(me.Religion.IsValid && me.Religion.Id == 4 && me.Religion.Name == "catholic",
            "Religion answers the public faith, its registry ordinal and its name");
        Check(me.SecretReligion.IsValid && me.SecretReligion.Id == 8 &&
              me.SecretReligion.Name == "sunni",
            "SecretReligion answers the record's field, a different religion from +0x168");
        Check(me.TrueReligion.Id == me.SecretReligion.Id &&
              me.TrueReligion.Name == "sunni",
            "TrueReligion is the secret faith when one is set");
        Check(me.ReligionGroup.IsValid && me.ReligionGroup.Name == "christian",
            "ReligionGroup answers the group at religion+0x2f8 with its name");
        Check(me.HasReligion("catholic") && !me.HasReligion("sunni"),
            "HasReligion resolves the name through the registry and compares identity");
        Check(me.HasReligionGroup("christian") && !me.HasReligionGroup("muslim"),
            "HasReligionGroup resolves the group name and compares identity");

        Check(me.Religion.Group.IsValid && me.Religion.Group.Name == "christian",
            "Religion.Group is the public faith's group at +0x2f8");
        Check(me.SecretReligionGroup.IsValid && me.SecretReligionGroup.Name == "muslim",
            "SecretReligionGroup is the secret faith's group, not the public faith's");
        Check(me.TrueReligionGroup.IsValid && me.TrueReligionGroup.Name == "muslim" &&
              me.TrueReligionGroup.Pointer == me.SecretReligionGroup.Pointer,
            "TrueReligionGroup is the secret faith's group when one is set");
        Check(me.HasSecretReligionGroup("muslim") && !me.HasSecretReligionGroup("christian"),
            "HasSecretReligionGroup resolves the group name against the secret faith's group");
        Check(me.HasTrueReligionGroup("muslim") && !me.HasTrueReligionGroup("christian"),
            "HasTrueReligionGroup resolves the group name against the true faith's group");

        int beforeReligion = Lines.Count;
        Check(!me.HasReligion("not_a_religion"),
            "a religion name the registry does not hold answers false");
        Check(Lines.Count == beforeReligion + 1 && Lines[^1].Contains("'not_a_religion'"),
            "a missing religion name is one line naming it");
        beforeReligion = Lines.Count;
        _ = me.HasReligion("not_a_religion");
        Check(Lines.Count == beforeReligion, "the same missing name is not written twice");
        beforeReligion = Lines.Count;
        Check(!me.HasReligionGroup("not_a_group"),
            "a group name the registry does not hold answers false");
        Check(Lines.Count == beforeReligion + 1 && Lines[^1].Contains("'not_a_group'"),
            "a missing group name is one line naming it");

        beforeReligion = Lines.Count;
        Check(!me.HasSecretReligionGroup("no_such_secret_group"),
            "a group name the registry does not hold answers false on the secret path");
        Check(Lines.Count == beforeReligion + 1 &&
              Lines[^1].Contains("'no_such_secret_group'"),
            "a missing secret group name is one line naming it");
        beforeReligion = Lines.Count;
        _ = me.HasSecretReligionGroup("no_such_secret_group");
        Check(Lines.Count == beforeReligion, "the same missing name is not written twice");
        beforeReligion = Lines.Count;
        Check(!me.HasTrueReligionGroup("no_such_true_group"),
            "a group name the registry does not hold answers false on the true path");
        Check(Lines.Count == beforeReligion + 1 && Lines[^1].Contains("'no_such_true_group'"),
            "a missing true group name is one line naming it");

        Character noFaith = me.Liege;
        Check(!noFaith.Religion.IsValid && noFaith.Religion.Name == string.Empty &&
              noFaith.Religion.Id == -1,
            "a character with no religion of a kind is an empty handle, not a null object");
        Check(!noFaith.HasReligion("catholic"),
            "a character with no religion answers false for every name");
        beforeReligion = Lines.Count;
        Check(!noFaith.SecretReligionGroup.IsValid && !noFaith.TrueReligionGroup.IsValid &&
              !noFaith.HasSecretReligionGroup("muslim") &&
              !noFaith.HasTrueReligionGroup("muslim"),
            "a character with no faith at all has no group of any kind");
        Check(Lines.Count == beforeReligion,
            "a character with no faith writes no line, whatever group name is asked");

        int beforeUnknownFaith = Lines.Count;
        bool noFaithUnknownReligion = noFaith.HasReligion("no_faith_unknown_religion");
        Check(!noFaithUnknownReligion,
            "a character with no faith answers false for a religion name the registry does not hold");
        Check(Lines.Count == beforeUnknownFaith,
            "a character with no faith refuses an unknown religion name before resolving it: no line (" +
            "lines " + beforeUnknownFaith + " -> " + Lines.Count + ")");

        beforeUnknownFaith = Lines.Count;
        bool noFaithUnknownGroup = noFaith.HasReligionGroup("no_faith_unknown_group");
        Check(!noFaithUnknownGroup,
            "a character with no faith answers false for a group name the registry does not hold");
        Check(Lines.Count == beforeUnknownFaith,
            "a character with no faith refuses an unknown group name before resolving it: no line (" +
            "lines " + beforeUnknownFaith + " -> " + Lines.Count + ")");

        Character publicOnly = Ck2NetRuntime.FromPointer(PublicOnlyPointer);
        Check(publicOnly.ReligionGroup.Name == "christian",
            "the public-faith character carries the christian group");
        Check(!publicOnly.SecretReligionGroup.IsValid,
            "with no secret faith the secret religion group is empty");
        Check(publicOnly.TrueReligionGroup.IsValid &&
              publicOnly.TrueReligionGroup.Name == "christian",
            "with no secret faith the true religion group is the public faith's group");
        Check(!publicOnly.HasSecretReligionGroup("christian") &&
              publicOnly.HasTrueReligionGroup("christian") &&
              !publicOnly.HasTrueReligionGroup("muslim"),
            "the two group predicates differ when only the public faith exists");

        Character noGroupSecret = Ck2NetRuntime.FromPointer(NoGroupPointer);
        Check(noGroupSecret.SecretReligion.IsValid &&
              noGroupSecret.SecretReligion.Name == "groupless_faith" &&
              !noGroupSecret.SecretReligionGroup.IsValid,
            "a secret faith with no group resolves, and its group is an empty handle");
        int beforeNoGroup = Lines.Count;
        bool noGroupUnknownSecret =
            noGroupSecret.HasSecretReligionGroup("no_group_unknown_secret_group");
        Check(!noGroupUnknownSecret,
            "a secret faith with no group answers false for a group name the registry does not hold");
        Check(Lines.Count == beforeNoGroup,
            "a secret faith with no group refuses an unknown group name before resolving it: no line (" +
            "lines " + beforeNoGroup + " -> " + Lines.Count + ")");

        beforeReligion = Lines.Count;
        Check(default(Character).Religion.Name == string.Empty &&
              !default(Character).ReligionGroup.IsValid &&
              !default(Character).Religion.Group.IsValid &&
              !default(Character).SecretReligionGroup.IsValid &&
              !default(Character).TrueReligionGroup.IsValid,
            "an empty handle has no religion and no group of any kind");
        Check(Lines.Count == beforeReligion, "an empty handle writes no line");

        Check(me.ControlsReligion,
            "ControlsReligion is true for the character who heads the faith it follows");
        Check(!Ck2NetRuntime.FromPointer(GrandLiegePointer).ControlsReligion,
            "ControlsReligion is false when the faith's head is another character");
        Check(!me.Liege.ControlsReligion,
            "ControlsReligion is false for a character with no religion");
        int beforeHead = Lines.Count;
        Check(!default(Character).ControlsReligion,
            "an empty handle is not the head of any faith");
        Check(Lines.Count == beforeHead, "an empty handle writes no head line");

        Check(me.HasFlag("seen") && !me.HasFlag("unseen"),
            "HasFlag (has_character_flag) asks the flag probe with the name");

        FlagCalls.Clear();
        me.SetFlag("seen");
        me.ClearFlag("gone");
        Check(FlagCalls.Count == 2 && FlagCalls[0] == "set:seen" && FlagCalls[1] == "clear:gone",
            "SetFlag and ClearFlag (set_/clr_character_flag) reach the flag entry with the name");

        GlobalFlagCalls.Clear();
        Check(!GlobalFlags.Has((string?)null) && !GlobalFlags.Has(string.Empty),
            "GlobalFlags.Has answers false for a null or empty name");
        GlobalFlags.Set(null!);
        GlobalFlags.Clear(null!);
        GlobalFlags.Set(string.Empty);
        GlobalFlags.Clear(string.Empty);
        Check(GlobalFlagCalls.Count == 0,
            "a null or empty global flag name never reaches the host");
        Check(GlobalFlags.Has("seen") && !GlobalFlags.Has("unseen"),
            "GlobalFlags.Has (has_global_flag) asks the world flag entry with the name");
        GlobalFlagCalls.Clear();
        GlobalFlags.Set("world_flag");
        GlobalFlags.Clear("world_flag");
        Check(GlobalFlagCalls.Count == 2 && GlobalFlagCalls[0] == "set:world_flag" &&
              GlobalFlagCalls[1] == "clear:world_flag",
            "GlobalFlags.Set and Clear reach the world flag entry with the name");

        ModifierDurationCalls.Clear();
        Check(me.ModifierDaysLeft((string?)null) is null && me.ModifierDaysLeft(string.Empty) is null,
            "ModifierDaysLeft answers null for a null or empty name");
        Check(me.ReduceModifier((string?)null, 5) == DurationChangeResult.Refused &&
              me.ReduceModifier(string.Empty, 5) == DurationChangeResult.Refused &&
              me.ExtendModifier((string?)null, 5) == DurationChangeResult.Refused &&
              me.ExtendModifier(string.Empty, 5) == DurationChangeResult.Refused,
            "ReduceModifier and ExtendModifier refuse a null or empty name");
        Check(ModifierDurationCalls.Count == 0,
            "a null or empty modifier name never reaches the host");
        _modifierDaysLeftAnswer = 0;
        Check(me.ModifierDaysLeft("probe") is null,
            "ModifierDaysLeft maps 0 to null (not held or refused)");
        _modifierDaysLeftAnswer = 1;
        _modifierDaysLeftDays = -1;
        Check(me.ModifierDaysLeft("probe") == -1,
            "ModifierDaysLeft reads -1 for a permanent modifier");
        _modifierDaysLeftDays = 7;
        Check(me.ModifierDaysLeft("probe") == 7,
            "ModifierDaysLeft reads N whole days left");
        _modifierDaysLeftDays = 0;
        Check(me.ModifierDaysLeft("probe") == 0,
            "ModifierDaysLeft reads 0 on the expiry day");
        Check(ModifierDurationCalls.Count == 4 && ModifierDurationCalls[0] == "days:probe" &&
              ModifierDurationCalls[3] == "days:probe",
            "ModifierDaysLeft marshals the exact UTF-8 name");
        ModifierDurationCalls.Clear();
        _modifierChangeOutDays = 4;
        _modifierChangeAnswer = 0;
        Check(me.ReduceModifier("probe", 5) == DurationChangeResult.Refused,
            "ReduceModifier maps 0 to Refused");
        _modifierChangeAnswer = 1;
        Check(me.ReduceModifier("probe", 5) == DurationChangeResult.Changed,
            "ReduceModifier maps 1 to Changed");
        _modifierChangeAnswer = 2;
        Check(me.ExtendModifier("probe", 6) == DurationChangeResult.Removed,
            "ExtendModifier maps the code to the shared enum (Removed)");
        _modifierChangeAnswer = 3;
        Check(me.ReduceModifier("probe", 5) == DurationChangeResult.NoDeadline &&
              me.ExtendModifier("probe", 6) == DurationChangeResult.NoDeadline,
            "ReduceModifier and ExtendModifier map 3 to NoDeadline");
        Check(ModifierDurationCalls.Count == 5 && ModifierDurationCalls[0] == "reduce:probe:5" &&
              ModifierDurationCalls[1] == "reduce:probe:5" &&
              ModifierDurationCalls[2] == "extend:probe:6" &&
              ModifierDurationCalls[3] == "reduce:probe:5" &&
              ModifierDurationCalls[4] == "extend:probe:6",
            "ReduceModifier and ExtendModifier marshal the exact name and day count");
        TimedFlagCalls.Clear();
        Check(me.FlagDaysLeft((string?)null) is null && me.FlagDaysLeft(string.Empty) is null,
            "FlagDaysLeft answers null for a null or empty name");
        Check(me.ReduceFlag((string?)null, 5) == DurationChangeResult.Refused &&
              me.ReduceFlag(string.Empty, 5) == DurationChangeResult.Refused &&
              me.ExtendFlag((string?)null, 5) == DurationChangeResult.Refused &&
              me.ExtendFlag(string.Empty, 5) == DurationChangeResult.Refused,
            "ReduceFlag and ExtendFlag refuse a null or empty name");
        me.SetFlag(string.Empty, 5);
        me.SetFlag(null!, 5);
        Check(TimedFlagCalls.Count == 0,
            "a null or empty timed flag name never reaches the host");
        _flagDaysLeftAnswer = 0;
        Check(me.FlagDaysLeft("probe") is null,
            "FlagDaysLeft maps 0 to null (not held or refused)");
        _flagDaysLeftAnswer = 1;
        _flagDaysLeftDays = -1;
        Check(me.FlagDaysLeft("probe") == -1,
            "FlagDaysLeft reads -1 for a held flag with no deadline");
        _flagDaysLeftDays = 7;
        Check(me.FlagDaysLeft("probe") == 7,
            "FlagDaysLeft reads N whole days left");
        Check(TimedFlagCalls.Count == 3 && TimedFlagCalls[0] == "days:probe" &&
              TimedFlagCalls[2] == "days:probe",
            "FlagDaysLeft marshals the exact UTF-8 name");
        TimedFlagCalls.Clear();
        me.SetFlag("probe", 30);
        Check(TimedFlagCalls.Count == 1 && TimedFlagCalls[0] == "set:probe:30",
            "SetFlag(name, days) reaches SetTimedFlag with the exact name and day count");
        TimedFlagCalls.Clear();
        Check(me.ReduceFlag("probe", 5) == DurationChangeResult.Changed,
            "ReduceFlag maps 1 to Changed");
        _flagChangeAnswer = 2;
        Check(me.ReduceFlag("probe", 6) == DurationChangeResult.Removed,
            "ReduceFlag maps 2 to Removed");
        _flagChangeAnswer = 3;
        Check(me.ExtendFlag("probe", 7) == DurationChangeResult.NoDeadline,
            "ExtendFlag maps 3 to NoDeadline");
        _flagChangeAnswer = 0;
        Check(me.ExtendFlag("probe", 8) == DurationChangeResult.Refused,
            "ExtendFlag maps 0 to Refused");
        Check(TimedFlagCalls.Count == 4 && TimedFlagCalls[0] == "reduce:probe:5" &&
              TimedFlagCalls[1] == "reduce:probe:6" &&
              TimedFlagCalls[2] == "extend:probe:7" &&
              TimedFlagCalls[3] == "extend:probe:8",
            "ReduceFlag and ExtendFlag marshal the exact name and day count");
        Check(me.OpinionOf(me.Liege) == 40,
            "OpinionOf (opinion) asks the opinion entry with both pointers");

        Check(me.Root.Pointer == (IntPtr)MePointer && me.From.Pointer == (IntPtr)LiegePointer &&
            me.Prev.Pointer == (IntPtr)ChildPointer,
            "Root, From and Prev answer the scope stack and event chain entries");
        _scopeProvinceId = (int)ProvincePointer;
        Check(me.ScopeProvince.Id == (int)ProvincePointer &&
              me.ScopeProvince.Pointer == (IntPtr)ProvincePointer && me.ScopeProvince.IsValid,
            "ScopeProvince builds a typed Province from the context's province id");
        _scopeProvinceId = 0;
        Check(me.ScopeProvince.Id == 0 && !me.ScopeProvince.IsValid,
            "a context with no province answers the empty Province handle");
        int scopeProvinceCalls = _scopeProvinceCalls;
        _ = default(Character).ScopeProvince;
        Check(_scopeProvinceCalls == scopeProvinceCalls + 1,
            "an empty character handle still asks the table: the entry reads the call's context");
        _scopeProvinceId = (int)ProvincePointer;
        _fromfromTitlePointer = (nint)TitlePointer;
        Check(me.FromfromTitle.Pointer == (IntPtr)TitlePointer && me.FromfromTitle.Id == 42 &&
              me.FromfromTitle.IsValid,
            "FromfromTitle builds a typed Title from the context's FROMFROM title");
        _fromfromTitlePointer = 0;
        Check(me.FromfromTitle.Pointer == IntPtr.Zero && me.FromfromTitle.Id == -1 &&
              !me.FromfromTitle.IsValid,
            "a context with no FROMFROM title answers the empty Title handle");
        int fromfromTitleCalls = _fromfromTitleCalls;
        _ = default(Character).FromfromTitle;
        Check(_fromfromTitleCalls == fromfromTitleCalls + 1,
            "an empty character handle still asks the table: the entry reads the call's context");
        _fromfromTitlePointer = (nint)TitlePointer;
        Check(me.Liege.Pointer == (IntPtr)LiegePointer, "Liege resolves through the link entry");
        Check(me.HolderScope.Pointer == (IntPtr)HolderPointer,
            "HolderScope resolves through the link entry");
        Check(me.Owner.Pointer == (IntPtr)OwnerPointer, "Owner resolves through the link entry");
        Check(me.Fromfrom.Pointer == (IntPtr)FromfromPointer,
            "Fromfrom resolves through the link entry");

        Check(me.Learning == 12 && me.Martial == 9,
            "Learning and Martial (learning, martial) answer the attribute entries");

        Check(me.Diplomacy == 14 && me.Stewardship == 6 && me.Intrigue == 4,
            "Diplomacy, Stewardship and Intrigue answer their attribute entries");

        Check(me.BaseFertility == 500 && me.Fertility == 5,
            "BaseFertility answers the stored base and Fertility answers the effective 5000 thousandths as 5");
        Check(me.HasTier(TitleRank.Duchy) && !me.HasTier(TitleRank.Kingdom) &&
            !me.HasTier(TitleRank.None),
            "HasTier (tier) compares the tier entry with the rank and never matches None");
        Check(me.HasLaw("crown_authority_2") && !me.HasLaw("not_a_law"),
            "HasLaw (has_law) asks the law entry with the name");

        Check(!me.SameCultureAs(default) && !default(Character).SameDynastyAs(me),
            "SameCultureAs and SameDynastyAs refuse an empty handle without reading a row");

        Character batchLiege = me.Liege;
        Character batchGrand = Ck2NetRuntime.FromPointer(GrandLiegePointer);
        Check(me.SameCultureAs(batchLiege) && me.SameDynastyAs(batchLiege),
            "SameCultureAs and SameDynastyAs are true for two characters carrying one object");
        Check(!me.SameCultureAs(batchGrand) && !me.SameDynastyAs(batchGrand),
            "SameCultureAs and SameDynastyAs are false for two different objects");
        Character refusedA = Ck2NetRuntime.FromPointer(VassalPointer);
        Character refusedB = Ck2NetRuntime.FromPointer(ChildPointer);
        Check(!refusedA.SameCultureAs(refusedB) && !refusedA.SameDynastyAs(refusedB),
            "a refused culture/dynasty row is not the same object as another refused row");

        Character noDynastyA = Ck2NetRuntime.FromPointer(NoDynastyPointer);
        Character noDynastyB = Ck2NetRuntime.FromPointer(NoDynastyPointer2);
        Check(noDynastyA.Dynasty == NoDynastyObject && noDynastyB.Dynasty == NoDynastyObject,
            "a dynasty-less character carries the NO_DYNASTY object, not a null field");
        Check(noDynastyA.SameDynastyAs(noDynastyB),
            "two dynasty-less characters answer true, as the raw +0xc0 compare does");

        Check(noDynastyA.IsLowborn && noDynastyB.IsLowborn,
            "IsLowborn is true for a character carrying the NO_DYNASTY object");
        Check(!me.IsLowborn && !batchGrand.IsLowborn,
            "IsLowborn is false for a character with a real dynasty");
        Character destroyed = Ck2NetRuntime.FromPointer(DestroyedPointer);
        Check(!destroyed.IsLowborn,
            "IsLowborn is false for a destroyed character, not an answer from a null +0xc0");
        Character noCultureA = Ck2NetRuntime.FromPointer(NoCulturePointer);
        Character noCultureB = Ck2NetRuntime.FromPointer(NoCulturePointer2);
        Check(!noCultureA.Culture.IsValid && !noCultureB.Culture.IsValid,
            "a culture-less character carries the no-culture singleton, which the handle refuses as invalid");
        Check(!noCultureA.SameCultureAs(noCultureB),
            "two culture-less characters answer false: the trigger refuses the singleton's IsValid");

        Check(me.Culture.IsValid && me.Culture.Name == "greek" &&
              me.Culture.Pointer == unchecked((IntPtr)CultureA),
            "Culture answers the object at +0x170 with its own name");
        Check(me.HasCulture("greek") && !me.HasCulture("norse"),
            "HasCulture resolves the name through the registry and compares identity");
        Check(me.Liege.Culture.Name == "greek" && me.Liege.HasCulture("greek"),
            "two characters carrying one object answer the same name");
        Character cultureGrand = Ck2NetRuntime.FromPointer(GrandLiegePointer);
        Check(cultureGrand.Culture.Name == "norse" &&
              !cultureGrand.HasCulture("greek") && cultureGrand.HasCulture("norse"),
            "a different culture object answers its own name and no other");

        int beforeCulture = Lines.Count;
        Check(!me.HasCulture("not_a_culture"),
            "a culture name the registry does not hold answers false");
        Check(Lines.Count == beforeCulture + 1 && Lines[^1].Contains("'not_a_culture'"),
            "a missing culture name is one line naming it");
        beforeCulture = Lines.Count;
        _ = me.HasCulture("not_a_culture");
        Check(Lines.Count == beforeCulture, "the same missing culture name is not written twice");

        beforeCulture = Lines.Count;
        Check(!refusedA.Culture.IsValid && refusedA.Culture.Name == string.Empty &&
              !refusedA.HasCulture("greek"),
            "a character the entry refuses reads an empty handle and no culture name");
        Check(Lines.Count == beforeCulture, "an empty culture handle writes no line");

        int beforeUnknownCulture = Lines.Count;
        bool noCultureUnknown = noCultureA.HasCulture("no_culture_unknown_name");
        Check(!noCultureUnknown,
            "a character with no culture answers false for a culture name the registry does not hold");
        Check(Lines.Count == beforeUnknownCulture,
            "a character with no culture refuses an unknown culture name before resolving it: no line (" +
            "lines " + beforeUnknownCulture + " -> " + Lines.Count + ")");

        Check(me.CultureGroupInstance.IsValid && me.CultureGroupInstance.Name == "north_germanic" &&
              me.CultureGroupInstance.Pointer == unchecked((IntPtr)NorthGermanicGroupPointer),
            "CultureGroupInstance answers the group at culture+0x128 with its own name");
        Check(me.HasCultureGroup("north_germanic") && !me.HasCultureGroup("latin"),
            "HasCultureGroup resolves the name through the group list and compares identity");
        Check(me.Liege.CultureGroupInstance.Name == "north_germanic" &&
              me.Liege.HasCultureGroup("north_germanic"),
            "two characters carrying one culture answer the same group");
        Check(cultureGrand.CultureGroupInstance.Name == "latin" &&
              cultureGrand.HasCultureGroup("latin") && !cultureGrand.HasCultureGroup("north_germanic"),
            "a different culture's group answers its own name and no other");

        Character sameName = Ck2NetRuntime.FromPointer(SameNameGroupPointer);
        Check(sameName.CultureGroupInstance.Name == "north_germanic" &&
              sameName.CultureGroupInstance.Pointer == unchecked((IntPtr)NorthGermanicGroupPointer2) &&
              sameName.CultureGroupInstance.Pointer != me.CultureGroupInstance.Pointer,
            "a second group object carries north_germanic's name at a different pointer");
        Check(!sameName.HasCultureGroup("north_germanic"),
            "HasCultureGroup compares identity, not the name: the same-name group at another pointer is false");

        int beforeGroup = Lines.Count;
        Check(!me.HasCultureGroup("not_a_group"),
            "a group name the registry does not hold answers false");
        Check(Lines.Count == beforeGroup + 1 && Lines[^1].Contains("'not_a_group'"),
            "a missing group name is one line naming it");
        beforeGroup = Lines.Count;
        _ = me.HasCultureGroup("not_a_group");
        Check(Lines.Count == beforeGroup, "the same missing group name is not written twice");

        int beforeNoCultureGroup = Lines.Count;
        Check(!noCultureA.CultureGroupInstance.IsValid &&
              noCultureA.CultureGroupInstance.Name == string.Empty &&
              !noCultureA.HasCultureGroup("north_germanic"),
            "a culture-less character reads an empty group handle and answers false");
        Check(Lines.Count == beforeNoCultureGroup, "a culture-less character writes no group line");

        int beforeRefusedGroup = Lines.Count;
        Check(!refusedA.CultureGroupInstance.IsValid && !refusedA.HasCultureGroup("north_germanic"),
            "a character the entry refuses reads no group");
        Check(Lines.Count == beforeRefusedGroup, "a refused character writes no group line");
    }

    private static nint[] _titles = new nint[] { TitlePointer, KingdomPointer, EmpirePointer };
}
