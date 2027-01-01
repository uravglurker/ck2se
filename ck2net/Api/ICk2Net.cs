using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>The registration surface handed to Configure.</summary>
    public interface ICk2Net
    {
        /// <summary>Writes one line through the host's Log entry (ABI 13) at info level.</summary>
        void Log(string line);

        /// <summary>The mod root folder: the absolute directory that holds descriptor.mod (the folder above ck2se\net), or the assembly's directory when the mod was loaded from a bare assembly path.</summary>
        string ModPath { get; }

        /// <summary>Reads this mod's global co-save value for key, or default(T) when the key is missing or unreadable. Safe from any thread that has an ambient mod (Configure, a body, an HTTP OnGameThread job).</summary>
        T Get<T>(string key);

        /// <summary>Stores this mod's global co-save value for key, replacing an earlier value. Nothing is serialized until a game save.</summary>
        void Set<T>(string key, T value);

        /// <summary>Reads this mod's global co-save value for key; true only when the key exists and yields a value (a stored null, 0 or false is a value).</summary>
        bool TryGet<T>(string key, out T value);

        /// <summary>True when this mod has a global entry for key, including 0, false, null and an unreadable blob.</summary>
        bool Has(string key);

        /// <summary>The world's characters as call-scoped handles, walked lazily over the engine's day-cached ids. Game-thread only.</summary>
        WorldCharacters Characters { get; }

        /// <summary>The world's provinces as call-scoped handles, walked lazily over the engine's day-cached ids. Game-thread only.</summary>
        WorldProvinces Provinces { get; }

        /// <summary>The world's landed titles as call-scoped handles, walked lazily over the engine's day-cached pool ids. Game-thread only.</summary>
        WorldTitles Titles { get; }

        /// <summary>The HTTP route surface: handlers run on server threads and must not touch game objects.</summary>
        HttpApi HttpApi { get; }

        /// <summary>The web UI surface for this mod: per-mod views, audio and client-area layout.</summary>
        UiApi Ui { get; }

        /// <summary>The keybind surface: actions, chord overrides, capture and custom actions.</summary>
        KeybindApi Keybinds { get; }

        /// <summary>Registers a trigger body: a predicate on the character scope - it runs wherever the engine reads it, so no side effects (use Effect).</summary>
        string Trigger(string name, Func<Character, bool> body);
        string Trigger(string name, Func<Character, int, bool> body);
        string Trigger(string name, Func<Character, bool, bool> body);
        string Trigger(string name, Func<Character, string, bool> body);
        string Trigger(string name, Func<Character, Character, bool> body);

        string Effect(string name, Action<Character> body);
        string Effect(string name, Action<Character, int> body);
        string Effect(string name, Action<Character, bool> body);
        string Effect(string name, Action<Character, string> body);
        string Effect(string name, Action<Character, Character> body);

        /// <summary>Replaces an existing trigger key (a shipped engine key or one a .txt mod defined): the body answers instead of the engine's clause, whose own slot does not run.</summary>
        string OverrideTrigger(string key, Func<Character, bool> body);

        /// <summary>Wraps an existing trigger key: the body runs around the engine's clause, and calling its second argument (<c>Func&lt;bool&gt;</c>) invokes the original slot and returns its answer.</summary>
        string WrapTrigger(string key, Func<Character, Func<bool>, bool> body);

        /// <summary>Replaces an existing effect key: the body runs instead of the engine's clause, whose own slot does not run.</summary>
        string OverrideEffect(string key, Action<Character> body);

        /// <summary>Wraps an existing effect key: the body runs around the engine's clause, and calling its second argument (<c>Action</c>) invokes the original slot.</summary>
        string WrapEffect(string key, Action<Character, Action> body);

        /// <summary>Builds one scripted score value and records it for apply after Configure returns: set exactly one of Multiply, Add, Set, Wrap or AddAfter; none is neutral (a new name is defined with a 1.0 multiplier, an existing definition is left untouched). Multiply also defines a new name; Add/Set/Wrap/AddAfter need an existing .txt definition with at least one modifier. Setting two members is refused with an ArgumentException. First registration of a name wins at apply; a rejected Configure applies nothing.</summary>
        string ScoreValue(string name, Action<ScoreValue> body);

        /// <summary>Whether the engine's scripted score-value name map holds this exact name or a mode-5 define for it is queued in the current Configure.</summary>
        bool HasScoreValue(string name);

        /// <summary>Registers one modifier provider under id and answers id: a pure function of a character answering zero or more (modifier definition name, block) pairs, recorded during Configure and handed to the host after Configure returns. The id follows the script-key text rule and is unique per mod (the second registration of the same id by one mod is refused at apply, first wins).</summary>
        string ModifierProvider(string id, Func<Character, IReadOnlyList<(string Name, ModifierBlock Block)>> body);

        /// <summary>Declares one custom modifier at Configure: the definition key (also its localisation key), the shared base block the body writes (script units; null for a base with no values) and an optional tooltip icon (below 0 leaves the definition's default). The definition is declared through EventModifier; the base block is kept for the additive merge with each character's custom block (Character.SetCustomModifier and its siblings). A second declaration of a key this process already declared (as a custom or a dynamic modifier) is refused with one log line, and a call outside a mod's Configure is refused with one log line.</summary>
        void CustomModifier(string key, Action<ModifierBlock>? baseBody = null, int icon = -1);

        /// <summary>Declares one dynamic modifier at Configure: the key (also each contributed block's display name and localisation key) and the slot lambdas the body writes (one Func&lt;Character, float&gt; per built-in slot, script units; a null slot is unset and contributes 0). No engine definition is created. Each character holds only presence (Character.AddDynamicModifier and its siblings); its slots are evaluated per character at every recalculation and contributed as one source block per held key. A second declaration of a key this process already declared (as a custom or a dynamic modifier) is refused with one log line, and a call outside a mod's Configure is refused with one log line.</summary>
        void DynamicModifier(string key, Action<DynamicModifierBlock> body);

        /// <summary>Records a listener for the action, applied after Configure returns: it runs every time the engine fires the action, with the action's scope as a Character.</summary>
        string OnAction(OnActionKind action, Action<ActionContext> body);

        /// <summary>Records a listener for the on_action name, applied after Configure returns: the escape hatch for an action a later engine build adds beyond OnActionKind.</summary>
        string OnAction(string name, Action<ActionContext> body);

        /// <summary>Records eventName for the action's events list, applied after Configure returns, so the engine gates it on the event's own trigger the way the source line did.</summary>
        string AddActionEvent(OnActionKind action, string eventName);

        /// <summary>Records eventName for the on_action actionName's events list, applied after Configure returns: the escape hatch for an action a later engine build adds beyond OnActionKind.</summary>
        string AddActionEvent(string actionName, string eventName);

        /// <summary>Builds a decision and records it for apply after Configure returns: the row lists when Potential is true, its button is live when Allow is true, and a click runs Effect.</summary>
        string Decision(string name, Action<Decision> body);

        /// <summary>Claims script namespace name during Configure; the engine's id range is taken or found after Configure returns. Its Event(ordinal, body) is the only way to register an event.</summary>
        EventNamespace Namespace(string name);

        /// <summary>Records one building definition for the native loader. A name the registry already answers starts prefilled from that building's readable fields and writes back only the fields the builder sets.</summary>
        string Building(string name, Action<Building> body);

        /// <summary>Records one minor title definition for the native loader, with its four clause bodies.</summary>
        string MinorTitle(string name, Action<MinorTitle> body);

        /// <summary>Records one law group definition for the native loader: its type, slider strings and councillor flag.</summary>
        string LawGroup(string name, Action<LawGroup> body);

        /// <summary>Records one law definition for the native loader: section, group and scalar fields. A name the registry already answers starts prefilled from that law's readable fields and writes its scalar fields into it; section and group changes are refused.</summary>
        string Law(string name, Action<Law> body);

        /// <summary>Records one job title definition for the native loader, with its six clause bodies. A name the registry already answers starts prefilled from that definition's readable fields and writes the fields the builder sets into it; identity, ordinal, action-list and loader-cached flag changes are refused.</summary>
        string JobTitle(string name, Action<JobTitle> body);

        /// <summary>Records one job_action definition for the native loader: its embedded modifier block, the two trigger clauses and the scalar fields. A name the registry already answers starts prefilled from that definition's readable fields and writes only what the builder sets; events and liege_modifier stay create-only.</summary>
        string JobAction(string name, Action<JobAction> body);

        /// <summary>Records one council_position definition for the native loader: icon and may_request_law_change, the two pointer-stored trigger clauses (Potential, WarTarget) and the two int-factor weighted blocks (Selection, DefaultSelection). A name the registry already answers starts prefilled from that position's readable fields and writes only what the builder sets; voting_patterns resolves names against the council_voting registry and the keyed override map at +0x1a0 is refused.</summary>
        string CouncilPosition(string name, Action<CouncilPosition> body);

        /// <summary>Records one cb_type definition for the native loader: its scalars, five embedded trigger clauses, eighteen effect blocks and five float-factor weighted blocks. A name the registry already answers starts prefilled from that casus belli's readable fields and writes only what the builder sets; is_permanent, is_revolt_cb and can_call_vassals stay create-only, and third_party_portrait is not carried.</summary>
        string CbType(string name, Action<CbType> body);

        /// <summary>Records one mercenary definition for the native loader: levy_size, the seven unit counts (x1000 script units), num_subunits and the one special-troop slot (the special-troops registry name and its count). A name the registry already answers starts prefilled from that mercenary's readable fields and writes only what the builder sets; the special-troop slot stays create-only.</summary>
        string Mercenary(string name, Action<Mercenary> body);

        /// <summary>Records one government definition in the feudal section for the native loader: its scalars, strings, 40 bit-packed flags, holding/tier/string lists, three embedded modifier blocks and inherited base clauses. A name the registry already answers starts prefilled from that government's readable fields and writes only what the builder sets; the five section flags stay create-only, and color, offmap_power and group are refused first cut.</summary>
        string Government(string name, Action<Government> body);

        /// <summary>Records one government definition in the named section (the ctor's five section flags at 0x196c bits 0..4). The section is create-only: naming an existing government with a section refuses the declaration.</summary>
        string Government(string name, GovernmentSection section, Action<Government> body);

        /// <summary>Records one retinue_subunit definition for the native loader: the two unit types and amounts, the Q15 hire_cost and maintenance_multiplier, the shared cost enum flags (costs_prestige/costs_piety), the special-troop name, the embedded modifier block at +0x48 and the potential clause. A name the registry already answers starts prefilled from that subunit's readable fields and writes only what the builder sets; special_troops stays create-only, and both cost flags at once are refused.</summary>
        string RetinueSubunit(string name, Action<RetinueSubunit> body);

        /// <summary>Records one wonder definition for the native loader: picture, model, the default-picture-stage offset, the four flag bytes, potential/active clauses and (create-only) the flag token list and available_upgrades name list. A name the registry already answers starts prefilled from that wonder's readable fields and writes only what the builder sets; stage and background_overrides are refused first cut, and flags/available_upgrades stay create-only.</summary>
        string Wonder(string name, Action<Wonder> body);

        /// <summary>Records one wonder_upgrade definition for the native loader: picture, build_time, the milli gold costs, show_in_history, the three clauses, the int-factor ai_will_do block, the two named modifier blocks and the create-only flag token list. A name the registry already answers starts prefilled from that upgrade's readable fields and writes only what the builder sets; flags stays create-only.</summary>
        string WonderUpgrade(string name, Action<WonderUpgrade> body);

        /// <summary>Records one trade_route definition for the native loader: the milli wealth/wealth_change/multiplier, the modifier block at +0x50, the trade_post_display_trigger clause and the create-only province-id start list. A name the registry already answers starts prefilled from that route's readable fields and writes only what the builder sets; start and path stay create-only (path is refused first cut).</summary>
        string TradeRoute(string name, Action<TradeRoute> body);

        /// <summary>Records one offmap_power definition for the native loader: the display/window/button/currency names, holder/governor title and government names, sound, currency_gain/non_aggression_modifier token keys, the date, tier and currency bools, the four clauses and the create-only policy/status token lists. A name the registry already answers starts prefilled from that power's readable fields and writes only what the builder sets; the nested holder_succession/temple_names/icon_triggers/buttons/monthly_currency_gain lists, coa_religion and the resolved title/government pointers stay refused first cut; title/government pointers are re-resolved by the after-insert hand hook.</summary>
        string OffmapPower(string name, Action<OffmapPower> body);

        /// <summary>Records one offmap_policy definition for the native loader: frame, static_modifier_cap, the flags token list, is_visible clause and the shared modifier block at +0. A name the registry already answers starts prefilled from that policy's readable fields and writes only what the builder sets; the identity name/description are never rewritten.</summary>
        string OffmapPolicy(string name, Action<OffmapPolicy> body);

        /// <summary>Records one offmap_status definition for the native loader: frame, static_modifier_cap, the flags token list, is_visible clause and the shared modifier block at +0. A name the registry already answers starts prefilled from that status's readable fields and writes only what the builder sets; the identity name/description are never rewritten.</summary>
        string OffmapStatus(string name, Action<OffmapStatus> body);

        /// <summary>Rewrites the trigger clause (+0x10) on one of the nine fixed holding_type slots (castle, city, temple, trade_post, family_palace, tribal, nomad, fort, hospital). Modify-only: a holding type cannot be added - a new name is refused with one line (the fixed 9-slot array); Trigger goes to the clause seam in TriggerInstall mode (Replace by default). A body that sets no Trigger sends nothing.</summary>
        string HoldingType(string name, Action<HoldingType> body);

        /// <summary>Records one trait definition for the native loader. A name the registry already answers starts prefilled from that shipped trait's readable fields and writes only what the builder sets; identity, ordinal, category-driving flags, opposites and loader-derived values are refused on an existing trait. Order is required on every declaration (a trait is saved by ordinal).</summary>
        string Trait(string name, Action<Trait> body);

        /// <summary>Records one culture_group definition for the native loader: the graphical culture lists and the optional alternate_start clause. A name the registry already answers starts prefilled from that shipped group's readable fields and writes only what the builder sets.</summary>
        string CultureGroup(string name, Action<CultureGroup> body);

        /// <summary>Records one culture definition for the native loader: its parent group name (Group), scalar fields, name lists, parent culture, event modifier pointer and embedded modifier block. A name the registry already answers writes only what the builder sets; Parent, MaleNames, FemaleNames and Group stay create-only.</summary>
        string Culture(string name, Action<Culture> body);

        /// <summary>Records one religion_group definition for the native loader: its scalar fields, name lists, graphical culture and alternate_start clause. A name the registry already answers starts prefilled from that shipped group's readable fields and writes only what the builder sets.</summary>
        string ReligionGroup(string name, Action<ReligionGroup> body);

        /// <summary>Records one religion definition for the native loader: its parent group name (Group), scalar fields, five embedded modifier blocks and the parent/reformed strings. A name the registry already answers writes into the DB-visible clone and only what the builder sets; Parent, OriginalParent, Reformed, OriginalReformed and Intermarry stay create-only.</summary>
        string Religion(string name, Action<Religion> body);

        /// <summary>Records one religion_feature group definition and its nested child features: name is the top-level feature group block (religion_nature and the other shipped groups or a new group), Buttons is the group's string list, and each entry added with Feature(name, body) declares a religion_feature child (picture, trigger, potential, effect, ai_will_do) under this group. A group or child name the engine already holds is written in place; the group or child is created when absent.</summary>
        string ReligionFeature(string name, Action<ReligionFeatureGroup> body);

        /// <summary>Records one religion_modifier definition for the native loader: its authority/opinion integer, months/years duration and the reason/behaviour flags. A name the registry already answers starts prefilled from that modifier's readable fields and writes only what the builder sets.</summary>
        string ReligionModifier(string name, Action<ReligionModifier> body);

        /// <summary>Records one succession_voting definition keyed by the elective law name (the script token). A name the registry already answers writes into that shipped definition; supplied weighted blocks and stances replace the parsed ones wholesale.</summary>
        string SuccessionVoting(string name, Action<SuccessionVoting> body);

        /// <summary>Installs one managed trigger on a job_title clause slot after the content window: Attach keeps the original children (AND), Replace destroys them first.</summary>
        string JobTitleClause(string name, JobTitleClauseField field, ClauseInstall mode,
            Func<Character, bool> condition);

        /// <summary>Installs one managed effect on a job_title clause slot after the content window: Attach runs after the original children, Replace destroys them first.</summary>
        string JobTitleClause(string name, JobTitleClauseField field, ClauseInstall mode,
            Action<Character> effect);

        /// <summary>Installs one managed trigger on any embedded compound clause slot (kind and field script name) after the content window; Attach ANDs with the original body and Replace destroys it first.</summary>
        string DefinitionClause(string kind, string name, string field, ClauseInstall mode,
            Func<Character, bool> condition);

        /// <summary>Installs one managed effect on any embedded compound clause slot (kind and field script name) after the content window; Attach runs after the original body and Replace destroys it first.</summary>
        string DefinitionClause(string kind, string name, string field, ClauseInstall mode,
            Action<Character> effect);

        /// <summary>Records one opinion modifier definition for the native loader.</summary>
        string OpinionModifier(string name, Action<OpinionModifier> body);

        /// <summary>Records one event modifier definition for the native loader. A name the registry already answers starts prefilled (Icon) and writes the named modifier slots onto the existing definition.</summary>
        string EventModifier(string name, Action<EventModifier> body);

        /// <summary>Records one nickname definition for the native loader: the name is the whole definition and its localisation key.</summary>
        string Nickname(string name, Action<Nickname> body);

        /// <summary>Declares one image sprite (png, jpeg, gif, webp) as a sprite type the engine resolves by name like a .gfx spriteType. source is relative to ModPath. A name the sprite-type map already holds is overridden and the builder starts from the previous definition's PlayOnShow and LoopCount.</summary>
        string Sprite(string name, string source);

        /// <summary>Declares one image sprite with builder options (animation behaviour now, image manipulation later). A name the sprite-type map already holds is overridden: the builder starts prefilled from the previous definition's PlayOnShow and LoopCount, and the source replaces the image.</summary>
        string Sprite(string name, string source, Action<Sprite> body);

        /// <summary>Records one artifact definition for the native loader: picture, quality, the slot key, history/indestructible/stacking, static_modifier_cap, the shared modifier block at +0, the flags token list and the is_visible/active/allowed_gift clauses. A name the registry already answers starts prefilled from that artifact's readable fields and writes only what the builder sets; flags stays create-only and the identity name/description are never rewritten.</summary>
        string Artifact(string name, Action<Artifact> body);

        /// <summary>Records one bloodline definition for the native loader: picture, stacking, allow_bastards, matrilineal_override, the inheritance enum, the shared modifier block at +0, the flags token list and the active clause. A name the registry already answers starts prefilled from that bloodline's readable fields and writes only what the builder sets; flags stays create-only and the identity name/description are never rewritten.</summary>
        string Bloodline(string name, Action<Bloodline> body);

        /// <summary>Records one objective definition for the native loader: type, modifier_name, diplomacy_icon, warning_level, the plot/focus bools (exclusive, can_cancel, is_job_ambition included), the shared modifier block at +0, the three trait-id lists, the chance/membership int-factor weighted blocks and the abort/potential/target_potential/allow/allow_join/player_allow/success/society_plot triggers and effect/abort_effect/creation_effect effects. The category comes from the name prefix before '_' at load (plot/faction/focus, else Ambition) and the per-category ordinal at +0x398 is assigned by the loader fan-out; the definition is saved by ordinal, so the declaration needs Order. A name the registry already answers starts prefilled from that objective's readable fields and writes only what the builder sets; the trait lists stay create-only and the identity name/description and category/ordinal are never rewritten.</summary>
        string Objective(string name, Action<Objective> body);

        /// <summary>Records one execution method definition for the native loader: the death key token, the trigger, the int-factor weight_multiplier block and the extra_effect. The kind has no name or identity in the engine (a plain vector), so the declaration name is only a mod-unique declaration key and the surface is append-only: a second declaration always appends a new vector entry and no existing method can be modified by name.</summary>
        string ExecutionMethod(string name, Action<ExecutionMethod> body);

        /// <summary>Records one council voting pattern definition for the native loader: icon (default 1), pattern_type (for/against/abstain, default 3 unset) and the keyed trigger map (Triggers: block key -> trigger, the key default goes to +0x50 and others to the vector at +0x38). A name the registry (manager+0x28) already answers starts prefilled from that pattern's readable fields and writes only what the builder sets; the trigger map is per-key overwrite/append and never removes keys it does not name.</summary>
        string CouncilVoting(string name, Action<CouncilVoting> body);

        /// <summary>Records one game rule for the native loader: its title key, its groups and at least one option. `has_game_rule` answers the option the player holds.</summary>
        string GameRule(string name, Action<GameRule> body);

        /// <summary>Records one defined_text provider for the native loader: the name is the [GetXxx]
        /// reference key, and its entries carry static text (a localisation key resolved through
        /// CSV, or literal text rendered verbatim) or a Func&lt;Character, string&gt; evaluated at
        /// render time, with an optional when trigger and weight, in source order, plus an
        /// optional fallback in either form; Random picks weighted (true, the engine default) or
        /// first-valid (false).</summary>
        string DefinedText(string name, Action<DefinedText> body);
    }

    /// <summary>The host's implementation of ICk2Net.</summary>
    public sealed class Ck2NetRegistry : ICk2Net
    {
        private readonly HttpApi _httpApi = new(new HttpRouteRegistry(), string.Empty);

        internal Ck2NetRegistry()
        {
        }

        public void Log(string line) => Ck2NetRuntime.WriteLog(line);

        public string ModPath => Ck2NetRuntime.CurrentModPath;

        public T Get<T>(string key) => CoSave.GetGlobal<T>(key);

        public void Set<T>(string key, T value) => CoSave.SetGlobal(key, value);

        public bool TryGet<T>(string key, out T value) => CoSave.TryGetGlobal(key, out value);

        public bool Has(string key) => CoSave.HasGlobal(key);

        public WorldCharacters Characters => default;

        public WorldProvinces Provinces => default;

        public WorldTitles Titles => default;

        public HttpApi HttpApi => _httpApi;

        public UiApi Ui => UiRuntime.ForCurrentMod();

        public KeybindApi Keybinds => KeybindRuntime.ForCurrentMod();

        public string Trigger(string name, Func<Character, bool> body) =>
            AddTrigger(name, body, Ck2NetRuntime.ValueKind.None);

        public string Trigger(string name, Func<Character, int, bool> body) =>
            AddTrigger(name, body, Ck2NetRuntime.ValueKind.Int);

        public string Trigger(string name, Func<Character, bool, bool> body) =>
            AddTrigger(name, body, Ck2NetRuntime.ValueKind.Bool);

        public string Trigger(string name, Func<Character, string, bool> body) =>
            AddTrigger(name, body, Ck2NetRuntime.ValueKind.String);

        public string Trigger(string name, Func<Character, Character, bool> body) =>
            AddTrigger(name, body, Ck2NetRuntime.ValueKind.Scope);

        public string Effect(string name, Action<Character> body) =>
            AddEffect(name, body, Ck2NetRuntime.ValueKind.None);

        public string Effect(string name, Action<Character, int> body) =>
            AddEffect(name, body, Ck2NetRuntime.ValueKind.Int);

        public string Effect(string name, Action<Character, bool> body) =>
            AddEffect(name, body, Ck2NetRuntime.ValueKind.Bool);

        public string Effect(string name, Action<Character, string> body) =>
            AddEffect(name, body, Ck2NetRuntime.ValueKind.String);

        public string Effect(string name, Action<Character, Character> body) =>
            AddEffect(name, body, Ck2NetRuntime.ValueKind.Scope);

        public string OverrideTrigger(string key, Func<Character, bool> body)
        {
            ArgumentNullException.ThrowIfNull(key);
            ArgumentNullException.ThrowIfNull(body);
            return Ck2NetRuntime.QueueTriggerOverride(key, false,
                Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None), Ck2NetRuntime.Store(body));
        }

        public string WrapTrigger(string key, Func<Character, Func<bool>, bool> body)
        {
            ArgumentNullException.ThrowIfNull(key);
            ArgumentNullException.ThrowIfNull(body);
            return Ck2NetRuntime.QueueTriggerOverride(key, true,
                Ck2NetRuntime.TriggerWrapBody(), Ck2NetRuntime.Store(body));
        }

        public string OverrideEffect(string key, Action<Character> body)
        {
            ArgumentNullException.ThrowIfNull(key);
            ArgumentNullException.ThrowIfNull(body);
            return Ck2NetRuntime.QueueEffectOverride(key, false,
                Ck2NetRuntime.EffectBody(Ck2NetRuntime.ValueKind.None), Ck2NetRuntime.Store(body));
        }

        public string WrapEffect(string key, Action<Character, Action> body)
        {
            ArgumentNullException.ThrowIfNull(key);
            ArgumentNullException.ThrowIfNull(body);
            return Ck2NetRuntime.QueueEffectOverride(key, true,
                Ck2NetRuntime.EffectWrapBody(), Ck2NetRuntime.Store(body));
        }

        public string ScoreValue(string name, Action<ScoreValue> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);
            var definition = new ScoreValue(Ck2NetRuntime.HasScoreValue(name));
            body(definition);
            int members = (definition.Multiply != null ? 1 : 0) + (definition.Add != null ? 1 : 0) +
                (definition.Set != null ? 1 : 0) + (definition.Wrap != null ? 1 : 0) +
                (definition.AddAfter != null ? 1 : 0);
            if (members > 1)
                throw new ArgumentException(
                    $"score value '{name}' sets {members} members; set at most one of Multiply, Add, Set, Wrap or AddAfter",
                    nameof(body));
            if (definition.Multiply != null)
                return Ck2NetRuntime.QueueScoreValue(name, definition.Exists ? 0 : 5,
                    Ck2NetRuntime.ScoreValueBody(),
                    Ck2NetRuntime.Store(definition.Multiply),
                    definition.Exists ? "score value multiply" : "score value define");
            if (definition.Add != null)
                return Ck2NetRuntime.QueueScoreValue(name, 1,
                    Ck2NetRuntime.ScoreValueBody(),
                    Ck2NetRuntime.Store(definition.Add), "score value add");
            if (definition.Set != null)
                return Ck2NetRuntime.QueueScoreValue(name, 2,
                    Ck2NetRuntime.ScoreValueBody(),
                    Ck2NetRuntime.Store(definition.Set), "score value set");
            if (definition.Wrap != null)
                return Ck2NetRuntime.QueueScoreValue(name, 3,
                    Ck2NetRuntime.ScoreValueWrapBody(), Ck2NetRuntime.Store(definition.Wrap),
                    "score value wrap");
            if (definition.AddAfter != null)
                return Ck2NetRuntime.QueueScoreValue(name, 4,
                    Ck2NetRuntime.ScoreValueBody(),
                    Ck2NetRuntime.Store(definition.AddAfter), "score value add-modifier");
            if (!definition.Exists)
                return Ck2NetRuntime.QueueScoreValue(name, 5,
                    Ck2NetRuntime.ScoreValueBody(),
                    Ck2NetRuntime.Store(new Func<Character, double>(me => 1.0)),
                    "score value define");
            return name;
        }

        public bool HasScoreValue(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            return Ck2NetRuntime.HasScoreValue(name);
        }

        public string ModifierProvider(string id,
            Func<Character, IReadOnlyList<(string Name, ModifierBlock Block)>> body)
        {
            ArgumentNullException.ThrowIfNull(id);
            ArgumentNullException.ThrowIfNull(body);

            string? problem = Ck2NetRuntime.KeyTextProblem(id);
            if (problem != null)
                throw new ArgumentException(
                    $"'{id}' is not a usable modifier provider id: {problem}", nameof(id));

            Ck2NetRuntime.QueueModifierProvider(id, Ck2NetRuntime.ModifierProviderBody(),
                Ck2NetRuntime.Store(body));
            return id;
        }

        public void CustomModifier(string key, Action<ModifierBlock>? baseBody = null, int icon = -1)
        {
            ArgumentNullException.ThrowIfNull(key);
            if (string.IsNullOrWhiteSpace(key))
                throw new ArgumentException("a custom modifier needs a key", nameof(key));

            // The base values are materialised first: a body that throws rejects the Configure
            // before the key is declared.
            var baseBlock = new ModifierBlock();
            if (baseBody != null)
                baseBody(baseBlock);

            string? refusal = CustomModifierStore.Declare(key, baseBlock, icon);
            if (refusal != null)
            {
                Ck2NetRuntime.WriteWarning(refusal);
                return;
            }
            EventModifier(key, m =>
            {
                if (icon >= 0)
                    m.Icon = icon;
                baseBody?.Invoke(m.Modifiers);
            });
            Ck2NetRuntime.QueueModifierSurfaceProvider();
        }

        public void DynamicModifier(string key, Action<DynamicModifierBlock> body)
        {
            ArgumentNullException.ThrowIfNull(key);
            ArgumentNullException.ThrowIfNull(body);
            if (string.IsNullOrWhiteSpace(key))
                throw new ArgumentException("a dynamic modifier needs a key", nameof(key));

            // The slots are materialised first: a body that throws rejects the Configure
            // before the key is declared.
            var block = new DynamicModifierBlock();
            body(block);

            string? refusal = DynamicModifierStore.Declare(key, block.CopySlots());
            if (refusal != null)
            {
                Ck2NetRuntime.WriteWarning(refusal);
                return;
            }
            Ck2NetRuntime.QueueModifierSurfaceProvider();
        }

        public string OnAction(OnActionKind action, Action<ActionContext> body) =>
            OnAction(action.ScriptName(), body);

        public string OnAction(string name, Action<ActionContext> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);
            Ck2NetRuntime.QueueAction(name, Ck2NetRuntime.ActionBody(),
                Ck2NetRuntime.Store(body));
            return name;
        }

        public string AddActionEvent(OnActionKind action, string eventName) =>
            AddActionEvent(action.ScriptName(), eventName);

        public string AddActionEvent(string actionName, string eventName)
        {
            ArgumentNullException.ThrowIfNull(actionName);
            ArgumentNullException.ThrowIfNull(eventName);
            Ck2NetRuntime.AddActionEvent(actionName, eventName);
            return eventName;
        }

        public string Decision(string name, Action<Decision> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Decision(name);
            body(definition);
            Ck2NetRuntime.QueueDecision(name, definition);
            return name;
        }

        public EventNamespace Namespace(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            return Ck2NetRuntime.QueueNamespace(name);
        }

        public string Building(string name, Action<Building> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Building(name);
            Ck2NetRuntime.PrefillContent("building", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string MinorTitle(string name, Action<MinorTitle> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new MinorTitle(name);
            Ck2NetRuntime.PrefillContent("minor_title", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string LawGroup(string name, Action<LawGroup> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new LawGroup(name);
            Ck2NetRuntime.PrefillContent("law_group", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Law(string name, Action<Law> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Law(name);
            Ck2NetRuntime.PrefillContent("law", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string JobTitle(string name, Action<JobTitle> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new JobTitle(name);
            Ck2NetRuntime.PrefillContent("job_title", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string JobAction(string name, Action<JobAction> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new JobAction(name);
            Ck2NetRuntime.PrefillContent("job_action", name, definition);
            body(definition);
            int declared = Ck2NetRuntime.DeclareContent(name, definition);
            if (declared != 0 && definition.Trigger != null)
                DefinitionClause("job_action", name, "trigger", ClauseInstall.Replace, definition.Trigger);
            if (declared != 0 && definition.Potential != null)
                DefinitionClause("job_action", name, "potential", ClauseInstall.Replace, definition.Potential);
            return name;
        }

        public string CouncilPosition(string name, Action<CouncilPosition> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new CouncilPosition(name);
            Ck2NetRuntime.PrefillContent("council_position", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string CbType(string name, Action<CbType> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new CbType(name);
            Ck2NetRuntime.PrefillContent("cb_type", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Mercenary(string name, Action<Mercenary> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Mercenary(name);
            Ck2NetRuntime.PrefillContent("mercenary", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Government(string name, Action<Government> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Government(name);
            Ck2NetRuntime.PrefillContent("government", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Government(string name, GovernmentSection section, Action<Government> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Government(name);
            Ck2NetRuntime.PrefillContent("government", name, definition);
            definition.Section = section;
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string RetinueSubunit(string name, Action<RetinueSubunit> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new RetinueSubunit(name);
            Ck2NetRuntime.PrefillContent("retinue_subunit", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Wonder(string name, Action<Wonder> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Wonder(name);
            Ck2NetRuntime.PrefillContent("wonder", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string WonderUpgrade(string name, Action<WonderUpgrade> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new WonderUpgrade(name);
            Ck2NetRuntime.PrefillContent("wonder_upgrade", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string TradeRoute(string name, Action<TradeRoute> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new TradeRoute(name);
            Ck2NetRuntime.PrefillContent("trade_route", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string OffmapPower(string name, Action<OffmapPower> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new OffmapPower(name);
            Ck2NetRuntime.PrefillContent("offmap_power", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string OffmapPolicy(string name, Action<OffmapPolicy> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new OffmapPolicy(name);
            Ck2NetRuntime.PrefillContent("offmap_policy", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string OffmapStatus(string name, Action<OffmapStatus> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new OffmapStatus(name);
            Ck2NetRuntime.PrefillContent("offmap_status", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string HoldingType(string name, Action<HoldingType> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new HoldingType(name);
            body(definition);
            if (definition.Trigger != null)
                Ck2NetRuntime.SetDefinitionClause("holding_type", name, "trigger",
                    definition.TriggerInstall, definition.Trigger);
            return name;
        }

        public string CultureGroup(string name, Action<CultureGroup> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new CultureGroup(name);
            Ck2NetRuntime.PrefillContent("culture_group", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Culture(string name, Action<Culture> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Culture(name);
            Ck2NetRuntime.PrefillContent("culture", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string ReligionGroup(string name, Action<ReligionGroup> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new ReligionGroup(name);
            Ck2NetRuntime.PrefillContent("religion_group", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Religion(string name, Action<Religion> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Religion(name);
            Ck2NetRuntime.PrefillContent("religion", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string ReligionFeature(string name, Action<ReligionFeatureGroup> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var group = new ReligionFeatureGroup(name);
            Ck2NetRuntime.PrefillContent("religion_feature_group", name, group);
            body(group);
            Ck2NetRuntime.DeclareContent(name, group);
            foreach (ReligionFeature feature in group.Features)
            {
                if (string.IsNullOrEmpty(feature.Group))
                    feature.Group = name;
                Ck2NetRuntime.DeclareContent(feature.Name, feature);
                Ck2NetRuntime.DeclareReligionFeatureMembers(feature.Name, feature);
            }
            return name;
        }

        public string SuccessionVoting(string name, Action<SuccessionVoting> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new SuccessionVoting(name);
            Ck2NetRuntime.PrefillContent("succession_voting", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Trait(string name, Action<Trait> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Trait(name);
            Ck2NetRuntime.PrefillContent("trait", name, definition);
            body(definition);
            int declared = Ck2NetRuntime.DeclareContent(name, definition);
            if (declared != 0 && definition.Potential != null)
                DefinitionClause("trait", name, "potential", definition.PotentialInstall,
                    definition.Potential);
            return name;
        }

        public string JobTitleClause(string name, JobTitleClauseField field, ClauseInstall mode,
            Func<Character, bool> condition)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(condition);
            return DefinitionClause("job_title", name, JobTitleClauseScript(field), mode, condition);
        }

        public string JobTitleClause(string name, JobTitleClauseField field, ClauseInstall mode,
            Action<Character> effect)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(effect);
            return DefinitionClause("job_title", name, JobTitleClauseScript(field), mode, effect);
        }

        public string DefinitionClause(string kind, string name, string field, ClauseInstall mode,
            Func<Character, bool> condition)
        {
            ArgumentNullException.ThrowIfNull(kind);
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(field);
            ArgumentNullException.ThrowIfNull(condition);
            Ck2NetRuntime.SetDefinitionClause(kind, name, field, mode, condition);
            return name;
        }

        public string DefinitionClause(string kind, string name, string field, ClauseInstall mode,
            Action<Character> effect)
        {
            ArgumentNullException.ThrowIfNull(kind);
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(field);
            ArgumentNullException.ThrowIfNull(effect);
            Ck2NetRuntime.SetDefinitionClause(kind, name, field, mode, effect);
            return name;
        }

        private static string JobTitleClauseScript(JobTitleClauseField field) => field switch
        {
            JobTitleClauseField.Allow => "allow",
            JobTitleClauseField.DismissTrigger => "dismiss_trigger",
            JobTitleClauseField.GainEffect => "gain_effect",
            JobTitleClauseField.LoseEffect => "lose_effect",
            JobTitleClauseField.RetireEffect => "retire_effect",
            JobTitleClauseField.DeathEffect => "death_effect",
            _ => throw new ArgumentOutOfRangeException(nameof(field)),
        };

        public string ReligionModifier(string name, Action<ReligionModifier> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new ReligionModifier(name);
            Ck2NetRuntime.PrefillContent("religion_modifier", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string OpinionModifier(string name, Action<OpinionModifier> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new OpinionModifier(name);
            Ck2NetRuntime.PrefillContent("opinion_modifier", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string EventModifier(string name, Action<EventModifier> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new EventModifier(name);
            Ck2NetRuntime.PrefillContent("event_modifier", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        /// <summary>The nickname kind needs nothing but its name: `nick_the_cuckoo = {}` is a whole
        /// definition and the text comes from the localisation key of the same name.</summary>
        public string Nickname(string name, Action<Nickname> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Nickname(name);
            Ck2NetRuntime.PrefillContent("nickname", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Sprite(string name, string source) => Sprite(name, source, static _ => { });

        public string Sprite(string name, string source, Action<Sprite> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(source);
            ArgumentNullException.ThrowIfNull(body);

            string? problem = Ck2NetRuntime.SpriteNameProblem(name);
            if (problem != null)
                throw new ArgumentException($"'{name}' is not a usable sprite name: {problem}", nameof(name));
            problem = Ck2NetRuntime.SpriteSourceProblem(source);
            if (problem != null)
                throw new ArgumentException($"'{source}' is not a usable sprite source path: {problem}", nameof(source));

            var sprite = new Sprite(name, source);
            Ck2NetRuntime.PrefillSprite(name, sprite);
            body(sprite);
            if (sprite.LoopCount < -1)
                throw new ArgumentException(
                    $"sprite '{name}': LoopCount {sprite.LoopCount} is below -1", nameof(body));

            Ck2NetRuntime.DeclareSprite(name, source, sprite);
            return name;
        }

        public string Artifact(string name, Action<Artifact> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Artifact(name);
            Ck2NetRuntime.PrefillContent("artifact", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Bloodline(string name, Action<Bloodline> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Bloodline(name);
            Ck2NetRuntime.PrefillContent("bloodline", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string Objective(string name, Action<Objective> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new Objective(name);
            Ck2NetRuntime.PrefillContent("objective", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string ExecutionMethod(string name, Action<ExecutionMethod> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new ExecutionMethod();
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string CouncilVoting(string name, Action<CouncilVoting> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new CouncilVoting(name);
            Ck2NetRuntime.PrefillContent("council_voting", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        public string GameRule(string name, Action<GameRule> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new GameRule(name);
            Ck2NetRuntime.PrefillContent("game_rule", name, definition);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        /// <summary>A defined_text provider: the name is the [GetXxx] reference key, and the body
        /// adds the entries in source order, the fallback text and Random (true weights, false
        /// answers the first qualifying entry).</summary>
        public string DefinedText(string name, Action<DefinedText> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);

            var definition = new DefinedText(name);
            body(definition);
            Ck2NetRuntime.DeclareContent(name, definition);
            return name;
        }

        private static string AddTrigger<TDelegate>(string name, TDelegate body, Ck2NetRuntime.ValueKind kind)
            where TDelegate : Delegate
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);
            return Ck2NetRuntime.QueueTrigger(name, kind, Ck2NetRuntime.TriggerBody(kind), Ck2NetRuntime.Store(body));
        }

        private static string AddEffect<TDelegate>(string name, TDelegate body, Ck2NetRuntime.ValueKind kind)
            where TDelegate : Delegate
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);
            return Ck2NetRuntime.QueueEffect(name, kind, Ck2NetRuntime.EffectBody(kind), Ck2NetRuntime.Store(body));
        }
    }
}
