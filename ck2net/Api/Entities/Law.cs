using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The law's script section, mapped to the ctor's flags at +0x910..+0x913.</summary>
    public enum LawSection
    {
        Laws = 0,
        SuccessionLaws = 1,
        GenderLaws = 2,
        DeJureLaws = 3,
    }

    /// <summary>The hand part of Law: the section selector, the parent group and the refused weighted block.</summary>
    public sealed partial class Law
    {
        public Law()
            : base("law")
        {
        }

        internal const int kHandMembers = 3;

        /// <summary>The script block the law belongs to (laws, succession_laws, gender_laws, de_jure_laws).</summary>
        public LawSection Section
        {
            get => GetBag<LawSection>("section", LawSection.Laws);
            set => Set("section", (int)value);
        }

        /// <summary>The law_group name; required for a new laws or de_jure_laws law.</summary>
        public string? Group
        {
            get => GetBag<string?>("group", null);
            set
            {
                if (!string.IsNullOrEmpty(value))
                    Set("group", value!);
            }
        }

        /// <summary>The weighted default_selection block at +0x698. Accepted in the surface but
        /// refused by DeclareContent in this build (the block is implemented with the law
        /// weighted clauses later).</summary>
        public DecisionScore? DefaultSelection { get; set; }
    }
}
