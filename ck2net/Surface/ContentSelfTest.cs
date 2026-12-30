using System;
using System.Collections.Generic;
using System.Reflection;
using Ck2Net.Api;
using Ck2Net.Api.Content;

namespace Ck2Net.Surface;

/// <summary>The generated-content harness: the pair-recording contract the generated Base's bag promises - a scalar and a list, each recorded on read and on write.</summary>
internal static class ContentSelfTest
{
    private static int _failures;

    internal static int Run()
    {
        CheckBuildingSurfaceEndToEnd();
        CheckGeneratedListMutation();
        CheckBuildingUnits();
        CheckBagStrictRead();
        CheckOrderRecordsTheAppendIndex();
        CheckNameSavedKindHasNoOrder();
        CheckSharedListWrapperContract();
        CheckDefinedTextSurface();
        CheckJobTitleSurface();
        CheckJobActionSurface();
        CheckCouncilPositionSurface();
        CheckCbTypeSurface();
        CheckMercenarySurface();
        CheckGovernmentSurface();
        CheckRetinueSubunitSurface();
        CheckWonderSurface();
        CheckTradeRouteOffmapSurface();
        CheckArtifactBloodlineSurface();
        CheckCouncilVotingSurface();
        CheckObjectiveExecutionSurface();
        CheckHoldingTypeSurface();
        CheckTraitSurface();
        CheckLawSurface();
        CheckSuccessionVotingSurface();

        Console.WriteLine(_failures == 0
            ? "content self-test: ok"
            : $"content self-test: {_failures} failure(s)");
        return _failures == 0 ? 0 : 1;
    }

    /// <summary>One definable kind end to end: Building is the surface for the rows ck2net/gen/fields.csv carries for it - the ctor+mod enum Holding.</summary>
    private static void CheckBuildingSurfaceEndToEnd()
    {
        var building = new Building("castle");
        Check(building.ContentKind == "building", "Building.ContentKind is the manifest id 'building'");

        building.Holding = HoldingCategory.City;
        building.Prerequisites = new[] { "ca_wall_1", "ca_wall_2" };
        building.NotIfXExists = new[] { "ca_wall_3" };

        // Directions: every one of the three rows is a public get and a public set.
        foreach (string member in new[] { "Holding", "Prerequisites", "NotIfXExists" })
        {
            PropertyInfo? property = typeof(Building).GetProperty(member, BindingFlags.Public | BindingFlags.Instance);
            Check(property?.GetMethod is { IsPublic: true } && property.SetMethod is { IsPublic: true },
                "Building." + member + " is a public get and a public set");
        }

        // The enum records its integer (the row is enum:holding_category), not the boxed enum.
        Check(Recorded(building, "holding_type") is int and 1,
            "Holding records holding_type as the enum's integer");
        Check(building.Holding == HoldingCategory.City, "Holding reads the recorded value back");

        Check(Recorded(building, "prerequisites") is string[] { Length: 2 } prerequisites &&
            prerequisites[0] == "ca_wall_1" && prerequisites[1] == "ca_wall_2",
            "Prerequisites records one snapshot holding both names in order");
        Check(building.Prerequisites.Count == 2 && building.Prerequisites[0] == "ca_wall_1" &&
            building.Prerequisites[1] == "ca_wall_2",
            "Prerequisites reads the recorded list back");

        Check(Recorded(building, "not_if_x_exists") is string[] { Length: 1 } opposite &&
            opposite[0] == "ca_wall_3",
            "NotIfXExists records one snapshot holding the cleared name");
        Check(building.NotIfXExists.Count == 1 && building.NotIfXExists[0] == "ca_wall_3",
            "NotIfXExists reads the recorded list back");

        // After every read above: the getters recorded nothing.
        Check(building.Values.Count == 3,
            "three assignments record exactly three pairs (" + building.Values.Count + ")");
    }

    /// <summary>A list member is a live mutable list even when unset: Add records one snapshot,
    /// the setter still snapshots an array, and reading records nothing.</summary>
    private static void CheckGeneratedListMutation()
    {
        var building = new Building("ca_mut");
        Check(building.Prerequisites.Count == 0 && !building.Prerequisites.IsReadOnly,
            "an unset Prerequisites list is an empty mutable list");
        Check(building.Values.Count == 0, "reading an unset list records nothing");
        building.Prerequisites.Add("ca_wall_1");
        Check(Recorded(building, "prerequisites") is string[] { Length: 1 } first &&
              first[0] == "ca_wall_1" && building.Values.Count == 1,
            "Prerequisites.Add on an unset list records one snapshot");
        building.Prerequisites.Add("ca_wall_2");
        Check(Recorded(building, "prerequisites") is string[] { Length: 2 } both &&
              both[0] == "ca_wall_1" && both[1] == "ca_wall_2" &&
              building.Prerequisites.Count == 2 && building.Values.Count == 2,
            "a second Add grows the same live list and records the whole snapshot");
        Check(ReferenceEquals(building.Prerequisites, building.Prerequisites),
            "Prerequisites returns the same mutable list on every read");

        building.NotIfXExists = new[] { "ca_wall_3" };
        int recorded = building.Values.Count;
        building.NotIfXExists.Add("ca_wall_4");
        Check(Recorded(building, "not_if_x_exists") is string[] { Length: 2 } cleared &&
              cleared[0] == "ca_wall_3" && cleared[1] == "ca_wall_4" &&
              building.Values.Count == recorded + 1,
            "the setter still snapshots an array and later Add appends to that snapshot");

        var trait = new Trait("ca_list_trait");
        Check(trait.Opposites is not null && trait.Opposites.Count == 0,
            "an unset Trait.Opposites is an empty mutable list, not null");
        trait.Opposites!.Add("craven");
        Check(Recorded(trait, "opposites") is string[] { Length: 1 } opposites &&
              opposites[0] == "craven",
            "Trait.Opposites.Add records one snapshot of the opposite names");

        var government = new Government("ca_list_gov");
        government.BuildsWithPrestige.Add("castle");
        Check(Recorded(government, "builds_with_prestige") is string[] { Length: 1 } prestige &&
              prestige[0] == "castle",
            "a holding-name list (Government.BuildsWithPrestige) is also mutable when unset");
    }

    /// <summary>The building numbers in script units.</summary>
    private static void CheckBuildingUnits()
    {
        var building = new Building("ca_keep");
        building.GoldCost = 350;
        Check(Recorded(building, "gold_cost") is int and 350000 && building.GoldCost == 350,
            "GoldCost = 350 is 350000 in the engine's store and 350 read back - one value, two units");

        building.LiegePiety = 0.25;
        Check(Recorded(building, "liege_piety") is int and 250 && building.LiegePiety == 0.25,
            "LiegePiety = 0.25 is 250 stored and 0.25 read back: a decimal keeps its unit");

        building.MilitaryTechpoints = 0.02;
        Check(Recorded(building, "military_techpoints") is int and 20 &&
                  building.MilitaryTechpoints == 0.02,
            "a whole-numbered store still takes a fraction: 0.02 tech points is 20 stored");

        building.BuildTime = 1100;
        Check(Recorded(building, "build_time") is int and 1100 && building.BuildTime == 1100,
            "BuildTime = 1100 is 1100 days in the store and 1100 read back - the odd member");

        var loaded = new Building("ca_library");
        Record(loaded, "gold_cost", 350000);
        Check(loaded.GoldCost == 350,
            "a stored 350000 reads as 350 whether a setter or the engine's parser put it there");
    }

    /// <summary>A wrong-typed bag value is a generator bug, not a conversion: the read names the field and both types.</summary>
    private static void CheckBagStrictRead()
    {
        var building = new Building("ca_keep");
        Record(building, "build_time", 1100.5);
        try
        {
            _ = building.BuildTime;
            Check(false, "a wrong-typed bag value throws instead of converting");
        }
        catch (InvalidCastException error)
        {
            Check(error.Message.Contains("build_time", StringComparison.Ordinal) &&
                  error.Message.Contains("Double", StringComparison.Ordinal) &&
                  error.Message.Contains("Int32", StringComparison.Ordinal),
                "a wrong-typed bag value names the field and both types: " + error.Message);
        }
    }

