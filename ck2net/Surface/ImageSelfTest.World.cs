using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal static unsafe partial class ImageSelfTest
{
    private static void CheckWorld(ImageFile image, ImageManifest manifest)
    {
        Check(manifest.WorldKey.StartsWith("save-", StringComparison.Ordinal),
            "the image names the save world it was captured from (world_key " + manifest.WorldKey + ")");
        Check(Directory.Exists(Path.Combine(ImagePaths.RepoRoot(), CorpusDirectory)),
            "the committed corpus the image's world is compared against is in the repo (" + CorpusDirectory + ")");

        ImageHost? host = Bind(image, manifest);
        if (host is null)
            return;

        if (!Resolve(host, out nint pointer, out int id))
            return;

        // Reading a Character handle needs a GetId round trip through the bound table.
        Character character = Ck2NetRuntime.FromPointer(pointer);
        Check(character.Id == id, "Character.Id answers " + character.Id + " through BaseRead (the +0x14 row)");

        SaveExpectation treasury = SaveValue("Treasury");
        SaveExpectation piety = SaveValue("PietyMilli");
        SaveExpectation prestige = SaveValue("PrestigeMilli");
        SaveExpectation health = SaveValue("BaseHealth");

        double gold = treasury.Value / 32768.0;
        Check(character.Wealth == gold,
            "Character.Wealth is " + character.Wealth + ", and the save prints wealth " + treasury.Shown +
            " for the int64 Q15 field " + treasury.Raw + " at record+0x1b4, which is " + gold + " gold");
        Check(character.Piety == ScriptUnits.FromMilliUnits((int)piety.Value),
            "Character.Piety is " + character.Piety + ", the save prints piety " + piety.Shown +
            " for " + piety.Raw + " (int32 thousandths at record+0x1a8, converted by ScriptUnits)");
        Check(character.Prestige == ScriptUnits.FromMilliUnits((int)prestige.Value),
            "Character.Prestige is " + character.Prestige + ", the save prints prestige " + prestige.Shown +
            " for " + prestige.Raw + " (int32 thousandths at record+0x1a4, converted by ScriptUnits)");
        Check(character.BaseHealth == health.Value,
            "Character.BaseHealth is " + character.BaseHealth + ", the save prints health " + health.Shown +
            " for " + health.Raw + " (int32 thousandths at record+0x19c, through BaseRead)");

        const int WitnessBirthDate = 51342360;
        const int WitnessYearOfBirth = 861;
        bool readBirthDate = image.TryReadI32((long)pointer + 0xb8, out int packedBirthDate, out string birthWhy);
        Check(readBirthDate && packedBirthDate == WitnessBirthDate,
            "character 606060's +0xb8 is the packed date " + (readBirthDate ? packedBirthDate.ToString(CultureInfo.InvariantCulture) : birthWhy) +
            " (861.1.1 in the save), not the year");
        Check(character.YearOfBirth == WitnessYearOfBirth,
            "Character.YearOfBirth is " + character.YearOfBirth + ", the year the save prints as b_d 861.1.1, " +
            "not the packed word 51342360 at +0xb8");

        int entry = Ck2NetRuntime.Host.GetPiety(pointer);
        Check(entry == piety.Value,
            "the GetPiety entry and the Piety row answer the same number (" + entry + ")");

        int before = host.Lines.Count;
        int learning = character.Learning;
        Check(learning == 0 && SaidSince(host, before, "GetLearning is not served from an image"),
            "Character.Learning refuses by name: GetLearning is an engine query (answered 0)");

        before = host.Lines.Count;
        int diplomacy = character.Diplomacy;
        Check(diplomacy == 0 && SaidSince(host, before, "GetDiplomacy is not served from an image"),
            "Character.Diplomacy refuses by name: GetDiplomacy is an engine query (answered 0)");

        before = host.Lines.Count;
        int intrigue = character.Intrigue;
        Check(intrigue == 0 && SaidSince(host, before, "GetIntrigue is not served from an image"),
            "Character.Intrigue refuses by name: GetIntrigue is an engine query (answered 0)");

        before = host.Lines.Count;
        int stewardship = character.Stewardship;
        Check(stewardship == 0 && SaidSince(host, before, "GetStewardship is not served from an image"),
            "Character.Stewardship refuses by its own name: GetStewardship answered 0 and logged " +
            "'GetStewardship', not its neighbour's line");

        before = host.Lines.Count;
        int titles = character.Titles.Count;
        Check(titles == 0 && SaidSince(host, before, "ContainerCount is not served from an image"),
            "Character.Titles.Count refuses by name: a container walk is code (answered 0)");

        // The vtable validity test, through the handle the runtime itself would build.
        before = host.Lines.Count;
        var scope = new Scope(pointer, ScopeKind.Character, id);
        bool valid = scope.IsValid;
        Check(!valid && SaidSince(host, before, "IsValidScope is not served from an image"),
            "Scope.IsValid refuses by name: validity is a vtable call, not a field");

        before = host.Lines.Count;
        int opinion = character.OpinionOf(character);
        Check(opinion == int.MinValue &&
                  SaidSince(host, before, "OpinionOf is not served from an image"),
            "Character.OpinionOf refuses by name and answers INT_MIN, not a neutral 0");

        before = host.Lines.Count;
        bool ai = character.IsAi;
        Check(!ai && SaidSince(host, before, "Ai is not served from an image"),
            "Character.IsAi refuses by name: the record's player flag is live character state");

        before = host.Lines.Count;
        bool inSociety = character.SocietyMemberOf("military_knights");
        Check(!inSociety && SaidSince(host, before, "SocietyMemberOf is not served from an image"),
            "Character.SocietyMemberOf refuses by name: the society pool is live manager state");

        before = host.Lines.Count;
        int societyRank = character.SocietyRank;
        Check(societyRank == 0 && SaidSince(host, before, "SocietyRank is not served from an image"),
            "Character.SocietyRank refuses by name and answers 0, the image host's refusal value for " +
            "an int it does not serve (the live plugin's unwired stub answers INT_MIN instead)");

        before = host.Lines.Count;
        bool societyRanked = character.SocietyRankIs("military_knights", 1);
        Check(!societyRanked && SaidSince(host, before, "SocietyRankIs is not served from an image"),
            "Character.SocietyRankIs refuses by name: the society pool and the token table are state");

        Province imageProvince = Provinces.ById(1);
        before = host.Lines.Count;
        bool provinceCulture = imageProvince.Culture.IsValid;
        Check(!provinceCulture && SaidSince(host, before, "ProvinceCulture is not served from an image"),
            "Province.Culture refuses by name: the engine's province getter and the culture's IsValid are calls");

        before = host.Lines.Count;
        bool provinceReligion = imageProvince.Religion.IsValid;
        Check(!provinceReligion && SaidSince(host, before, "ProvinceReligion is not served from an image"),
            "Province.Religion refuses by name: the engine's province getter and the religion registry are calls");

        before = host.Lines.Count;
        Ck2NetRuntime.SetCulture(pointer, 0);
        Check(SaidSince(host, before, "SetCulture is not served from an image"),
            "Character.SetCulture refuses by name: a write to a frozen image would corrupt the evidence");

        before = host.Lines.Count;
        Ck2NetRuntime.SetReligion(pointer, 0);
        Check(SaidSince(host, before, "SetReligion is not served from an image"),
            "Character.SetReligion refuses by name: a write to a frozen image would corrupt the evidence");

        before = host.Lines.Count;
        Ck2NetRuntime.Abdicate(pointer, 1);
        Check(SaidSince(host, before, "Abdicate is not served from an image"),
            "Character.Abdicate refuses by name: the effect body is engine code and a write would corrupt the evidence");

        before = host.Lines.Count;
        Ck2NetRuntime.Banish(pointer);
        Check(SaidSince(host, before, "Banish is not served from an image"),
            "Character.Banish refuses by name: the effect body is engine code and a write would corrupt the evidence");

        before = host.Lines.Count;
        int scopeProvince = Ck2NetRuntime.ScopeProvince(pointer);
        Check(scopeProvince == 0 && SaidSince(host, before, "ScopeProvince is not served from an image"),
            "Character.ScopeProvince refuses by name and answers 0: the evaluation context is engine state");

        before = host.Lines.Count;
        nint fromfromTitle = Ck2NetRuntime.ScopeFromfromTitle(pointer);
        Check(fromfromTitle == 0 && SaidSince(host, before, "ScopeFromfromTitle is not served from an image"),
            "Character.FromfromTitle refuses by name and answers the empty handle: the evaluation context is engine state");

        before = host.Lines.Count;
        nint primaryTitle = Ck2NetRuntime.CharacterPrimaryTitle(pointer);
        Check(primaryTitle == 0 && SaidSince(host, before, "CharacterPrimaryTitle is not served from an image"),
            "Character.PrimaryTitle refuses by name and answers the empty handle: the primary-title body is engine code");

        // A 4-byte read that starts inside a dumped range and ends past it.
        ImageFile.Range last = image.Ranges[image.Ranges.Count - 1];
        bool crossed = image.TryRead(last.End - 2, 4, out _, out string crossing);
        Check(!crossed && crossing.Contains("runs past the end of the dumped range", StringComparison.Ordinal),
            "a 4-byte read at " + Hex(last.End - 2) + " is refused: " + crossing);

        string members = Path.Combine(ImagePaths.RepoRoot(), MembersPath);
        CheckPerturbations(host, character, members, piety, prestige);
        CheckRowDrift(host, character, members);
        CheckRebind(host, character, prestige);

        CheckTitleShapes(image, manifest, host);

        CheckCorpus(manifest);
    }

    /// <summary>The two title paths, asserted as the split the capture actually has rather than as one blanket identity: a title scope link and the Titles container hand out a.</summary>
    private static void CheckTitleShapes(ImageFile image, ImageManifest manifest, ImageHost host)
    {
        if (!host.TryReadEmptyTitle(out ulong empty))
        {
            Check(false, "the empty-title cell is readable, so a no-title record can be told from a title");
            return;
        }

        long slots = 0;
        long resolved = 0;
        long pointerEqual = 0;
        long idWordEqual = 0;
        long noTitle = 0;
        long ownSlot = 0;
        long shellSlot = 0;
        long orphanCtitle = 0;
        long nameEqual = 0;
        long rankEqual = 0;
        long failures = 0;
        var examples = new List<string>();

        void Fail(string what)
        {
            failures++;
            if (examples.Count < 4)
                examples.Add(what);
        }

        for (long id = 0; id < manifest.TitleCount; ++id)
        {
            long block = id >> 10;
            if (block >= manifest.TitleBlockCount)
                break;
            if (!image.TryReadU64(manifest.TitleBlocks + block * 8, out ulong blockBase, out _) ||
                blockBase == 0)
            {
                continue;
            }
            long record = (long)blockBase + (id & 0x3ff) * ImageRunner.TitleSlotStride;
            if (!image.TryReadU64(manifest.TitleEntries + id * ImageRunner.TitleEntryStride +
                    ImageRunner.TitleEntrySlot, out ulong owner, out _) || (long)owner != record)
            {
                continue;
            }
            if (!image.TryReadU32(record + ImageRunner.TitleSlotMarker, out uint marker, out _) ||
                marker == ImageRunner.TitleMarkerFree)
            {
                continue;
            }
            slots++;
            long recordIdWord = marker & ImageRunner.TitleIdMask;

            Title byRecord = Title.Get((int)id);
            if (byRecord.Pointer == IntPtr.Zero)
            {
                Fail("slot " + id + ": Title.Get refused a record the pool's own test owns");
                continue;
            }
            resolved++;
            if ((long)byRecord.Pointer == record)
                pointerEqual++;
            else
                Fail("slot " + id + ": Title.Get answered " + Hex((long)byRecord.Pointer) +
                    ", the pool's record is " + Hex(record));
            if (byRecord.Id == (int)recordIdWord)
                idWordEqual++;
            else
                Fail("slot " + id + ": Title.Id is " + byRecord.Id + ", the record's own id word is " + recordIdWord);

            if (!image.TryReadU64(record + 0x30, out ulong ctitle, out string why))
            {
                Fail("slot " + id + ": its +0x30 is unreadable (" + why + ")");
                continue;
            }
            if (ctitle == 0 || ctitle == empty)
            {
                noTitle++;
                if (byRecord.Name is not null || byRecord.Rank != TitleRank.None)
                    Fail("slot " + id + " has no title data but answers '" +
                        (byRecord.Name ?? "null") + "' / " + byRecord.Rank);
                continue;
            }

            // The other shape, through the seam the container's enumerator itself uses.
            Title byCtitle = Ck2NetRuntime.FromTitlePointer((nint)ctitle);
            if (string.Equals(byRecord.Name, byCtitle.Name, StringComparison.Ordinal))
                nameEqual++;
            else
                Fail("slot " + id + ": Get name '" + (byRecord.Name ?? "null") + "' vs CTitle name '" +
                    (byCtitle.Name ?? "null") + "'");
            if (byRecord.Rank == byCtitle.Rank)
                rankEqual++;
            else
                Fail("slot " + id + ": Get rank " + byRecord.Rank + " vs CTitle rank " + byCtitle.Rank);

            if (!image.TryReadU32((long)ctitle + 0x3e0, out uint titleWord, out _))
            {
                Fail("slot " + id + ": the CTitle's +0x3e0 is unreadable");
                continue;
            }
            if (titleWord == ImageRunner.TitleMarkerFree)
            {
                orphanCtitle++;
                if (byCtitle.Id != -1)
                    Fail("slot " + id + ": an orphan CTitle answers id " + byCtitle.Id);
                continue;
            }

            long titleId = titleWord & ImageRunner.TitleIdMask;
            if (titleId == id)
            {
                ownSlot++;
                if (byCtitle.Id != (int)id || byRecord.Id != byCtitle.Id)
                    Fail("slot " + id + ": own-slot ids disagree (" + byRecord.Id + " vs " + byCtitle.Id + ")");
                continue;
            }

            shellSlot++;
            if (byCtitle.Id != (int)titleId)
            {
                Fail("slot " + id + ": the shell's CTitle answers " + byCtitle.Id + ", its +0x3e0 says " + titleId);
                continue;
            }
            if (byRecord.Id == byCtitle.Id)
                Fail("slot " + id + ": a shell slot and its CTitle answer the same id");
            Title byTitleId = Title.Get(byCtitle.Id);
            if (byTitleId.Id != byCtitle.Id ||
                !string.Equals(byTitleId.Name, byCtitle.Name, StringComparison.Ordinal) ||
                byTitleId.Rank != byCtitle.Rank)
            {
                Fail("slot " + id + ": Get(" + byCtitle.Id + ") does not answer the container's title");
            }
        }

        Check(slots == 7_483 && resolved == 7_483,
            "the pool owns " + slots + " records and Title.Get resolves all " + resolved + " of them");
        Check(pointerEqual == 7_483,
            "Title.Get answers the pool's own record address for every slot (" + pointerEqual + " of 7,483)");
        Check(idWordEqual == 7_483,
            "Title.Id on a record is that record's +0x18 id word (" + idWordEqual + " of 7,483)");
        Check(noTitle == 1_008,
            "1,008 records point at the empty CTitle and answer a null name and rank None");
        Check(nameEqual == 6_475 && rankEqual == 6_475,
            "the record path and the CTitle path answer the same Name and Rank on all 6,475 titled " +
            "records (" + nameEqual + " names, " + rankEqual + " ranks)");
        Check(ownSlot == 4_804 && shellSlot == 1_613 && orphanCtitle == 58,
            "the id split: " + ownSlot + " own-slot records answer the same id both ways, " + shellSlot +
            " shell slots answer their slot from the record and the title's id from the CTitle, " +
            orphanCtitle + " orphan CTitles answer -1");
        Check(failures == 0,
            "the two paths agree exactly where the split says they should and differ where it says they do" +
            (failures == 0 ? string.Empty : ": " + string.Join("; ", examples)));
    }

    private static ImageFile? Load(string folder, out ImageManifest? manifest)
    {
        manifest = null;
        var loaded = Stopwatch.StartNew();
        try
        {
            manifest = ImageManifest.Load(folder);
            ImageFile image = ImageFile.Load(manifest.DumpPath, out long index);

            long fileLength = new FileInfo(manifest.DumpPath).Length;
            Console.WriteLine(
                "  image " + manifest.DumpPath + ": " + image.Bytes.ToString("n0", CultureInfo.InvariantCulture) +
                " bytes, " + image.Ranges.Count.ToString("n0", CultureInfo.InvariantCulture) + " dumped ranges, " +
                image.Modules.Count + " modules");
            Console.WriteLine(
                "  the index took " + index + " ms (a positioned read of the header and the memory list, " +
                "never the file); the whole load " + loaded.ElapsedMilliseconds + " ms");
            Console.WriteLine(
                "  captured in " + manifest.DumpMilliseconds + " ms at the settled moment; " +
                manifest.NamedAddresses().Count() + " named addresses");

            string? refusal = manifest.Check(image, fileLength);
            Check(refusal is null,
                "the manifest agrees with the image: " + (refusal ?? "module base, module size, world key and every named address"));
            if (refusal is not null)
            {
                image.Dispose();
                return null;
            }

            return image;
        }
        catch (ImageException error)
        {
            Check(false, "the image loads: " + error.Message);
            return null;
        }
    }

    private static ImageHost? Bind(ImageFile image, ImageManifest manifest)
    {
        try
        {
            var watch = Stopwatch.StartNew();
            var host = new ImageHost(image, manifest);
            nint table = host.Bind();
            long bound = watch.ElapsedMilliseconds;
            Check(Ck2NetRuntime.Version > 0 &&
                  Ck2NetRuntime.SizeOfTable == Ck2NetRuntime.TableBytes &&
                  Ck2NetRuntime.TableBytes == Ck2NetRuntime.TableWords * 8,
                "the ABI is version " + Ck2NetRuntime.Version + " and the table is " + Ck2NetRuntime.SizeOfTable + " bytes");
            Check(sizeof(Ck2NetRuntime.CreateCharacterSpecNative) == 104 &&
                  (int)Marshal.OffsetOf<Ck2NetRuntime.CreateCharacterSpecNative>("Dynasty") == 64,
                "the creator spec is the 104-byte record with the dynasty id at +64");
            Check(sizeof(Ck2NetRuntime.DecisionScopeSpecNative) == 168 &&
                  (int)Marshal.OffsetOf<Ck2NetRuntime.DecisionScopeSpecNative>("Filter") == 40,
                "the decision scope spec is 168 bytes with the pointer block at +40");
            Check(sizeof(Ck2NetRuntime.DefinedTextEntrySpecNative) == 32 &&
                  (int)Marshal.OffsetOf<Ck2NetRuntime.DefinedTextEntrySpecNative>("Weight") == 24,
                "the defined_text entry spec is the 32-byte record the native builder reads");
            Check(sizeof(Ck2NetRuntime.DefinedTextEntrySpecV2Native) == 48 &&
                  (int)Marshal.OffsetOf<Ck2NetRuntime.DefinedTextEntrySpecV2Native>("TextBody") == 32 &&
                  (int)Marshal.OffsetOf<Ck2NetRuntime.DefinedTextEntrySpecV2Native>("TextState") == 40,
                "the defined_text V2 entry spec is 48 bytes with the text callback at +32/+40");
            Check(table != 0 && Ck2NetRuntime.Host.BaseRead is not null,
                "Ck2NetRuntime bound the image's table at " + Hex((long)table) + ": it refuses any other version");
            Check(Filled(table), "all " + ((Ck2NetRuntime.SizeOfTable - 8) / 8) + " function pointers in the table are set");
            int generated = GeneratedRowCount(out string? countRefusal);
            Check(generated > 0 && host.Rows.Count == generated,
                "the host carries the generated table's " + generated + " descriptor rows (kBaseMemberCount), read " +
                host.Rows.Count + " from " + MembersPath + " (bound in " + bound + " ms)" +
                (countRefusal is null ? string.Empty : ": " + countRefusal));
            return host;
        }
        catch (ImageException error)
        {
            Check(false, "the host binds: " + error.Message);
            return null;
        }
    }

    private static bool Resolve(ImageHost host, out nint pointer, out int id)
    {
        id = WitnessCharacter;
        pointer = 0;
        var watch = Stopwatch.StartNew();
        if (!host.TryResolveCharacter(id, out pointer, out string refusal))
        {
            Check(false, "character " + id + " is in the image: " + refusal);
            return false;
        }

        Check(true, "character " + id + " is at " + Hex((long)pointer) + " (" + host.CharactersScanned +
            (host.CharactersScanned == 1 ? " entry" : " entries") + " read from the manifest's character registry in " +
            watch.ElapsedMilliseconds + " ms)");
        return true;
    }

    /// <summary>The manifest is the offset source, so moving one offset must move the number.</summary>
    private static void CheckPerturbations(ImageHost host, Character character, string members,
        SaveExpectation piety, SaveExpectation prestige)
    {
        const string prestigePath = "@0x28*@0x1a4:i32";
        const string pietyPath = "@0x28*@0x1a8:i32";
        string text = File.ReadAllText(members, Encoding.UTF8);
        int occurrences = 0;
        int at = 0;
        while ((at = text.IndexOf(prestigePath, at, StringComparison.Ordinal)) >= 0)
        {
            occurrences++;
            at += prestigePath.Length;
        }

        Check(occurrences == 1,
            "the Prestige row's path '" + prestigePath + "' appears once in members.csv, so one offset decides the read");

        MembersTable real = host.Rows;
        var copies = new List<string>();
        try
        {
            host.Rows = Copy(members, text.Replace(prestigePath, pietyPath, StringComparison.Ordinal), copies);
            double swapped = character.Prestige;
            Check(swapped == ScriptUnits.FromMilliUnits((int)piety.Value),
                "with Prestige's offset moved to Piety's field (" + pietyPath + ") Character.Prestige is " + swapped +
                " - the value " + piety.Value + " the manifest's Piety row reads - instead of " + prestige.Value);

            host.Rows = Copy(members, text.Replace(prestigePath, "@0x28*@0x1a4*:i32", StringComparison.Ordinal), copies);
            int before = host.Lines.Count;
            double wandered = character.Prestige;
            Check(wandered == ScriptUnits.FromMilliUnits(int.MinValue) && SaidSince(host, before, "Character.Prestige") &&
                SaidSince(host, before, "is not in the image"),
                "with Prestige's path pointed at an address the image does not carry, Character.Prestige " +
                "refuses by name: " + (host.Lines.Count > before ? host.Lines[before] : "no line"));
        }
        finally
        {
            host.Rows = real;
            foreach (string copy in copies)
                Directory.Delete(copy, recursive: true);
        }

        Check(character.Prestige == ScriptUnits.FromMilliUnits((int)prestige.Value),
            "with the manifest's own offset back, Character.Prestige is " + character.Prestige + " again");
    }

    /// <summary>The count above is pinned; this is the other half of the same rule.</summary>
    private static void CheckRowDrift(ImageHost host, Character character, string members)
    {
        string text = File.ReadAllText(members, Encoding.UTF8);
        string[] lines = text.Split('\n');
        int drop = -1;
        for (int index = 1; index < lines.Length; ++index)
        {
            if (lines[index].Length == 0)
                continue;
            List<string[]> cells = MembersTable.ParseCsv(lines[index]);
            if (cells.Count == 1 && cells[0].Length > 9 && cells[0][0] == "character" &&
                cells[0][2] == "PrestigeMilli" && cells[0][9] == "raw")
            {
                drop = index;
                break;
            }
        }

        if (drop < 0)
        {
            Check(false, "members.csv carries the Character.PrestigeMilli row this check drops");
            return;
        }

        string shorter = string.Join("\n", lines.Where((line, index) => index != drop));
        var copies = new List<string>();
        MembersTable real = host.Rows;
        try
        {
            MembersTable drifted = Copy(members, shorter, copies);
            host.Rows = drifted;
            int before = host.Lines.Count;
            int full = real.Count;
            double value = character.Prestige;
            Check(drifted.Count == full - 1 && value == ScriptUnits.FromMilliUnits(int.MinValue) &&
                SaidSince(host, before, "witness is") && SaidSince(host, before, "the caller sent"),
                "a manifest one native row short (" + (full - 1) + ") is refused, not misread: " +
                (host.Lines.Count > before ? host.Lines[before] : "no line"));
        }
        finally
        {
            host.Rows = real;
            foreach (string copy in copies)
                Directory.Delete(copy, recursive: true);
        }
    }

    /// <summary>The seam's contract: a rebind that is refused leaves the table that was bound where it was - the runtime reads and version-checks the new table before it replaces anything.</summary>
    private static void CheckRebind(ImageHost host, Character character, SaveExpectation prestige)
    {
        Check(Ck2NetRuntime.Rebind(0) == Ck2NetRuntime.BindNullTable &&
            character.Prestige == ScriptUnits.FromMilliUnits((int)prestige.Value),
            "Rebind(0) answers 1 (null table) and the image table stays bound: Prestige is still " + character.Prestige);

        nint wrong = (nint)NativeMemory.Alloc(16);
        try
        {
            *(int*)wrong = Ck2NetRuntime.Version - 1;
            Check(Ck2NetRuntime.Rebind(wrong) == Ck2NetRuntime.BindVersionMismatch &&
                character.Prestige == ScriptUnits.FromMilliUnits((int)prestige.Value),
                "Rebind of a version " + (Ck2NetRuntime.Version - 1) + " table answers 2, and the image table stays bound");
        }
        finally
        {
            NativeMemory.Free((void*)wrong);
        }

        Check(Ck2NetRuntime.Bind(host.Table) == Ck2NetRuntime.BindAlreadyBound,
            "Bind still answers 3 (already bound): the game's one-shot entry point is unchanged");
    }

    /// <summary>The image's second witness offline: the committed corpus's header.json.</summary>
    private static void CheckCorpus(ImageManifest manifest)
    {
        string path = Path.Combine(ImagePaths.RepoRoot(), CorpusDirectory, "header.json");
        if (!File.Exists(path))
        {
            Console.WriteLine("  note  no " + CorpusDirectory + "/header.json to cross-check the identity block against");
            return;
        }

        string text = File.ReadAllText(path, Encoding.UTF8);
        using var document = JsonDocument.Parse(text);
        JsonElement root = document.RootElement;
        JsonElement world = root.GetProperty("world");

        string[] mismatches = WorldMismatches(manifest, world);
        Check(mismatches.Length == 0,
            "the image and " + CorpusDirectory + "/header.json describe the same world (kind, date, counts, " +
            "fingerprint)" + (mismatches.Length == 0 ? string.Empty : ": " + string.Join("; ", mismatches)));

        string header = Convert.ToHexStringLower(SHA256.HashData(File.ReadAllBytes(path)));
        if (string.Equals(header, manifest.CorpusHeaderSha256, StringComparison.OrdinalIgnoreCase))
        {
            string[] identity = IdentityMismatches(manifest, root);
            Check(identity.Length == 0,
                "the manifest's corpus_header_sha256 is that header, and its identity block matches it field for field" +
                (identity.Length == 0 ? string.Empty : ": " + string.Join("; ", identity)));
        }
        else
        {
            Console.WriteLine(
                "  note  the committed header is the sanitized fixture (or another run): the image's " +
                "corpus_header_sha256 is " + manifest.CorpusHeaderSha256[..12] + "..., the committed header.json " +
                "hashes to " + header[..12] + " (its save name and sha256 are placeholders). The world block matches; " +
                "the image alone cannot prove the build binary, the CK2AL dist, the mods, the DLC or the save file; " +
                "the manifest attests them.");
        }
    }

    private static string[] WorldMismatches(ImageManifest manifest, JsonElement world)
    {
        var mismatches = new List<string>();
        void Compare(string name, object expected, object actual)
        {
            string left = Convert.ToString(expected, CultureInfo.InvariantCulture) ?? string.Empty;
            string right = Convert.ToString(actual, CultureInfo.InvariantCulture) ?? string.Empty;
            if (!string.Equals(left, right, StringComparison.Ordinal))
                mismatches.Add(name + " image=" + left + " header=" + right);
        }

        Compare("world.kind", manifest.WorldKind, world.GetProperty("kind").GetString() ?? string.Empty);
        Compare("world.date_days", manifest.WorldDateDays, world.GetProperty("date_days").GetInt64());
        Compare("world.characters", manifest.WorldCharacters, world.GetProperty("characters").GetInt64());
        Compare("world.provinces", manifest.WorldProvinces, world.GetProperty("provinces").GetInt64());
        Compare("world.titles", manifest.WorldTitles, world.GetProperty("titles").GetInt64());
        Compare("world.fingerprint", manifest.WorldFingerprint, world.GetProperty("fingerprint").GetString() ?? string.Empty);
        // The committed header's save name and sha256 are placeholders; the world fingerprint ties the two.
        return mismatches.ToArray();
    }

    /// <summary>The families both files carry, compared when the two files are the same run.</summary>
    private static string[] IdentityMismatches(ImageManifest manifest, JsonElement header)
    {
        var mismatches = new List<string>();
        void Compare(string name, object expected, object actual)
        {
            string left = Convert.ToString(expected, CultureInfo.InvariantCulture) ?? string.Empty;
            string right = Convert.ToString(actual, CultureInfo.InvariantCulture) ?? string.Empty;
            if (!string.Equals(left, right, StringComparison.Ordinal))
                mismatches.Add(name + " image=" + left + " header=" + right);
        }

        JsonElement build = header.GetProperty("build");
        JsonElement ck2al = header.GetProperty("ck2al");
        JsonElement ck2se = header.GetProperty("ck2se");
        Compare("build.size", manifest.BuildSize, build.GetProperty("size").GetInt64());
        Compare("build.sha256", manifest.BuildSha256, build.GetProperty("sha256").GetString() ?? string.Empty);
        Compare("ck2al.bin", manifest.Ck2alBin, ck2al.GetProperty("bin").GetString() ?? string.Empty);
        Compare("ck2al.sha256", manifest.Ck2alSha256, ck2al.GetProperty("sha256").GetString() ?? string.Empty);
        Compare("runtime", manifest.Runtime, header.GetProperty("runtime").GetInt64());
        Compare("ck2se.version", manifest.Ck2seVersion, ck2se.GetProperty("version").GetInt64());
        Compare("ck2se.module_sha256", manifest.Ck2seModuleSha256, ck2se.GetProperty("module_sha256").GetString() ?? string.Empty);
        Compare("mods.fingerprint", manifest.ModsFingerprint,
            header.GetProperty("mods").GetProperty("fingerprint").GetString() ?? string.Empty);
        Compare("dlc.sha256", manifest.DlcSha256, header.GetProperty("dlc").GetProperty("sha256").GetString() ?? string.Empty);
        return mismatches.ToArray();
    }

    /// <summary>The same members.csv with one path replaced, beside the bases.csv it needs, in a temp folder the caller removes: the committed manifest is never written by a harness.</summary>
    private static MembersTable Copy(string members, string text, List<string> copies)
    {
        string folder = Path.Combine(Path.GetTempPath(), "ck2net-image-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        copies.Add(folder);
        string target = Path.Combine(folder, Path.GetFileName(members));
        File.WriteAllText(target, text, new UTF8Encoding(false));
        string bases = Path.Combine(Path.GetDirectoryName(members)!, "bases.csv");
        File.Copy(bases, Path.Combine(folder, Path.GetFileName(bases)));
        return MembersTable.Load(target);
    }

    private readonly struct SaveExpectation
    {
        private SaveExpectation(long value, string shown, string raw)
        {
            Value = value;
            Shown = shown;
            Raw = raw;
        }

        internal long Value { get; }

        internal string Shown { get; }

        internal string Raw { get; }

        internal static SaveExpectation Parse(string member, string example)
        {
            const string prefix = "606060: ";
            if (!example.StartsWith(prefix, StringComparison.Ordinal))
                throw new ImageException($"{SaveMapPath}: the {member} row's example does not start with '{prefix}'");
            int arrow = example.IndexOf(" -> ", prefix.Length, StringComparison.Ordinal);
            if (arrow < 0)
                throw new ImageException($"{SaveMapPath}: the {member} row's example has no ' -> '");
            int end = example.IndexOf(" (", arrow, StringComparison.Ordinal);
            if (end < 0)
                throw new ImageException($"{SaveMapPath}: the {member} row's example has no locator");
            string raw = example[(arrow + 4)..end].Replace(",", string.Empty, StringComparison.Ordinal);
            if (!long.TryParse(raw, NumberStyles.Integer, CultureInfo.InvariantCulture, out long value))
                throw new ImageException($"{SaveMapPath}: the {member} row's value '{raw}' is not one integer");
            return new SaveExpectation(value, example[prefix.Length..arrow], raw);
        }
    }

    /// <summary>What the game's own save carries for the witness character, from the committed witness map: the row's example column is 606060: 2858.014 -&amp;gt.</summary>
    private static SaveExpectation SaveValue(string member)
    {
        string path = Path.Combine(ImagePaths.RepoRoot(), SaveMapPath);
        List<string[]> rows = MembersTable.ParseCsv(File.ReadAllText(path, Encoding.UTF8));
        int memberColumn = -1;
        int exampleColumn = -1;
        string[] header = rows[0];
        for (int index = 0; index < header.Length; ++index)
        {
            if (header[index] == "member") memberColumn = index;
            if (header[index] == "example") exampleColumn = index;
        }
        if (memberColumn < 0 || exampleColumn < 0)
            throw new ImageException($"{SaveMapPath}: no member/example column");

        SaveExpectation answer = default;
        bool found = false;
        for (int index = 1; index < rows.Count; ++index)
        {
            string[] row = rows[index];
            if (row.Length <= exampleColumn || row[memberColumn] != member)
                continue;
            if (found)
                throw new ImageException($"{SaveMapPath}: the {member} row appears twice");
            answer = SaveExpectation.Parse(member, row[exampleColumn]);
            found = true;
        }

        if (!found)
            throw new ImageException($"{SaveMapPath}: no {member} row");
        return answer;
    }

    /// <summary>Whether the host wrote a line containing this text since the given line count.</summary>
    private static bool SaidSince(ImageHost host, int from, string text)
    {
        for (int index = from; index < host.Lines.Count; ++index)
        {
            if (host.Lines[index].Contains(text, StringComparison.Ordinal))
                return true;
        }
        return false;
    }

    /// <summary>kBaseMemberCount from ck2net/Host/native/gen/ck2net_base_table.g.h, the header the native bind compiles, or -1 and the reason it could not be read.</summary>
    private static int GeneratedRowCount(out string? refusal)
    {
        refusal = null;
        string path = Path.Combine(ImagePaths.RepoRoot(), "ck2net", "Host", "native", "gen", "ck2net_base_table.g.h");
        if (!File.Exists(path))
        {
            refusal = "the generated header is not there: " + path;
            return -1;
        }

        const string marker = "inline constexpr int kBaseMemberCount = ";
        foreach (string line in File.ReadLines(path))
        {
            int at = line.IndexOf(marker, StringComparison.Ordinal);
            if (at < 0)
                continue;
            ReadOnlySpan<char> tail = line.AsSpan(at + marker.Length);
            int end = tail.IndexOf(';');
            if (end > 0 && int.TryParse(tail[..end], out int count))
                return count;
            refusal = "kBaseMemberCount is not a number: " + line.Trim();
            return -1;
        }

        refusal = "the generated header declares no kBaseMemberCount";
        return -1;
    }

    /// <summary>Every word after Version and its padding is a function pointer, and none is null.</summary>
    private static bool Filled(nint table)
    {
        for (int offset = 8; offset < Ck2NetRuntime.SizeOfTable; offset += 8)
        {
            if (*(nint*)((byte*)table + offset) == 0)
                return false;
        }
        return true;
    }

    private static string Hex(long value) => "0x" + value.ToString("x", CultureInfo.InvariantCulture);
}
