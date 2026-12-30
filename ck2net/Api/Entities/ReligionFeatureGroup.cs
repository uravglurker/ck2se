using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of ReligionFeatureGroup: the nested child feature list. Buttons is the generated group field list at +0x30; a feature group is declared with net.ReligionFeature and each nested feature is declared as a religion_feature child under it.</summary>
    public sealed partial class ReligionFeatureGroup
    {
        public ReligionFeatureGroup()
            : base("religion_feature_group")
        {
        }

        internal const int kHandMembers = 1;

        /// <summary>The nested feature declarations of this group; each entry is declared as a religion_feature child whose Group is this group's block name. Use Feature(name, body) to prefill an existing child before the body runs.</summary>
        public IList<ReligionFeature> Features { get; } = new List<ReligionFeature>();

        /// <summary>Creates one nested feature under this group: prefills its readable fields when the engine already holds the feature name, runs body and queues the feature for declaration when the group is declared.</summary>
        public ReligionFeatureGroup Feature(string name, Action<ReligionFeature> body)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(body);
            var feature = new ReligionFeature(name);
            Ck2NetRuntime.PrefillContent("religion_feature", name, feature);
            body(feature);
            feature.Group = Name;
            Features.Add(feature);
            return this;
        }
    }
}