    /// <summary>The defined_text provider: the name is the [GetXxx] reference key, and the entries
    /// keep the source order, the optional trigger and the fallback/Random the engine reads. The
    /// entries are their own list, not a field bag.</summary>
    private static void CheckDefinedTextSurface()
    {
        var provider = new DefinedText("GetSocietyName");
        Check(provider.ContentKind == "defined_text", "DefinedText.ContentKind is the manifest id 'defined_text'");
        Check(provider.Name == "GetSocietyName", "DefinedText.Name reads the declared reference key back");

        provider.Entry("A kind guest.", when: t => t.SocietyMemberOf("military_knights"), weight: 2);
        provider.Entry("military_knights1");
        provider.Entry(t => "guest " + t.Id);
        provider.Fallback("military_knights_fallback");
        bool defaultRandom = provider.Random;
        provider.Random = false;

        Check(provider.Values.Count == 0,
            "an entry list is not a field bag: a defined_text declaration records no ContentValue");
        Check(provider.Entries.Count == 3 &&
              provider.Entries[0].Text == "A kind guest." &&
              provider.Entries[0].LocalisationKey == "A kind guest." &&
              provider.Entries[0].TextFactory is null &&
              provider.Entries[1].Text == "military_knights1" &&
              provider.Entries[1].TextFactory is null &&
              provider.Entries[2].Text is null &&
              provider.Entries[2].TextFactory is not null,
            "DefinedText.Entries keeps static text and scope-to-string callbacks distinct in source order");
        Check(provider.Entries[0].Trigger is not null && provider.Entries[1].Trigger is null,
            "an entry's when trigger is optional: the second entry qualifies unconditionally");
        Check(provider.Entries[0].Weight == 2 && provider.Entries[1].Weight == 1 &&
              provider.Entries[2].Weight == 1,
            "an entry's weight is carried and defaults to the engine entry constructor's 1");
        Check(provider.FallbackText == "military_knights_fallback" &&
              provider.FallbackFactory is null,
            "DefinedText.Fallback(string) records static fallback text at provider+0x48");

        var callbackFallback = new DefinedText("GetCallbackFallback");
        callbackFallback.Entry("only_entry");
        callbackFallback.Fallback(t => "fallback " + t.Id);
        Check(callbackFallback.FallbackText is null && callbackFallback.FallbackFactory is not null,
            "DefinedText.Fallback(Func<Character,string>) records a computed fallback");

        var literalFallback = new DefinedText("GetLiteralFallback");
        literalFallback.Entry("only_entry");
        literalFallback.Fallback("A stranger.");
        Check(literalFallback.FallbackText == "A stranger.",
            "a literal fallback string is carried like a localisation key");

        Check(defaultRandom && !provider.Random,
            "DefinedText.Random defaults true (the engine's weighted choice) and records the inverted use_first_valid");
    }

