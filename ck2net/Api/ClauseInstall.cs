using System;

namespace Ck2Net.Api
{
    /// <summary>How an explicit managed clause joins an embedded compound clause slot.</summary>
    public enum ClauseInstall
    {
        /// <summary>Append a child: a trigger ANDs with the original body; an effect runs after it.</summary>
        Attach = 0,

        /// <summary>Destroy the original children, then install the managed body as the only child.</summary>
        Replace = 1,
    }

    /// <summary>The six embedded clause slots of a job_title definition, in script-name order.</summary>
    public enum JobTitleClauseField
    {
        Allow,
        DismissTrigger,
        GainEffect,
        LoseEffect,
        RetireEffect,
        DeathEffect,
    }
}
