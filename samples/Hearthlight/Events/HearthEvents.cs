using Ck2Net.Api;
using Hearthlight.Vocabulary;

namespace Hearthlight.Events
{
    /// <summary>The five events of the <c>hearthlight</c> namespace: a ruler's wayside hearth,
    /// the guests who pass it, and the chain that follows a night of hospitality.</summary>
    /// <remarks>
    /// Event 1 is the MTTH event with two weighted options and an immediate that picks a courtier
    /// into the <see cref="GuestTarget"/> event target. Event 2 runs on that guest and reads the
    /// event target. Event 3 is a windowless, description-less chain event fired after a delay.
    /// Event 4 is added to the yearly on_action list and picks a vassal into
    /// <see cref="VassalTarget"/>; one option fires event 5 on that vassal with the ruler as its
    /// FROM. Every localisation key is in <c>localisation/hearthlight.csv</c>.
    /// </remarks>
    internal static class HearthEvents
    {
        internal static string Event1Id = string.Empty;
        internal static string Event2Id = string.Empty;
        internal static string Event3Id = string.Empty;
        internal static string Event4Id = string.Empty;
        internal static string Event5Id = string.Empty;

        /// <summary>The courtier picked in event 1's immediate, read again in event 2 and 3.</summary>
        internal static readonly EventTarget GuestTarget = EventTarget.Declare("hearthlight_guest");

        /// <summary>The vassal picked in event 4's immediate.</summary>
        internal static readonly EventTarget VassalTarget = EventTarget.Declare("hearthlight_vassal");

        internal static void Register(ICk2Net net)
        {
            EventNamespace hearth = net.Namespace("hearthlight");
            Event1Id = hearth.Event(1, Event1);
            Event2Id = hearth.Event(2, Event2);
            Event3Id = hearth.Event(3, Event3);
            Event4Id = hearth.Event(4, Event4);
            Event5Id = hearth.Event(5, Event5);
        }

        /// <summary>hearthlight.1 - a ruler with a lit hearth offers a meal to a courtier.</summary>
        private static void Event1(Event e)
        {
            e.Title = "hearthlight_event_1_title";
            e.Desc = "hearthlight_event_1_desc";
            e.Picture = "GFX_evt_campfire_hf";
            e.Border = "GFX_event_normal_frame_diplomacy";

            e.MeanTimeToHappen.Months = 24;
            e.MeanTimeToHappenModifier.Add(new EventTimeModifier
            {
                Factor = 750f,
                Trigger = me => me.CapitalHolding.HasBuilding(HearthKeys.BuildingHostel),
            });
            e.MeanTimeToHappenModifier.Add(new EventTimeModifier
            {
                Factor = 500f,
                Trigger = me => me.HasGameRule(HearthKeys.GameRuleHearth, HearthKeys.GameRuleGenerous),
            });

            e.Trigger = me =>
                me.IsLanded
                && me.HasFlag(HearthKeys.HearthLitFlag)
                && me.CapitalHolding.HasBuilding(HearthKeys.BuildingHearth);

            e.Immediate = me =>
            {
                if (Pick.TryPick(me.Courtiers, me, out Character guest))
                    guest.SaveAsTarget(GuestTarget);
                else
                    me.ClearFlag(HearthKeys.HearthLitFlag);
            };

            e.Option(o =>
            {
                o.Text = "hearthlight_event_1_option_feed";
                o.Trigger = me => me.Wealth >= 5;
                o.AiChance.Factor = 10f;
                o.AiChance.Modifier.Add(new EventTimeModifier
                {
                    Factor = 2000f,
                    Trigger = me => me.HasTrait("charitable") || me.HasTrait("kind"),
                });
                o.AiChance.Modifier.Add(new EventTimeModifier
                {
                    Factor = 500f,
                    Trigger = me => me.HasTrait("cruel"),
                });
                o.EffectBody = body =>
                {
                    body.Custom("hearthlight_tooltip_feed_guest", feed =>
                    {
                        feed.Do(me =>
                        {
                            me.Wealth -= 5;
                            me.Piety += 4;
                            me.Prestige += 2;
                            me.AddModifier(HearthKeys.EventModifierGlow, 180);
                            Character guest = me.Target<Character>(GuestTarget);
                            if (!guest.IsValid)
                                return;
                            guest.AddOpinion(me, HearthKeys.OpinionSharedMeal, 0, 6);
                            guest.FireEvent(Event2Id);
                        });
                    });
                };
            });

            e.Option(o =>
            {
                o.Text = "hearthlight_event_1_option_farewell";
                o.AiChance.Factor = 5f;
                o.Effect = me =>
                {
                    me.Prestige += 1;
                    Character guest = me.Target<Character>(GuestTarget);
                    if (guest.IsValid)
                        guest.AddOpinion(me, HearthKeys.OpinionColdFarewell, 1, 0);
                };
                o.EffectTooltip = EffectTooltip.Custom("hearthlight_tooltip_farewell");
            });

            e.Option(o =>
            {
                o.Text = "hearthlight_event_1_option_news";
                o.Trigger = me => me.HasTrait("scholar") || me.Learning >= 8;
                o.Effect = me => me.FireEvent(Event3Id, days: 5, random: 3);
                o.EffectTooltip = EffectTooltip.Hidden;
            });
        }