    /// <summary>The job_title surface: the script-unit fields, the action list, the attribute enum and the six hand clause slots.</summary>
    private static void CheckJobTitleSurface()
    {
        var job = new JobTitle("probe_job");
        Check(job.ContentKind == "job_title", "JobTitle.ContentKind is the manifest id 'job_title'");
        Check(job.ShowInCouncilScreen && job.Attribute == JobAttribute.None,
            "JobTitle defaults read the ctor's show_in_council_screen 1 and attribute 5");
        job.TitleKey = "PROBE_JOB";
        job.Attribute = JobAttribute.Martial;
        job.MonthlySalary = 0.05;
        job.MonthlyPrestige = 0.02;
        job.MonthlyPiety = 0.01;
        job.Dignity = 0.33;
        job.Actions = new[] { "action_improve_relations" };
        Check(Recorded(job, "attribute") is int and 1, "JobTitle.Attribute records the enum's integer");
        Check(Recorded(job, "monthly_salary") is long and 1638 &&
              Recorded(job, "monthly_prestige") is int and 20 &&
              Recorded(job, "monthly_piety") is int and 10 &&
              Recorded(job, "dignity") is int and 330,
            "JobTitle's fixed-point fields record Q15/milli script units");
        Check(Recorded(job, "action") is string[] { Length: 1 } actions &&
              actions[0] == "action_improve_relations",
            "JobTitle.Actions records one snapshot of the action names");
        FieldInfo? expected = typeof(JobTitle).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 6,
            "JobTitle carries six hand clause members");
    }

    /// <summary>The job_action surface: the scalar fields, the modifier block, the event-modifier
    /// name string and the two hand trigger clause slots.</summary>
    private static void CheckJobActionSurface()
    {
        var action = new JobAction("probe_action");
        Check(action.ContentKind == "job_action", "JobAction.ContentKind is the manifest id 'job_action'");
        Check(action.Attribute == JobAttribute.Stewardship && action.AttributeCap == 2147483647 &&
              !action.Offmap,
            "JobAction defaults read the ctor's attribute 2 (stewardship) and attribute_cap 0x7fffffff");
        action.Attribute = JobAttribute.Martial;
        action.AttributeCap = 25;
        action.Offmap = true;
        action.LiegeModifier = "probe_event_modifier";
        action.Events.Add("910.1");
        action.Modifiers.Martial = 1f;
        action.Trigger = me => me.IsLanded;
        action.Potential = me => me.IsLanded;
        Check(Recorded(action, "attribute") is int and 1, "JobAction.Attribute records the enum's integer");
        Check(Recorded(action, "attribute_cap") is int and 25,
            "JobAction.AttributeCap records the int32");
        Check(Recorded(action, "offmap") is bool and true, "JobAction.Offmap records the bool");
        Check(Recorded(action, "liege_modifier") is string liege && liege == "probe_event_modifier",
            "JobAction.LiegeModifier records the event-modifier name string");
        Check(Recorded(action, "events") is string[] { Length: 1 } events && events[0] == "910.1",
            "JobAction.Events records one snapshot of the event names");
        Check(Recorded(action, "martial") is float martial && martial == 1f,
            "JobAction.Modifiers.Martial records the modifier-block float under its script key");
        Check(typeof(JobAction).GetProperty("Trigger")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(JobAction).GetProperty("Potential")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(JobAction).GetProperty("Modifiers")?.PropertyType == typeof(ModifierBlock),
            "JobAction exposes Trigger, Potential and Modifiers");
        FieldInfo? expected = typeof(JobAction).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 2,
            "JobAction carries two hand clause members");
    }

    /// <summary>The council_position surface: the scalar bag fields, the two pointer-stored
    /// trigger clauses, the two weighted score blocks and the VotingPatterns IList<string> name
    /// list (replaces the vector wholesale, sentinel on a missing name).</summary>
    private static void CheckCouncilPositionSurface()
    {
        var position = new CouncilPosition("probe_position");
        Check(position.ContentKind == "council_position",
            "CouncilPosition.ContentKind is the manifest id 'council_position'");
        Check(position.Icon == 1 && position.MayRequestLawChange,
            "CouncilPosition defaults read the ctor's icon 1 and may_request_law_change true");
        position.Icon = 4;
        position.MayRequestLawChange = false;
        position.Selection = new ScoreBlock { Factor = 2 };
        position.DefaultSelection = new ScoreBlock { Factor = 3 };
        Check(Recorded(position, "icon") is int and 4,
            "CouncilPosition.Icon records the int32");
        Check(Recorded(position, "may_request_law_change") is bool and false,
            "CouncilPosition.MayRequestLawChange records the bool");
        Check(typeof(CouncilPosition).GetProperty("Potential")?.PropertyType ==
                  typeof(Func<Character, bool>) &&
              typeof(CouncilPosition).GetProperty("WarTarget")?.PropertyType ==
                  typeof(Func<Character, bool>) &&
              typeof(CouncilPosition).GetProperty("Selection")?.PropertyType == typeof(ScoreBlock) &&
              typeof(CouncilPosition).GetProperty("DefaultSelection")?.PropertyType ==
                  typeof(ScoreBlock),
            "CouncilPosition exposes Potential, WarTarget, Selection and DefaultSelection");
        Check(typeof(CouncilPosition).GetProperty("VotingPatterns")?.PropertyType ==
                  typeof(IList<string>),
            "CouncilPosition exposes VotingPatterns as IList<string>");
        FieldInfo? expected = typeof(CouncilPosition).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 5,
            "CouncilPosition carries five hand members");
    }

    /// <summary>The trait surface: the content ctor shares the handle type, the enum types and
    /// defaults match the parser, the visibility aliases record their codes, and the two hand
    /// members (Potential and Opposites) plus the generated Order and Modifiers are present.</summary>
    private static void CheckTraitSurface()
    {
        var trait = new Trait("probe_trait");
        Check(trait.ContentKind == "trait", "Trait.ContentKind is the manifest id 'trait'");
        Check(!trait.IsValid && trait.Id == -1 && trait.Ordinal == 0,
            "a content Trait is not a valid handle: IsValid false, Id -1, Ordinal 0 placeholder");
        Check(trait.Attribute == TraitAttribute.Diplomacy && trait.Combat == TraitCombat.None &&
              trait.CanHoldTitles && trait.Customizer && trait.Hidden == TraitVisibility.Visible,
            "Trait defaults read attribute 0, combat 5 (none), can_hold_titles 1, customizer 1 and visible");

        trait.Order = 100;
        trait.Personality = true;
        trait.Attribute = TraitAttribute.Intrigue;
        trait.Combat = TraitCombat.Wedge;
        trait.Hidden = TraitVisibility.SameTrait;
        trait.HiddenFromOthers = TraitVisibility.HiddenFromOthers;
        trait.SameTraitVisibility = TraitVisibility.SameTrait;
        trait.ReligiousBranch = "catholic";
        trait.MaleInsult = "PROBE_INSULT";
        trait.ChildComplimentAdj = "PROBE_CHILD";
        trait.Potential = me => me.IsLanded;
        trait.PotentialInstall = ClauseInstall.Replace;
        trait.Opposites = new[] { "craven" };

        Check(Recorded(trait, "$order") is int and 100, "Trait.Order records $order for the ordinal append");
        Check(Recorded(trait, "personality") is bool and true,
            "Trait.Personality records the bool");
        Check(Recorded(trait, "attribute") is int and 3 && trait.Attribute == TraitAttribute.Intrigue,
            "Trait.Attribute records the enum's integer");
        Check(Recorded(trait, "combat") is int and 2 && trait.Combat == TraitCombat.Wedge,
            "Trait.Combat records the tactic enum's integer");
        Check(Recorded(trait, "hidden") is int and 1 && trait.Hidden == TraitVisibility.SameTrait,
            "Trait.Hidden records the visibility code directly");
        Check(Recorded(trait, "hidden_from_others") is int and 2 &&
              Recorded(trait, "same_trait_visibility") is int and 1,
            "the two visibility alias keys record the enum codes 2 and 1");
        Check(Recorded(trait, "religious_branch") is string branch && branch == "catholic",
            "Trait.ReligiousBranch records its string");
        Check(Recorded(trait, "male_insult") is string insult && insult == "PROBE_INSULT" &&
              Recorded(trait, "child_compliment_adj") is string child && child == "PROBE_CHILD",
            "the opinion text members (including the child alias) record their loc keys");
        Check(Recorded(trait, "opposites") is string[] { Length: 1 } opposites &&
              opposites[0] == "craven",
            "Trait.Opposites records one snapshot of the opposite names");
        Check(trait.Potential != null && trait.PotentialInstall == ClauseInstall.Replace,
            "Trait.Potential and PotentialInstall are hand members with Attach the default mode");
        Check(typeof(Trait).GetProperty("Potential")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(Trait).GetProperty("Opposites")?.PropertyType == typeof(IList<string>) &&
              typeof(Trait).GetProperty("Modifiers")?.PropertyType == typeof(ModifierBlock) &&
              typeof(Trait).GetProperty("Order")?.PropertyType == typeof(int),
            "Trait exposes Potential, Opposites, Modifiers and Order");
        FieldInfo? expected = typeof(Trait).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 2,
            "Trait carries two hand members (Potential and Opposites)");
    }

    /// <summary>The law_group and law surfaces: the law_type enum token ids, the section selector,
    /// the parent group and the scalar bag fields.</summary>
    private static void CheckSuccessionVotingSurface()
    {
        var voting = new SuccessionVoting("probe_vote");
        Check(voting.ContentKind == "succession_voting",
            "SuccessionVoting.ContentKind is the manifest id 'succession_voting'");
        FieldInfo? expected = typeof(SuccessionVoting).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static);
        Check(expected?.GetRawConstantValue() is 5,
            "SuccessionVoting carries five hand members");
        Check(typeof(SuccessionVoting).GetProperty("CandidateVoteScore")?.PropertyType ==
                  typeof(ScoreBlock) &&
              typeof(SuccessionVoting).GetProperty("ElectorSelection")?.PropertyType ==
                  typeof(ElectorSelection) &&
              typeof(SuccessionVoting).GetProperty("ElectorVoteStrength")?.PropertyType ==
                  typeof(ScoreBlock) &&
              typeof(SuccessionVoting).GetProperty("ElectorStances")?.PropertyType ==
                  typeof(IList<ElectorStance>) &&
              typeof(SuccessionVoting).GetProperty("CandidateTrigger")?.PropertyType ==
                  typeof(Func<Character, bool>),
            "SuccessionVoting exposes the weighted block, stance list and trigger members");
        var score = new ScoreBlock();
        var selection = new ElectorSelection();
        var stance = new ElectorStance();
        Check(score.Factor == 1 && selection.Factor == 1 && selection.MaxAmount == null &&
              stance.Factor == 1 && stance.Icon == 0 && stance.Name == "",
            "ScoreBlock defaults Factor 1, ElectorSelection leaves MaxAmount null and ElectorStance "
            + "starts empty");
        new ScoreBlock().Modifier.Add(new EventTimeModifier());
        Check(score.Modifier.Count == 0,
            "each ScoreBlock owns its own modifier list");
    }

    private static void CheckLawSurface()
    {
        var group = new LawGroup("probe_group");
        Check(group.ContentKind == "law_group", "LawGroup.ContentKind is the manifest id 'law_group'");
        group.LawType = LawType.Realm;
        group.LeftValue = "PROBE_LEFT";
        group.RightValue = "PROBE_RIGHT";
        group.SliderSprite = "GFX_law_default";
        group.AllowedForCouncillors = true;
        Check(Recorded(group, "law_type") is int and 11170,
            "LawGroup.LawType records the RHS token id 0x2ba2, not 0/1/2");
        Check(Recorded(group, "allowed_for_councillors") is bool and true,
            "LawGroup.AllowedForCouncillors records the councillor boolean");
        Check(group.LawType == LawType.Realm && group.LeftValue == "PROBE_LEFT",
            "LawGroup reads its recorded values back");

        var law = new Law("probe_law");
        Check(law.ContentKind == "law", "Law.ContentKind is the manifest id 'law'");
        law.Section = LawSection.SuccessionLaws;
        law.Group = "probe_group";
        law.ShowAsTitle = true;
        law.Major = true;
        law.Icon = 3;
        law.OnlyRulers = 1;
        Check(Recorded(law, "section") is int and 1,
            "Law.Section records the section selector integer for the ctor");
        Check(Recorded(law, "group") is string groupName && groupName == "probe_group",
            "Law.Group records the law_group parent name");
        Check(Recorded(law, "icon") is int and 3 && law.Icon == 3,
            "Law.Icon records the int32 at +0x340");
        Check(Recorded(law, "only_rulers") is int and 1,
            "Law.OnlyRulers records the mode word");
        Check(law.Section == LawSection.SuccessionLaws && law.Group == "probe_group",
            "Law reads the section and group back");
        Check(typeof(Law).GetProperty("DefaultSelection")?.PropertyType == typeof(DecisionScore),
            "Law.DefaultSelection is a DecisionScore hand member, not the generated byte");
        Check(typeof(Law).GetProperty("Potential")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(Law).GetProperty("Allow")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(Law).GetProperty("Effect")?.PropertyType == typeof(Action<Character>) &&
              typeof(Law).GetProperty("AiWillDo")?.PropertyType == typeof(DecisionScore) &&
              typeof(Law).GetProperty("AiAcceptance")?.PropertyType == typeof(AcceptanceScore),
            "Law's clause and weighted members carry their delegate and score types");
        FieldInfo? expected = typeof(Law).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 15,
            "Law carries fifteen hand members");
    }

    /// <summary>The cb_type surface: the corrected name key (TitleKey) and Title/Description
    /// fallback, the scalar/string/enum bag fields, the five trigger clauses, eighteen effect
    /// blocks and five float-factor weighted blocks as hand members, and the removed File/Sprites names.</summary>
    private static void CheckCbTypeSurface()
    {
        var cb = new CbType("claim");
        Check(cb.ContentKind == "cb_type", "CbType.ContentKind is the manifest id 'cb_type'");
        Check(cb.Title == "claim" && cb.Description == "claim_desc",
            "CbType.Title and Description fall back to the block name when no name key is set");
        cb.TitleKey = "CB_NAME_CLAIM";
        Check(cb.Title == "CB_NAME_CLAIM" && cb.Description == "CB_NAME_CLAIM_desc",
            "CbType.Title and Description read the script name key when set");
        Check(Recorded(cb, "name") is string title && title == "CB_NAME_CLAIM",
            "CbType.TitleKey records the script name key as 'name'");
        cb.Sprite = 2;
        cb.TruceDays = 365;
        cb.IsPermanent = true;
        cb.CheckDeJureTier = CbDeJureTier.Duke;
        cb.InfamyModifier = 0.85;
        Check(Recorded(cb, "sprite") is int sprite && sprite == 2 &&
              Recorded(cb, "truce_days") is int truce && truce == 365 &&
              Recorded(cb, "is_permanent") is bool permanent && permanent &&
              Recorded(cb, "check_de_jure_tier") is int tier && tier == 3,
            "CbType records Sprite, TruceDays, IsPermanent and the CheckDeJureTier enum value");
        Check(Recorded(cb, "infamy_modifier") is int infamy && infamy == 850,
            "CbType.InfamyModifier is script units and records millis (0.85 -> 850)");
        Check(typeof(CbType).GetProperty("TitleKey")?.PropertyType == typeof(string) &&
              typeof(CbType).GetProperty("Sprite")?.PropertyType == typeof(int) &&
              typeof(CbType).GetProperty("CheckDeJureTier")?.PropertyType == typeof(CbDeJureTier),
            "CbType carries TitleKey, Sprite and CheckDeJureTier as typed members");
        Check(typeof(CbType).GetProperty("File") is null &&
              typeof(CbType).GetProperty("Sprites") is null &&
              typeof(CbType).GetProperty("ThirdPartyPortrait") is null,
            "CbType carries no File, Sprites or ThirdPartyPortrait property");
        Check(typeof(CbType).GetProperty("IsValid")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(CbType).GetProperty("CanUseTitle")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(CbType).GetProperty("OnAdd")?.PropertyType == typeof(Action<Character>) &&
              typeof(CbType).GetProperty("OnInvalidationPosttitle")?.PropertyType == typeof(Action<Character>),
            "CbType exposes the embedded trigger and effect clauses as delegate members");
        Check(typeof(CbType).GetProperty("AttackerAiVictoryWorth")?.PropertyType == typeof(FloatScoreBlock) &&
              typeof(CbType).GetProperty("AiWillDo")?.PropertyType == typeof(FloatScoreBlock) &&
              typeof(FloatScoreBlock).GetProperty("Factor")?.PropertyType == typeof(float),
            "CbType exposes the five float-factor weighted blocks as FloatScoreBlock members");
        FieldInfo? expected = typeof(CbType).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 28,
            "CbType carries twenty-eight hand members (5 triggers, 18 effects, 5 weighted blocks)");
    }

    /// <summary>The mercenary surface: the x1000 script-unit composition members, the raw
    /// num_subunits int, the special-troop name/count pair, and the removed Father/File names.</summary>
    private static void CheckMercenarySurface()
    {
        var merc = new Mercenary("probe_merc");
        Check(merc.ContentKind == "mercenary", "Mercenary.ContentKind is the manifest id 'mercenary'");
        Check(merc.Name == "probe_merc", "Mercenary.Name is the block identity");
        merc.LevySize = 4;
        merc.LightInfantry = 1.5;
        merc.HeavyInfantry = 3;
        merc.Pikemen = 500;
        merc.LightCavalry = 0.5;
        merc.Knights = 0.2;
        merc.Archers = 300;
        merc.Galleys = 50;
        merc.NumSubunits = 4;
        merc.SpecialTroop = "horse_archers";
        merc.SpecialTroopCount = 1.5;
        Check(Recorded(merc, "levy_size") is int levy && levy == 4000 &&
              Recorded(merc, "light_infantry") is int light && light == 1500 &&
              Recorded(merc, "heavy_infantry") is int heavy && heavy == 3000 &&
              Recorded(merc, "pikemen") is int pike && pike == 500000 &&
              Recorded(merc, "light_cavalry") is int cav && cav == 500 &&
              Recorded(merc, "knights") is int knights && knights == 200 &&
              Recorded(merc, "archers") is int archers && archers == 300000 &&
              Recorded(merc, "galleys") is int galleys && galleys == 50000 &&
              Recorded(merc, "num_subunits") is int subunits && subunits == 4 &&
              Recorded(merc, "special_troop") is string troop && troop == "horse_archers" &&
              Recorded(merc, "special_troop_count") is int troopCount && troopCount == 1500,
            "Mercenary records x1000 script units, raw num_subunits, the special-troop name and its x1000 count");
        Check(merc.LevySize == 4 && merc.Pikemen == 500 && merc.SpecialTroop == "horse_archers",
            "Mercenary reads the script-unit values back");
        Check(typeof(Mercenary).GetProperty("LevySize")?.PropertyType == typeof(double) &&
              typeof(Mercenary).GetProperty("LightInfantry")?.PropertyType == typeof(double) &&
              typeof(Mercenary).GetProperty("Galleys")?.PropertyType == typeof(double) &&
              typeof(Mercenary).GetProperty("NumSubunits")?.PropertyType == typeof(int) &&
              typeof(Mercenary).GetProperty("SpecialTroop")?.PropertyType == typeof(string) &&
              typeof(Mercenary).GetProperty("SpecialTroopCount")?.PropertyType == typeof(double),
            "Mercenary carries the composition members as double (x1000), NumSubunits int and the special-troop pair");
        Check(typeof(Mercenary).GetProperty("Father") is null &&
              typeof(Mercenary).GetProperty("File") is null,
            "Mercenary carries no Father or File property (the name is the identity surface)");
        FieldInfo? expected = typeof(Mercenary).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 0,
            "Mercenary carries no hand members");
    }

    /// <summary>The government surface: the five section flags, the bit-packed flags as bool, the
    /// holding/tier name lists, the three named modifier blocks, the inherited base clauses and
    /// the refused offmap_power field.</summary>
    private static void CheckGovernmentSurface()
    {
        var gov = new Government("probe_gov");
        Check(gov.ContentKind == "government" && gov.Name == "probe_gov",
            "Government.ContentKind is the manifest id 'government' and Name is the block identity");
        gov.Section = GovernmentSection.Republic;
        Check(Recorded(gov, "feudal") is bool feudal && !feudal &&
              Recorded(gov, "republic") is bool republic && republic &&
              Recorded(gov, "theocracy") is bool theocracy && !theocracy &&
              Recorded(gov, "tribal") is bool tribal && !tribal &&
              Recorded(gov, "nomadic") is bool nomadic && !nomadic,
            "Government.Section records the five ctor section flags with one true");
        gov.AllowLooting = true;
        gov.AllowsMatrilinealMarriage = false;
        Check(gov.CanBuildHoldings,
            "Government.CanBuildHoldings defaults true from the four build-holding bits");
        gov.CanBuildCastle = false;
        Check(!gov.CanBuildHoldings,
            "Government.CanBuildHoldings derives false when one of the four bits is false");
        gov.CanBuildHoldings = false;
        Check(Recorded(gov, "allow_looting") is bool looting && looting &&
              Recorded(gov, "allows_matrilineal_marriage") is bool matrilineal && !matrilineal &&
              Recorded(gov, "can_build_holdings") is bool holdings && !holdings,
            "the bit-packed flags record bool values for the bit writer");
        gov.PreferredHoldings.Add("castle");
        gov.FreeRevokeOnTiers.Add("duke");
        Check(Recorded(gov, "preferred_holdings") is string[] preferred && preferred.Length == 1 &&
              preferred[0] == "castle" &&
              Recorded(gov, "free_revoke_on_tiers") is string[] tiers && tiers.Length == 1 &&
              tiers[0] == "duke",
            "the holding and tier lists record holding/tier names");
        gov.UnitModifier.Martial = 1.5f;
        gov.CharacterModifier.Martial = 0.25f;
        Check(Recorded(gov, "unit_modifier.martial") is float unit && unit == 1.5f &&
              Recorded(gov, "character_modifier.martial") is float character && character == 0.25f,
            "the three named modifier blocks record prefixed keys");
        gov.Potential = me => true;
        gov.Allow = me => true;
        gov.Effect = me => { };
        Check(gov.Potential != null && gov.Allow != null && gov.Effect != null,
            "the inherited base clauses are hand delegate members");
        gov.OffmapPower = "offmap_china";
        Check(Recorded(gov, "offmap_power") is string power && power == "offmap_china",
            "OffmapPower is a string member (the native writer refuses it first cut)");
        Check(typeof(Government).GetProperty("AllowLooting")?.PropertyType == typeof(bool) &&
              typeof(Government).GetProperty("Aggression")?.PropertyType == typeof(double) &&
              typeof(Government).GetProperty("PreferredHoldings")?.PropertyType ==
                  typeof(IList<string>) &&
              typeof(Government).GetProperty("CharacterModifier")?.PropertyType ==
                  typeof(ModifierBlock),
            "Government exposes bool flags, x1000 double scalars, name lists and ModifierBlocks");
        FieldInfo? expected = typeof(Government).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 66,
            "Government carries 66 hand members");
    }

    /// <summary>The retinue_subunit surface: the enum types/amounts, the Q15 cost members, the shared
    /// cost-flag booleans, the special-troop name, the embedded modifier block and the potential clause.</summary>
    private static void CheckRetinueSubunitSurface()
    {
        var retinue = new RetinueSubunit("probe_ret");
        Check(retinue.ContentKind == "retinue_subunit" && retinue.Name == "probe_ret",
            "RetinueSubunit.ContentKind is the manifest id 'retinue_subunit' and Name is the block identity");
        retinue.FirstType = RetinueUnitType.HeavyInfantry;
        retinue.FirstAmount = 150;
        retinue.SecondType = RetinueUnitType.Archers;
        retinue.SecondAmount = 50;
        retinue.HireCost = 75;
        retinue.MaintenanceMultiplier = 0.75;
        retinue.CostsPrestige = true;
        retinue.SpecialTroops = "horse_archers";
        retinue.Modifiers.Martial = 0.2f;
        retinue.Potential = me => true;
        Check(Recorded(retinue, "first_type") is int firstType && firstType == (int)RetinueUnitType.HeavyInfantry &&
              Recorded(retinue, "second_type") is int secondType && secondType == (int)RetinueUnitType.Archers &&
              Recorded(retinue, "first_amount") is int firstAmount && firstAmount == 150 &&
              Recorded(retinue, "second_amount") is int secondAmount && secondAmount == 50 &&
              Recorded(retinue, "hire_cost") is long hire && hire == 75L * 0x8000 &&
              Recorded(retinue, "maintenance_multiplier") is long maintenance && maintenance == 0x8000L * 3 / 4 &&
              Recorded(retinue, "costs_prestige") is bool prestige && prestige &&
              Recorded(retinue, "special_troops") is string special && special == "horse_archers" &&
              Recorded(retinue, "martial") is float martial && martial == 0.2f &&
              retinue.Potential != null,
            "RetinueSubunit records the enum types, amounts, Q15 costs, cost flag, special-troop name, modifier key and potential clause");
        Check(retinue.FirstType == RetinueUnitType.HeavyInfantry &&
              retinue.SecondType == RetinueUnitType.Archers &&
              retinue.FirstAmount == 150 && retinue.SecondAmount == 50 &&
              retinue.HireCost == 75 && retinue.MaintenanceMultiplier == 0.75 &&
              retinue.CostsPrestige && !retinue.CostsPiety &&
              retinue.SpecialTroops == "horse_archers",
            "RetinueSubunit reads the script-unit values back");
        Check(typeof(RetinueSubunit).GetProperty("FirstType")?.PropertyType == typeof(RetinueUnitType) &&
              typeof(RetinueSubunit).GetProperty("HireCost")?.PropertyType == typeof(double) &&
              typeof(RetinueSubunit).GetProperty("MaintenanceMultiplier")?.PropertyType == typeof(double) &&
              typeof(RetinueSubunit).GetProperty("CostsPrestige")?.PropertyType == typeof(bool) &&
              typeof(RetinueSubunit).GetProperty("CostsPiety")?.PropertyType == typeof(bool) &&
              typeof(RetinueSubunit).GetProperty("SpecialTroops")?.PropertyType == typeof(string) &&
              typeof(RetinueSubunit).GetProperty("Modifiers")?.PropertyType == typeof(ModifierBlock) &&
              typeof(RetinueSubunit).GetProperty("Potential")?.PropertyType == typeof(Func<Character, bool>),
            "RetinueSubunit exposes enum types, Q15 doubles, bool cost flags, the special-troop name, Modifiers and Potential");
        FieldInfo? expected = typeof(RetinueSubunit).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 3,
            "RetinueSubunit carries three hand members (CostsPiety, CostsPrestige, Potential)");
    }

    /// <summary>The wonder and wonder_upgrade surfaces: the bag fields, the create-only lists, the
    /// clauses and the named modifier blocks.</summary>
    private static void CheckWonderSurface()
    {
        var wonder = new Wonder("probe_wonder");
        Check(wonder.ContentKind == "wonder" && wonder.Name == "probe_wonder" &&
              typeof(Wonder).GetProperty("Order") is null,
            "Wonder.ContentKind is 'wonder', Name is the block identity and a name-saved wonder has no Order");
        wonder.Picture = "GFX_probe";
        wonder.Model = "probe_model";
        wonder.DefaultPictureStage = 3;
        wonder.IsInWater = true;
        wonder.AllowCoastal = true;
        wonder.AllowConstruction = false;
        wonder.ShowModel = false;
        wonder.Flags.Add("holy_building");
        wonder.AvailableUpgrades.Add("upgrade_roads");
        wonder.Potential = me => true;
        wonder.Active = me => true;
        Check(Recorded(wonder, "picture") is string picture && picture == "GFX_probe" &&
              Recorded(wonder, "model") is string model && model == "probe_model" &&
              Recorded(wonder, "default_picture_stage") is int stage && stage == 3 &&
              Recorded(wonder, "is_in_water") is bool water && water &&
              Recorded(wonder, "allow_coastal") is bool coastal && coastal &&
              Recorded(wonder, "allow_construction") is bool construction && !construction &&
              Recorded(wonder, "show_model") is bool show && !show &&
              Recorded(wonder, "flags") is string[] flags && flags.Length == 1 && flags[0] == "holy_building" &&
              Recorded(wonder, "available_upgrades") is string[] upgrades && upgrades.Length == 1 &&
              upgrades[0] == "upgrade_roads" &&
              wonder.Potential != null && wonder.Active != null,
            "Wonder records its strings, scalars, flags list, upgrade list and clauses");
        Check(typeof(Wonder).GetProperty("DefaultPictureStage")?.PropertyType == typeof(int) &&
              typeof(Wonder).GetProperty("Flags")?.PropertyType == typeof(IList<string>) &&
              typeof(Wonder).GetProperty("AvailableUpgrades")?.PropertyType == typeof(IList<string>) &&
              typeof(Wonder).GetProperty("Potential")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(Wonder).GetProperty("Active")?.PropertyType == typeof(Func<Character, bool>),
            "Wonder exposes the picture-stage int, the two lists and the two clause members");
        FieldInfo? wonderHand = typeof(Wonder).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(wonderHand is not null && (int)wonderHand.GetRawConstantValue()! == 4,
            "Wonder carries four hand members (Active, AvailableUpgrades, Flags, Potential)");

        var upgrade = new WonderUpgrade("probe_upgrade");
        upgrade.Picture = "GFX_upgrade";
        upgrade.BuildTime = 30;
        upgrade.GoldCostFlat = 450;
        upgrade.GoldCostTicking = 1.5;
        upgrade.ShowInHistory = false;
        upgrade.Flags.Add("is_plural");
        upgrade.Allow = me => true;
        upgrade.Potential = me => true;
        upgrade.Active = me => true;
        upgrade.AiWillDo = new ScoreBlock { Factor = 2 };
        upgrade.LocalModifier.Martial = 0.25f;
        upgrade.OwnerModifier.Martial = 0.5f;
        Check(Recorded(upgrade, "picture") is string upgradePicture && upgradePicture == "GFX_upgrade" &&
              Recorded(upgrade, "build_time") is int buildTime && buildTime == 30 &&
              Recorded(upgrade, "gold_cost_flat") is int flat && flat == 450000 &&
              Recorded(upgrade, "gold_cost_ticking") is int ticking && ticking == 1500 &&
              Recorded(upgrade, "show_in_history") is bool history && !history &&
              Recorded(upgrade, "flags") is string[] upgradeFlags && upgradeFlags.Length == 1 &&
              Recorded(upgrade, "local_modifier.martial") is float local && local == 0.25f &&
              Recorded(upgrade, "owner_modifier.martial") is float owner && owner == 0.5f,
            "WonderUpgrade records picture, build_time, milli gold costs, show_in_history, flags and the two prefixed modifier blocks");
        Check(upgrade.GoldCostFlat == 450 && upgrade.GoldCostTicking == 1.5 &&
              upgrade.Allow != null && upgrade.Potential != null && upgrade.Active != null &&
              upgrade.AiWillDo != null,
            "WonderUpgrade reads the script-unit costs back and holds the three clauses and the score block");
        FieldInfo? upgradeHand = typeof(WonderUpgrade).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(upgradeHand is not null && (int)upgradeHand.GetRawConstantValue()! == 7,
            "WonderUpgrade carries seven hand members (Active, AiWillDo, Allow, Flags, LocalModifier, OwnerModifier, Potential)");
    }

    /// <summary>The trade_route and offmap power/policy/status surfaces: the milli scalars,
    /// the IList<int> start list, the token-key display name, the flag/policy lists and clauses.</summary>
    private static void CheckTradeRouteOffmapSurface()
    {
        var route = new TradeRoute("probe_route");
        route.Wealth = 7.5;
        route.WealthChange = 3;
        route.Multiplier = 1.25;
        route.Start.Add(811);
        route.TradePostDisplayTrigger = me => true;
        Check(route.ContentKind == "trade_route" &&
              Recorded(route, "wealth") is int wealth && wealth == 7500 &&
              Recorded(route, "wealth_change") is int change && change == 3000 &&
              Recorded(route, "multiplier") is int multiplier && multiplier == 1250 &&
              Recorded(route, "start") is int[] start && start.Length == 1 && start[0] == 811 &&
              route.TradePostDisplayTrigger != null,
            "TradeRoute records milli scalars, the int start list and the display-trigger clause");
        Check(typeof(TradeRoute).GetProperty("Start")?.PropertyType == typeof(IList<int>) &&
              typeof(TradeRoute).GetProperty("Modifiers")?.PropertyType == typeof(ModifierBlock),
            "TradeRoute exposes Start as IList<int> and the +0x50 Modifiers block");

        var power = new OffmapPower("probe_power");
        power.DisplayName = "probe_china";
        power.WindowName = "probe_window";
        power.CurrencyGain = "monthly_grace";
        power.BeginningOfHistory = "618.6.18";
        power.Tier = 4;
        power.Policies.Add("china_open");
        power.DisplayTrigger = me => true;
        Check(power.ContentKind == "offmap_power" && power.Title == "probe_china" &&
              Recorded(power, "name") is string name && name == "probe_china" &&
              Recorded(power, "policies") is string[] policies && policies.Length == 1 &&
              policies[0] == "china_open" &&
              typeof(OffmapPower).GetProperty("File") is null &&
              typeof(OffmapPower).GetProperty("Policies")?.PropertyType == typeof(IList<string>) &&
              typeof(OffmapPower).GetProperty("DisplayTrigger")?.PropertyType == typeof(Func<Character, bool>),
            "OffmapPower reads the display name, has no bogus File member, and exposes the policies list and clauses");

        var policy = new OffmapPolicy("probe_policy");
        policy.Frame = 2;
        policy.StaticModifierCap = 5;
        policy.Flags.Add("disallow_interactions");
        policy.IsVisible = me => true;
        Check(policy.ContentKind == "offmap_policy" &&
              Recorded(policy, "frame") is int frame && frame == 2 &&
              Recorded(policy, "static_modifier_cap") is int cap && cap == 5 &&
              Recorded(policy, "flags") is string[] flags && flags.Length == 1 &&
              typeof(OffmapPolicy).GetProperty("Flags")?.PropertyType == typeof(IList<string>) &&
              typeof(OffmapPolicy).GetProperty("IsVisible")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(OffmapPolicy).GetProperty("Modifiers")?.PropertyType == typeof(ModifierBlock),
            "OffmapPolicy records frame, static_modifier_cap, flags and the is_visible clause with Modifiers");
        var status = new OffmapStatus("probe_status");
        status.Frame = 3;
        status.Flags.Add("disallow_troops");
        Check(status.ContentKind == "offmap_status" && status.Title == "probe_status" &&
              status.Description == "probe_status_desc" &&
              Recorded(status, "frame") is int statusFrame && statusFrame == 3 &&
              typeof(OffmapStatus).GetProperty("Flags")?.PropertyType == typeof(IList<string>),
            "OffmapStatus records frame and flags with the name-derived loc keys");
        Check(typeof(TradeRoute).GetConstructor(Type.EmptyTypes) is not null &&
              typeof(ICk2Net).GetMethod("Wonder") is not null &&
              typeof(ICk2Net).GetMethod("TradeRoute") is not null &&
              typeof(ICk2Net).GetMethod("OffmapPower") is not null &&
              typeof(ICk2Net).GetMethod("OffmapPolicy") is not null &&
              typeof(ICk2Net).GetMethod("OffmapStatus") is not null,
            "ICk2Net carries the Wonder/TradeRoute/OffmapPower/OffmapPolicy/OffmapStatus declaration methods");
    }

    /// <summary>The artifact and bloodline surfaces: the name-saved definitions, the shared
    /// modifier block, the flag lists, the token-id slot, the inheritance enum and the clauses.</summary>
    private static void CheckArtifactBloodlineSurface()
    {
        var artifact = new Artifact("probe_artifact");
        Check(artifact.ContentKind == "artifact" && artifact.Name == "probe_artifact" &&
              artifact.Title == "probe_artifact" && artifact.Description == "probe_artifact_desc" &&
              typeof(Artifact).GetProperty("Order") is null,
            "Artifact.ContentKind is 'artifact', the loc keys derive from the name and a name-saved artifact has no Order");
        artifact.Picture = "GFX_probe_artifact";
        artifact.Quality = 3;
        artifact.Slot = "weapon";
        artifact.Stacking = false;
        artifact.History = false;
        artifact.Indestructible = true;
        artifact.StaticModifierCap = 5;
        artifact.Flags.Add("unique");
        artifact.IsVisible = me => true;
        artifact.Active = me => true;
        artifact.AllowedGift = me => true;
        artifact.Modifiers.Martial = 1.5f;
        Check(Recorded(artifact, "picture") is string picture && picture == "GFX_probe_artifact" &&
              Recorded(artifact, "quality") is int quality && quality == 3 &&
              Recorded(artifact, "slot") is string slot && slot == "weapon" &&
              Recorded(artifact, "stacking") is bool stacking && !stacking &&
              Recorded(artifact, "history") is bool history && !history &&
              Recorded(artifact, "indestructible") is bool indestructible && indestructible &&
              Recorded(artifact, "static_modifier_cap") is int cap && cap == 5 &&
              Recorded(artifact, "flags") is string[] flags && flags.Length == 1 && flags[0] == "unique" &&
              Recorded(artifact, "martial") is float martial && martial == 1.5f &&
              artifact.IsVisible != null && artifact.Active != null && artifact.AllowedGift != null,
            "Artifact records its fields, flags list, clauses and the shared modifier block");
        Check(typeof(Artifact).GetProperty("Picture")?.PropertyType == typeof(string) &&
              typeof(Artifact).GetProperty("Quality")?.PropertyType == typeof(int) &&
              typeof(Artifact).GetProperty("Slot")?.PropertyType == typeof(string) &&
              typeof(Artifact).GetProperty("Flags")?.PropertyType == typeof(IList<string>) &&
              typeof(Artifact).GetProperty("IsVisible")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(Artifact).GetProperty("Active")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(Artifact).GetProperty("AllowedGift")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(Artifact).GetProperty("Modifiers")?.PropertyType == typeof(ModifierBlock),
            "Artifact exposes the string slot key, flags list, three clauses and Modifiers");
        FieldInfo? artifactHand = typeof(Artifact).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(artifactHand is not null && (int)artifactHand.GetRawConstantValue()! == 4,
            "Artifact carries four hand members (Active, AllowedGift, Flags, IsVisible)");

        var bloodline = new Bloodline("probe_bloodline");
        Check(bloodline.ContentKind == "bloodline" && bloodline.Name == "probe_bloodline" &&
              bloodline.Title == "probe_bloodline" && bloodline.Description == "probe_bloodline_desc" &&
              typeof(Bloodline).GetProperty("Order") is null,
            "Bloodline.ContentKind is 'bloodline', the loc keys derive from the name and a name-saved bloodline has no Order");
        bloodline.Picture = "GFX_probe_bloodline";
        bloodline.Stacking = false;
        bloodline.AllowBastards = true;
        bloodline.MatrilinealOverride = false;
        bloodline.Inheritance = BloodlineInheritance.Patrilineal;
        bloodline.Flags.Add("historical_bloodline");
        bloodline.Active = me => true;
        bloodline.Modifiers.CombatRating = 5f;
        Check(Recorded(bloodline, "picture") is string bPicture && bPicture == "GFX_probe_bloodline" &&
              Recorded(bloodline, "stacking") is bool bStacking && !bStacking &&
              Recorded(bloodline, "allow_bastards") is bool allow && allow &&
              Recorded(bloodline, "matrilineal_override") is bool matri && !matri &&
              Recorded(bloodline, "inheritance") is int inheritance && inheritance == (int)BloodlineInheritance.Patrilineal &&
              Recorded(bloodline, "flags") is string[] bFlags && bFlags.Length == 1 && bFlags[0] == "historical_bloodline" &&
              Recorded(bloodline, "combat_rating") is float combat && combat == 5f &&
              bloodline.Active != null &&
              bloodline.Inheritance == BloodlineInheritance.Patrilineal,
            "Bloodline records its fields, inheritance enum, flags list, active clause and the shared modifier block");
        Check(typeof(Bloodline).GetProperty("Inheritance")?.PropertyType == typeof(BloodlineInheritance) &&
              typeof(Bloodline).GetProperty("Flags")?.PropertyType == typeof(IList<string>) &&
              typeof(Bloodline).GetProperty("Active")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(Bloodline).GetProperty("Modifiers")?.PropertyType == typeof(ModifierBlock),
            "Bloodline exposes the inheritance enum, flags list, active clause and Modifiers");
        FieldInfo? bloodlineHand = typeof(Bloodline).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(bloodlineHand is not null && (int)bloodlineHand.GetRawConstantValue()! == 2,
            "Bloodline carries two hand members (Active, Flags)");
        Check(typeof(ICk2Net).GetMethod("Artifact") is not null &&
              typeof(ICk2Net).GetMethod("Bloodline") is not null,
            "ICk2Net carries the Artifact and Bloodline declaration methods");
    }

    /// <summary>The council_voting surface: icon, the pattern_type enum and the keyed trigger map.</summary>
    private static void CheckCouncilVotingSurface()
    {
        var voting = new CouncilVoting("loyalist_pattern_for");
        Check(voting.ContentKind == "council_voting" && voting.Name == "loyalist_pattern_for" &&
              voting.Title == "loyalist_pattern_for" && voting.Description == "loyalist_pattern_for_desc" &&
              typeof(CouncilVoting).GetProperty("Order") is null,
            "CouncilVoting.ContentKind is 'council_voting', the loc keys derive from the name and it has no Order");
        Check(voting.Icon == 1 && (int)voting.PatternType == 3,
            "CouncilVoting defaults read icon 1 and pattern_type 3 (unset)");
        voting.Icon = 4;
        voting.PatternType = PatternType.Against;
        voting.Triggers.Add(new CouncilVotingTrigger { Name = "default", Trigger = me => true });
        Check(Recorded(voting, "icon") is int icon && icon == 4 &&
              Recorded(voting, "pattern_type") is int pattern && pattern == (int)PatternType.Against &&
              voting.Triggers.Count == 1 && voting.Triggers[0].Name == "default" &&
              voting.Triggers[0].Trigger != null,
            "CouncilVoting records icon, the pattern_type enum and the Triggers map entries");
        Check(typeof(CouncilVoting).GetProperty("Icon")?.PropertyType == typeof(int) &&
              typeof(CouncilVoting).GetProperty("PatternType")?.PropertyType == typeof(PatternType) &&
              typeof(CouncilVoting).GetProperty("Triggers")?.PropertyType ==
                  typeof(IList<CouncilVotingTrigger>),
            "CouncilVoting exposes int Icon, PatternType PatternType and IList<CouncilVotingTrigger> Triggers");
        FieldInfo? hand = typeof(CouncilVoting).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(hand is not null && (int)hand.GetRawConstantValue()! == 1,
            "CouncilVoting carries one hand member (Triggers)");
        Check(typeof(ICk2Net).GetMethod("CouncilVoting") is not null,
            "ICk2Net carries the CouncilVoting declaration method");
    }

    /// <summary>The objective and execution_method surfaces: the ordinal-saved objective with
    /// its shared modifier block, enum type, trait lists, weighted blocks and clauses, and the
    /// nameless append-only execution_method.</summary>
    private static void CheckObjectiveExecutionSurface()
    {
        var objective = new Objective("plot_probe");
        Check(objective.ContentKind == "objective" && objective.Name == "plot_probe" &&
              objective.Title == "plot_probe" && objective.Description == "plot_probe_desc",
            "Objective.ContentKind is 'objective' and the loc keys derive from the name");
        objective.Order = 7;
        objective.Type = ObjectiveType.LiegeTitles;
        objective.WarningLevel = 0.7;
        objective.Exclusive = true;
        objective.IsJobAmbition = true;
        objective.DiplomacyIcon = "GFX_probe";
        objective.PotentialTraits.Add("brave");
        objective.GoodTraits.Add("genius");
        objective.BadTraits.Add("lunatic");
        objective.Chance = new ScoreBlock { Factor = 2 };
        objective.Membership = new ScoreBlock { Factor = 3 };
        objective.Abort = me => true;
        objective.Potential = me => true;
        objective.TargetPotential = me => true;
        objective.Allow = me => true;
        objective.AllowJoin = me => true;
        objective.PlayerAllow = me => true;
        objective.Success = me => true;
        objective.SocietyPlot = me => true;
        objective.Effect = me => { };
        objective.AbortEffect = me => { };
        objective.CreationEffect = me => { };
        objective.Modifiers.Martial = 1.5f;
        Check(Recorded(objective, "type") is int typeValue &&
              typeValue == (int)ObjectiveType.LiegeTitles &&
              Recorded(objective, "warning_level") is int warning && warning == 700 &&
              Recorded(objective, "exclusive") is bool exclusive && exclusive &&
              Recorded(objective, "is_job_ambition") is bool job && job &&
              Recorded(objective, "diplomacy_icon") is string icon && icon == "GFX_probe" &&
              Recorded(objective, "potential_traits") is string[] potential &&
              potential.Length == 1 && potential[0] == "brave" &&
              Recorded(objective, "good_traits") is string[] good && good.Length == 1 &&
              Recorded(objective, "bad_traits") is string[] bad && bad.Length == 1 &&
              Recorded(objective, "martial") is float martial && martial == 1.5f,
            "Objective records the enum type, milli warning_level, bools, strings, the three trait lists and the shared modifier block");
        Check(typeof(Objective).GetProperty("Type")?.PropertyType == typeof(ObjectiveType) &&
              typeof(Objective).GetProperty("WarningLevel")?.PropertyType == typeof(double) &&
              typeof(Objective).GetProperty("PotentialTraits")?.PropertyType == typeof(IList<string>) &&
              typeof(Objective).GetProperty("Chance")?.PropertyType == typeof(ScoreBlock) &&
              typeof(Objective).GetProperty("Membership")?.PropertyType == typeof(ScoreBlock) &&
              typeof(Objective).GetProperty("Abort")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(Objective).GetProperty("Effect")?.PropertyType == typeof(Action<Character>) &&
              typeof(Objective).GetProperty("Modifiers")?.PropertyType == typeof(ModifierBlock),
            "Objective exposes the type enum, milli warning_level, trait lists, weighted blocks, clauses and Modifiers");
        FieldInfo? objectiveHand = typeof(Objective).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(objectiveHand is not null && (int)objectiveHand.GetRawConstantValue()! == 16,
            "Objective carries sixteen hand members (3 trait lists, 2 weighted blocks, 11 clauses)");
        Check(typeof(Objective).GetProperty("Order") is not null,
            "Objective carries the set-only Order (save form ordinal)");

        var method = new ExecutionMethod();
        Check(method.ContentKind == "execution_method" && typeof(ExecutionMethod).GetProperty("Name") is null &&
              typeof(ExecutionMethod).GetProperty("Order") is null,
            "ExecutionMethod.ContentKind is 'execution_method' and it has no Name or Order");
        method.Death = "death_execution_crushing";
        method.Trigger = me => true;
        method.WeightMultiplier = new ScoreBlock { Factor = 4 };
        method.ExtraEffect = me => { };
        Check(Recorded(method, "death") is string death && death == "death_execution_crushing" &&
              method.WeightMultiplier is { Factor: 4 } &&
              method.Trigger != null && method.ExtraEffect != null,
            "ExecutionMethod records the death token, the weight block and both clauses");
        Check(typeof(ExecutionMethod).GetProperty("Death")?.PropertyType == typeof(string) &&
              typeof(ExecutionMethod).GetProperty("Trigger")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(ExecutionMethod).GetProperty("WeightMultiplier")?.PropertyType == typeof(ScoreBlock) &&
              typeof(ExecutionMethod).GetProperty("ExtraEffect")?.PropertyType == typeof(Action<Character>),
            "ExecutionMethod exposes the string death token, trigger, weighted block and extra_effect");
        FieldInfo? methodHand = typeof(ExecutionMethod).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(methodHand is not null && (int)methodHand.GetRawConstantValue()! == 3,
            "ExecutionMethod carries three hand members (ExtraEffect, Trigger, WeightMultiplier)");
        Check(typeof(ICk2Net).GetMethod("Objective") is not null &&
              typeof(ICk2Net).GetMethod("ExecutionMethod") is not null,
            "ICk2Net carries the Objective and ExecutionMethod declaration methods");
    }

    /// <summary>The modify-only holding_type surface: the fixed-slot name loc keys, the trigger
    /// clause hand member and the Replace mode default.</summary>
    private static void CheckHoldingTypeSurface()
    {
        var holding = new HoldingType("tribal");
        Check(holding.ContentKind == "holding_type" && holding.Name == "tribal" &&
              holding.Title == "tribal" && holding.Description == "tribal_desc",
            "HoldingType.ContentKind is the manifest id 'holding_type' and the loc keys derive from the slot name");
        Check(holding.Trigger == null && holding.TriggerInstall == ClauseInstall.Replace,
            "HoldingType.Trigger defaults to null and TriggerInstall defaults to Replace");
        holding.Trigger = me => me.IsLanded;
        holding.TriggerInstall = ClauseInstall.Attach;
        Check(holding.Trigger != null && holding.TriggerInstall == ClauseInstall.Attach &&
              holding.Values.Count == 0,
            "HoldingType.Trigger and TriggerInstall are hand members and record nothing in the field bag");
        Check(typeof(HoldingType).GetProperty("Trigger")?.PropertyType == typeof(Func<Character, bool>) &&
              typeof(HoldingType).GetProperty("TriggerInstall")?.PropertyType == typeof(ClauseInstall),
            "HoldingType exposes Trigger and TriggerInstall");
        FieldInfo? expected = typeof(HoldingType).GetField("kExpectedHandMembers",
            BindingFlags.NonPublic | BindingFlags.Static);
        Check(expected is not null && (int)expected.GetRawConstantValue()! == 1,
            "HoldingType carries one hand member row (Trigger)");
    }

    /// <summary>Records a field the way the loader does: into the definition's own values, in the unit the engine holds.</summary>
    private static void Record(ContentDefinition definition, string field, object value) =>
        ((List<ContentValue>)definition.Values).Add(new ContentValue(field, value));

    /// <summary>The append order: a kind whose manifest save form is ordinal or both carries one set-only Order, and the setter records $order.</summary>
    private static void CheckOrderRecordsTheAppendIndex()
    {
        Type[] ordinalKinds =
        {
            typeof(Building), typeof(Trait), typeof(Society), typeof(Objective),
        };
        foreach (Type type in ordinalKinds)
        {
            var definition = (ContentDefinition)Activator.CreateInstance(type)!;
            PropertyInfo? property = type.GetProperty("Order", BindingFlags.Public | BindingFlags.Instance);
            Check(property is not null && property.GetMethod is null && property.SetMethod is { IsPublic: true },
                type.Name + ".Order is set-only: the index is written for the loader, not read back");
            if (property is null)
                continue;

            property.SetValue(definition, 200);
            Check(Recorded(definition, "$order") is int and 200, type.Name + ".Order records $order as an int");
        }
    }

    /// <summary>The other half of the rule: a kind whose save form is name (or none) gets no member at all, so the asymmetry is a compile-time fact.</summary>
    private static void CheckNameSavedKindHasNoOrder()
    {
        foreach (Type type in new[] { typeof(Law), typeof(Culture), typeof(Wonder), typeof(WonderUpgrade), typeof(Artifact), typeof(Bloodline) })
        {
            Check(type.GetProperty("Order", BindingFlags.Public | BindingFlags.Instance) is null,
                "a name-saved kind has no Order (" + type.Name + ")");
        }
    }

    /// <summary>The last value a definition recorded under a script key, or null.</summary>
    private static object? Recorded(ContentDefinition definition, string field)
    {
        object? answer = null;
        foreach (ContentValue value in definition.Values)
        {
            if (string.Equals(value.Field, field, StringComparison.Ordinal))
                answer = value.Value;
        }
        return answer;
    }

    /// <summary>The shared list contract on ContentDefinition: retained, not retired.</summary>
    private static void CheckSharedListWrapperContract()
    {
        var probe = new ContentBagProbe();
        probe.Names.Add("ca_wall_1");
        probe.Names.Add("ca_wall_2");

        int matches = 0;
        string[] snapshot = Array.Empty<string>();
        foreach (ContentValue value in probe.Values)
        {
            if (value.Field == "names")
            {
                matches++;
                snapshot = (string[])value.Value!;
            }
        }

        Check(matches == 2, $"the shared List wrapper records one snapshot per mutation (recorded {matches})");
        Check(snapshot.Length == 2 && snapshot[0] == "ca_wall_1" && snapshot[1] == "ca_wall_2",
            "the last shared-List snapshot holds both names in order");
        Check(ReferenceEquals(probe.Names, probe.Names), "the shared List returns one wrapper per field");

        int before = probe.Values.Count;
        probe.Names.Remove("ca_wall_1");
        Check(probe.Values.Count == before + 1 &&
            probe.Values[probe.Values.Count - 1].Value is string[] { Length: 1 } remaining && remaining[0] == "ca_wall_2",
            "a removal through the shared List records the remaining snapshot");
    }

    /// <summary>A hand-written definition: the only remaining caller of ContentDefinition.List.</summary>
    private sealed class ContentBagProbe : ContentDefinition
    {
        internal ContentBagProbe()
            : base("probe")
        {
        }

        internal IList<string> Names => List("names");
    }

    private static void Check(bool condition, string what)
    {
        if (condition)
        {
            Console.WriteLine($"  ok    {what}");
            return;
        }

        _failures++;
        Console.WriteLine($"  FAIL  {what}");
    }
}
