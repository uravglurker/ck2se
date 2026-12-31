using System;
using System.Threading;

namespace Ck2Net.Api
{
    /// <summary>A reference to a content declaration by kind and name. Create it before the
    /// declaration (a static readonly field is fine): the name is known immediately, the engine id
    /// fills in after the content window. It converts implicitly to its name so every member that
    /// takes a definition name accepts it.</summary>
    public class ContentRef
    {
        private int _reported;

        public ContentRef(string kind, string name)
        {
            ArgumentNullException.ThrowIfNull(kind);
            ArgumentNullException.ThrowIfNull(name);
            Kind = kind;
            Name = name;
        }

        /// <summary>The content kind (the descriptor name, for example trait).</summary>
        public string Kind { get; }

        /// <summary>The definition name as the engine registry knows it.</summary>
        public string Name { get; }

        /// <summary>The engine id after the content window: a trait ordinal or another id field
        /// the kind carries, -1 before the window, when unresolved, and for a kind the engine does
        /// not number.</summary>
        public int Id
        {
            get
            {
                Resolve(out int id);
                return id;
            }
        }

        /// <summary>True after the content window when the declaration applied or the shipped
        /// definition exists; false before the window and when the declaration was refused.</summary>
        public bool IsValid => Resolve(out _);

        /// <summary>The name, so string contexts accept the reference without a conversion call.</summary>
        public override string ToString() => Name;

        /// <summary>Any member that takes a definition name accepts the reference through this.</summary>
        public static implicit operator string(ContentRef reference) =>
            reference is null ? string.Empty : reference.Name;

        internal bool Resolve(out int id)
        {
            id = -1;
            if (string.IsNullOrEmpty(Kind) || string.IsNullOrEmpty(Name))
                return false;
            byte status;
            int resolvedId;
            try
            {
                status = Ck2NetRuntime.ContentLookup(Kind, Name, out resolvedId);
            }
            catch
            {
                return false;
            }
            if (status == 1)
            {
                id = resolvedId;
                return true;
            }
            if (status == 2)
                ReportUnresolved();
            return false;
        }

        private void ReportUnresolved()
        {
            if (Interlocked.Exchange(ref _reported, 1) != 0)
                return;
            Ck2NetRuntime.WriteWarning(
                $"ck2net: content reference '{Kind}:{Name}' did not resolve - no applied declaration with that name");
        }
    }

    public sealed class BuildingRef : ContentRef
    {
        public BuildingRef(string name) : base("building", name) { }
    }

    public sealed class MinorTitleRef : ContentRef
    {
        public MinorTitleRef(string name) : base("minor_title", name) { }
    }

    public sealed class LawGroupRef : ContentRef
    {
        public LawGroupRef(string name) : base("law_group", name) { }
    }

    public sealed class LawRef : ContentRef
    {
        public LawRef(string name) : base("law", name) { }
    }

    public sealed class JobTitleRef : ContentRef
    {
        public JobTitleRef(string name) : base("job_title", name) { }
    }

    public sealed class JobActionRef : ContentRef
    {
        public JobActionRef(string name) : base("job_action", name) { }
    }

    public sealed class CouncilPositionRef : ContentRef
    {
        public CouncilPositionRef(string name) : base("council_position", name) { }
    }

    public sealed class CbTypeRef : ContentRef
    {
        public CbTypeRef(string name) : base("cb_type", name) { }
    }

    public sealed class MercenaryRef : ContentRef
    {
        public MercenaryRef(string name) : base("mercenary", name) { }
    }

    public sealed class GovernmentRef : ContentRef
    {
        public GovernmentRef(string name) : base("government", name) { }
    }

    public sealed class RetinueSubunitRef : ContentRef
    {
        public RetinueSubunitRef(string name) : base("retinue_subunit", name) { }
    }

    public sealed class WonderRef : ContentRef
    {
        public WonderRef(string name) : base("wonder", name) { }
    }

    public sealed class WonderUpgradeRef : ContentRef
    {
        public WonderUpgradeRef(string name) : base("wonder_upgrade", name) { }
    }

    public sealed class TradeRouteRef : ContentRef
    {
        public TradeRouteRef(string name) : base("trade_route", name) { }
    }

    public sealed class OffmapPowerRef : ContentRef
    {
        public OffmapPowerRef(string name) : base("offmap_power", name) { }
    }

    public sealed class OffmapPolicyRef : ContentRef
    {
        public OffmapPolicyRef(string name) : base("offmap_policy", name) { }
    }

    public sealed class OffmapStatusRef : ContentRef
    {
        public OffmapStatusRef(string name) : base("offmap_status", name) { }
    }

    public sealed class TraitRef : ContentRef
    {
        public TraitRef(string name) : base("trait", name) { }
    }

    public sealed class CultureGroupRef : ContentRef
    {
        public CultureGroupRef(string name) : base("culture_group", name) { }
    }

    public sealed class CultureRef : ContentRef
    {
        public CultureRef(string name) : base("culture", name) { }
    }

    public sealed class ReligionGroupRef : ContentRef
    {
        public ReligionGroupRef(string name) : base("religion_group", name) { }
    }

    public sealed class ReligionRef : ContentRef
    {
        public ReligionRef(string name) : base("religion", name) { }
    }

    public sealed class ReligionFeatureGroupRef : ContentRef
    {
        public ReligionFeatureGroupRef(string name) : base("religion_feature_group", name) { }
    }

    public sealed class ReligionFeatureRef : ContentRef
    {
        public ReligionFeatureRef(string name) : base("religion_feature", name) { }
    }

    public sealed class ReligionModifierRef : ContentRef
    {
        public ReligionModifierRef(string name) : base("religion_modifier", name) { }
    }

    public sealed class SuccessionVotingRef : ContentRef
    {
        public SuccessionVotingRef(string name) : base("succession_voting", name) { }
    }

    public sealed class CouncilVotingRef : ContentRef
    {
        public CouncilVotingRef(string name) : base("council_voting", name) { }
    }

    public sealed class OpinionModifierRef : ContentRef
    {
        public OpinionModifierRef(string name) : base("opinion_modifier", name) { }
    }

    public sealed class EventModifierRef : ContentRef
    {
        public EventModifierRef(string name) : base("event_modifier", name) { }
    }

    public sealed class NicknameRef : ContentRef
    {
        public NicknameRef(string name) : base("nickname", name) { }
    }

    public sealed class ArtifactRef : ContentRef
    {
        public ArtifactRef(string name) : base("artifact", name) { }
    }

    public sealed class BloodlineRef : ContentRef
    {
        public BloodlineRef(string name) : base("bloodline", name) { }
    }

    public sealed class ObjectiveRef : ContentRef
    {
        public ObjectiveRef(string name) : base("objective", name) { }
    }

    public sealed class ExecutionMethodRef : ContentRef
    {
        public ExecutionMethodRef(string name) : base("execution_method", name) { }
    }

    public sealed class GameRuleRef : ContentRef
    {
        public GameRuleRef(string name) : base("game_rule", name) { }
    }

    public sealed class DefinedTextRef : ContentRef
    {
        public DefinedTextRef(string name) : base("defined_text", name) { }
    }
}