        /// <summary>hearthlight.2 - the chosen guest sits at the table or sings for the hall.</summary>
        private static void Event2(Event e)
        {
            e.Title = "hearthlight_event_2_title";
            e.Desc = "hearthlight_event_2_desc";
            e.Picture = "GFX_evt_feast";
            e.Border = "GFX_event_normal_frame_economy";
            e.IsTriggeredOnly = true;

            e.Trigger = me => me.Age >= 16;
            e.Immediate = me => me.SetFlag(HearthKeys.GuestFlag);

            e.Option(o =>
            {
                o.Text = "hearthlight_event_2_option_feast";
                o.Trigger = me => !me.IsAi || me.HasTrait("gregarious") || me.Prestige >= 20;
                o.AiChance.Factor = 20f;
                o.AiChance.Modifier.Add(new EventTimeModifier
                {
                    Factor = 1500f,
                    Trigger = me => me.HasTrait("gregarious"),
                });
                o.Effect = me =>
                {
                    me.AddModifier(HearthKeys.EventModifierGlow, 90);
                    me.Piety += 2;
                    me.AddOpinion(me.From, HearthKeys.OpinionSharedMeal, 0, 6);
                };
                o.EffectTooltip = EffectTooltip.Custom("hearthlight_tooltip_feast_guest");
            });

            e.Option(o =>
            {
                o.Text = "hearthlight_event_2_option_song";
                o.Effect = me =>
                {
                    WeightedList.Roll(me, list => list
                        .Arm(60, host => host.AddVariable(HearthKeys.SongsVariable, 1))
                        .Arm(30, host => host.Prestige += 1)
                        .Factor(2f, host => host.HasTrait("poet"))
                        .Arm(10, host => host.SetFlag(HearthKeys.SongFlag)));
                };
                o.EffectTooltip = EffectTooltip.Hidden;
            });
        }

        /// <summary>hearthlight.3 - a hidden chain event: no window, no description, no option.
        /// It reads the guest target, opens a little opinion and re-arms event 1.</summary>
        private static void Event3(Event e)
        {
            e.HideWindow = true;
            e.IsTriggeredOnly = true;

            e.Immediate = me =>
            {
                me.AddVariable(HearthKeys.NewsVariable, 1);
                Character guest = me.Target<Character>(GuestTarget);
                if (guest.IsValid)
                {
                    guest.Prestige += 2;
                    guest.AddOpinion(me, HearthKeys.OpinionSharedMeal, 0, 12);
                    me.AddOpinion(guest, HearthKeys.OpinionSharedMeal, 0, 12);
                }
                me.ClearFlag(HearthKeys.HearthLitFlag);
            };
        }

