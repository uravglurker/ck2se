using System;
using Ck2Net.Api;
using Ck2Net.Api.Content;

namespace TestMods
{
    /// <summary>The managed fixture: triggers read the scope so a call round-trips through the host table's stubs, effects write or fire so the harness can see the thunk run.</summary>
    [Ck2NetMod("good")]
    public sealed class GoodMod : Ck2NetMod
    {
        private static readonly EventTarget Keeper = EventTarget.Declare("good_keeper");
        private static readonly EventTarget NeverSaved = EventTarget.Declare("good_never_saved");
        private static readonly EventTarget TitleTarget = EventTarget.Declare("good_target_title");
        private static readonly EventTarget ProvinceTarget = EventTarget.Declare("good_target_province");
        private static readonly EventTarget ObjectTarget = EventTarget.Declare("good_target_object");
        private static readonly TraitRef PhaseTrait = new("good_phase_trait");

        public override void Configure(ICk2Net net)
        {
            net.Log("good: configure begin");
            // The harness stubs answer Id 4242, Age 18+, IsLanded false.
            net.Trigger("good_is_bored", (Character me) => me.Id == 4242 && me.Age >= 18 && !me.IsLanded);
            net.Effect("good_bore", (Character me) => me.AddVariable("boredom", 1));

            EventNamespace good = net.Namespace("good");

            good.Event(1, e =>
            {
                e.Title = "good_tax_event_title";
                e.Desc = "good_tax_event_desc";
                e.Trigger = me => { me.GetVariable("good_tax_event_trigger"); return true; };
                e.Immediate = me => me.GetVariable("good_tax_event_immediate");
                e.HideWindow = true;
                e.Option(o =>
                {
                    o.Text = "good_tax_ok";
                    o.Effect = me =>
                    {
                        me.GetVariable("good_tax_option");
                        me.FireEvent("good.9");   // planted by the harness, never registered here
                        me.FireEvent("good.10");  // planted kind 4: refuses, no fire
                    };
                    o.Trigger = me => { me.GetVariable("good_tax_option_trigger"); return true; };
                    o.AiChance.Factor = 1.5f;
                    o.AiChance.Trigger = me =>
                    {
                        me.GetVariable("good_tax_option_ai_chance");
                        return true;
                    };
                    o.AiChance.Modifier.Add(new EventTimeModifier
                    {
                        Factor = 500f,
                        Trigger = me =>
                        {
                            me.GetVariable("good_tax_option_ai_chance_modifier");
                            return true;
                        },
                    });
                    o.AiChance.Modifier.Add(new EventTimeModifier { Factor = 2500f });
                });
            });

            good.Event(1, e => e.Title = "duplicate_must_not_build");

            // The event and its on_action entry are recorded in the same Configure: FIFO apply
            // files the event before AddActionEvent resolves the name.
            good.Event(20, e =>
            {
                e.Title = "good_phase_event_title";
                e.Desc = "good_phase_event_desc";
                e.Trigger = me => true;
                e.Option(o =>
                {
                    o.Text = "good_phase_event_ok";
                    o.Effect = me => { };
                });
            });
            net.AddActionEvent(OnActionKind.OnBirth, "good.20");
            net.OnAction(OnActionKind.OnBirth, ctx => ctx.Scope.SetFlag("good_on_birth"));

            net.Decision("good_tax", d =>
            {
                d.Potential = me => { me.Do("decision_potential"); return true; };
                d.Allow = me => { me.HasVariable("decision_allow"); return true; };
                d.Effect = me =>
                {
                    me.SetFlag("good_tax_paid");
                    me.FireEvent("good_missing_event");
                    me.FireEvent("good.1");
                    me.FireEvent("good.1", days: 3);
                    me.FireEvent("good.1", days: 1, random: 2);
                };
                d.IsHighPrio = true;
                d.AiWillDo.Factor = 1.25f;
                d.AiWillDo.Trigger = me =>
                {
                    me.GetVariable("decision_ai_will_do");
                    return true;
                };
                d.AiWillDo.Modifier.Add(new EventTimeModifier
                {
                    Factor = 1500f,
                    Trigger = me =>
                    {
                        me.GetVariable("decision_ai_will_do_modifier");
                        return true;
                    },
                });
                d.RevokeAllowed = me =>
                {
                    me.GetVariable("decision_revoke_allowed");
                    return false;
                };
            });

            net.Decision("good_tax", d => d.Effect = me => me.SetFlag("duplicate_must_not_run"));

            net.Trigger("good_throws", (Character me) =>
                throw new InvalidOperationException("good_throws fixture: the trigger body throws"));
            // The building clause's scope read, typed: From's tier, its capital holding title, and
            // the province technology level the clause's TECH_CONSTRUCTION compares.
            net.Trigger("good_province_scope", (Character me) =>
                me.HasTier(TitleRank.Duchy) && me.CapitalHolding.Id == 1 &&
                me.Capital.TechLevel("TECH_CONSTRUCTION") == 3);

            // The landed fixture's primary title is the county title; the liege (FakeLiege) holds
            // none and the empty handle (me.Root) is no character, so both answer the empty Title.
            net.Trigger("good_primary_title", (Character me) =>
            {
                Title landed = me.PrimaryTitle;
                Title unlanded = me.Scope<Character>("liege").PrimaryTitle;
                Title empty = me.Root.PrimaryTitle;
                return landed.IsValid && landed.Id == 0 && landed.Name == "Mopsouest\u00eda" &&
                       landed.Rank == TitleRank.County &&
                       !unlanded.IsValid && unlanded.Id == -1 && unlanded.Name == null &&
                       !empty.IsValid && empty.Id == -1 && empty.Name == null;
            });

            net.Trigger("good_liege_chain", (Character me) =>
            {
                Character liege = me.Scope<Character>("liege");
                bool resolved = liege.IsValid;
                bool empty = !me.TryScope<Character>("no_liege", out _);
                bool typo = !me.TryScope<Character>("not_a_scope_key", out _);
                return resolved && empty && typo;
            });

            net.Effect("good_modifier", (Character me) =>
            {
                bool clean = me.RemoveModifiers() && !me.HasModifier("student_of_strategy");
                bool added = me.AddModifier("student_of_strategy", 30);
                bool held = me.HasModifier("student_of_strategy");
                bool hidden = me.AddModifier("planning_claimant_adventure", 0, true);
                bool stacked = me.HasModifier("planning_claimant_adventure");
                bool removed = me.RemoveModifier("student_of_strategy");
                bool gone = !me.HasModifier("student_of_strategy");
                bool all = me.RemoveModifiers();
                bool empty = !me.HasModifier("planning_claimant_adventure");
                bool refused = !me.AddModifier("no_such_modifier_in_this_build");
                bool passed = clean && added && held && hidden && stacked && removed && gone &&
                              all && empty && refused;
                net.Log(passed ? "ck2net: good_modifier ok"
                               : "ck2net: good_modifier failed");
            });

            // Custom modifiers: one with a shared base of +2 martial and icon 3, one with no base.
            net.CustomModifier("good_custom_martial", b => b.Martial = 2, 3);
            net.CustomModifier("good_custom_bare");
            net.Effect("good_custom_modifier", (Character me) =>
            {
                bool before = !me.HasCustomModifier("good_custom_martial");
                bool set = me.SetCustomModifier("good_custom_martial", b => b.Martial = 10);
                bool held = me.HasCustomModifier("good_custom_martial");
                bool changed = me.ChangeCustomModifier("good_custom_martial", b => b.Martial -= 3);
                bool noBlock = !me.ChangeCustomModifier("good_custom_bare", b => b.Martial = 1);
                bool stillHeld = me.HasCustomModifier("good_custom_martial");
                bool removed = me.RemoveCustomModifier("good_custom_martial");
                bool gone = !me.HasCustomModifier("good_custom_martial");
                bool passed = before && set && held && changed && noBlock && stillHeld && removed && gone;
                net.Log(passed ? "ck2net: good_custom_modifier ok"
                               : "ck2net: good_custom_modifier failed");
            });

            // Dynamic modifiers: no engine definition, presence only, slots evaluated per character.
            net.DynamicModifier("good_dynamic_martial", b =>
            {
                b.Martial = ch => 3f;
                b.MonthlyCharacterPrestige = ch => 1.5f;
            });
            net.Effect("good_dynamic_modifier", (Character me) =>
            {
                bool before = !me.HasDynamicModifier("good_dynamic_martial");
                bool added = me.AddDynamicModifier("good_dynamic_martial");
                bool held = me.HasDynamicModifier("good_dynamic_martial");
                bool twice = !me.AddDynamicModifier("good_dynamic_martial");
                bool undeclared = !me.AddDynamicModifier("good_dynamic_missing");
                bool refused = !me.HasDynamicModifier("good_dynamic_missing");
                bool removed = me.RemoveDynamicModifier("good_dynamic_martial");
                bool gone = !me.HasDynamicModifier("good_dynamic_martial");
                bool twiceRemoved = !me.RemoveDynamicModifier("good_dynamic_martial");
                bool passed = before && added && held && twice && undeclared && refused &&
                              removed && gone && twiceRemoved;
                net.Log(passed ? "ck2net: good_dynamic_modifier ok"
                               : "ck2net: good_dynamic_modifier failed");
            });

            net.Trigger("good_demesne", (Character me) =>
            {
                int count = me.DemesneProvinces.Count;
                int walked = 0;
                bool idsOk = true;
                bool validOk = true;
                foreach (Province province in me.DemesneProvinces)
                {
                    ++walked;
                    idsOk = idsOk && province.Id == 7;
                    validOk = validOk && province.IsValid;
                }
                return count == 1 && walked == 1 && idsOk && validOk && me.Titles.Count == 3;
            });

            net.Trigger("good_siblings", (Character me) =>
            {
                int visited = 0;
                foreach (Character sibling in me.Siblings)
                    ++visited;
                bool first = me.Siblings.Any(s => !s.IsAi);
                bool second = me.Siblings.Any(s => s.IsAi);
                bool none = !me.Siblings.Any(s => s.IsAi && !s.IsAi);
                return visited == 2 && me.Siblings.Count == 2 && first && second && none;
            });

            net.Effect("good_fire_delayed", (Character me) =>
            {
                me.FireEvent("good.1", days: 3);
                me.FireEvent("good.1", days: 1, random: 2);
                me.FireEvent("good.1", days: 0);
                me.FireEvent("good.1", days: -1);
                me.FireEvent("good.1", days: 2, random: -1);
            });

            // A fire that names its FROM, then one that keeps the default: the host stub sees both
            // paths and records the explicit sender.
            net.Effect("good_fire_from", (Character me) =>
            {
                me.FireEvent("good_from_sender", chain => chain.FROM = me);
                me.FireEvent("good_from_default");
            });

            net.Effect("good_target_save", (Character me) => me.SaveAsTarget(Keeper));
            net.Effect("good_target_read", (Character me) =>
            {
                Character keeper = me.Target<Character>(Keeper);
                Character missing = me.Target<Character>(NeverSaved);
                Character absent = me.Root;                       // the harness's Root is no handle
                Character fromNobody = absent.Target<Character>(Keeper);
                Title title = me.Target<Title>(TitleTarget);
                Province province = me.Target<Province>(ProvinceTarget);
                Character wrongKind = me.Target<Character>(TitleTarget);
                Title wrongTitle = me.Target<Title>(ProvinceTarget);
                Province wrongProvince = me.Target<Province>(Keeper);
                Scope erasedKeeper = me.Target(Keeper);
                Scope erasedTitle = me.Target(TitleTarget);
                Scope erasedProvince = me.Target(ProvinceTarget);
                Scope erasedMissing = me.Target(NeverSaved);
                Scope erasedObject = me.Target(ObjectTarget);
                Character objectAsCharacter = me.Target<Character>(ObjectTarget);
                bool passed = keeper.IsValid && keeper.Id == 4242 && !missing.IsValid &&
                              fromNobody.Pointer == keeper.Pointer &&
                              title.IsValid && title.Id == 0 &&
                              province.IsValid && province.Id == 7 &&
                              !wrongKind.IsValid && !wrongTitle.IsValid && !wrongProvince.IsValid &&
                              erasedKeeper.Kind == ScopeKind.Character &&
                              erasedKeeper.Pointer == keeper.Pointer &&
                              erasedTitle.Kind == ScopeKind.Title &&
                              erasedProvince.Kind == ScopeKind.Province &&
                              erasedProvince.Pointer == province.Pointer &&
                              erasedMissing.Kind == ScopeKind.None &&
                              erasedObject.Kind == ScopeKind.Object && !erasedObject.IsValid &&
                              !objectAsCharacter.IsValid;
                net.Log("ck2net: good_target_read " + (passed ? "ok" : "failed") +
                        " (character " + keeper.Id + ", title " + title.Id + ", province " +
                        province.Id + ", erased " + erasedKeeper.Kind + "/" + erasedTitle.Kind +
                        "/" + erasedProvince.Kind + ", object " + erasedObject.Kind + ", wrong kinds " +
                        wrongKind.IsValid + "/" + wrongTitle.IsValid + "/" + wrongProvince.IsValid + ")");
            });

            net.Effect("good_record_facts", (Character me) =>
            {
                int traits = me.NumOfTraits;
                bool married = me.IsMarried;
                bool sameSex = me.SameSexAs(me);
                bool opposite = me.IsOppositeSexTo(me);
                Character empty = me.Root;
                bool ai = me.IsAi;
                bool aiEmpty = empty.IsAi;
                net.Log("ck2net: good_record_facts traits " + traits + ", married " +
                        married + ", same " + sameSex + ", opposite " + opposite +
                        ", ai " + ai + ", ai(empty) " + aiEmpty +
                        " (the harness stand-in carries no record)");
            });

            net.Trigger("good_context_set", (Character me) =>
            {
                Character from = me.From;
                Character prev = me.Prev;
                Character prevOfFrom = from.Prev;
                return from.Pointer != IntPtr.Zero && prev.Pointer != IntPtr.Zero &&
                       prevOfFrom.Pointer == prev.Pointer;
            });
            // The clause mirrors ct_rep_arsenal_1's FROM = { capital_holding = { title =
            // FROMFROM } ... } (game:common/buildings/00_buildings.txt#L142-L150) with its
            // is_merchant_republic test replaced by tier = KING, and ct_rep_arsenal_2's
            // TECH_CITY_CONSTRUCTION = 4 gate (#L173). me.From is the ruler the building context
            // carries at +0xB8; me.Fromfrom
            // is the character two hops out (0x1406E30C0#L14-L22). Both handles compare by Id,
            // the engine id, so an absent FROMFROM answers no rather than matching an absent
            // holder; the gate reads the province the potential just proved is the ruler's
            // capital (0x140B06930#L54-L58).
            net.Building("from_clause_1", b =>
            {
                b.Order = 1;
                b.Holding = HoldingCategory.Castle;
                b.Desc = "from_clause_1_desc";
                b.GoldCost = 200;
                b.BuildTime = 730;
                b.AiCreationFactor = 70;
                b.ExtraTechBuildingStart = 100;
                b.AddNumberToName = false;
                b.LiegePiety = 0.25;
                b.EconomyTechpoints = 0.02;
                b.MilitaryTechpoints = 0.01;
                b.CultureTechpoints = 0.05;
                b.Potential = me =>
                {
                    Character from = me.From;
                    Character fromfrom = me.Fromfrom;
                    return fromfrom.Id != 0 && from.HasTier(TitleRank.Kingdom) &&
                           from.CapitalHolding.Holder.Id == fromfrom.Id;
                };
                b.Trigger = me => me.From.Capital.TechLevel("TECH_CITY_CONSTRUCTION") >= 4;
            });
            // The holding effects. add_building writes the vector HasBuilding reads,
            // remove_building takes it back, imprison runs the prison action, and AddModifier's
            // inherit argument is the block's own field.
            net.Effect("good_holding_effects", (Character me) =>
            {
                Title holding = me.Scope<Title>("capital_holding");
                bool added = holding.AddBuilding("ca_wall_1");
                bool read = holding.HasBuilding("ca_wall_1");
                bool removed = holding.RemoveBuilding("ca_wall_1");
                bool gone = !holding.HasBuilding("ca_wall_1");
                bool jailed = me.Imprison();
                bool inherited = me.AddModifier("exotic_plant_ca_garden", 0, false, true);
                net.Log("good holding effects: add " + (added ? 1 : 0) + " read " +
                        (read ? 1 : 0) + " remove " + (removed ? 1 : 0) + " gone " +
                        (gone ? 1 : 0) + " imprison " + (jailed ? 1 : 0) + " inherit " +
                        (inherited ? 1 : 0));
            });

            net.Trigger("good_context_empty", (Character me) =>
            {
                Character from = me.From;
                Character prev = me.Prev;
                Character prevOfFrom = from.Prev;
                return from.Pointer != IntPtr.Zero && prev.Pointer == IntPtr.Zero &&
                       prevOfFrom.Pointer == IntPtr.Zero;
            });

            // defined_text: a triggered entry ahead of an unconditional one; Random = false is the
            // .txt's use_first_valid = yes, so the first qualifying entry answers. The harness
            // calls both bodies. The random_off/random_on pair carries the same two entries with
            // the second heavier: random_off answers the first (lighter) entry, random_on's
            // weighted choice takes the heavier one, so the flag is shown to change the choice.
            net.DefinedText("good_text", d =>
            {
                d.Entry("good_text_first", me => me.Id == 4242);
                d.Entry("good_text_second");
                d.Fallback("good_text_fallback");
                d.Random = false;
            });
            net.DefinedText("good_text_fallback_only", d =>
            {
                d.Entry("good_text_never", me => me.Id == -1);
                d.Fallback("good_text_fallback");
                d.Random = false;
            });
            net.DefinedText("good_text_random_off", d =>
            {
                d.Entry("good_text_first_light", null, 1);
                d.Entry("good_text_heavy", null, 5);
                d.Random = false;
            });
            net.DefinedText("good_text_random_on", d =>
            {
                d.Entry("good_text_first_light", null, 1);
                d.Entry("good_text_heavy", null, 5);
            });

            // A trait declared in Configure is applied at the content window; the trigger body
            // reads its ContentRef after the window and stays false while Configure runs.
            net.Trait("good_phase_trait", t => { t.Order = 400; });
            net.Log("good: phase trait in Configure " +
                    (PhaseTrait.IsValid ? "valid" : "invalid") + " id " + PhaseTrait.Id);
            net.Trigger("good_phase_trait_applied",
                (Character me) => PhaseTrait.IsValid && PhaseTrait.Id == 2);
            net.ScoreValue("good_score", s => s.Multiply = me => 1.5);
            net.Log("good: configure end");
        }
    }
}
