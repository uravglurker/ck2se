using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    /// <summary>Checks the job-title surface: the declared job title and the two shipped-title
    /// clause installs are recorded at Configure; this probe reads has_job_title by name and
    /// reports honestly when the character holds neither title.</summary>
    internal static class JobTitleProbe
    {
        internal const string DeclaredJobTitle = "ck2net_verify_probe_job";
        internal const string ShippedJobTitle = "job_chancellor";

        internal static ProbeResult Run(ProbeContext context)
        {
            Character target = context.Character;
            if (!target.IsValid)
                return ProbeResult.Fail("no live character to probe");

            bool declaredHeld = target.HasJobTitle(DeclaredJobTitle);
            bool shippedHeld = target.HasJobTitle(ShippedJobTitle);
            string detail = "declared job_title '" + DeclaredJobTitle + "' (title key, salary/prestige,"
                + " dignity, opinion effect, one action and Allow/GainEffect clauses) and shipped '"
                + ShippedJobTitle + "' clauses (Allow Attach, GainEffect Replace) were declared at "
                + "Configure; HasJobTitle(declared)=" + declaredHeld + ", HasJobTitle(shipped)="
                + shippedHeld;
            if (!declaredHeld && !shippedHeld)
            {
                return ProbeResult.Fail(detail + " - the character holds neither job title, so the "
                    + "engine's held-job resolution and the installed clauses cannot be observed "
                    + "on this character (grant a job title; needs the live game)");
            }
            return ProbeResult.Ok(detail);
        }
    }
}