        /// <summary>hearthlight.4 - the yearly-pulse event: the ruler weighs a gift for a vassal.</summary>
        private static void Event4(Event e)
        {
            e.Title = "hearthlight_event_4_title";
            e.Desc = "hearthlight_event_4_desc";
            e.Picture = "GFX_evt_pilgrims_epic_journey";
            e.Border = "GFX_event_normal_frame_religion";
            e.IsTriggeredOnly = true;

            e.Trigger = me =>
                me.IsRuler
                && !me.HasFlag(HearthKeys.BountyFlag)
                && me.CapitalHolding.HasBuilding(HearthKeys.BuildingHearth)
                && (me.HasGameRule(HearthKeys.GameRuleHearth, HearthKeys.GameRuleGenerous)
                    || me.Piety >= 25);

            e.Immediate = me =>
            {
                me.SetFlag(HearthKeys.BountyFlag);
                foreach (Character vassal in me.Vassals)
                {
                    if (!vassal.IsValid)
                        continue;
                    vassal.SaveAsTarget(VassalTarget);
                    break;
                }
                if (!me.Target<Character>(VassalTarget).IsValid
                    && Pick.TryPick(me.Courtiers, me, out Character guest))
                    guest.SaveAsTarget(VassalTarget);
            };

            e.Option(o =>
            {
                o.Text = "hearthlight_event_4_option_reward";
                o.Trigger = me => me.Target<Character>(VassalTarget).IsValid && me.Wealth >= 10;
                o.AiChance.Factor = 15f;
                o.AiChance.Modifier.Add(new EventTimeModifier
                {
                    Factor = 0f,
                    Trigger = me => me.HasTrait("cruel"),
                });
                o.EffectBody = body =>
                {
                    body.Do(me =>
                    {
                        Character vassal = me.Target<Character>(VassalTarget);
                        me.Wealth -= 10;
                        me.Prestige += 5;
                        me.AddOpinion(vassal, HearthKeys.OpinionSharedMeal, 0, 12);
                        vassal.Wealth += 10;
                        vassal.AddOpinion(me, HearthKeys.OpinionSharedMeal, 0, 12);
                        vassal.FireEvent(Event5Id, chain => { chain.FROM = me; });
                    });
                };
                o.EffectTooltip = EffectTooltip.Custom("hearthlight_tooltip_reward_vassal");
            });

            e.Option(o =>
            {
                o.Text = "hearthlight_event_4_option_keep";
                o.Trigger = me => me.Piety >= 10;
                o.Effect = me =>
                {
                    me.Piety -= 5;
                    me.AddModifier(HearthKeys.EventModifierGlow, 120);
                    me.FireEvent(Event1Id, days: 10, random: 5);
                };
                o.EffectTooltip = EffectTooltip.Hidden;
            });
        }

        /// <summary>hearthlight.5 - a vassal answers the ruler's gift; its FROM is the ruler.</summary>
        private static void Event5(Event e)
        {
            e.Title = "hearthlight_event_5_title";
            e.Desc = "hearthlight_event_5_desc";
            e.Picture = "GFX_evt_charity";
            e.Border = "GFX_event_normal_frame_diplomacy";
            e.IsTriggeredOnly = true;

            e.Trigger = me => me.IsValid;
            e.Immediate = me =>
            {
                Character host = me.From;
                if (host.IsValid)
                    me.AddOpinion(host, HearthKeys.OpinionSharedMeal, 0, 24);
            };

            e.Option(o =>
            {
                o.Text = "hearthlight_event_5_option_accept";
                o.Trigger = me => me.HasTrait("humble") || me.Piety >= 10 || !me.IsAi;
                o.AiChance.Factor = 25f;
                o.Effect = me =>
                {
                    me.Piety += 5;
                    me.Prestige += 5;
                    me.SetFlag(HearthKeys.RewardedFlag);
                    me.GiveNickname(HearthKeys.NicknameHospitable);
                    if (me.HasMinorTitle(HearthKeys.MinorTitleKeeper))
                        me.Prestige += 2;
                };
                o.EffectTooltip = EffectTooltip.Custom("hearthlight_tooltip_keeper_blessing");
            });

            e.Option(o =>
            {
                o.Text = "hearthlight_event_5_option_decline";
                o.Effect = me => me.Prestige += 1;
                o.EffectTooltip = EffectTooltip.Hidden;
            });
        }
    }
}
