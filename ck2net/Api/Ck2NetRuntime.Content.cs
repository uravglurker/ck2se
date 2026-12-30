using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    internal static unsafe partial class Ck2NetRuntime
    {
        internal const int ReligionPublic = 0;
        internal const int ReligionSecret = 1;
        internal const int ReligionTrue = 2;

        internal const int ReligionNameOfReligion = 0;
        internal const int ReligionNameOfGroup = 1;

        internal const int ReligionNameOfCultureGroup = 2;

        /// <summary>The character's religion of one kind, resolved in one native call: the object, its registry ordinal (-1 when the registry does not hold it there) and its group.</summary>
        internal static bool ReligionOf(nint character, int kind, out nint religion, out int id,
            out nint group)
        {
            religion = 0;
            id = -1;
            group = 0;
            if (character == 0)
                return false;

            int ordinal = -1;
            nint object_ = 0;
            nint group_ = 0;
            int found = Host.ReligionOf(character, kind, &ordinal, &object_, &group_);
            if (found == 0 || object_ == 0)
                return false;

            religion = object_;
            id = ordinal;
            group = group_;
            return true;
        }

        /// <summary>One object's own name - a religion's or a group's - read live.</summary>
        internal static unsafe string ReligionName(nint object_, int kind)
        {
            if (object_ == 0)
                return string.Empty;

            const int capacity = 200;
            byte* buffer = stackalloc byte[capacity];
            int written = Host.ReligionName(object_, kind, buffer, capacity);
            if (written <= 0)
                return string.Empty;
            return Encoding.UTF8.GetString(buffer, written);
        }

        /// <summary>A script name -&gt; the object the registry holds it as.</summary>
        internal static unsafe bool ReligionNamed(string name, int kind, out nint object_)
        {
            object_ = 0;
            if (string.IsNullOrEmpty(name))
                return false;

            nint resolved = 0;
            fixed (byte* utf8 = Utf8Z(name))
            {
                if (Host.ReligionNamed((nint)utf8, kind, &resolved) != 0 && resolved != 0)
                {
                    object_ = resolved;
                    return true;
                }
            }
            ReportReligionName(name, kind);
            return false;
        }

        private const int ReligionReportedMax = 16;

        private static readonly ulong[] ReligionReported = new ulong[ReligionReportedMax];

        private static int _religionReportedCount;

        private static void ReportReligionName(string name, int kind)
        {
            ulong hash = 1469598103934665603UL;
            hash = Mix(hash, (ulong)kind + 1UL);
            for (int index = 0; index < name.Length; ++index)
                hash = Mix(hash, name[index]);

            if (!FirstReport(ReligionReported, ref _religionReportedCount, hash))
                return;

            LogLine(1,
                kind == ReligionNameOfGroup
                    ? $"ck2net: religion_group '{name}' is not a group in this build's registry - answering false"
                    : $"ck2net: religion '{name}' is not a religion in this build's registry - answering false");
        }

        /// <summary>The character's culture, resolved in one native call: the object at +0x170 that passes its own IsValid. false for an empty character.</summary>
        internal static bool CultureOf(nint character, out nint culture)
        {
            culture = 0;
            if (character == 0)
                return false;

            nint object_ = 0;
            if (Host.CultureOf(character, &object_) == 0 || object_ == 0)
                return false;

            culture = object_;
            return true;
        }

        /// <summary>The province's culture, resolved in one native call: the object the engine's own
        /// province getter answers (0x140930E70) and that passes its own IsValid. false for an id
        /// outside the world's province table, an object the getter cannot read, or no live world.</summary>
        internal static unsafe bool ProvinceCultureOf(int provinceId, out nint culture)
        {
            culture = 0;
            if (!_bound || provinceId <= 0)
                return false;

            nint object_ = 0;
            if (Host.ProvinceCulture(provinceId, &object_) == 0 || object_ == 0)
                return false;

            culture = object_;
            return true;
        }

        /// <summary>The province's religion: the object the engine's own province getter answers
        /// (0x140931360), with its registry ordinal and group, when it passes its own IsValid.</summary>
        internal static unsafe bool ProvinceReligionOf(int provinceId, out nint religion, out int id,
            out nint group)
        {
            religion = 0;
            id = -1;
            group = 0;
            if (!_bound || provinceId <= 0)
                return false;

            int ordinal = -1;
            nint object_ = 0;
            nint group_ = 0;
            if (Host.ProvinceReligion(provinceId, &ordinal, &object_, &group_) == 0 || object_ == 0)
                return false;

            religion = object_;
            id = ordinal;
            group = group_;
            return true;
        }

        /// <summary>`culture = &lt;culture&gt;` on a character: the engine's own setter
        /// (0x1401FA4A0 through the effect body 0x14059F840#L45-L62); 1 written.</summary>
        internal static byte SetCulture(nint character, nint culture) =>
            Host.SetCulture(character, culture);

        /// <summary>`religion = &lt;religion&gt;` on a character: the engine's own setter
        /// (0x1401F90F0 through the effect body 0x140563970#L58-L121); 1 written.</summary>
        internal static byte SetReligion(nint character, nint religion) =>
            Host.SetReligion(character, religion);

        /// <summary>A culture's own name, read live off the object.</summary>
        internal static unsafe string CultureName(nint object_)
        {
            if (object_ == 0)
                return string.Empty;

            const int capacity = 200;
            byte* buffer = stackalloc byte[capacity];
            int written = Host.CultureName(object_, buffer, capacity);
            if (written <= 0)
                return string.Empty;
            return Encoding.UTF8.GetString(buffer, written);
        }

        /// <summary>A script name -&gt; the culture the registry holds it as.</summary>
        internal static unsafe bool CultureNamed(string name, out nint culture)
        {
            culture = 0;
            if (string.IsNullOrEmpty(name))
                return false;

            nint resolved = 0;
            fixed (byte* utf8 = Utf8Z(name))
            {
                if (Host.CultureNamed((nint)utf8, &resolved) != 0 && resolved != 0)
                {
                    culture = resolved;
                    return true;
                }
            }
            ReportCultureName(name);
            return false;
        }

        private const int CultureReportedMax = 16;

        private static readonly ulong[] CultureReported = new ulong[CultureReportedMax];

        private static int _cultureReportedCount;

        private static void ReportCultureName(string name)
        {
            ulong hash = 1469598103934665603UL;
            for (int index = 0; index < name.Length; ++index)
                hash = Mix(hash, name[index]);

            if (!FirstReport(CultureReported, ref _cultureReportedCount, hash))
                return;

            LogLine(1,
                $"ck2net: culture '{name}' is not a culture in this build's registry - answering false");
        }

        /// <summary>A culture group's own name, read live off the object at +0x58, through the name entry with the culture-group kind.</summary>
        internal static string CultureGroupName(nint object_) =>
            ReligionName(object_, ReligionNameOfCultureGroup);

        /// <summary>A group name -&gt; the object the culture registry's group list holds it as.</summary>
        internal static unsafe bool CultureGroupNamed(string name, out nint group)
        {
            group = 0;
            if (string.IsNullOrEmpty(name))
                return false;

            nint resolved = 0;
            fixed (byte* utf8 = Utf8Z(name))
            {
                if (Host.ReligionNamed((nint)utf8, ReligionNameOfCultureGroup, &resolved) != 0 &&
                    resolved != 0)
                {
                    group = resolved;
                    return true;
                }
            }
            ReportCultureGroupName(name);
            return false;
        }

        // Same bounded set as the other two name reports.
        private const int CultureGroupReportedMax = 16;

        private static readonly ulong[] CultureGroupReported = new ulong[CultureGroupReportedMax];

        private static int _cultureGroupReportedCount;

        private static void ReportCultureGroupName(string name)
        {
            ulong hash = 1469598103934665603UL;
            for (int index = 0; index < name.Length; ++index)
                hash = Mix(hash, name[index]);

            if (!FirstReport(CultureGroupReported, ref _cultureGroupReportedCount, hash))
                return;

            LogLine(1,
                $"ck2net: culture_group '{name}' is not a group in this build's registry - answering false");
        }

        /// <summary>Resolves a title by its pool id, in one native call.</summary>
        internal static unsafe bool TitleGet(int id, out nint title)
        {
            title = 0;
            nint resolved = 0;
            if (Host.TitleGet(id, &resolved) == 0 || resolved == 0)
                return false;
            title = resolved;
            return true;
        }

        /// <summary>A title's name, read live off the CTitle the record points at. null when the record has no title data (a null CTitle or the empty-title object) and when the engine's bytes.</summary>
        internal static unsafe string? TitleName(nint title)
        {
            if (title == 0)
                return null;

            const int capacity = 512;
            byte* buffer = stackalloc byte[capacity];
            int written = Host.TitleName(title, buffer, capacity);
            if (written < 0)
                return null;
            return Encoding.UTF8.GetString(buffer, written);
        }

        /// <summary>The pool slot an object already carries, or -1 when the pool does not own it.</summary>
        internal static int TitleId(nint title) => title == 0 ? -1 : Host.TitleId(title);

        /// <summary>The character the CTitle's +0x498 names, or 0 for no holder and for a title with no title data. 0x140A61850#L1056-L1079</summary>
        internal static nint TitleHolder(nint title) => title == 0 ? 0 : Host.TitleHolder(title);

        /// <summary>The county's province id at the title's CTitle +0x3e4 (ABI entry 56), or 0 for a non-county title and a null handle. 0x140B2BFC0#L63-L81</summary>
        internal static int TitleProvince(nint title) => title == 0 ? 0 : Host.TitleProvince(title);

        /// <summary>The `has_building` test in title scope: the holding's own building vector scanned for the definition the name resolves to (ABI entry 64).</summary>
        internal static unsafe bool TitleHasBuilding(nint title, string name)
        {
            if (title == 0 || name.Length == 0)
                return false;
            fixed (byte* utf8 = Utf8Z(name))
                return Host.TitleHasBuilding(title, (nint)utf8) != 0;
        }

        /// <summary>`add_building` in title scope: the holding's own building vector gains the
        /// definition the name resolves to, through the settlement writer the effect calls
        /// (0x14056D010#L92). False for a null handle, an unknown name, or a building of another
        /// holding type (the effect does nothing there: 0x14056D010#L80).</summary>
        internal static unsafe bool TitleAddBuilding(nint title, string name)
        {
            if (title == 0 || string.IsNullOrEmpty(name))
                return false;
            fixed (byte* utf8 = Utf8Z(name))
                return Host.TitleAddBuilding(title, (nint)utf8) != 0;
        }

        /// <summary>`remove_building` in title scope: the same vector loses the definition
        /// (0x14056D5F0#L84).</summary>
        internal static unsafe bool TitleRemoveBuilding(nint title, string name)
        {
            if (title == 0 || string.IsNullOrEmpty(name))
                return false;
            fixed (byte* utf8 = Utf8Z(name))
                return Host.TitleRemoveBuilding(title, (nint)utf8) != 0;
        }

        /// <summary>Wraps a registered decision's effect (optionIndex -1) or one option's effect in the engine's own tooltip class (ABI entry 63).</summary>
        internal static unsafe void SetEffectTooltip(string name, int optionIndex, EffectTooltip tooltip)
        {
            if (tooltip.TooltipKind == EffectTooltip.Kind.None)
                return;

            string? textKey = tooltip.TextKey;
            fixed (byte* nameUtf8 = Utf8Z(name))
            fixed (byte* textUtf8 = textKey != null ? Utf8Z(textKey) : null)
            {
                byte set = Host.SetEffectTooltip((nint)nameUtf8, optionIndex,
                    (int)tooltip.TooltipKind, (nint)textUtf8);
                if (set != 0)
                    return;
            }

            string wrapper = tooltip.TooltipKind == EffectTooltip.Kind.Custom
                ? "custom_tooltip"
                : "hidden_tooltip";
            string slot = optionIndex < 0
                ? "its effect"
                : $"option {optionIndex + 1}'s effect";
            LogLine(1, $"ck2net: mod '{CurrentModId}': '{name}' {slot} could not be wrapped in a {wrapper} - the body still runs and describes nothing");
        }

        /// <summary>Resolves a content reference by (kind, name): 1 resolved with its id, 0 before the
        /// content window, 2 unresolved after it, 6 invalid request. Never throws for an unbound host.</summary>
        internal static unsafe byte ContentLookup(string kind, string name, out int id)
        {
            id = -1;
            if (!_bound || string.IsNullOrEmpty(kind) || string.IsNullOrEmpty(name))
                return 0;
            Table table = Host;
            if (table.ContentLookup == null)
                return 0;
            int resolved = -1;
            fixed (byte* kindUtf8 = Utf8Z(kind))
            fixed (byte* nameUtf8 = Utf8Z(name))
            {
                byte status = table.ContentLookup((nint)kindUtf8, (nint)nameUtf8, &resolved);
                if (status == 1)
                    id = resolved;
                return status;
            }
        }

        /// <summary>A trait name -&gt; the engine id (the u32 at trait+0xe8c) and the trait object, in one native call.</summary>
        internal static unsafe bool TraitNamed(string name, out int id, out nint trait)
        {
            id = -1;
            trait = 0;
            if (string.IsNullOrEmpty(name))
                return false;

            int resolvedId = -1;
            nint resolved = 0;
            fixed (byte* utf8 = Utf8Z(name))
            {
                if (Host.TraitNamed((nint)utf8, &resolvedId, &resolved) != 0 && resolved != 0)
                {
                    id = resolvedId;
                    trait = resolved;
                    return true;
                }
            }
            ReportTraitName(name);
            return false;
        }

        /// <summary>The character's u16 trait vector, asked for one already-resolved id: the same comparison the name form makes, without the registry lookup.</summary>
        internal static bool HasTraitId(nint character, int id) =>
            character != 0 && id >= 0 && Host.HasTraitId(character, id) != 0;

        /// <summary>A religion object's registry ordinal, or -1 for a null object and one the registry does not hold at the index the object claims.</summary>
        internal static int ReligionId(nint religion) =>
            religion == 0 ? -1 : Host.ReligionId(religion);

        private const int TraitReportedMax = 16;

        private static readonly ulong[] TraitReported = new ulong[TraitReportedMax];

        private static int _traitReportedCount;

        private static void ReportTraitName(string name)
        {
            ulong hash = 1469598103934665603UL;
            for (int index = 0; index < name.Length; ++index)
                hash = Mix(hash, name[index]);

            if (!FirstReport(TraitReported, ref _traitReportedCount, hash))
                return;

            LogLine(1,
                $"ck2net: trait '{name}' is not a trait in this build's registry - answering an invalid handle");
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct ContentFieldSpec
        {
            public nint Field;
            public int Type;
            public int Reserved;
            public long Integer;
            public nint Text;
            public nint Items;
            public int ItemCount;
            public int ItemsReserved;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct SuccessionVotingStanceSpecNative
        {
            public nint Name;
            public int Factor;
            public int Icon;
            public nint Body;
            public nint State;
            public nint Specs;
            public int Count;
            public int Reserved;
        }

        private static int ContentValueType(object? value) => value switch
        {
            sbyte => 0,
            int => 1,
            long => 2,
            bool => 3,
            float => 4,
            string => 5,
            string[] => 6,
            int[] => 6,
            _ => 1,
        };

        private static unsafe string ReadUtf8z(byte[] buffer, int offset)
        {
            if (offset < 0 || offset >= buffer.Length)
                return string.Empty;
            int end = offset;
            while (end < buffer.Length && buffer[end] != 0)
                ++end;
            return Encoding.UTF8.GetString(buffer, offset, end - offset);
        }

        /// <summary>Reads the live existing definition's readable fields (ABI ReadContentFields)
        /// into the definition bag as the prefilled baseline before the builder runs. Status 1
        /// (no existing definition) or any other non-zero answer leaves the bag untouched so a
        /// new declaration starts from defaults.</summary>
        internal static unsafe void PrefillContent(string kind, string name,
            ContentDefinition definition)
        {
            if (!_bound || string.IsNullOrEmpty(kind) || string.IsNullOrEmpty(name))
                return;

            byte[]? data = null;
            fixed (byte* kindUtf8 = Utf8Z(kind))
            fixed (byte* nameUtf8 = Utf8Z(name))
            {
                int required = 0;
                byte status = Host.ReadContentFields((nint)kindUtf8, (nint)nameUtf8, 0, 0,
                    &required);
                if (status == 4 && required >= 16)
                {
                    byte[] buffer = new byte[required];
                    fixed (byte* outUtf8 = buffer)
                    {
                        int written = 0;
                        status = Host.ReadContentFields((nint)kindUtf8, (nint)nameUtf8,
                            (nint)outUtf8, required, &written);
                        if (status == 0 && written >= 16)
                        {
                            if (written != buffer.Length)
                                Array.Resize(ref buffer, written);
                            data = buffer;
                        }
                    }
                }
            }
            if (data == null)
                return;

            int version = BitConverter.ToInt32(data, 0);
            int headerSize = BitConverter.ToInt32(data, 4);
            int fieldCount = BitConverter.ToInt32(data, 8);
            if (version != 1 || headerSize < 16 || fieldCount < 0)
                return;
            for (int index = 0; index < fieldCount; ++index)
            {
                int record = headerSize + index * 32;
                if (record < 0 || record + 32 > data.Length)
                    break;
                string field = ReadUtf8z(data, BitConverter.ToInt32(data, record));
                if (field.Length == 0)
                    continue;
                int type = BitConverter.ToInt32(data, record + 4);
                long integer = BitConverter.ToInt64(data, record + 8);
                int textOffset = BitConverter.ToInt32(data, record + 16);
                int itemsOffset = BitConverter.ToInt32(data, record + 20);
                int itemCount = BitConverter.ToInt32(data, record + 24);
                switch (type)
                {
                case 0:
                    definition.PrefillValue(field, unchecked((byte)integer));
                    break;
                case 1:
                    definition.PrefillValue(field, unchecked((int)integer));
                    break;
                case 2:
                    definition.PrefillValue(field, integer);
                    break;
                case 3:
                    definition.PrefillValue(field, integer != 0);
                    break;
                case 4:
                    definition.PrefillValue(field,
                        BitConverter.Int32BitsToSingle(unchecked((int)integer)));
                    break;
                case 5:
                case 10:
                    if (textOffset >= 0)
                        definition.PrefillValue(field, ReadUtf8z(data, textOffset));
                    break;
                case 6:
                case 12:
                {
                    IList<string> list = definition.PrefillList(field);
                    for (int item = 0; item < itemCount; ++item)
                    {
                        int cell = itemsOffset + item * 4;
                        if (cell < 0 || cell + 4 > data.Length)
                            break;
                        list.Add(ReadUtf8z(data, BitConverter.ToInt32(data, cell)));
                    }
                    break;
                }
                case 7:
                    definition.PrefillValue(field, unchecked((int)integer));
                    break;
                }
            }
            definition.SealPrefill();
        }

        /// <summary>Hands one content definition to the native host; 0 when the host refused it.</summary>
        internal static unsafe int DeclareContent(string name, ContentDefinition definition)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(definition);
            if (!_bound)
                return 0;

            string modId = CurrentModId;
            if (modId.Length == 0)
            {
                LogLine(LogLevelError,
                    $"ck2net: {definition.ContentKind} '{name}' declared outside a mod's Configure - refused");
                return 0;
            }

            var values = new Dictionary<string, ContentValue>(StringComparer.Ordinal);
            var authored = new HashSet<string>(StringComparer.Ordinal);
            int order = 0;
            bool hasOrder = false;
            int baseline = definition.PrefillBaseline;
            for (int index = 0; index < definition.Values.Count; ++index)
            {
                ContentValue value = definition.Values[index];
                if (string.Equals(value.Field, "$order", StringComparison.Ordinal))
                {
                    if (value.Value is int recordedOrder)
                    {
                        order = recordedOrder;
                        hasOrder = true;
                    }
                    continue;
                }
                values[value.Field] = value;
                if (index >= baseline)
                    authored.Add(value.Field);
            }
            // Prefilled values the builder left untouched are not writes: only what the builder
            // set after the baseline is sent back to the host.
            var untouched = new List<string>();
            foreach (string field in values.Keys)
            {
                if (!authored.Contains(field))
                    untouched.Add(field);
            }
            foreach (string field in untouched)
                values.Remove(field);

            var allocations = new List<nint>();
            nint Utf8(string? text)
            {
                if (text == null)
                    return 0;
                nint pointer = Marshal.StringToCoTaskMemUTF8(text);
                allocations.Add(pointer);
                return pointer;
            }

            var specs = new ContentFieldSpec[values.Count];
            try
            {
                int index = 0;
                foreach (KeyValuePair<string, ContentValue> pair in values)
                {
                    ContentValue value = pair.Value;
                    ContentFieldSpec spec = default;
                    spec.Field = Utf8(pair.Key);
                    spec.Type = ContentValueType(value.Value);
                    switch (value.Value)
                    {
                    case string text:
                        spec.Text = Utf8(text);
                        break;
                    case string[] items:
                        var pointers = new nint[items.Length];
                        for (int item = 0; item < items.Length; ++item)
                            pointers[item] = Utf8(items[item]);
                        nint block = Marshal.AllocCoTaskMem(IntPtr.Size * items.Length);
                        allocations.Add(block);
                        Marshal.Copy(pointers, 0, block, items.Length);
                        spec.Items = block;
                        spec.ItemCount = items.Length;
                        break;
                    case int[] numbers:
                        var numberPointers = new nint[numbers.Length];
                        for (int item = 0; item < numbers.Length; ++item)
                            numberPointers[item] = Utf8(numbers[item].ToString(System.Globalization.CultureInfo.InvariantCulture));
                        nint numberBlock = Marshal.AllocCoTaskMem(IntPtr.Size * numbers.Length);
                        allocations.Add(numberBlock);
                        Marshal.Copy(numberPointers, 0, numberBlock, numbers.Length);
                        spec.Items = numberBlock;
                        spec.ItemCount = numbers.Length;
                        break;
                    case bool boolean:
                        spec.Integer = boolean ? 1 : 0;
                        break;
                    case int number:
                        spec.Integer = number;
                        break;
                    case long wide:
                        spec.Integer = wide;
                        break;
                    case sbyte small:
                        spec.Integer = small;
                        break;
                    case byte tiny:
                        spec.Integer = tiny;
                        break;
                    case float single:
                        spec.Integer = BitConverter.SingleToInt32Bits(single);
                        break;
                    }
                    specs[index++] = spec;
                }

                fixed (byte* kindUtf8 = Utf8Z(definition.ContentKind))
                fixed (byte* modUtf8 = Utf8Z(modId))
                fixed (byte* nameUtf8 = Utf8Z(name))
                fixed (ContentFieldSpec* fieldSpecs = specs)
                {
                    if (definition is Building building)
                    {
                        nint potentialBody =
                            building.Potential != null ? TriggerBody(ValueKind.None) : 0;
                        nint potentialState =
                            building.Potential != null ? Store(building.Potential) : 0;
                        nint triggerBody =
                            building.Trigger != null ? TriggerBody(ValueKind.None) : 0;
                        nint triggerState = building.Trigger != null ? Store(building.Trigger) : 0;
                        byte registered = Host.RegisterBuilding(
                            (nint)kindUtf8, (nint)modUtf8, (nint)nameUtf8, order,
                            hasOrder ? 1 : 0, (nint)fieldSpecs, specs.Length, potentialBody,
                            potentialState, triggerBody, triggerState);
                        if (registered == 0)
                        {
                            ReleaseState(potentialState);
                            ReleaseState(triggerState);
                            return 0;
                        }
                        RecordSlot(potentialState, "building", name, "potential");
                        RecordSlot(triggerState, "building", name, "trigger");
                        return 1;
                    }
                    if (definition is MinorTitle minorTitle)
                    {
                        nint holdBody =
                            minorTitle.AllowedToHold != null ? TriggerBody(ValueKind.None) : 0;
                        nint holdState =
                            minorTitle.AllowedToHold != null ? Store(minorTitle.AllowedToHold) : 0;
                        nint grantBody =
                            minorTitle.AllowedToGrant != null ? TriggerBody(ValueKind.None) : 0;
                        nint grantState =
                            minorTitle.AllowedToGrant != null ? Store(minorTitle.AllowedToGrant) : 0;
                        nint gainBody =
                            minorTitle.GainEffect != null ? EffectBody(ValueKind.None) : 0;
                        nint gainState =
                            minorTitle.GainEffect != null ? Store(minorTitle.GainEffect) : 0;
                        nint loseBody =
                            minorTitle.LoseEffect != null ? EffectBody(ValueKind.None) : 0;
                        nint loseState =
                            minorTitle.LoseEffect != null ? Store(minorTitle.LoseEffect) : 0;
                        byte registered = Host.RegisterMinorTitle(
                            (nint)kindUtf8, (nint)modUtf8, (nint)nameUtf8, order,
                            hasOrder ? 1 : 0, (nint)fieldSpecs, specs.Length, holdBody, holdState,
                            grantBody, grantState, gainBody, gainState, loseBody, loseState);
                        if (registered == 0)
                        {
                            ReleaseState(holdState);
                            ReleaseState(grantState);
                            ReleaseState(gainState);
                            ReleaseState(loseState);
                            return 0;
                        }
                        RecordSlot(holdState, "minor_title", name, "allowed_to_hold");
                        RecordSlot(grantState, "minor_title", name, "allowed_to_grant");
                        RecordSlot(gainState, "minor_title", name, "gain_effect");
                        RecordSlot(loseState, "minor_title", name, "lose_effect");
                        return 1;
                    }
                    if (definition is JobTitle jobTitle)
                    {
                        nint allowBody =
                            jobTitle.Allow != null ? TriggerBody(ValueKind.None) : 0;
                        nint allowState =
                            jobTitle.Allow != null ? Store(jobTitle.Allow) : 0;
                        nint dismissBody =
                            jobTitle.DismissTrigger != null ? TriggerBody(ValueKind.None) : 0;
                        nint dismissState =
                            jobTitle.DismissTrigger != null ? Store(jobTitle.DismissTrigger) : 0;
                        nint gainBody =
                            jobTitle.GainEffect != null ? EffectBody(ValueKind.None) : 0;
                        nint gainState =
                            jobTitle.GainEffect != null ? Store(jobTitle.GainEffect) : 0;
                        nint loseBody =
                            jobTitle.LoseEffect != null ? EffectBody(ValueKind.None) : 0;
                        nint loseState =
                            jobTitle.LoseEffect != null ? Store(jobTitle.LoseEffect) : 0;
                        nint retireBody =
                            jobTitle.RetireEffect != null ? EffectBody(ValueKind.None) : 0;
                        nint retireState =
                            jobTitle.RetireEffect != null ? Store(jobTitle.RetireEffect) : 0;
                        nint deathBody =
                            jobTitle.DeathEffect != null ? EffectBody(ValueKind.None) : 0;
                        nint deathState =
                            jobTitle.DeathEffect != null ? Store(jobTitle.DeathEffect) : 0;
                        byte registered = Host.RegisterJobTitle(
                            (nint)kindUtf8, (nint)modUtf8, (nint)nameUtf8, order,
                            hasOrder ? 1 : 0, (nint)fieldSpecs, specs.Length, allowBody, allowState,
                            dismissBody, dismissState, gainBody, gainState, loseBody, loseState,
                            retireBody, retireState, deathBody, deathState);
                        if (registered == 0)
                        {
                            ReleaseState(allowState);
                            ReleaseState(dismissState);
                            ReleaseState(gainState);
                            ReleaseState(loseState);
                            ReleaseState(retireState);
                            ReleaseState(deathState);
                            return 0;
                        }
                        RecordSlot(allowState, "job_title", name, "allow");
                        RecordSlot(dismissState, "job_title", name, "dismiss_trigger");
                        RecordSlot(gainState, "job_title", name, "gain_effect");
                        RecordSlot(loseState, "job_title", name, "lose_effect");
                        RecordSlot(retireState, "job_title", name, "retire_effect");
                        RecordSlot(deathState, "job_title", name, "death_effect");
                        return 1;
                    }
                    if (definition is DefinedText definedText)
                    {
                        IReadOnlyList<DefinedTextEntry> entries = definedText.Entries;
                        var entrySpecs = new DefinedTextEntrySpecV2Native[entries.Count];
                        var entryStates = new List<(int Index, nint State, string Slot)>();
                        for (int entryIndex = 0; entryIndex < entries.Count; ++entryIndex)
                        {
                            DefinedTextEntry entry = entries[entryIndex];
                            entrySpecs[entryIndex].Weight = entry.Weight;
                            if (entry.TextFactory != null)
                            {
                                entrySpecs[entryIndex].TextBody = DefinedTextTextBody();
                                nint textState = Store(entry.TextFactory);
                                entrySpecs[entryIndex].TextState = textState;
                                entryStates.Add((entryIndex, textState,
                                    $"entry {entryIndex + 1} text"));
                            }
                            else
                            {
                                entrySpecs[entryIndex].Text = Utf8(entry.Text ?? string.Empty);
                            }
                            if (entry.Trigger != null)
                            {
                                entrySpecs[entryIndex].TriggerBody = TriggerBody(ValueKind.None);
                                nint state = Store(entry.Trigger);
                                entrySpecs[entryIndex].TriggerState = state;
                                entryStates.Add((entryIndex, state,
                                    $"entry {entryIndex + 1} trigger"));
                            }
                        }
                        nint fallbackText = definedText.FallbackText != null
                            ? Utf8(definedText.FallbackText)
                            : 0;
                        nint fallbackBody = 0;
                        nint fallbackState = 0;
                        if (definedText.FallbackFactory != null)
                        {
                            fallbackBody = DefinedTextTextBody();
                            fallbackState = Store(definedText.FallbackFactory);
                            entryStates.Add((-1, fallbackState, "fallback text"));
                        }
                        fixed (DefinedTextEntrySpecV2Native* entryPointers = entrySpecs)
                        {
                            byte registered = Host.RegisterDefinedTextV2(
                                (nint)kindUtf8, (nint)modUtf8, (nint)nameUtf8,
                                (nint)entryPointers, entrySpecs.Length, fallbackText, fallbackBody,
                                fallbackState, definedText.Random ? (byte)1 : (byte)0);
                            if (registered == 0)
                            {
                                foreach ((int _, nint state, string _) in entryStates)
                                    ReleaseState(state);
                                return 0;
                            }
                        }
                        foreach ((int _, nint state, string slot) in entryStates)
                            RecordSlot(state, "defined_text", name, slot);
                        return 1;
                    }
                    int declared = Host.DeclareContent((nint)kindUtf8, (nint)modUtf8,
                        (nint)nameUtf8, order, hasOrder ? 1 : 0, (nint)fieldSpecs, specs.Length);
                    if (declared != 0 && definition is Law law)
                        DeclareLawClauses(name, law);
                    if (declared != 0 && definition is SuccessionVoting voting)
                        DeclareSuccessionVotingBlocks(name, voting);
                    if (declared != 0 && definition is CouncilPosition position)
                        DeclareCouncilPositionBlocks(modId, name, position);
                    if (declared != 0 && definition is CouncilVoting councilVoting)
                        DeclareCouncilVotingMembers(name, councilVoting);
                    if (declared != 0 && definition is CbType cbType)
                        DeclareCbTypeMembers(modId, name, cbType);
                    if (declared != 0 && definition is Government government)
                        DeclareGovernmentMembers(name, government);
                    if (declared != 0 && definition is RetinueSubunit retinue)
                        DeclareRetinueSubunitMembers(name, retinue);
                    if (declared != 0 && definition is Wonder wonder)
                        DeclareWonderMembers(name, wonder);
                    if (declared != 0 && definition is WonderUpgrade upgrade)
                        DeclareWonderUpgradeMembers(modId, name, upgrade);
                    if (declared != 0 && definition is TradeRoute tradeRoute)
                        DeclareTradeRouteMembers(name, tradeRoute);
                    if (declared != 0 && definition is OffmapPower offmapPower)
                        DeclareOffmapPowerMembers(name, offmapPower);
                    if (declared != 0 && definition is OffmapPolicy offmapPolicy)
                        DeclareOffmapPolicyMembers(name, offmapPolicy);
                    if (declared != 0 && definition is OffmapStatus offmapStatus)
                        DeclareOffmapStatusMembers(name, offmapStatus);
                    if (declared != 0 && definition is Artifact artifact)
                        DeclareArtifactMembers(name, artifact);
                    if (declared != 0 && definition is Bloodline bloodline)
                        DeclareBloodlineMembers(name, bloodline);
                    if (declared != 0 && definition is Objective objective)
                        DeclareObjectiveMembers(CurrentModId, name, objective);
                    if (declared != 0 && definition is ExecutionMethod executionMethod)
                        DeclareExecutionMethodMembers(name, executionMethod);
                    return declared != 0 ? 1 : 0;
                }
            }
            finally
            {
                foreach (nint pointer in allocations)
                    Marshal.FreeCoTaskMem(pointer);
            }
        }

        /// <summary>Records the clause and weighted-block members of a Law declaration after its field bag: inline trigger/effect slots go through SetDefinitionClause in Replace mode, pointer-stored triggers and weighted blocks through SetLawClause. A member left null is not sent, so a declaration naming an existing law leaves that parsed clause alone.</summary>
        private static unsafe void DeclareLawClauses(string name, Law law)
        {
            string modId = CurrentModId;
            if (law.Potential != null) SetLawTriggerClause(modId, name, 0, "potential", law.Potential);
            if (law.FromPotential != null)
                SetLawTriggerClause(modId, name, 1, "from_potential", law.FromPotential);
            if (law.ThirdPartyPotential != null)
                SetLawTriggerClause(modId, name, 2, "third_party_potential",
                    law.ThirdPartyPotential);
            if (law.Allow != null)
                SetDefinitionClause("law", name, "allow", ClauseInstall.Replace, law.Allow);
            if (law.RevokeAllowed != null)
                SetDefinitionClause("law", name, "revoke_allowed", ClauseInstall.Replace,
                    law.RevokeAllowed);
            if (law.ThirdPartyAllow != null)
                SetDefinitionClause("law", name, "third_party_allow", ClauseInstall.Replace,
                    law.ThirdPartyAllow);
            if (law.Effect != null)
                SetDefinitionClause("law", name, "effect", ClauseInstall.Replace, law.Effect);
            if (law.RevokeEffect != null)
                SetDefinitionClause("law", name, "revoke_effect", ClauseInstall.Replace,
                    law.RevokeEffect);
            if (law.PassEffect != null)
                SetDefinitionClause("law", name, "pass_effect", ClauseInstall.Replace, law.PassEffect);
            if (law.AiWillDo != null)
                SetLawScoreClause(modId, name, 3, "ai_will_do", law.AiWillDo, true, 0, -1);
            if (law.DefaultSelection != null)
                SetLawScoreClause(modId, name, 4, "default_selection", law.DefaultSelection, false,
                    0, -1);
            if (law.ThirdPartyScore != null)
                SetLawScoreClause(modId, name, 5, "third_party_score", law.ThirdPartyScore, false,
                    0, -1);
            if (law.AiAcceptance != null)
                SetLawScoreClause(modId, name, 6, "ai_acceptance", law.AiAcceptance, false,
                    law.AiAcceptance.YesThreshold,
                    law.AiAcceptance.ShowMaybeForHuman is bool maybe ? (maybe ? 1 : 0) : -1);
        }

        private static unsafe void SetLawTriggerClause(string modId, string name, int slot,
            string slotName, Func<Character, bool> condition)
        {
            nint state = Store(condition);
            nint body = TriggerBody(ValueKind.None);
            byte recorded;
            fixed (byte* modUtf8 = Utf8Z(modId))
            fixed (byte* nameUtf8 = Utf8Z(name))
            {
                recorded = Host.SetLawClause((nint)modUtf8, (nint)nameUtf8, slot, 0f, body,
                    state, 0, 0, 0, -1);
            }
            if (recorded == 0)
            {
                ReleaseState(state);
                return;
            }
            RecordSlot(state, "law", name, slotName);
        }

        private static unsafe void SetLawScoreClause(string modId, string name, int slot,
            string slotName, DecisionScore score, bool factorIsFloat, int yesThreshold,
            int showMaybe)
        {
            var states = new List<(nint State, string Slot)>();
            nint body = 0;
            nint state = 0;
            if (score.Trigger != null)
            {
                body = TriggerBody(ValueKind.None);
                state = Store(score.Trigger);
                states.Add((state, slotName + " trigger"));
            }
            int count = score.Modifier.Count;
            EventTimeModifierSpec* specs = stackalloc EventTimeModifierSpec[count];
            for (int index = 0; index < count; ++index)
                FillScoreSpec(score.Modifier[index], specs + index, index, slotName, states);
            float factor = factorIsFloat ? score.Factor : (float)(int)MathF.Round(score.Factor);
            byte recorded;
            fixed (byte* modUtf8 = Utf8Z(modId))
            fixed (byte* nameUtf8 = Utf8Z(name))
            {
                recorded = Host.SetLawClause((nint)modUtf8, (nint)nameUtf8, slot, factor, body,
                    state, count > 0 ? (nint)specs : 0, count, yesThreshold, showMaybe);
            }
            if (recorded == 0)
            {
                foreach ((nint failed, _) in states)
                    ReleaseState(failed);
                return;
            }
            foreach ((nint owned, string slotLabel) in states)
                RecordSlot(owned, "law", name, slotLabel);
        }

        /// <summary>Records the hand clause member of a RetinueSubunit declaration after its field bag: the embedded potential clause at +0x468 goes through the clause seam in Replace mode. Omitted, nothing is sent, so an existing subunit keeps its parsed clause.</summary>
        private static void DeclareRetinueSubunitMembers(string name, RetinueSubunit retinue)
        {
            if (retinue.Potential != null)
                SetDefinitionClause("retinue_subunit", name, "potential", ClauseInstall.Replace,
                    retinue.Potential);
        }

        /// <summary>Records the hand clause members of a Wonder declaration after its field bag: potential and active go through the clause seam in Replace mode. Omitted members send nothing, so an existing wonder keeps its parsed clauses; flags and available_upgrades record through the bag list helper and stay create-only.</summary>
        private static void DeclareWonderMembers(string name, Wonder wonder)
        {
            if (wonder.Potential != null)
                SetDefinitionClause("wonder", name, "potential", ClauseInstall.Replace, wonder.Potential);
            if (wonder.Active != null)
                SetDefinitionClause("wonder", name, "active", ClauseInstall.Replace, wonder.Active);
        }

        /// <summary>Records the hand members of a WonderUpgrade declaration after its field bag: allow, potential and active go through the clause seam in Replace mode and ai_will_do goes to the int-factor weighted-block entry. Omitted members send nothing, so an existing upgrade keeps its parsed clauses and block; flags stays create-only.</summary>
        private static void DeclareWonderUpgradeMembers(string modId, string name,
            WonderUpgrade upgrade)
        {
            if (upgrade.Allow != null)
                SetDefinitionClause("wonder_upgrade", name, "allow", ClauseInstall.Replace, upgrade.Allow);
            if (upgrade.Potential != null)
                SetDefinitionClause("wonder_upgrade", name, "potential", ClauseInstall.Replace, upgrade.Potential);
            if (upgrade.Active != null)
                SetDefinitionClause("wonder_upgrade", name, "active", ClauseInstall.Replace, upgrade.Active);
            if (upgrade.AiWillDo != null)
                SetContentWeightedBlock(modId, "wonder_upgrade", name, "ai_will_do", upgrade.AiWillDo);
        }

        private static void DeclareTradeRouteMembers(string name, TradeRoute route)
        {
            if (route.TradePostDisplayTrigger != null)
                SetDefinitionClause("trade_route", name, "trade_post_display_trigger",
                    ClauseInstall.Replace, route.TradePostDisplayTrigger);
        }

        private static void DeclareOffmapPowerMembers(string name, OffmapPower power)
        {
            if (power.DiplomaticRange != null)
                SetDefinitionClause("offmap_power", name, "diplomatic_range", ClauseInstall.Replace,
                    power.DiplomaticRange);
            if (power.TributeDecisionsTrigger != null)
                SetDefinitionClause("offmap_power", name, "tribute_decisions_trigger",
                    ClauseInstall.Replace, power.TributeDecisionsTrigger);
            if (power.BoonDecisionsTrigger != null)
                SetDefinitionClause("offmap_power", name, "boon_decisions_trigger",
                    ClauseInstall.Replace, power.BoonDecisionsTrigger);
            if (power.DisplayTrigger != null)
                SetDefinitionClause("offmap_power", name, "display_trigger", ClauseInstall.Replace,
                    power.DisplayTrigger);
        }

        private static void DeclareOffmapPolicyMembers(string name, OffmapPolicy policy)
        {
            if (policy.IsVisible != null)
                SetDefinitionClause("offmap_policy", name, "is_visible", ClauseInstall.Replace,
                    policy.IsVisible);
        }

        private static void DeclareOffmapStatusMembers(string name, OffmapStatus status)
        {
            if (status.IsVisible != null)
                SetDefinitionClause("offmap_status", name, "is_visible", ClauseInstall.Replace,
                    status.IsVisible);
        }

        private static void DeclareArtifactMembers(string name, Artifact artifact)
        {
            if (artifact.IsVisible != null)
                SetDefinitionClause("artifact", name, "is_visible", ClauseInstall.Replace,
                    artifact.IsVisible);
            if (artifact.Active != null)
                SetDefinitionClause("artifact", name, "active", ClauseInstall.Replace,
                    artifact.Active);
            if (artifact.AllowedGift != null)
                SetDefinitionClause("artifact", name, "allowed_gift", ClauseInstall.Replace,
                    artifact.AllowedGift);
        }

        private static void DeclareBloodlineMembers(string name, Bloodline bloodline)
        {
            if (bloodline.Active != null)
                SetDefinitionClause("bloodline", name, "active", ClauseInstall.Replace,
                    bloodline.Active);
        }

        private static void DeclareObjectiveMembers(string modId, string name, Objective objective)
        {
            if (objective.Abort != null) SetDefinitionClause("objective", name, "abort", ClauseInstall.Replace, objective.Abort);
            if (objective.Potential != null) SetDefinitionClause("objective", name, "potential", ClauseInstall.Replace, objective.Potential);
            if (objective.TargetPotential != null) SetDefinitionClause("objective", name, "target_potential", ClauseInstall.Replace, objective.TargetPotential);
            if (objective.Allow != null) SetDefinitionClause("objective", name, "allow", ClauseInstall.Replace, objective.Allow);
            if (objective.AllowJoin != null) SetDefinitionClause("objective", name, "allow_join", ClauseInstall.Replace, objective.AllowJoin);
            if (objective.PlayerAllow != null) SetDefinitionClause("objective", name, "player_allow", ClauseInstall.Replace, objective.PlayerAllow);
            if (objective.Success != null) SetDefinitionClause("objective", name, "success", ClauseInstall.Replace, objective.Success);
            if (objective.SocietyPlot != null) SetDefinitionClause("objective", name, "society_plot", ClauseInstall.Replace, objective.SocietyPlot);
            if (objective.Effect != null) SetDefinitionClause("objective", name, "effect", ClauseInstall.Replace, objective.Effect);
            if (objective.AbortEffect != null) SetDefinitionClause("objective", name, "abort_effect", ClauseInstall.Replace, objective.AbortEffect);
            if (objective.CreationEffect != null) SetDefinitionClause("objective", name, "creation_effect", ClauseInstall.Replace, objective.CreationEffect);
            if (objective.Chance != null) SetContentWeightedBlock(modId, "objective", name, "chance", objective.Chance);
            if (objective.Membership != null) SetContentWeightedBlock(modId, "objective", name, "membership", objective.Membership);
        }

        private static void DeclareExecutionMethodMembers(string name, ExecutionMethod method)
        {
            if (method.Trigger != null) SetDefinitionClause("execution_method", name, "trigger", ClauseInstall.Replace, method.Trigger);
            if (method.ExtraEffect != null) SetDefinitionClause("execution_method", name, "extra_effect", ClauseInstall.Replace, method.ExtraEffect);
            if (method.WeightMultiplier != null) SetContentWeightedBlock(CurrentModId, "execution_method", name, "weight_multiplier", method.WeightMultiplier);
        }

        /// <summary>Records the hand clause members of a Government declaration after its field bag: the base 0x940 clauses go through the clause seam in Replace mode (the pointer-stored triggers create or reuse their 0x60 block; the embedded triggers/effects join their compound). Omitted members send nothing, so an existing government keeps its parsed clauses.</summary>
        private static void DeclareGovernmentMembers(string name, Government government)
        {
            if (government.Potential != null) SetDefinitionClause("government", name, "potential", ClauseInstall.Replace, government.Potential);
            if (government.FromPotential != null) SetDefinitionClause("government", name, "from_potential", ClauseInstall.Replace, government.FromPotential);
            if (government.ThirdPartyPotential != null) SetDefinitionClause("government", name, "third_party_potential", ClauseInstall.Replace, government.ThirdPartyPotential);
            if (government.ThirdPartyAllow != null) SetDefinitionClause("government", name, "third_party_allow", ClauseInstall.Replace, government.ThirdPartyAllow);
            if (government.Allow != null) SetDefinitionClause("government", name, "allow", ClauseInstall.Replace, government.Allow);
            if (government.RevokeAllowed != null) SetDefinitionClause("government", name, "revoke_allowed", ClauseInstall.Replace, government.RevokeAllowed);
            if (government.Effect != null) SetDefinitionClause("government", name, "effect", ClauseInstall.Replace, government.Effect);
            if (government.PassEffect != null) SetDefinitionClause("government", name, "pass_effect", ClauseInstall.Replace, government.PassEffect);
            if (government.RevokeEffect != null) SetDefinitionClause("government", name, "revoke_effect", ClauseInstall.Replace, government.RevokeEffect);
        }

        /// <summary>Records the hand members of a CouncilPosition declaration after its field bag: Potential and WarTarget go through the clause seam in Replace mode (the pointer-stored trigger fields) and Selection and DefaultSelection go to the descriptor-driven weighted-block entry. Omitted members send nothing, so an existing position keeps its parsed clauses and blocks.</summary>
        private static unsafe void DeclareCouncilPositionBlocks(string modId, string name,
            CouncilPosition position)
        {
            if (position.Potential != null)
                SetDefinitionClause("council_position", name, "potential", ClauseInstall.Replace,
                    position.Potential);
            if (position.WarTarget != null)
                SetDefinitionClause("council_position", name, "war_target", ClauseInstall.Replace,
                    position.WarTarget);
            if (position.Selection != null)
                SetContentWeightedBlock(modId, "council_position", name, "selection",
                    position.Selection);
            if (position.DefaultSelection != null)
                SetContentWeightedBlock(modId, "council_position", name, "default_selection",
                    position.DefaultSelection);
        }

        internal static void DeclareReligionFeatureMembers(string name, ReligionFeature feature)
        {
            if (feature.Trigger != null)
                SetDefinitionClause("religion_feature", name, "trigger", ClauseInstall.Replace,
                    feature.Trigger);
            if (feature.Potential != null)
                SetDefinitionClause("religion_feature", name, "potential", ClauseInstall.Replace,
                    feature.Potential);
            if (feature.Effect != null)
                SetDefinitionClause("religion_feature", name, "effect", ClauseInstall.Replace,
                    feature.Effect);
            if (feature.AiWillDo != null)
                SetContentWeightedBlock(CurrentModId, "religion_feature", name, "ai_will_do",
                    feature.AiWillDo);
        }

        private static void DeclareCouncilVotingMembers(string name, CouncilVoting voting)
        {
            foreach (CouncilVotingTrigger trigger in voting.Triggers)
            {
                if (trigger == null || string.IsNullOrEmpty(trigger.Name) || trigger.Trigger == null)
                    continue;
                SetDefinitionClause("council_voting", name, "triggers." + trigger.Name,
                    ClauseInstall.Replace, trigger.Trigger);
            }
        }

        private static unsafe void SetContentWeightedBlock(string modId, string kind, string name,
            string field, ScoreBlock block)
        {
            var states = new List<(nint State, string Slot)>();
            nint body = 0;
            nint state = 0;
            if (block.Trigger != null)
            {
                body = TriggerBody(ValueKind.None);
                state = Store(block.Trigger);
                states.Add((state, field + " trigger"));
            }
            int count = block.Modifier.Count;
            EventTimeModifierSpec* specs = stackalloc EventTimeModifierSpec[count];
            for (int index = 0; index < count; ++index)
                FillScoreSpec(block.Modifier[index], specs + index, index, field, states);
            byte recorded;
            fixed (byte* kindUtf8 = Utf8Z(kind))
            fixed (byte* modUtf8 = Utf8Z(modId))
            fixed (byte* nameUtf8 = Utf8Z(name))
            fixed (byte* fieldUtf8 = Utf8Z(field))
            {
                recorded = Host.SetContentWeightedBlock((nint)kindUtf8, (nint)modUtf8,
                    (nint)nameUtf8, (nint)fieldUtf8, block.Factor, body, state,
                    count > 0 ? (nint)specs : 0, count);
            }
            if (recorded == 0)
            {
                foreach ((nint failed, _) in states)
                    ReleaseState(failed);
                return;
            }
            foreach ((nint owned, string slotLabel) in states)
                RecordSlot(owned, kind, name, slotLabel);
        }

        /// <summary>Records the hand members of a CbType declaration after its field bag: the five trigger clauses and eighteen effect blocks go through the clause seam in Replace mode and the five float-factor weighted blocks go to the descriptor-driven float weighted-block entry. Omitted members send nothing, so an existing casus belli keeps its parsed clauses and blocks.</summary>
        private static void DeclareCbTypeMembers(string modId, string name, CbType cb)
        {
            if (cb.IsValid != null) SetDefinitionClause("cb_type", name, "is_valid", ClauseInstall.Replace, cb.IsValid);
            if (cb.IsValidTitle != null) SetDefinitionClause("cb_type", name, "is_valid_title", ClauseInstall.Replace, cb.IsValidTitle);
            if (cb.CanUse != null) SetDefinitionClause("cb_type", name, "can_use", ClauseInstall.Replace, cb.CanUse);
            if (cb.CanUseGui != null) SetDefinitionClause("cb_type", name, "can_use_gui", ClauseInstall.Replace, cb.CanUseGui);
            if (cb.CanUseTitle != null) SetDefinitionClause("cb_type", name, "can_use_title", ClauseInstall.Replace, cb.CanUseTitle);
            if (cb.OnAdd != null) SetDefinitionClause("cb_type", name, "on_add", ClauseInstall.Replace, cb.OnAdd);
            if (cb.OnAddTitle != null) SetDefinitionClause("cb_type", name, "on_add_title", ClauseInstall.Replace, cb.OnAddTitle);
            if (cb.OnAddPosttitle != null) SetDefinitionClause("cb_type", name, "on_add_posttitle", ClauseInstall.Replace, cb.OnAddPosttitle);
            if (cb.OnSuccess != null) SetDefinitionClause("cb_type", name, "on_success", ClauseInstall.Replace, cb.OnSuccess);
            if (cb.OnSuccessTitle != null) SetDefinitionClause("cb_type", name, "on_success_title", ClauseInstall.Replace, cb.OnSuccessTitle);
            if (cb.OnSuccessPosttitle != null) SetDefinitionClause("cb_type", name, "on_success_posttitle", ClauseInstall.Replace, cb.OnSuccessPosttitle);
            if (cb.OnFail != null) SetDefinitionClause("cb_type", name, "on_fail", ClauseInstall.Replace, cb.OnFail);
            if (cb.OnFailTitle != null) SetDefinitionClause("cb_type", name, "on_fail_title", ClauseInstall.Replace, cb.OnFailTitle);
            if (cb.OnFailPosttitle != null) SetDefinitionClause("cb_type", name, "on_fail_posttitle", ClauseInstall.Replace, cb.OnFailPosttitle);
            if (cb.OnReverseDemand != null) SetDefinitionClause("cb_type", name, "on_reverse_demand", ClauseInstall.Replace, cb.OnReverseDemand);
            if (cb.OnReverseDemandTitle != null) SetDefinitionClause("cb_type", name, "on_reverse_demand_title", ClauseInstall.Replace, cb.OnReverseDemandTitle);
            if (cb.OnReverseDemandPosttitle != null) SetDefinitionClause("cb_type", name, "on_reverse_demand_posttitle", ClauseInstall.Replace, cb.OnReverseDemandPosttitle);
            if (cb.OnAttackerLeaderDeath != null) SetDefinitionClause("cb_type", name, "on_attacker_leader_death", ClauseInstall.Replace, cb.OnAttackerLeaderDeath);
            if (cb.OnDefenderLeaderDeath != null) SetDefinitionClause("cb_type", name, "on_defender_leader_death", ClauseInstall.Replace, cb.OnDefenderLeaderDeath);
            if (cb.OnThirdpartyDeath != null) SetDefinitionClause("cb_type", name, "on_thirdparty_death", ClauseInstall.Replace, cb.OnThirdpartyDeath);
            if (cb.OnInvalidation != null) SetDefinitionClause("cb_type", name, "on_invalidation", ClauseInstall.Replace, cb.OnInvalidation);
            if (cb.OnInvalidationTitle != null) SetDefinitionClause("cb_type", name, "on_invalidation_title", ClauseInstall.Replace, cb.OnInvalidationTitle);
            if (cb.OnInvalidationPosttitle != null) SetDefinitionClause("cb_type", name, "on_invalidation_posttitle", ClauseInstall.Replace, cb.OnInvalidationPosttitle);
            if (cb.AttackerAiVictoryWorth != null) SetContentWeightedBlockFloat(modId, "cb_type", name, "attacker_ai_victory_worth", cb.AttackerAiVictoryWorth);
            if (cb.AttackerAiDefeatWorth != null) SetContentWeightedBlockFloat(modId, "cb_type", name, "attacker_ai_defeat_worth", cb.AttackerAiDefeatWorth);
            if (cb.DefenderAiVictoryWorth != null) SetContentWeightedBlockFloat(modId, "cb_type", name, "defender_ai_victory_worth", cb.DefenderAiVictoryWorth);
            if (cb.DefenderAiDefeatWorth != null) SetContentWeightedBlockFloat(modId, "cb_type", name, "defender_ai_defeat_worth", cb.DefenderAiDefeatWorth);
            if (cb.AiWillDo != null) SetContentWeightedBlockFloat(modId, "cb_type", name, "ai_will_do", cb.AiWillDo);
        }

        private static unsafe void SetContentWeightedBlockFloat(string modId, string kind, string name,
            string field, FloatScoreBlock block)
        {
            var states = new List<(nint State, string Slot)>();
            nint body = 0;
            nint state = 0;
            if (block.Trigger != null)
            {
                body = TriggerBody(ValueKind.None);
                state = Store(block.Trigger);
                states.Add((state, field + " trigger"));
            }
            int count = block.Modifier.Count;
            EventTimeModifierSpec* specs = stackalloc EventTimeModifierSpec[count];
            for (int index = 0; index < count; ++index)
                FillScoreSpec(block.Modifier[index], specs + index, index, field, states);
            byte recorded;
            fixed (byte* kindUtf8 = Utf8Z(kind))
            fixed (byte* modUtf8 = Utf8Z(modId))
            fixed (byte* nameUtf8 = Utf8Z(name))
            fixed (byte* fieldUtf8 = Utf8Z(field))
            {
                recorded = Host.SetContentWeightedBlockFloat((nint)kindUtf8, (nint)modUtf8,
                    (nint)nameUtf8, (nint)fieldUtf8, block.Factor, body, state,
                    count > 0 ? (nint)specs : 0, count);
            }
            if (recorded == 0)
            {
                foreach ((nint failed, _) in states)
                    ReleaseState(failed);
                return;
            }
            foreach ((nint owned, string slotLabel) in states)
                RecordSlot(owned, kind, name, slotLabel);
        }

        /// <summary>Records the hand members of a SuccessionVoting declaration after its field bag: each supplied weighted block and stance list goes to its own content entry and the candidate trigger goes through the clause seam in Replace mode. A member left null or an empty stance list sends nothing, so a declaration naming an existing definition leaves the omitted blocks alone.</summary>
        private static unsafe void DeclareSuccessionVotingBlocks(string name, SuccessionVoting voting)
        {
            string modId = CurrentModId;
            if (voting.CandidateVoteScore != null)
                SetSuccessionVotingBlock(modId, name, 0, "candidate_vote_score",
                    voting.CandidateVoteScore, null);
            if (voting.ElectorSelection != null)
                SetSuccessionVotingBlock(modId, name, 1, "elector_selection",
                    voting.ElectorSelection, voting.ElectorSelection.MaxAmount);
            if (voting.ElectorVoteStrength != null)
                SetSuccessionVotingBlock(modId, name, 2, "elector_vote_strength",
                    voting.ElectorVoteStrength, null);
            if (voting.ElectorStances.Count > 0)
                SetSuccessionVotingStances(modId, name, voting.ElectorStances);
            if (voting.CandidateTrigger != null)
                SetDefinitionClause("succession_voting", name, "candidate_trigger",
                    ClauseInstall.Replace, voting.CandidateTrigger);
        }

        private static unsafe void SetSuccessionVotingBlock(string modId, string name, int slot,
            string slotName, ScoreBlock block, int? maxAmount)
        {
            var states = new List<(nint State, string Slot)>();
            nint body = 0;
            nint state = 0;
            if (block.Trigger != null)
            {
                body = TriggerBody(ValueKind.None);
                state = Store(block.Trigger);
                states.Add((state, slotName + " trigger"));
            }
            int count = block.Modifier.Count;
            EventTimeModifierSpec* specs = stackalloc EventTimeModifierSpec[count];
            for (int index = 0; index < count; ++index)
                FillScoreSpec(block.Modifier[index], specs + index, index, slotName, states);
            byte recorded;
            fixed (byte* modUtf8 = Utf8Z(modId))
            fixed (byte* nameUtf8 = Utf8Z(name))
            {
                recorded = Host.SetSuccessionVotingBlock((nint)modUtf8, (nint)nameUtf8, slot,
                    block.Factor, maxAmount.HasValue ? 1 : 0, maxAmount ?? -1, body, state,
                    count > 0 ? (nint)specs : 0, count);
            }
            if (recorded == 0)
            {
                foreach ((nint failed, _) in states)
                    ReleaseState(failed);
                return;
            }
            foreach ((nint owned, string slotLabel) in states)
                RecordSlot(owned, "succession_voting", name, slotLabel);
        }

        private static unsafe void SetSuccessionVotingStances(string modId, string name,
            IList<ElectorStance> stances)
        {
            int total = 0;
            foreach (ElectorStance stance in stances)
                total += stance.Modifier.Count;
            EventTimeModifierSpec* allSpecs = stackalloc EventTimeModifierSpec[total];
            var specs = new SuccessionVotingStanceSpecNative[stances.Count];
            var states = new List<(nint State, string Slot)>();
            var allocated = new List<nint>();
            try
            {
                int nextSpec = 0;
                for (int index = 0; index < stances.Count; ++index)
                {
                    ElectorStance stance = stances[index];
                    string slot = "stance " + (index + 1);
                    nint utf8 = Marshal.StringToCoTaskMemUTF8(stance.Name ?? string.Empty);
                    allocated.Add(utf8);
                    specs[index] = default;
                    specs[index].Name = utf8;
                    specs[index].Factor = stance.Factor;
                    specs[index].Icon = stance.Icon;
                    if (stance.Trigger != null)
                    {
                        specs[index].Body = TriggerBody(ValueKind.None);
                        nint state = Store(stance.Trigger);
                        specs[index].State = state;
                        states.Add((state, slot + " trigger"));
                    }
                    int count = stance.Modifier.Count;
                    if (count > 0)
                    {
                        specs[index].Specs = (nint)(allSpecs + nextSpec);
                        specs[index].Count = count;
                        for (int modifier = 0; modifier < count; ++modifier)
                            FillScoreSpec(stance.Modifier[modifier], allSpecs + nextSpec++,
                                modifier, slot, states);
                    }
                }
                byte recorded;
                fixed (SuccessionVotingStanceSpecNative* pointers = specs)
                fixed (byte* modUtf8 = Utf8Z(modId))
                fixed (byte* nameUtf8 = Utf8Z(name))
                {
                    recorded = Host.SetSuccessionVotingStances((nint)modUtf8, (nint)nameUtf8,
                        stances.Count > 0 ? (nint)pointers : 0, specs.Length);
                }
                if (recorded == 0)
                {
                    foreach ((nint failed, _) in states)
                        ReleaseState(failed);
                    return;
                }
                foreach ((nint owned, string slotLabel) in states)
                    RecordSlot(owned, "succession_voting", name, slotLabel);
            }
            finally
            {
                foreach (nint pointer in allocated)
                    Marshal.FreeCoTaskMem(pointer);
            }
        }

        /// <summary>Records one explicit trigger clause install for the content window (ABI SetDefinitionClause).</summary>
        internal static unsafe void SetDefinitionClause(string kind, string name, string field,
            ClauseInstall mode, Func<Character, bool> condition)
        {
            if (!_bound)
                return;
            string modId = CurrentModId;
            if (modId.Length == 0)
            {
                LogLine(LogLevelError,
                    $"ck2net: clause install on '{name}' field '{field}' outside a mod's Configure - refused");
                return;
            }
            nint state = Store(condition);
            nint body = TriggerBody(ValueKind.None);
            byte recorded;
            fixed (byte* kindUtf8 = Utf8Z(kind))
            fixed (byte* modUtf8 = Utf8Z(modId))
            fixed (byte* nameUtf8 = Utf8Z(name))
            fixed (byte* fieldUtf8 = Utf8Z(field))
            {
                recorded = Host.SetDefinitionClause((nint)kindUtf8, (nint)modUtf8, (nint)nameUtf8,
                    (nint)fieldUtf8, (int)mode, body, state);
            }
            if (recorded == 0)
            {
                ReleaseState(state);
                return;
            }
            RecordSlot(state, "clause", name, kind + ":" + field);
        }

        /// <summary>Records one explicit effect clause install for the content window (ABI SetDefinitionClause).</summary>
        internal static unsafe void SetDefinitionClause(string kind, string name, string field,
            ClauseInstall mode, Action<Character> effect)
        {
            if (!_bound)
                return;
            string modId = CurrentModId;
            if (modId.Length == 0)
            {
                LogLine(LogLevelError,
                    $"ck2net: clause install on '{name}' field '{field}' outside a mod's Configure - refused");
                return;
            }
            nint state = Store(effect);
            nint body = EffectBody(ValueKind.None);
            byte recorded;
            fixed (byte* kindUtf8 = Utf8Z(kind))
            fixed (byte* modUtf8 = Utf8Z(modId))
            fixed (byte* nameUtf8 = Utf8Z(name))
            fixed (byte* fieldUtf8 = Utf8Z(field))
            {
                recorded = Host.SetDefinitionClause((nint)kindUtf8, (nint)modUtf8, (nint)nameUtf8,
                    (nint)fieldUtf8, (int)mode, body, state);
            }
            if (recorded == 0)
            {
                ReleaseState(state);
                return;
            }
            RecordSlot(state, "clause", name, kind + ":" + field);
        }
    }
}
