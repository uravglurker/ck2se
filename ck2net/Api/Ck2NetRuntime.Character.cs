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
        /// <summary>A stored character id -&gt; the live object, through the engine's by-id registry.</summary>
        internal static unsafe bool CharacterById(int id, out nint character)
        {
            character = 0;
            if (!_bound || id <= 0)
                return false;
            nint resolved = 0;
            if (Host.CharacterById(id, &resolved) == 0 || resolved == 0)
                return false;
            character = resolved;
            return true;
        }

        /// <summary>The character's stored name (the MSVC std::string at character+0x38), decoded from Windows-1252 into UTF-8; string.Empty for the empty handle or a refused read.</summary>
        internal static unsafe string CharacterName(nint character)
        {
            if (character == 0)
                return string.Empty;
            const int capacity = 512;
            byte* buffer = stackalloc byte[capacity];
            int written = Host.CharacterName(character, buffer, capacity);
            if (written <= 0)
                return string.Empty;
            return Encoding.UTF8.GetString(buffer, written);
        }

        internal static unsafe bool EnterCharacterScope(nint character, out nint token)
        {
            token = 0;
            if (!_bound || character == 0)
            {
                WriteWarning("ck2net: Character.InScope refused: empty character handle - work did not run");
                return false;
            }
            if (!GameThreadDispatcher.IsGameThread)
            {
                WriteWarning("ck2net: Character.InScope refused: not on the game thread - work did not run");
                return false;
            }
            string modId = CurrentCaller;
            fixed (byte* modUtf8 = Utf8Z(modId))
                token = (nint)Host.PushCharacterScope(character, (nint)modUtf8);
            return token != 0;
        }

        internal static void ExitCharacterScope(nint token)
        {
            if (!_bound || token == 0)
                return;
            Host.PopCharacterScope(token);
        }

        internal static byte Abdicate(nint character, byte value) =>
            Host.Abdicate(character, value);

        internal static byte Banish(nint character) => Host.Banish(character);

        internal static int ScopeProvince(nint character) => Host.ScopeProvince(character);

        internal static nint ScopeFromfromTitle(nint character) =>
            Host.ScopeFromfromTitle(character);

        internal static nint CharacterPrimaryTitle(nint character) =>
            character == 0 ? 0 : Host.CharacterPrimaryTitle(character);

        internal static byte IsMarried(nint character) => Host.Married(character);

        internal static byte SameSex(nint character, nint other) => Host.SameSex(character, other);

        internal static byte IsOppositeSex(nint character, nint other) =>
            Host.OppositeSex(character, other);

        internal static byte IsAi(nint character) => Host.Ai(character);

        internal static byte HasHeresies(nint character) => Host.HasHeresies(character);

        internal static byte IsFriend(nint character, nint other) => Host.IsFriend(character, other);

        internal static byte IsRival(nint character, nint other) => Host.IsRival(character, other);

        internal static byte IsSibling(nint character, nint other) => Host.IsSibling(character, other);

        internal static byte IsLiegeOrAbove(nint character, nint other) =>
            Host.IsLiegeOrAbove(character, other);

        internal static byte IsAtLocation(nint character, int province) =>
            Host.IsAtLocation(character, province);

        internal static byte IsAlive(nint character) => Host.IsAlive(character);

        internal static byte IsPowerfulVassal(nint character) => Host.IsPowerfulVassal(character);

        internal static int LocationProvince(nint character) => Host.LocationProvince(character);

        internal static unsafe byte SocietyMemberOf(nint character, string society)
        {
            fixed (byte* utf8 = Utf8Z(society))
                return Host.SocietyMemberOf(character, (nint)utf8);
        }

        internal static int SocietyRank(nint character) => Host.SocietyRank(character);

        internal static unsafe byte SocietyRankIs(nint character, string society, int rank)
        {
            fixed (byte* utf8 = Utf8Z(society))
                return Host.SocietyRankIs(character, (nint)utf8, rank);
        }

        internal static byte IsLover(nint character, nint other) => Host.IsLover(character, other);

        internal static byte IsFemale(nint character) => Host.IsFemale(character);

        internal static byte IsPatrician(nint character) => Host.IsPatrician(character);

        internal static byte IsHeretic(nint character) => Host.IsHeretic(character);

        internal static byte IsCloseRelative(nint character, nint other) =>
            Host.IsCloseRelative(character, other);

        internal static byte IsMotherOf(nint character, nint other) =>
            Host.IsMotherOf(character, other);

        internal static unsafe byte HasDlc(nint character, string name)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.HasDlc(character, (nint)utf8);
        }

        internal static unsafe byte HasGameRule(nint character, string rule, string option)
        {
            fixed (byte* ruleUtf8 = Utf8Z(rule))
            fixed (byte* optionUtf8 = Utf8Z(option))
                return Host.HasGameRule(character, (nint)ruleUtf8, (nint)optionUtf8);
        }

        internal static unsafe byte HasMinorTitle(nint character, string name)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.HasMinorTitle(character, (nint)utf8);
        }

        internal static unsafe byte HasJobTitle(nint character, string name)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.HasJobTitle(character, (nint)utf8);
        }

        internal static unsafe byte HasPlot(nint character, string name)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.HasPlot(character, (nint)utf8);
        }

        internal static int NumOfCountTitles(nint character) => Host.NumOfCountTitles(character);

        internal static byte IsPrisoner(nint character) => Host.Prisoner(character);

        internal static byte AddFertility(nint character, int milli) =>
            Host.AddFertility(character, milli);

        internal static byte AddMilitaryTechPoints(nint character, int milli) =>
            Host.AddMilitaryTechPoints(character, milli);

        internal static byte AddEconomyTechPoints(nint character, int milli) =>
            Host.AddEconomyTechPoints(character, milli);

        internal static byte AddCultureTechPoints(nint character, int milli) =>
            Host.AddCultureTechPoints(character, milli);

        internal static unsafe byte Die(nint character, string? reason, nint killer)
        {
            if (reason is null)
                return Host.Death(character, 0, killer);
            fixed (byte* utf8 = Utf8Z(reason))
                return Host.Death(character, (nint)utf8, killer);
        }

        internal static unsafe byte GiveNickname(nint character, string name)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.GiveNickname(character, (nint)utf8);
        }

        internal static unsafe byte AddProvinceModifier(int provinceId, string name, int days)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.AddProvinceModifier(provinceId, (nint)utf8, days);
        }

        internal static unsafe byte RemoveProvinceModifier(int provinceId, string name)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.RemoveProvinceModifier(provinceId, (nint)utf8);
        }

        internal static unsafe byte ModifierDaysLeft(nint character, string name, int* outDays)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.ModifierDaysLeft(character, (nint)utf8, outDays);
        }

        internal static unsafe int ModifierReduceDays(nint character, string name, int days,
                                                       int* outDays)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.ModifierReduceDays(character, (nint)utf8, days, outDays);
        }

        internal static unsafe int ModifierExtendDays(nint character, string name, int days,
                                                       int* outDays)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.ModifierExtendDays(character, (nint)utf8, days, outDays);
        }

        internal static unsafe byte FlagDaysLeft(nint character, string name, int* outDays)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.FlagDaysLeft(character, (nint)utf8, outDays);
        }

        internal static unsafe void SetTimedFlag(nint character, string name, int days)
        {
            fixed (byte* utf8 = Utf8Z(name))
                Host.SetTimedFlag(character, (nint)utf8, days);
        }

        internal static unsafe int ReduceFlagDays(nint character, string name, int days,
                                                   int* outDays)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.ReduceFlagDays(character, (nint)utf8, days, outDays);
        }

        internal static unsafe int ExtendFlagDays(nint character, string name, int days,
                                                   int* outDays)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.ExtendFlagDays(character, (nint)utf8, days, outDays);
        }

        internal static unsafe byte HasArtifact(nint character, string name)
        {
            fixed (byte* utf8 = Utf8Z(name))
                return Host.HasArtifact(character, (nint)utf8);
        }

        internal static unsafe void AddArtifact(nint character, string name)
        {
            fixed (byte* utf8 = Utf8Z(name))
                Host.AddArtifact(character, (nint)utf8);
        }

        internal static unsafe void DestroyArtifact(nint character, string name)
        {
            fixed (byte* utf8 = Utf8Z(name))
                Host.DestroyArtifact(character, (nint)utf8);
        }

        internal static unsafe int ArtifactSet(nint character, int index, int* outId,
                                                byte* outName, int nameCapacity,
                                                byte* outActive, byte* outEquipped) =>
            Host.ArtifactSet(character, index, outId, (nint)outName, nameCapacity, (nint)outActive,
                             (nint)outEquipped);

        /// <summary>`create_character = { ... }`: one native creator call, the handle it returns is
        /// the world-owned character. A null pointer is one of the pre-flight refusals; it says
        /// nothing about a fault inside the creator after the character is registered.</summary>
        internal static unsafe Character? CreateCharacter(nint scope, CreateCharacterSpec spec)
        {
            if (!_bound)
                return null;
            var pins = new List<GCHandle>();
            nint Pin(string? text)
            {
                if (string.IsNullOrEmpty(text))
                    return 0;
                GCHandle handle = GCHandle.Alloc(Utf8Z(text!), GCHandleType.Pinned);
                pins.Add(handle);
                return handle.AddrOfPinnedObject();
            }
            try
            {
                IReadOnlyList<string>? traits = spec.Traits;
                int traitCount = traits?.Count ?? 0;
                nint[] traitPointers = new nint[traitCount];
                for (int index = 0; index < traitCount; ++index)
                    traitPointers[index] = Pin(traits![index]);
                fixed (nint* traitArray = traitPointers)
                {
                    CharacterAttributes attributes = spec.Attributes ?? default;
                    var native = new CreateCharacterSpecNative
                    {
                        Age = spec.Age,
                        Female = spec.Female ? 1 : 0,
                        RandomTraits = spec.RandomTraits ? 1 : 0,
                        HasAttributes = spec.Attributes.HasValue ? 1 : 0,
                        Diplomacy = attributes.Diplomacy,
                        Martial = attributes.Martial,
                        Stewardship = attributes.Stewardship,
                        Intrigue = attributes.Intrigue,
                        Learning = attributes.Learning,
                        TraitCount = traitCount,
                        Name = Pin(spec.Name),
                        Culture = Pin(spec.Culture),
                        Religion = Pin(spec.Religion),
                        Dynasty = spec.Dynasty,
                        Dna = Pin(spec.Dna),
                        Traits = traitCount == 0 ? 0 : (nint)traitArray,
                        Father = spec.Father.HasValue ? spec.Father.Value.RawPointer : 0,
                        Mother = spec.Mother.HasValue ? spec.Mother.Value.RawPointer : 0,
                    };
                    nint pointer = Host.CreateCharacter(scope, &native);
                    if (pointer == 0)
                        return null;
                    int id = Host.GetId(pointer);
                    return new Character(new Scope(pointer, ScopeKind.Character, id > 0 ? id : 0));
                }
            }
            finally
            {
                foreach (GCHandle handle in pins)
                    handle.Free();
            }
        }
    }
}
