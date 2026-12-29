using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    /// <summary>Proves AddTrait/HasTrait/Traits/RemoveTrait on a live character and puts the
    /// character's prior trait state back.</summary>
    internal static class TraitProbe
    {
        private const string TraitName = "brave";

        internal static ProbeResult Run(ProbeContext context)
        {
            Character target = context.Character;
            if (!target.IsValid)
                return ProbeResult.Fail("no live character to probe");

            bool hadBefore = target.HasTrait(TraitName);
            Trait trait = Trait.Get(TraitName);
            if (!trait.IsValid)
                return ProbeResult.Fail("trait '" + TraitName
                    + "' did not resolve in this host (needs the live game)");

            if (hadBefore)
                target.RemoveTrait(TraitName);

            target.AddTrait(TraitName);
            bool hasAfterAdd = target.HasTrait(TraitName);
            bool listedAfterAdd = ContainsTraitId(target, trait.Id);
            target.RemoveTrait(TraitName);
            bool hasAfterRemove = target.HasTrait(TraitName);

            bool restored;
            if (hadBefore)
            {
                target.AddTrait(TraitName);
                restored = target.HasTrait(TraitName);
            }
            else
            {
                restored = !target.HasTrait(TraitName);
            }

            bool pass = hasAfterAdd && listedAfterAdd && !hasAfterRemove && restored;
            string detail = "trait '" + TraitName + "' (id " + trait.Id + "): had=" + hadBefore
                + ", AddTrait -> HasTrait=" + hasAfterAdd + ", Traits contains id="
                + listedAfterAdd + ", RemoveTrait -> HasTrait=" + hasAfterRemove
                + ", restored=" + restored;
            return pass ? ProbeResult.Ok(detail) : ProbeResult.Fail(detail);
        }

        private static bool ContainsTraitId(Character target, int traitId)
        {
            foreach (int id in target.Traits)
            {
                if (id == traitId)
                    return true;
            }
            return false;
        }
    }
}
