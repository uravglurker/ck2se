using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    /// <summary>Proves AddModifier/HasModifier/RemoveModifier on a shipped character modifier
    /// and reports whether add_character_modifier accepts a net.EventModifier definition.</summary>
    internal static class CharacterModifierProbe
    {
        // common/event_modifiers/00_event_modifiers.txt, student_of_strategy (martial = 1).
        internal const string ShippedModifier = "student_of_strategy";
        private const int TimedDays = 5;

        internal static ProbeResult Run(ProbeContext context)
        {
            Character target = context.Character;
            if (!target.IsValid)
                return ProbeResult.Fail("no live character to probe");

            bool hadShippedBefore = target.HasModifier(ShippedModifier);
            if (hadShippedBefore)
                target.RemoveModifier(ShippedModifier);

            bool timedAdd = target.AddModifier(ShippedModifier, TimedDays);
            bool timedSeen = target.HasModifier(ShippedModifier);
            bool timedRemoved = target.RemoveModifier(ShippedModifier);
            bool timedGone = !target.HasModifier(ShippedModifier);

            bool permanentAdd = target.AddModifier(ShippedModifier);
            bool permanentSeen = target.HasModifier(ShippedModifier);
            bool permanentRemoved = target.RemoveModifier(ShippedModifier);
            bool permanentGone = !target.HasModifier(ShippedModifier);

            bool restored;
            if (hadShippedBefore)
            {
                target.AddModifier(ShippedModifier);
                restored = target.HasModifier(ShippedModifier);
            }
            else
            {
                restored = !target.HasModifier(ShippedModifier);
            }

            bool shippedPass = timedAdd && timedSeen && timedRemoved && timedGone
                && permanentAdd && permanentSeen && permanentRemoved && permanentGone
                && restored;

            string declared = Ck2NetVerifyMod.DeclaredEventModifier;
            bool hadDeclaredBefore = target.HasModifier(declared);
            if (hadDeclaredBefore)
                target.RemoveModifier(declared);

            bool declaredAdd = target.AddModifier(declared, TimedDays);
            bool declaredSeen = target.HasModifier(declared);
            bool declaredRemoved = target.RemoveModifier(declared);
            bool declaredGone = !target.HasModifier(declared);
            if (hadDeclaredBefore)
                target.AddModifier(declared);

            bool declaredPass = declaredAdd && declaredSeen && declaredRemoved && declaredGone;

            bool pass = shippedPass && declaredPass;
            string detail = "shipped '" + ShippedModifier + "': days=" + TimedDays
                + " add=" + timedAdd + " seen=" + timedSeen + " removed=" + timedRemoved
                + " gone=" + timedGone + "; permanent add=" + permanentAdd + " seen="
                + permanentSeen + " removed=" + permanentRemoved + " gone=" + permanentGone
                + " restored=" + restored + "; declared event modifier '" + declared
                + "': AddModifier=" + declaredAdd + " HasModifier=" + declaredSeen
                + " RemoveModifier=" + declaredRemoved + " gone=" + declaredGone
                + " (add_character_modifier " + (declaredSeen ? "sees" : "does not see")
                + " net.EventModifier definitions)";
            if (!timedAdd && !permanentAdd && !declaredAdd)
                detail += "; no live character modifier store (needs the live game)";
            return pass ? ProbeResult.Ok(detail) : ProbeResult.Fail(detail);
        }
    }
}
