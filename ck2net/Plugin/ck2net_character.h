// The Character accessors of the ck2net host table. Engine-free: every engine address comes from the plugin (CK2AL).
// CCharacter is 0x1ec bytes; offsets are access-derived, and each constant names the body it was read from.
#pragma once

#include "ck2se_title_pool.h"

#include <cstddef>
#include <cstdint>

namespace ck2net {

// Append-only: slot numbers never move.
enum CharacterSlot : int {
    kSlotGetId = 0,
    kSlotIsValid,
    kSlotAge,
    kSlotPiety,
    kSlotWealth,
    kSlotPrestige,
    kSlotLanded,
    kSlotInCommand,
    kSlotHasTrait,
    kSlotHasFlag,
    kSlotHasVariable,
    kSlotGetVariable,
    kSlotAddVariable,
    kSlotSetVariable,
    kSlotAddTrait,
    kSlotSetFlag,
    kSlotSetWealth,
    kSlotOpinion,
    kSlotRandom,
    kSlotCheck,
    kSlotDo,
    kSlotRoot,
    kSlotFrom,
    kSlotPrev,
    kSlotClearFlag,
    kSlotLearning,
    kSlotMartial,
    kSlotTier,
    kSlotHasLaw,
    kSlotTraitSet,
    kSlotRemoveTrait,
    kSlotTraitNamed,
    kSlotHasTraitId,
    kSlotReligionId,
    kSlotDiplomacy,
    kSlotStewardship,
    kSlotIntrigue,
    kSlotMarried,
    kSlotSameSex,
    kSlotOppositeSex,
    kSlotAi,
    // The environment triggers.
    kSlotHasHeresies,
    kSlotHasDlc,
    kSlotHasGameRule,
    // The relation, location and liveness clauses.
    kSlotIsFriend,
    kSlotIsRival,
    kSlotIsSibling,
    kSlotIsLiegeOrAbove,
    kSlotIsAtLocation,
    kSlotIsAlive,
    kSlotIsPowerfulVassal,
    kSlotLocationProvince,
    // The lover relation and the six record tests.
    kSlotIsLover,
    kSlotIsFemale,
    kSlotIsPatrician,
    kSlotIsHeretic,
    kSlotIsCloseRelative,
    kSlotIsMotherOf,
    // The title and property triggers.
    kSlotHasMinorTitle,
    kSlotHasJobTitle,
    kSlotHasPlot,
    kSlotNumOfCountTitles,
    // The prisoner trigger and four effect writes.
    kSlotPrisoner,
    kSlotAddFertility,
    kSlotAddMilitaryTechPoints,
    kSlotAddEconomyTechPoints,
    kSlotAddCultureTechPoints,
    // The death, nickname and province-modifier effects.
    kSlotDeath,
    kSlotGiveNickname,
    kSlotAddProvinceModifier,
    kSlotRemoveProvinceModifier,
    // The one create_character creator call.
    kSlotCreateCharacter,
    // The society clauses (society_member_of, society_rank).
    kSlotSocietyMemberOf,
    kSlotSocietyRank,
    kSlotSocietyRankIs,
    // The province culture/religion reads and the two effect writers.
    kSlotProvinceCulture,
    kSlotProvinceReligion,
    kSlotSetCulture,
    kSlotSetReligion,
    // The abdicate and banish effect bodies.
    kSlotAbdicate,
    kSlotBanish,
    // The world's flag store (world+0x68).
    kSlotHasGlobalFlag,
    kSlotSetGlobalFlag,
    kSlotClearGlobalFlag,
    // Timed character flags: the flag date word deadline and the daily sweep.
    kSlotFlagDaysLeft,
    kSlotSetTimedFlag,
    kSlotReduceFlagDays,
    kSlotExtendFlagDays,
    // Character artifacts: the owned world-id list and the definition registry.
    kSlotHasArtifact,
    kSlotAddArtifact,
    kSlotDestroyArtifact,
    kSlotArtifactSet,
    kSlotCount
};


// u32 character id; the by-id registry tests +0x14 for it and +0x10 for type 0x42 (0x1406E8480#L67).
inline constexpr std::size_t kCharacterIdOffset = 0x14;

// Validity byte: bit 1 (0x02) is every accessor's gate (0x140AD0310#L68).
inline constexpr std::size_t kCharacterValidityFlagsOffset = 0x1e9;
inline constexpr unsigned char kCharacterValidBit = 2;

// u16 age (0x140B1C040#L16).
inline constexpr std::size_t kCharacterAgeOffset = 0x1ca;

// Trait-id set: a {begin,end} pair of uint16 ids (0x140B0E450#L41, 0x14059D810#L144-L148).
inline constexpr std::size_t kCharacterTraitBeginOffset = 0x150;
inline constexpr std::size_t kCharacterTraitEndOffset = 0x158;

// The spouse set: {begin,end} the one-operand `is_married` tests for emptiness (0x140B1E770#L21-L25).
inline constexpr std::size_t kCharacterSpouseBeginOffset = 0xe8;
inline constexpr std::size_t kCharacterSpouseEndOffset = 0xf0;

// The lover set: {begin,end} of character pointers on the record; `add_lover` pushes the other
// handle here on both sides, and `is_lover = <scope>` walks the argument's pair for this character
// (0x1401FB480#L92-L95, 0x140B1F880#L31-L45).
inline constexpr std::size_t kRecordLoverBeginOffset = 0xbac;
inline constexpr std::size_t kRecordLoverEndOffset = 0xbb4;

// Sex bit, 0x04 of the validity byte; `same_sex` and `is_opposite_sex` are its complements (0x140B49B40#L23).
inline constexpr unsigned char kCharacterSexBit = 4;

// The lazily created 0xd70-byte character record; the numeric fields below live on it (0x14024B9A0#L19).
inline constexpr std::size_t kCharacterRecordOffset = 0x28;

// The character's plot object at record+0x128 (0x1400EBE30), its definition pointer at +0x10 and the
// definition's "the plot is live" byte at +0x888 - the gate the reveal effect body reads before it
// calls the reveal body (0x1405A3E00#L50-L52).
inline constexpr std::size_t kRecordPlotOffset = 0x128;
inline constexpr std::size_t kPlotDefinitionOffset = 0x10;
inline constexpr std::size_t kPlotActiveOffset = 0x888;
// The plot manager's name -> definition map at +0x28 (0x140ADAEA0#L73-L74).
inline constexpr std::size_t kPlotManagerMapOffset = 0x28;

// The held job-title object at record+0xf0 (0x140AE3100#L75); it is a title object, not a byte.
inline constexpr std::size_t kCharacterJobTitleOffset = 0xf0;

// The per-character minor-title byte array: record+0xd0 holds its base, indexed by the definition's
// u16 ordinal (0x140AE4D80#L68-L70).
inline constexpr std::size_t kCharacterMinorTitleArrayOffset = 0xd0;
// Both title kinds keep their u16 id at the definition's +0x2bc (0x140A435B0#L87, 0x140AE4D80#L66).
inline constexpr std::size_t kTitleOrdinalOffset = 0x2bc;

// The title database is a heap singleton behind the pointer at DAT_141667508 (0x140388180#L343-L347),
// with one name hash per kind: minor titles +0x160, job titles +0x88 (0x140AE2FE0#L28), each a
// vector at +0x10/+0x18 beyond its hash head.
inline constexpr std::uintptr_t kTitleDatabaseRva = 0x1667508;
inline constexpr std::size_t kMinorTitleHashOffset = 0x160;
inline constexpr std::size_t kJobTitleHashOffset = 0x88;
inline constexpr std::size_t kJobTitleVectorOffset = 0x98;
inline constexpr std::uintptr_t kMinorTitleFinderRva = 0xA87680;
// The main-menu frontend class and the loader entry the pinned-image check compares against:
// the frontend object (world+0x370 in mainMenu) has vtable 0x141064B80 set by 0x14070A750#L46;
// slot 0x08 is the tick 0x14070BB10 and slot 0xE0 the session accessor 0x14064F2E0.
inline constexpr std::uintptr_t kFrontendVtableRva = 0x1064B80;
inline constexpr std::uintptr_t kSaveLoadBodyRva = 0x77E900;

// The character's variable store: 0x48 bytes at record+0x28 (0x1405A13E0#L80-L85).
inline constexpr std::size_t kRecordVariableStoreOffset = 0x28;

// int32 value in a 0x28-byte variable entry; the name is an MSVC std::string at +0 (0x140BD6690#L27).
inline constexpr std::size_t kVariableEntryValueOffset = 0x20;

// Flags: a 0x40-byte container at record+0x70; id vector at +0x10/+0x18, dates at +0x28/+0x30 (0x140700D00#L16-L18).
inline constexpr std::size_t kRecordFlagStoreOffset = 0x70;
inline constexpr std::size_t kWorldFlagStoreOffset = 0x68;
inline constexpr std::size_t kFlagStoreIdBeginOffset = 0x10;
inline constexpr std::size_t kFlagStoreIdEndOffset = 0x18;
inline constexpr std::size_t kFlagStoreDateBeginOffset = 0x28;
inline constexpr std::size_t kFlagStoreDateEndOffset = 0x30;

// Timed flag deadlines: a deadline is now + days * 0x18, a parallel date word in the same flag
// store. The last exact deadline is the last day word whose float year product is exact
// (year index 45,964); above it the flag age arithmetic and the save date text lose a day.
inline constexpr std::int64_t kFlagDeadlineDayTicks = 0x18;
inline constexpr std::int64_t kFlagDeadlineMaxDateWord = 446453376;

// The flag intern table's id -> name vector: begin at DAT_141770048, end +8, cap +0x10, one
// 0x20-byte std::string per id (0x1405697E0#L104-L154 appends; 0x1407016E0#L18 inserts the key).
// The vector lives in the pinned image only; the witness is the probe body 0x140701980 (CK2AL 13015).
inline constexpr std::uintptr_t kFlagProbeBodyRva = 0x701980;
inline constexpr std::uintptr_t kFlagNameVectorRva = 0x1770048;
inline constexpr std::size_t kFlagNameStride = 0x20;

// A character's modifier list: entry array at record+0x9e4, count at record+0x9f0; each 0x20-byte
// entry holds its definition at +0x10 (ck2net_modifier.cpp; 0x1401B8160). Event-modifier definitions
// store their script name as a std::string at +0x368 (ck2net/gen/kinds.csv event_modifier row;
// 0x140874D00#L36-L52 compares it).
inline constexpr std::size_t kRecordModifierListOffset = 0x9e4;
inline constexpr std::size_t kRecordModifierCountOffset = 0x9f0;
inline constexpr std::size_t kModifierEntryDefinitionOffset = 0x10;
inline constexpr std::size_t kModifierDefinitionNameOffset = 0x368;

// A character's owned artifacts: the container at record+0xd3c, data (u32 world ids) at
// record+0xd44, live count at record+0xd50 (0x14037CDA0#L17-L20, 0x14037C110#L52-L54). Each id
// resolves through the artifact pool lookup to a 0x180-byte world object: id word +0x18,
// definition pointer +0xd0, active byte +0x130, equipped byte +0x131 (0x14017C380, 0x140178450).
inline constexpr std::size_t kRecordArtifactListOffset = 0xd3c;
inline constexpr std::size_t kRecordArtifactDataOffset = 0xd44;
inline constexpr std::size_t kRecordArtifactCountOffset = 0xd50;
inline constexpr std::size_t kArtifactIdOffset = 0x18;
inline constexpr std::size_t kArtifactDefinitionOffset = 0xd0;
inline constexpr std::size_t kArtifactCreatedOffset = 0xe8;
inline constexpr std::size_t kArtifactActiveOffset = 0x130;
inline constexpr std::size_t kArtifactEquippedOffset = 0x131;
// The artifact registry object's name hash starts at +0x18 (kinds.csv artifact registry row).
inline constexpr std::size_t kArtifactRegistryHashOffset = 0x18;
inline constexpr std::uint32_t kArtifactNoWorldId = 0xffffffffu;
// An artifact definition: its script name std::string at +0x368 (the vtable name accessor's
// inline path 0x140177320), indestructible byte +0x450 and stacking byte +0x451
// (0x140177430#L5-L22), IsValid vtable slot +0xd0.
inline constexpr std::size_t kArtifactDefinitionNameOffset = 0x368;
inline constexpr std::size_t kArtifactDefinitionIndestructibleOffset = 0x450;
inline constexpr std::size_t kArtifactDefinitionStackingOffset = 0x451;
inline constexpr std::size_t kArtifactIsValidSlot = 0xd0;
// The artifact registry (hash at +0x18), the no-definition and no-object sentinels and the pool:
// four pointer cells read from the pinned image only. The finder (0x14017C760) at its manifest RVA
// proves the image; the cell RVAs are DAT_141665D78, DAT_14185A658, DAT_14185A660 and DAT_14185A668.
inline constexpr std::uintptr_t kArtifactFinderRva = 0x17C760;
inline constexpr std::uintptr_t kArtifactRegistryCellRva = 0x1665D78;
inline constexpr std::uintptr_t kArtifactNoDefinitionCellRva = 0x185A658;
inline constexpr std::uintptr_t kArtifactPoolCellRva = 0x185A660;
inline constexpr std::uintptr_t kArtifactNoObjectCellRva = 0x185A668;


// `in_command`'s two legs, both on the record at character+0x28: the object at +0xcf0 answers
// through its vtable slot 9 first, then +0xcf8's pointer. The trigger body inlines the read
// (0x140B1C8D0#L11-L25); FUN_1401AE040 is the engine's one-argument copy of it.
inline constexpr std::size_t kRecordInCommandObjectOffset = 0xcf0;
inline constexpr std::size_t kRecordInCommandUnitOffset = 0xcf8;
inline constexpr std::size_t kInCommandMethodOffset = 0x48;

// The record's flags byte, bit 1 = the human player: the save writer prints `player` when it is set (0x14022CC40#L475-L476).
// `ai` negates it: the Evaluate returns `bit clear != clause+0x60`, so `ai = yes` matches the bit clear (0x140B26090#L11-L15).
inline constexpr std::size_t kRecordFlagsOffset = 0xd6d;
inline constexpr unsigned char kRecordPlayerBit = 2;

// int32 prestige (0x140B0F8A0#L22).
inline constexpr std::size_t kRecordPrestigeOffset = 0x1a4;

// int32 piety (0x140B0FCF0#L22).
inline constexpr std::size_t kRecordPietyOffset = 0x1a8;

// int32 fertility: the base at +0x194 and the effective slot at +0x198. The `fertility` effect adds
// to the base and calls the engine's setter, which recomputes +0x198; the finalise rebuilds +0x198
// from +0x194 (0x1405A7820#L80-L83, 0x1401EF760#L13-L22, 0x1401B9300#L1109).
inline constexpr std::size_t kRecordBaseFertilityOffset = 0x194;
inline constexpr std::size_t kRecordFertilityOffset = 0x198;

// The two aggregate slots the setter adds to the base: a bonus at +0x8a8, counted only when positive,
// and a derived modifier at +0x7a4 (0x1401EF760#L17-L22).
inline constexpr std::size_t kRecordFertilityBonusOffset = 0x8a8;
inline constexpr std::size_t kRecordFertilityModifierOffset = 0x7a4;

// The record's prisoner bit: byte +0xd6c, mask 0x20, the value `prisoner = yes` matches
// (0x140B265E0, the gap body the trigger arm 0x140AB7957 builds).
inline constexpr std::size_t kRecordPrisonerOffset = 0xd6c;
inline constexpr unsigned char kRecordPrisonerBit = 0x20;

// The death the `death` effect records: the reason token id at character+0x1bc and the killer's
// character id at +0x1b8, written before the body sets the record's dead bit in the +0xd6c byte
// (0x140591EA0#L73-L84). Absent a `death_reason`, the arm stores the natural-death token 0x2e55
// (0x140544C50#L2209), the death type the block reader interns a named reason to (0x140591DB0#L13-L20).
inline constexpr std::size_t kCharacterDeathReasonOffset = 0x1bc;
inline constexpr std::size_t kCharacterKillerOffset = 0x1b8;
inline constexpr int kDeathReasonNaturalToken = 0x2e55;

// The nickname request cell: the writer (0x1401BD640#L93-L99) stores the queued request at
// character+0xc8, replacing any earlier one.
inline constexpr std::size_t kCharacterNicknameRequestOffset = 0xc8;

// The world's deferred-death flag: set when the notification catches the default body, so the next
// tick walks every dead record (0x140591EA0#L79-L81, FUN_14077D1C0#L9-L20).
inline constexpr std::size_t kWorldDeathDeferOffset = 0x62c;

// A province's modifier list: head at +0xca8, tail at +0xcb0, count at +0xcb8; each node's +0 is the
// modifier instance and its +0x10 the next node (FUN_140928120#L56-L66, FUN_140927bd0#L29-L37).
inline constexpr std::size_t kProvinceModifierHeadOffset = 0xca8;

// The three tech-point pools on the character's realm object, int32 thousandths: military +0x2d8,
// economy +0x2dc, culture +0x2e0 (0x140561FE0#L23-L33, 0x1405626C0#L23-L33, 0x140562DA0#L23-L33).
inline constexpr std::size_t kRealmMilitaryTechpointsOffset = 0x2d8;
inline constexpr std::size_t kRealmEconomyTechpointsOffset = 0x2dc;
inline constexpr std::size_t kRealmCultureTechpointsOffset = 0x2e0;

// The realm's own IsValid predicate, the virtual the three effect bodies call before writing
// (0x140561FE0#L17-L19); a realm that answers 0 takes no write.
inline constexpr std::size_t kRealmIsValidSlot = 0x30;

// int64 wealth in 1/32768 gold (Q15): `>> 0xf` gives gold (0x1407FF400#L97).
inline constexpr std::size_t kRecordWealthOffset = 0x1b4;

// int64 yearly income in 1/32768 gold (Q15), the multiplier both scaled-value bodies read
// (0x14055FC20#L54, 0x140B13510#L22).
inline constexpr std::size_t kRecordYearlyIncomeOffset = 0x1f4;

// An attribute total is not one field: base byte + aggregated modifiers + penalty, floored at zero.

// The base attribute byte: learning +0x1e5, martial +0x1e2 (0x140B0CBA0#L20, 0x140B0B0E0#L31).
inline constexpr std::size_t kCharacterLearningOffset = 0x1e5;
inline constexpr std::size_t kCharacterMartialOffset = 0x1e2;

// The record's aggregate in thousandths, added as value/1000: learning +0x7a0, martial +0x790 (0x140B0CBA0#L50).
inline constexpr std::size_t kRecordLearningModifierOffset = 0x7a0;
inline constexpr std::size_t kRecordMartialModifierOffset = 0x790;

// The penalty field, added only when negative: learning +0x8a4, martial +0x894 (0x140B0CBA0#L51).
inline constexpr std::size_t kRecordLearningPenaltyOffset = 0x8a4;
inline constexpr std::size_t kRecordMartialPenaltyOffset = 0x894;

// With no record the body walks the traits instead: registry DAT_141667540, modifier array at trait+0x28.
// The slot indexes come from the two engine switches (0x14017FB80, 0x14017FBE0) folded at compile time.
inline constexpr std::uintptr_t kLearningBodyRva = 0xB0CBA0;
inline constexpr std::uintptr_t kTraitRegistryRva = 0x1667540;
inline constexpr std::uintptr_t kTraitRegistryEmptyRva = 0x1667548;
// The opinion body, used as the pinned-image witness for the two cells below (0x1404124C0).
inline constexpr std::uintptr_t kOpinionBodyRva = 0x4124C0;
// The default opinion-modifier type, the one an `opinion` effect without `modifier =` uses (0x14056E840#L48).
inline constexpr std::uintptr_t kOpinionDefaultTypeRva = 0x1667388;
// The relation manager; its type map (name -> modifier) starts at +0x240 (0x140257710#L30).
inline constexpr std::uintptr_t kRelationManagerRva = 0x1667390;
inline constexpr std::size_t kRelationTypeMapOffset = 0x240;
// The engine's "eternal" expiry offset in date ticks: today + 0x85AAC0 = 1000 years (0x14056E840#L81).
inline constexpr std::int32_t kOpinionEternalTicks = 0x85AAC0;
// One year of date ticks: 365 * 24 (0x14056E840#L62).
inline constexpr std::int32_t kOpinionYearTicks = 0x2238;
// The character's opinion-pair map on the record: a sorted vector of 0x18-byte entries keyed by
// the target pointer (target at +0, opinion list object at +8, shared control block at +0x10),
// from record+0xad4..+0xadc (0x14025C4A0#L17-L27, 0x14025C680#L40-L41).
inline constexpr std::size_t kRecordOpinionMapBeginOffset = 0xad4;
inline constexpr std::size_t kRecordOpinionMapEndOffset = 0xadc;
inline constexpr std::size_t kRecordOpinionEntrySize = 0x18;
// The list object's row pointer vector: begin +0x10, end +0x18 (vtable 0x141029840, the add-row
// body 0x14041AC90#L12-L36). Each row is a 0x48-byte record (0x140257E90#L37-L45) with the
// modifier type at +0x30, the expiry word at +0x38, the row count int16 at +0x3c and a removal
// flag at +0x43 (0x14041ADE0#L53-L72); the type's script name is the std::string at +0x10 and
// its opinion value the int32 at +0x54 (0x1408B0CB0#L20-L54, 0x1408B1130#L31-L32).
inline constexpr std::size_t kOpinionRowListBeginOffset = 0x10;
inline constexpr std::size_t kOpinionRowListEndOffset = 0x18;
inline constexpr std::size_t kOpinionRowTypeOffset = 0x30;
inline constexpr std::size_t kOpinionRowExpiryOffset = 0x38;
inline constexpr std::size_t kOpinionRowCountOffset = 0x3c;
inline constexpr std::size_t kOpinionRowRemovedOffset = 0x43;
inline constexpr std::size_t kOpinionDefinitionNameOffset = 0x10;
inline constexpr std::size_t kOpinionDefinitionValueOffset = 0x54;
inline constexpr std::size_t kTraitRegistryBeginOffset = 0x10;
inline constexpr std::size_t kTraitRegistryEndOffset = 0x18;
// A trait's script name: the embedded modifier block's std::string at +0x368 (ctor 0x140AA4300 ->
// 0x1408700E0 -> 0x140870910#L58).
inline constexpr std::size_t kTraitNameOffset = 0x368;
inline constexpr std::size_t kTraitModifierBaseOffset = 0x28;
inline constexpr std::size_t kLearningModifierIndex = 0x59;
inline constexpr std::size_t kLearningPenaltyIndex = 0x9a;
inline constexpr std::size_t kMartialModifierIndex = 0x55;
inline constexpr std::size_t kMartialPenaltyIndex = 0x96;
inline constexpr std::size_t kDiplomacyModifierIndex = 0x57;
inline constexpr std::size_t kDiplomacyPenaltyIndex = 0x98;
inline constexpr std::size_t kStewardshipModifierIndex = 0x58;
inline constexpr std::size_t kStewardshipPenaltyIndex = 0x99;
inline constexpr std::size_t kIntrigueModifierIndex = 0x56;
inline constexpr std::size_t kIntriguePenaltyIndex = 0x97;

// The other three attribute bytes: +0x1e1/+0x1e3/+0x1e4, aggregate +0x798/+0x79c/+0x794, penalty +0x89c/+0x8a0/+0x898.
inline constexpr std::size_t kCharacterDiplomacyOffset = 0x1e1;
inline constexpr std::size_t kCharacterStewardshipOffset = 0x1e3;
inline constexpr std::size_t kCharacterIntrigueOffset = 0x1e4;
inline constexpr std::size_t kRecordDiplomacyModifierOffset = 0x798;
inline constexpr std::size_t kRecordStewardshipModifierOffset = 0x79c;
inline constexpr std::size_t kRecordIntrigueModifierOffset = 0x794;
inline constexpr std::size_t kRecordDiplomacyPenaltyOffset = 0x89c;
inline constexpr std::size_t kRecordStewardshipPenaltyOffset = 0x8a0;
inline constexpr std::size_t kRecordIntriguePenaltyOffset = 0x898;

// The character's own held titles: {begin,end} at +0x70 (0x140B2D550#L30-L36).
inline constexpr std::size_t kCharacterTitleBeginOffset = 0x70;
inline constexpr std::size_t kCharacterTitleEndOffset = 0x78;

// A title's law set: {begin,end} at +0x590; the comparison is pointer identity (0x140B32DE0#L90-L99).
inline constexpr std::size_t kTitleLawBeginOffset = 0x590;
inline constexpr std::size_t kTitleLawEndOffset = 0x598;

// The law registry: the decision manager +0x218, FUN_14017C760 finds a name in it (0x140B32DE0#L18-L21).
inline constexpr std::size_t kLawRegistryMapOffset = 0x218;

inline constexpr std::size_t kLawIsValidSlot = 0xd8;

// Three religions, one field each: FUN_1401F8E40(character, kind) with 0 public, 1 secret, 2 true.
// The public religion is the pointer at character+0x168 (FUN_1401F8E40#L11-L13).
inline constexpr std::size_t kCharacterReligionOffset = 0x168;

// Secret and true live on the record at record+0xd0c; true falls back to +0x168 (FUN_1401F8E40#L19-L31).
inline constexpr std::size_t kRecordTrueReligionOffset = 0xd0c;

// A religion's group object at religion+0x2f8 (0x140ADF930#L23-L25).
inline constexpr std::size_t kReligionGroupOffset = 0x2f8;

// `parent` in the religion files: the religion this one is a heresy of. `is_heresy_of = X` is
// `religion+0x110 == X` (0x140AD7580#L55-L60); cathar's `parent = catholic` is the same link.
inline constexpr std::size_t kReligionParentOffset = 0x110;

// The second link the heresy scan excludes: `has_heresies` accepts a child only when this word is
// not the religion itself (0x140AD72C0#L69-L70). What the engine stores there is not proved.
inline constexpr std::size_t kReligionSecondLinkOffset = 0x120;

// The registry ordinal: int32 at +0x100, the only stable id a religion has (0x1406E8990#L18-L27).
inline constexpr std::size_t kReligionOrdinalOffset = 0x100;

// The registry: a 0xf0-byte singleton; groups at +0x10, religions at +0x28 (FUN_140990F20).
inline constexpr std::size_t kReligionRegistryGroupBeginOffset = 0x10;
inline constexpr std::size_t kReligionRegistryGroupEndOffset = 0x18;
inline constexpr std::size_t kReligionRegistryBeginOffset = 0x28;
inline constexpr std::size_t kReligionRegistryEndOffset = 0x30;

// Script names as MSVC std::string: a religion's at +0x1e8, a group's at +0x28 (0x140991880#L239-L265).
inline constexpr std::size_t kReligionNameOffset = 0x1e8;
inline constexpr std::size_t kReligionGroupNameOffset = 0x28;

// A religion's own IsValid, vtable byte 0x30 (0x1401F8E40#L26).
inline constexpr std::size_t kReligionIsValidSlot = 0x30;

// The kind numbers FUN_1401F8E40 switches on, i.e. the clause factories' own argument.
enum ReligionKind : int {
    kReligionPublic = 0,
    kReligionSecret = 1,
    kReligionTrue = 2,
};

// The name's kind: a religion, a group, or a culture group (kind 2), so the entry answers for all three.
enum ReligionNameKind : int {
    kReligionNameReligion = 0,
    kReligionNameGroup = 1,
    kReligionNameCultureGroup = 2,
};

// `culture` is a pointer at character+0x170, compared by identity (0x140ADDD20#L22-L24).
inline constexpr std::size_t kCharacterCultureOffset = 0x170;

// The race object the creator writes at +0x1b0 (0x140362B00#L352-L362), the parsed `race` default.
inline constexpr std::size_t kCharacterRaceOffset = 0x1b0;

// The created character's "initialised" byte, set last by the execute body (0x1405C1940#L649).
inline constexpr std::size_t kCharacterInitialisedOffset = 0x1c8;

// The culture registry: a 0x98-byte singleton with 0x1ff 8-byte buckets at +0x08 (0x14045BC00#L8-L18).
inline constexpr std::size_t kCultureRegistryBucketCountOffset = 0x04;
inline constexpr std::size_t kCultureRegistryBucketsOffset = 0x08;

// A culture's name: an MSVC std::string at +0xc0; a culture has no ordinal, the name is its identity.
inline constexpr std::size_t kCultureNameOffset = 0xc0;

// A culture's own IsValid, vtable byte 0x30 (0x1406E7EF0#L148-L150).
inline constexpr std::size_t kCultureIsValidSlot = 0x30;

// The culture's group at +0x128 (0x14045DD90#L109).
inline constexpr std::size_t kCultureGroupOffset = 0x128;

// A culture group's name: an MSVC std::string at +0x58; the group has no ordinal either.
inline constexpr std::size_t kCultureGroupNameOffset = 0x58;

// A culture group's own IsValid, vtable byte 0x30 (0x140ADED30#L19-L21).
inline constexpr std::size_t kCultureGroupIsValidSlot = 0x30;

// The treasury at record+0x1b4 is Q15: one gold is 0x8000 of its units, and the display shifts out 15.
inline constexpr std::int64_t kWealthUnit = 0x8000;

// Sets are {begin,end} pairs of 8-byte element pointers, re-read by every walk, so a mid-walk mutation stays safe.
// Titles, vassals and children start at record+0xb0 (a wrapper whose +8 is the realm object).
inline constexpr std::size_t kRecordRealmWrapperOffset = 0xb0;
inline constexpr std::size_t kRealmWrapperObjectOffset = 0x8;
// int32 score in thousandths at realm wrapper +0x40 (ScoreMilli, 0x1407FF400#L123-L131).
inline constexpr std::size_t kRealmScoreOffset = 0x40;

// Held titles: the realm's vector at +0x38..+0x40 (0x140B36E80#L66-L72).
inline constexpr std::size_t kRealmTitleBeginOffset = 0x38;
inline constexpr std::size_t kRealmTitleEndOffset = 0x40;

// Courtiers: the realm's vector at +0x50..+0x58, but of the court head (+0x130), not this character (0x140AF68B0#L79-L86).
inline constexpr std::size_t kRealmCourtierBeginOffset = 0x50;
inline constexpr std::size_t kRealmCourtierEndOffset = 0x58;

// +0x130: the character whose court this one is in - the host for a courtier, self for a ruler.
inline constexpr std::size_t kCharacterCourtHeadOffset = 0x130;

// Vassals: the realm's vector at +0x1b0..+0x1b8 (0x140AEA7E0#L63-L73).
inline constexpr std::size_t kRealmVassalBeginOffset = 0x1b0;
inline constexpr std::size_t kRealmVassalEndOffset = 0x1b8;

// Children: the character's own vector at +0x118..+0x120 (0x140B210E0#L82-L87).
inline constexpr std::size_t kCharacterChildBeginOffset = 0x118;
inline constexpr std::size_t kCharacterChildEndOffset = 0x120;

inline constexpr std::size_t kCharacterFatherOffset = 0xd0;
inline constexpr std::size_t kCharacterMotherOffset = 0xd8;

inline constexpr std::size_t kDynastyMemberBeginOffset = 0x90;
inline constexpr std::size_t kDynastyMemberEndOffset = 0x98;

inline constexpr std::size_t kRealmCourtSecondBeginOffset = 0x68;
inline constexpr std::size_t kRealmCourtSecondEndOffset = 0x70;

inline constexpr std::size_t kRealmLordBeginOffset = 0x1c8;
inline constexpr std::size_t kRealmLordEndOffset = 0x1d0;

inline constexpr std::size_t kRecordSecondFlagsOffset = 0xd6c;
inline constexpr unsigned char kRecordSecondFlagBit = 2;
inline constexpr std::size_t kCharacterBirthDateOffset = 0xb8;
inline constexpr std::size_t kCharacterDeathDateOffset = 0xbc;

inline constexpr std::size_t kCharacterCourtLinkOffset = 0x1a8;

// The ruler's government definition object: character+0x88, written by the switch body
// 0x1401FCCC0#L28-L32 and compared by the `government` trigger 0x140B28E30#L52-L57.
inline constexpr std::size_t kCharacterGovernmentOffset = 0x88;
// The government definition's script name is the std::string at +0x368 (the slot +0x38 the
// generic content-map finder 0x14017C760#L41-L50 reads inline) and its group bits are at +0x196c
// (0x1407AE330#L157-L159 from the five section flags 0x14046BE80#L582-L600; 0x1407B19A0#L1661-L1683).
inline constexpr std::size_t kGovernmentNameOffset = 0x368;
inline constexpr std::size_t kGovernmentGroupFlagsOffset = 0x196c;
inline constexpr unsigned char kGovernmentGroupFeudal = 0x01;
inline constexpr unsigned char kGovernmentGroupRepublic = 0x02;
inline constexpr unsigned char kGovernmentGroupTheocracy = 0x04;
inline constexpr unsigned char kGovernmentGroupTribal = 0x08;
inline constexpr unsigned char kGovernmentGroupNomadic = 0x10;

// A province object's own id: the u16 the at_location body compares and the one the explain body
// indexes the world's province table with (0x140B27DB0#L16, 0x140B27E50#L49-L52).
inline constexpr std::size_t kProvinceIdOffset = 0xe8;

// The `is_alive` body compares this module date word with the death date before it does the window
// test (0x140AD5A70#L48-L49); it holds the epoch 43800000 at 0x140013B00#L21. The address library does
// not carry a cell, so it is reached as main + RVA behind the pinned-image check, witnessed by the
// date accessor FUN_140780A60 (id 13722) sitting at its manifest RVA.
inline constexpr std::uintptr_t kCurrentDateRva = 0x780A60;
inline constexpr std::uintptr_t kIsAliveReferenceDateRva = 0x176A6D8;

enum ContextSlot : int {
    kContextSlotRoot = 0,
    kContextSlotFrom = 1,
    kContextSlotPrev = 2,
};

// Demesne provinces are not a vector: the held county titles mapped through kTitleProvinceOffset (its own contract).

// The landed title's tier: an int32 at CTitle+0x3f0; a pool record has no tier and answers 0.
// 1 barony, 2 county, 3 duchy, 4 kingdom, 5 empire - 1 and 2 proved, the rest read off the ladder (0x140B2BFC0#L63-L81).
inline constexpr std::size_t kTitleKindOffset = 0x3f0;

// A county's province id: a uint16 at CTitle+0x3e4, read only for kind 2 (0x140B2BFC0#L63-L81).
inline constexpr std::size_t kTitleProvinceOffset = 0x3e4;

// Pool: block = id >> 10, slot = id & 0x3ff, record = block_base + slot * 0xd38 (0x1409FE350#L17-L32).
inline constexpr std::size_t kTitlePoolBlocks = 0x10;
inline constexpr std::size_t kTitlePoolBlockCount = 0x18;
inline constexpr std::size_t kTitlePoolEntries = 0x20;
inline constexpr std::size_t kTitlePoolCount = 0x28;   // the entry array's capacity
inline constexpr std::size_t kTitlePoolHighestId = 0x2c;
inline constexpr std::size_t kTitlePoolUsed = 0x30;
inline constexpr std::uint32_t kTitleBlockShift = 10;   // 0x400 slots in a block
inline constexpr std::uint32_t kTitleSlotMask = 0x3ff;
inline constexpr std::size_t kTitleSlotStride = 0xd38;
inline constexpr std::size_t kTitleEntryStride = 0x10;
inline constexpr std::size_t kTitleEntrySlot = 0x08;
inline constexpr std::size_t kTitleRecordIdOffset = 0x18;
// The holding's building vector at record+0x50..+0x58 (0x14056D010#L62-L104).
inline constexpr std::size_t kTitleRecordBuildingBeginOffset = 0x50;
inline constexpr std::size_t kTitleRecordBuildingEndOffset = 0x58;
// A building definition's script name: the embedded std::string at +0x368 (kinds.csv building
// row; the name hash's inline fast path, 0x14017C760#L41-L51).
inline constexpr std::size_t kBuildingNameOffset = 0x368;
// The record's id mask is ck2se::kTitleIdMask.
inline constexpr std::uint32_t kTitleMarkerFree = 0xffffffff;
inline constexpr std::size_t kTitleRecordCtitleOffset = 0x30;
// The title's own id word at CTitle+0x3e0, 0xffffffff for none; its low 24 bits are the pool slot (0x140A453F0#L89).
// This word, not the slot a caller reached the title by, is the title's identity: shell records share a CTitle.
inline constexpr std::size_t kTitleCtitleIdOffset = 0x3e0;
inline constexpr std::size_t kTitleNameOffset = 0x10;
inline constexpr std::size_t kTitleNameMax = 4096;  // the largest name the reader accepts
// The holder: the character the `holder` key resolved to, stored at CTitle+0x498 (0x140A61850#L1056-L1079).
inline constexpr std::size_t kTitleHolderOffset = 0x498;
static_assert(kTitleHolderOffset == 0x498,
              "the holder is at CTitle+0x498 (0x140A61850_FUN_140a61850.c#L1056-L1079)");

// A landed title is one of two objects, told apart by the class at +0: the pool record (0x141089CF0) or the CTitle (0x14108FA18).
// With neither class resolved the pool's own links decide, and an object that passes neither is refused.
enum TitleObject : int {
    kTitleObjectUnknown = 0,
    kTitleObjectRecord = 1,
    kTitleObjectCtitle = 2,
};

// The container order of docs/ABI.md entries 19-20 and of the managed ContainerKind: appending appends here.
enum ContainerKind : int {
    kContainerTitles = 0,
    kContainerVassals = 1,
    kContainerChildren = 2,
    kContainerCourtiers = 3,
    // Not a {begin,end} pair: the element is a province id carried as a pointer.
    kContainerDemesneProvinces = 4,
    kContainerSiblings = 5,
    kContainerDynastyMembers = 6,
    kContainerRealmCharacters = 7,
    kContainerCourtiersOrVassals = 8,
    kContainerCount
};


// int32 trait id at +0xe8c (0x14059D810#L148).
inline constexpr std::size_t kTraitIdOffset = 0xe8c;

// A trait's own IsValid, vtable byte 0xe8 (0x14059D810#L55).
inline constexpr std::size_t kTraitIsValidSlot = 0xe8;

// A landed title's IsValid, vtable byte 0x40 (0x140B1D1A0#L49-L50).
inline constexpr std::size_t kTitleIsValidSlot = 0x40;

// The dynasty at character+0xc0 (0x140B1E030#L11-L12); the NO_DYNASTY singleton is 0x140523170's.
inline constexpr std::size_t kCharacterDynastyOffset = 0xc0;

// The dynasty's answer at vtable byte 0x48: 1 on a real dynasty, 0 on NO_DYNASTY.
inline constexpr std::size_t kDynastyNotLowbornSlot = 0x48;

// The province table: {begin,end} at world+0x278/+0x280, and element i is province i (0x1406E8780#L50-L58).
inline constexpr std::size_t kWorldProvinceBeginOffset = 0x278;
inline constexpr std::size_t kWorldProvinceEndOffset = 0x280;

// The character source is the vector at world+0x100..+0x108, element = CCharacter*, id at +0x14 (0x140AE9560#L25-L30).
// The vector is append-only: death does not remove the object, and +0x1e9 bit 1 is what says alive.
inline constexpr std::size_t kWorldCharacterBeginOffset = 0x100;
inline constexpr std::size_t kWorldCharacterEndOffset = 0x108;
// The highest character id handed out, u32; the next id is this + 1 (0x1403624A0#L35-L37).
inline constexpr std::size_t kWorldHighestCharacterIdOffset = 0x160;

// The date word: u32 at world+0x34c; day = (date - 43800000) / 0x18 (0x140362B00#L103-L110).
// The engine's clock accessor has a debug/override branch through DAT_141666cd0+0xc8/+0xcc; the
// plugin always reads this world word (default override flag 0).
inline constexpr std::size_t kWorldDateOffset = 0x34c;
inline constexpr std::int64_t kWorldDateEpoch = 43800000;
inline constexpr std::int64_t kWorldDateTicksPerDay = 0x18;
// The game speed index 0..4: the console writes it clamped to that range (0x1403E0B00#L47-L54),
// which is the basis for reporting index + 1 as speeds 1..5; the top bar uses index + 2 with
// paused overriding 1 (0x140668AF0#L1067-L1070), so a game run confirms the UI mapping.
inline constexpr std::size_t kWorldGameSpeedOffset = 0x378;
// The player character pointer: its setter stores the character here (0x14078E900#L14) and the
// save meta writer reads the player and its id through it (0x140780AC0#L90, #L161).
inline constexpr std::size_t kWorldPlayerOffset = 0x3f0;
// The human-record list: head at world+0x198, tail +0x1A0, count (u32) +0x1A8 (0x14078E410#L38-L50
// appends and increments; the world ctor leaves all three zero). The embedded fallback record
// lives in place at world+0x1B0 (0x14077FDB0, ctor 0x1407C68F0: local id -1, download_status 0).
// Human record fields: local player id (+0x30), cached character pointer (+0x38), {type,id} key
// (+0x40), primary-local flag (+0x48), local flag (+0x50), observer byte (+0x59) (0x1407C67A0,
// 0x1407C6A60, 0x140405660#L385-L399, 0x14078C950#L40-L43).
inline constexpr std::size_t kHumanRecordIdOffset = 0x30;
inline constexpr std::size_t kHumanRecordCharacterOffset = 0x38;
inline constexpr std::size_t kHumanRecordKeyOffset = 0x40;
inline constexpr std::size_t kHumanRecordLocalFlagOffset = 0x50;
inline constexpr std::size_t kHumanRecordObserverOffset = 0x59;
// A character's own name is the MSVC std::string at +0x38 (0x14022CC40#L54-L55).
inline constexpr std::size_t kCharacterNameOffset = 0x38;
// The active session idler's paused flag, a byte at +0x5238 (idler[0xa47] as a 64-bit index):
// toggled by 0x14064F560#L16 and read by 0x1403E0CC0#L42-L46.
inline constexpr std::size_t kSessionIdlerPausedOffset = 0x5238;

// The game-rule manager: world+0x530 answers the selected option id for a rule id
// (0x1402B6460#L30-L33, the same two calls the trigger's Evaluate makes at 0x140B58FD0#L10-L13).
inline constexpr std::size_t kWorldGameRulesOffset = 0x530;

// The numbers IsValidScope dispatches on: the managed ScopeKind and the ScopeLink kinds.
enum ScopeValidityKind : int {
    kScopeValidityNone = 0,
    kScopeValidityCharacter = 1,
    kScopeValidityTitle = 2,
    kScopeValidityProvince = 3,
    kScopeValidityBloodline = 4,
    kScopeValidityDynasty = 6,
};

// The character's society: a u32 pool id at record+0xa94 (0x140B5B040#L45, 0x140B5B2A0#L41) that the
// engine's society pool maps to one object per society. The record's "no society" word is 0xffffffff
// - the leave path writes it (0x140213300#L1832-L1837), the record ctor writes it (0x1401B2230#L187)
// and is_in_society tests `(int)id != -1` (0x140B5B040#L45-L47). The pool lookup masks the id with
// 0xffffff itself (0x1401524D0#L10), so a caller compares the whole word and lets the lookup mask.
inline constexpr std::size_t kRecordSocietyIdOffset = 0xa94;
inline constexpr std::uint32_t kNoSocietyId = 0xffffffff;

// The pool object's type pointer at +0xc8 (0x140B5B2A0#L55, 0x1406DB670#L2330-L2333), and the type's own
// interned definition token at +0x310 (0x140A10700#L55, read back at 0x140250E70#L33). The string at
// type+0x318 is the localised display name (0x140A10700#L60-L63 fills it from the localisation
// database), so it is not the identity a name comparison may use.
inline constexpr std::size_t kSocietyTypeOffset = 0xc8;
inline constexpr std::size_t kSocietyTypeTokenOffset = 0x310;

// The *pool object's* membership list - the instance the id resolves to, not the +0xc8 type: a
// 0x28-stride vector over +0xd0..+0xd8, the character pointer at element+0x10 and the rank at
// element+0x1c (0x140B5B660#L72-L81 passes the pool element itself to 0x140A0B7C0 and 0x140A08CD0,
// which read param_1+0xd0; the rank is 0x140B5B660#L84-L85).
inline constexpr std::size_t kSocietyMemberBeginOffset = 0xd0;
inline constexpr std::size_t kSocietyMemberEndOffset = 0xd8;
inline constexpr std::size_t kSocietyMemberStride = 0x28;
inline constexpr std::size_t kSocietyMemberCharacterOffset = 0x10;
inline constexpr std::size_t kSocietyMemberRankOffset = 0x1c;

// The realm wrapper's top-liege character pointer at +0xcc (0x14059F840#L50-L52, 0x140B29EA0#L51-L52):
// the culture effect refreshes the realm's title names only when this pointer is not a valid character.
inline constexpr std::size_t kRealmWrapperTopLiegeOffset = 0xcc;
// The realm wrapper's abdicate flag byte at +0x1b3, bit 0x04, set for the resolved heir at the end of
// the abdicate body (0x1405B07A0#L119-L126).
inline constexpr std::size_t kRealmWrapperHeirFlagOffset = 0x1b3;
inline constexpr unsigned char kRealmWrapperHeirFlagBit = 4;

// A title's heir list (the heir_under_* law nav bodies): vector begin at +0x4b0, live count at +0x4c0.
// Abdicate takes the first entry and falls back to the empty-character singleton DAT_141665DA0 when
// the list is empty (0x1405B07A0#L87-L106, 0x1406E65E0, 0x1406E6570).
inline constexpr std::size_t kTitleHeirBeginOffset = 0x4b0;
inline constexpr std::size_t kTitleHeirCountOffset = 0x4c0;

// A title's holy-order byte at +0x9d3, bit 0x40 (0x140563970#L74): a valid title carrying it refuses
// the `religion` effect's character write (0x140563970#L86-L90).
inline constexpr std::size_t kTitleHolyOrderOffset = 0x9d3;
inline constexpr unsigned char kTitleHolyOrderBit = 0x40;

// The two effect objects the plugin synthesizes for the engine's own Execute bodies:
// CAbdicateEffect (0x68 bytes; ctor 0x14054D4B0 sets the operand byte at +0x60 to 1) and
// CCharacterBanishEffect (0xB8 bytes; ctor 0x1405925F0 sets +0xB0 = 1 and +0xB1 = the reverse flag).
// `abdicate = yes/no` parses the boolean into +0x60 (0x1405B0E90#L13); `banish = yes` clears +0xB0
// (0x140592630#L8-L9), leaving the random-courtier arm.
inline constexpr std::size_t kAbdicateEffectSize = 0x68;
inline constexpr std::size_t kAbdicateOperandOffset = 0x60;
inline constexpr std::size_t kBanishEffectSize = 0xb8;
inline constexpr std::size_t kBanishRandomFlagOffset = 0xb0;
inline constexpr std::size_t kBanishReverseFlagOffset = 0xb1;

// The evaluation context the bodies read directly: the scope character at +0x48
// (0x1405B07A0#L36, 0x140592660#L101) and, for banish's random draw, the PRNG state int at +0xC8
// (0x140592660#L114-L119).
inline constexpr std::size_t kEffectContextCharacterOffset = 0x48;
inline constexpr std::size_t kEffectContextRandomOffset = 0xc8;
inline constexpr std::size_t kEffectContextSize = 0x108;

// Append-only: field offsets never move.
struct CharacterEngine {
    int version;      // kCharacterEngineVersion
    void* primaryTitle;   // FUN_140200870: a character's primary landed title
    void* resolveNamed;   // FUN_1406e9390: a named object in its own registry (a trait)
    void* addWealth;      // FUN_14024baa0: the engine's own income mutation
    void* variableFind;   // FUN_140462070: a name -> entry in a variable store, 0 when absent
    void* variableSet;    // FUN_140bd6690: create an absent variable, else replace the value
    void* flagProbe;      // FUN_140701770: std::string key -> id under the reader lock, 0xffffffff absent
    void* flagIntern;     // FUN_1407016e0: std::string key -> id under the writer lock, inserts on a miss
    void* flagSet;        // FUN_140700d00: insert an id or refresh its date
    void* flagClear;      // FUN_140700e70: swap-remove an id from both vectors
    void* traitInsert;    // FUN_1401e8e50: add the trait's id to the character's vector (insert)
    void* traitErase;     // FUN_1401e93b0: remove the id from the vector and fix the counters
    void* lawManager;     // FUN_14046ab90: the manager whose law map is at +0x218
    void* lawMapFind;     // FUN_14017c760: a name -> law object in that map, 0 on a miss
    void* traitRegistry;  // &DAT_141667540: the address of the trait registry pointer
    void* religionRegistry;  // FUN_140990f20: the religion registry (groups +0x10, religions +0x28)
    void* religionFind;      // FUN_1409a6760: a religion name -> religion object (the +0x08 hash)
    void* religionGroupFind; // FUN_140992720: a group name -> group object in that registry
    void* cultureRegistry;   // FUN_14045bb80: the culture registry (bucket array at +0x08)
    void* cultureFind;       // FUN_140461f80: a culture name -> culture object
    // Two cells, not objects: *titlePoolCell is the pool, *emptyTitleCell the empty CTitle (0x1409EACC0#L26).
    void* titlePoolCell;     // &DAT_14185a618: the cell that holds the title pool
    void* emptyTitleCell;    // &DAT_141667510: the cell that holds the empty CTitle
    void (*log)(int level, const char* text);
    void* titleRecordVtable;  // 0x141089CF0: the pool record's class
    void* titleCtitleVtable;  // 0x14108FA18: the CTitle's class
    void* cultureGroupFind;  // FUN_14045c690: a group name -> culture group object
    void* worldPointerCell;  // &DAT_141666ca0: the cell that holds the world
    void* characterById;     // FUN_1406e8480: the by-id character lookup
    void* currentContext;    // () -> the body's evaluation context, or null outside a body
// FUN_1404124C0 takes a 0x28 request: +0 the scope, +8 the one it is about, +0x10 realm, +0x18 text, +0x20 two option bytes.
    void* opinion;           // FUN_1404124C0: the opinion of one character toward another
    void* buildingRegistry;  // FUN_14018B690: the building definition registry accessor
    void* contextCharacter;
    // Relation writers.
    void* opinionAdd;         // FUN_140257E90: push N rows of one opinion-modifier type onto a pair
    void* opinionTypeCell;    // &DAT_141667388: the cell that holds the default opinion-modifier type
    void* relationManagerCell;  // &DAT_141667390: the cell that holds the relation manager
    void* relationTypeFind;   // FUN_1401AC900: a name -> modifier type in a map object
    void* addMonths;          // FUN_1401ACC30: add calendar months to a date word
    void* addFriend;          // FUN_14024A020: the engine's mutual friendship writer
    void* addRival;           // FUN_14024A3D0: the engine's mutual rivalry writer
    void* addLover;           // FUN_1401FB480: one direction of the lover relation
    // The environment triggers.
    void* dlcPresent;         // FUN_1408E4A20: a DLC name -> the game holds it
    // FUN_140C37D50 is an interner: a word -> its token id, allocating a fresh id for one it does not
    // hold (a fault is -1), so a name is never "absent" the way a getter's -1 would say.
    void* tokenId;
    void* gameRuleSelected;   // FUN_140730F40: a rule id -> its selected option id, -1 unknown
    // The betrothal and plot effects.
    void* betroth;            // FUN_1401FACB0: the one mutual betrothal writer (both +0xcd8 slots)
    void* characterPlot;      // FUN_1400EBE30: a character's plot at record+0x128, 0 when none
    void* revealPlot;         // FUN_140372190: reveal a plot, optionally to a named discoverer
    // The betrothal effect body's divorce pre-step (0x14059A370#L54-L65).
    void* divorce;            // FUN_14020F540: divorce param_1 from param_3, the spouse; param_2 unused
    // The relation, location and liveness clauses.
    void* pairFriend;         // FUN_140249F70: (character, other) -> the pair's row carries friendship
    void* pairRival;          // FUN_14024A320: the same scan for the rivalry type
    void* locationProvince;   // retired: FUN_140200A00 answers the table's first entry for an unlanded character
    void* currentDate;        // FUN_140780A60: a pointer to the current date word (world or debug clock)
    void* powerfulVassal;     // FUN_140421BD0: (character) -> the whole is_powerful_vassal test
    void* isAliveDateCell;    // &DAT_14176A6D8: the reference date the is_alive body skips the window on
    // The family-palace test and the close-relative relation kind.
    void* familyPalace;       // FUN_1400B2CC0: (character) -> the family-palace title, the family_palace nav body
    void* relationKind;       // FUN_1402099B0: (character, other) -> the relation-kind code is_close_relative switches on
    // The title database and the plot manager.
    void* minorTitleFind;     // FUN_140A87680: the title DB's name finder for the minor-title hash
    void* titleDatabaseCell;  // &DAT_141667508: the cell that holds the title database
    void* plotManager;        // FUN_1403699B0: the plot manager whose +0x28 is a name -> plot definition map
    // The fertility write's engine setter.
    void* fertilitySet;       // FUN_1401ef760: write base fertility (+0x194) and recompute the effective slot
    // The death, nickname and province-modifier effect writers.
    void* nicknameSet;          // FUN_1401bd640: queue a nickname request on the character (+0xc8)
    void* provinceModifierAdd;  // FUN_140927fd0: add a named modifier to a province object
    void* provinceModifierRemove;  // FUN_140927bd0: remove a named modifier from a province object
    // The create_character effect's one creator call.
    void* createCharacter;      // FUN_1403629b0: the engine's creator, 0x140362b00 registers the result
    void* stringAssign;         // FUN_1400b1240: std::string::assign(ptr, len) into the character name
    void* dynastySet;           // FUN_14020d440: character, dynasty, 1 (the execute body's writer)
    void* characterFinalise;    // FUN_1401b9300: the engine's post-create finalise
    void* dnaInsert;            // FUN_140906ae0: append bytes to the dna byte vector
    void* dnaMove;              // FUN_140232250: move a vector into the character's +0x178
    void* vectorFree;           // FUN_1400b1800: free a vector or string buffer the engine allocated
    void* dynastyRegistryCell;  // &DAT_1417675b0: the id -> dynasty hash (pinned image only)
    void* noDynastyCell;        // &DAT_141666bb8: the cell holding NO_DYNASTY (pinned image only)
    // The holding and title effects.
    void* holdingAddBuilding;     // FUN_1409ed4a0: append a building to a holding's vector (the effect's writer)
    void* holdingRemoveBuilding;  // FUN_1409ed8b0: remove it
    void* characterImprison;      // FUN_14023ad90: the prison action the one-operand effect calls
    // The scaled-value effect's negative arm.
    void* wealthRemove;           // FUN_14024bf80: take wealth away, with the effect's reason code
    // The engine's own in_command test.
    void* inCommand;      // FUN_1401AE040: (character) -> the +0xcf0 slot 9 leg, else +0xcf8
    // The society clauses.
    void* societyById;      // FUN_1401524D0: a pool id -> the society object, the default on a miss
    void* societyMember;    // FUN_140A0B7C0: (society, character) -> the member list holds the character
    void* societyMemberAt;  // FUN_140A08CD0: (society, character) -> the member element, 0 when absent
    void* tokenNameArray;   // &DAT_141667590: 0x1fffe cells, indexed 0..0x1fffd
    void* tokenNameMax;     // &DAT_141667588: static_max_token_id (the static table only)
    // The province culture/religion reads and the two effect writers.
    void* provinceCulture;      // FUN_140930E70: (province) -> its culture object
    void* provinceReligion;     // FUN_140931360: (province) -> its religion object
    void* characterSetCulture;  // FUN_1401FA4A0: (character, culture, 1), the culture effect's write
    void* characterSetReligion; // FUN_1401F90F0: (character, religion, 1, 0), the religion effect's write
    void* realmCulture;         // FUN_1404A53C0: (realm, culture, 1), the independent-ruler title-name refresh
    // The two effect Execute bodies the plugin delegates to.
    void* abdicateEffect;       // FUN_1405B07A0: CAbdicateEffect::Execute (0x1405B07A0#L8-L138)
    void* banishEffect;         // FUN_140592660: CCharacterBanishEffect::Execute (0x140592660#L8-L136)
    // The session idler pointer cell (GameStatus).
    void* idlerPointerCell;     // &DAT_141666c08: non-null only while a loaded session exists
    // The menu's save loader and its post-load steps (POST /game/load).
    void* saveLoad;             // FUN_14077E900: (world, std::string* relative path), the local-save loader
    void* savePostLoad;         // FUN_14078AD20: (world), the post-load character pass
    void* saveApplyPlayers;     // FUN_14078F5D0: (world), the launch tick's active-player pass (not called by the route: inGame load is refused)
    // The launcher Play button callback (POST /game/launch).
    void* launcherPlay;         // FUN_140D7E1A0: the Play button handler, takes the launcher UI object
    // The launch's controller pass and the frontend identity.
    void* saveReassignControllers;  // FUN_14078C950: (world), the launch's controller/human pass (not called by the route)
    void* frontendVtable;       // 0x141064B80 from the pinned image: the main-menu frontend class
    // The main-menu launch session install (ArmFrontendLaunch).
    void* sessionAllocate;      // 0x140DC423C operator_new(size): allocates the 0x3f8 session
    void* sessionCreate;        // 0x140C39C80 FUN_140c39c80(obj, std::string* name, std::string* host)
    void* sessionInstall;       // 0x14064F2F0 FUN_14064f2f0(frontend, session): frontend slot 0xE8
    void* sessionFree;          // 0x140DC4520 _free_base(ptr): frees a faulted create's allocation
    // The menu load's controller reset/restore and AI rebuild.
    void* saveClearControllers; // FUN_14078D010: (world), 0x140767550#L54 pre-load controller reset
    void* saveAiStart;          // FUN_14078DB90: (world), the launch/idler ctor AI control rebuild (not called by the route)
    void* objectResolve;        // FUN_1400D3FA0: (const uint* {type,id}) -> object
    void* controllerCommandAlloc;   // 0x140DC423C operator_new(size) for the set_controller command
    void* controllerCommandBuild;   // FUN_1404055A0: build the set_controller command
    void* controllerCommandExecute; // FUN_140405660: run the set_controller command body
    // The mainMenu restore fallback for 0x140405660's
    // guard (it returns early while the game UI is not active: 0x140405C3F-L0x140405C67).
    void* humanRecordFind;   // FUN_14078E7A0: (world, localId) -> listed record or world+0x1B0
    void* humanRecordCtor;   // FUN_1407C67A0: (record buffer, std::string* name, localId) -> record
    void* humanRecordBind;   // FUN_1407C6A60: (record, const SoftRef* {character,type,id})
    void* humanRecordAdd;    // FUN_14078E410: (world, record) copies/appends to world+0x198
    void* humanRecordLocal;  // FUN_14078E890: (world) -> the local human record or world+0x1B0
    void* saveSetController; // FUN_14078C3C0: (world, character, 1) controller map, +0x3F0, human mark
    // The menu load-and-play RNG-state command body
    // (ArmFrontendLaunch seeds the engine random state before the Launch session install).
    void* randomStateSeed;   // FUN_1407CE150: RNG-state command execute (seed +0x80, counter +0x84)
    // The flag intern table's id -> name vector (GET /game/character).
    void* flagNameVectorCell; // &DAT_141770048: begin at +0, end +8, cap +0x10 (pinned image only)
    // The console `play <id>` command handler
    // (POST /game/character/{id}/play runs the switch through it).
    void* consolePlay;        // FUN_1403D7F00: console `play <id>` handler (result block, unused, arg vector)
    // The engine console command executor (POST /game/console runs one
    // line through it).
    void* consoleExecute;     // FUN_1403F1050: console executor (command table, result block, command context, human record, args, run direct)
    // The minor-title grant/revoke writers the HTTP route calls.
    void* minorTitleGrant;    // FUN_1401E9FF0: (character, definition, 1, 0) sets the ordinal byte
    void* minorTitleRevoke;   // FUN_1401EAAB0: (character, definition, 0) clears it
    // The engine's at_location resolver the trigger 0x140B27DB0
    // calls for both sides; an unlanded courtier resolves to its court head's (+0x130) province.
    void* characterLocation;  // FUN_1402026F0: (character, nullptr) -> the province object the character is in
    // The session controls (POST /game/quit and
    // POST /game/return-to-menu).
    void* sdlPushEvent;       // SDL2.dll SDL_PushEvent: pushes the engine's own SDL_QUIT (0x100) clean-exit event
    void* returnToMenu;       // FUN_14064BA80: (idler) sets idler+0x6611 = 1 so the idler tick tears the session down to mainMenu
    // Character artifacts: the registry finder, pool lookup, create/add/remove/free bodies, the
    // stale-id-filtered scan witness and the four pinned-image pointer cells.
    void* artifactFind;       // FUN_14017c760: artifact definition name hash finder (registry+0x18)
    void* artifactLookup;     // FUN_14017c380: pool world id -> instance, sentinel on a miss
    void* artifactCreate;     // FUN_14079d710: (world, definition, 0) -> fresh instance
    void* artifactHasScan;    // FUN_14037cda0: the engine's type-level scan (witness)
    void* artifactAdd;        // FUN_14037c110: (character, &id) inserts the id and applies the duplicate rule
    void* artifactRemove;     // FUN_14037c8d0: (character, &id) removes the id from the owned list
    void* artifactFree;       // FUN_140269670: (pool, id) destroys and frees the world object
    void* artifactRegistryCell;    // &DAT_141665d78: the cell that holds the artifact registry
    void* artifactNoDefinitionCell;  // &DAT_14185a658: the cell that holds the no-definition sentinel
    void* artifactPoolCell;        // &DAT_14185a660: the cell that holds the artifact pool
    void* artifactNoObjectCell;    // &DAT_14185a668: the cell that holds the no-object sentinel
};

inline constexpr int kCharacterEngineVersion = 48;

// The creator call's argument block: the fields 0x1405C10E0 parses and 0x1405C1940 reads. A C POD
// only - ints, pointers and a long long - so the managed CreateCharacterSpec marshals into exactly
// this layout (the size and the dynasty offset are asserted here and in the Api self-test).
struct CreateCharacterSpec {
    int age;              // -1 leaves the engine's own random age
    int female;           // 0/1, the +0x50 byte
    int randomTraits;     // 0/1, the +0x53 byte
    int hasAttributes;    // 1: the five below are applied after the creator, like the +0x70..+0x74 bytes
    int diplomacy;
    int martial;
    int stewardship;
    int intrigue;
    int learning;
    int traitCount;
    const char* name;     // UTF-8 or null (the creator's own random name)
    const char* culture;  // UTF-8 or null (the scope's culture)
    const char* religion; // UTF-8 or null (the scope's religion)
    long long dynasty;    // 0 = NONE; else the numeric dynasty id
    const char* dna;      // UTF-8 or null
    const char* const* traits;
    void* father;
    void* mother;
};

static_assert(sizeof(CreateCharacterSpec) == 104, "the creator spec is the ABI record");
static_assert(offsetof(CreateCharacterSpec, dynasty) == 64, "the managed spec puts dynasty at +64");

// The pinned image's creator and the two dynasty cells, read as main+RVA only after the creator
// resolves there (the same guard the opinion and is_alive cells use).
inline constexpr std::uintptr_t kCreateCharacterRva = 0x3629B0;
inline constexpr std::uintptr_t kDynastyRegistryCellRva = 0x17675B0;
inline constexpr std::uintptr_t kNoDynastyCellRva = 0x1666BB8;

void Character_Initialize(const CharacterEngine& engine) noexcept;

// The by-id lookup owns no context; kept for the harness teardown seam and safe to call twice.
void Character_Shutdown() noexcept;

// The world pointer the province test and the world walk share; false when unresolved, null or faulting.
bool CharacterWorld(const void*& world) noexcept;

// GET /game/status, read on the game thread into the caller's 10-int block (the layout is
// documented at ck2net/gen/abi.csv word 161) and a UTF-8 player name buffer. 1 values written,
// 0 refused for a null values pointer. Only plain copied values cross the boundary.
unsigned char __cdecl GameStatusRead(int* values, char* nameUtf8, int nameCapacity) noexcept;

// The phase and the active player character for the on-demand event fire on the game thread.
// Returns the GameStatusRead phase code (0 unknown, 1 launcher, 2 mainMenu, 3 inGame); when the
// answer is 3, outPlayer is the live player character from world+0x3f0 (validity bit +0x1e9 & 2)
// or null when the pointer is absent or not valid, and outWorld its world. Plain pointers only;
// the caller is already on the game thread.
int SessionPlayerRead(void** outPlayer, void** outWorld) noexcept;

// The phase and the live world/idler pointers for the active-event reads on the game thread.
// Returns the GameStatusRead phase code (0 unknown, 1 launcher, 2 mainMenu, 3 inGame); outWorld
// and outIdler are filled only for 3. Plain pointers only; the caller is on the game thread.
int SessionWorldIdlerRead(void** outWorld, void** outIdler) noexcept;

// POST /game/time, on the game thread. request is 4 ints: flags (bit 0 pause, bit 1 speed, bit 2
// pauseOn), pause 0/1, HTTP speed 1..5, pauseOn YYYYMMDD or 0 to clear. reply is 3 ints: paused
// 0/1, HTTP speed 1..5, armed pauseOn or 0. Status byte (ck2net/gen/abi.csv word 163): 0 applied,
// 1 launcher, 2 mainMenu, 3 phase unknown, 4 refused request, 5 engine fields unavailable.
unsigned char __cdecl GameTimeWrite(const int* request, int* reply) noexcept;

// The pump tick's one-shot pauseOn check, on the game thread before the dispatch drain. Clears
// the armed date when the phase leaves inGame or the world/idler pointer changes; pauses the game
// once when the game date reaches the armed date. saveGuardHeld skips the check while a save or
// load is serialising.
void GameTimeTick(bool saveGuardHeld) noexcept;

// Clears the armed pauseOn date (save/load events, tests).
void GameTimeClearPauseOn() noexcept;

// The armed pauseOn date as YYYYMMDD, or 0.
int GameTimeArmedPauseOn() noexcept;

// The absolute save folder the game's own relative save paths resolve under (<user dir>\save games).
// Captured once at plugin load from the CK2SE UserDirectory interface; tests and the plugin set it.
// GetSaveDirectory (ck2net/gen/abi.csv word 164) copies it UTF-8 and answers the byte count, or 0.
void SetSaveDirectory(const char* utf8SaveFolder) noexcept;
int __cdecl GetSaveDirectory(char* buffer, int capacity) noexcept;

// Reads the game's live active user directory through the CK2SE UserDirectory v2 interface on the
// calling (game) thread: the folder includes the enabled mods' user_dir mount when one is set.
using ActiveUserDirectoryFn = std::uint32_t (*)(char* buffer, std::uint32_t capacity);
void SetActiveUserDirectorySource(ActiveUserDirectoryFn source) noexcept;
ActiveUserDirectoryFn ActiveUserDirectorySource() noexcept;

// The save-event bridge's absolute save path, on the game thread: validates the relative
// "save games/..." stream path and joins it with the live active user directory using
// backslashes. Answers true with the buffer filled, or false with the buffer empty (no path,
// refused path, unresolved active user directory, or truncation into capacity) and one log line
// for each failure except an empty path.
bool ResolveSaveEventPath(const char* streamPathUtf8, char* buffer, int capacity) noexcept;

// ReadActiveSaveDirectory (ck2net/gen/abi.csv word 167) asks the active user directory source on
// the game thread, appends "\save games", stores it as the folder LoadSave re-checks under, and
// copies it UTF-8 into the caller's buffer: byte count excluding the NUL, or 0 on refusal.
int __cdecl ReadActiveSaveDirectory(char* buffer, int capacity) noexcept;

// POST /game/load, on the game thread: loads the PHYSFS-relative path "save games/..." through the
// engine's own local-save loader (0x14077E900) and its post-load steps (0x14078AD20, 0x14078F5D0)
// when the game is in mainMenu or inGame. *outPhase receives the GameStatusRead phase code seen
// before the load (1 launcher, 2 mainMenu, 3 inGame; 0 on a refusal). Status byte
// (ck2net/gen/abi.csv word 165): 0 loaded, 1 launcher, 2 phase unknown, 3 save file missing or
// unreadable (or path refused), 4 save engine unavailable, 5 load faulted.
// mainMenu runs only the loader half (0x14077E900, 0x14078AD20); inGame adds the active-player
// restore (0x14078F5D0) and the launch's controller pass (0x14078C950), both unconditional like
// the launch path (0x140710A00#L251-L252).
unsigned char __cdecl LoadSave(const char* relativePathUtf8, int* outPhase) noexcept;

// POST /game/load with the saved player restored (ck2net/gen/abi.csv word 172), on the game
// thread: the menu's Load path (0x140767550 + the set_controller command 0x14074FDA0#L3996-L4025).
// Clears the controller map/records (0x14078D010 = 0x140767550#L54), loads the save (0x14077E900 +
// 0x14078AD20), resolves the saved player {type,id} (0x1400D3FA0) and runs the engine's
// set_controller command (0x1404055A0/0x140405660) with the post-load world+0x3F0 and the session
// local player id, setting world+0x3F0 to the loaded character (0x14078C3C0#L87-L90, #L136-L138).
// The command body is guarded (0x140405660#L227-L231: world+0x50C / world+0x62A / record+0x54);
// when it ran guarded at mainMenu and left world+0x3F0 at the post-load singleton, the console
// play 0x1403D7F00 sequence runs instead: local "Human" record find/create/bind/append
// (0x14078E7A0/0x1407C67A0/0x1407C6A60/0x14078E410) and 0x14078C3C0(world, character, 1), verified
// through the record key and world+0x3F0. mainMenu then stops there: ArmFrontendLaunch and the
// next tick's 0x140710A00 launch/0x14063F2C0 idler ctor run the player list, controllers and AI
// control rebuild. inGame also runs the
// active-player list pass (0x14078F5D0), the controller pass (0x14078C950) and the AI control
// rebuild (0x14078DB90) here. Status byte (word 172): 0 loaded, 1 launcher, 2 phase unknown,
// 3 save file missing or unreadable (or path refused), 4 save engine unavailable, 5 load faulted,
// 6 saved player character unavailable (not in the loaded world, invalid, or restore faulted).
unsigned char __cdecl LoadSaveWithPlayer(const char* relativePathUtf8, int playerType,
                                         int playerId, int* outPhase) noexcept;

// POST /game/load from mainMenu, on the game thread: reproduces the single-player tail of
// 0x14075DED0. The frontend is world+0x370 and must carry the pinned frontend vtable
// (0x141064B80) with the single-player flag +0x65 == 0. First seeds the engine RNG state the
// way the menu load-and-play handler 0x14075D950/0x14075D460 does before 0x14075DED0: it runs
// the RNG-state command execute 0x1407CE150 on a command-shaped block (seed at +0x80 from the
// clock, counter 0 at +0x84), which seeds the global MT19937 at DAT_14165CC10 through
// 0x140C47C30 and stores the pair at *(world+0x408) (0x14078C340). The route never runs
// 0x14075D950, so without this step FUN_140C47D00 returned 0 for every roll and the engine's
// province MTTH scheduler 0x1404E6560 spun forever at the first due province event.
// Then installs a fresh 0x3f8 "Launch" session (0x140C39C80, then 0x14064F2F0
// through the frontend's slot 0xE8: frees the old session, stores it at app+0x218, sets
// +0x3a8/+0x3b0 callbacks), writes frontend+0x328 = 0 and +0x1425 = 1 (0x14075DED0#L96-L160).
// The next frontend tick (0x14070BB10#L585 -> 0x140710A00) runs the launch, creates the session
// idler (0x14063F2C0#L2560 writes DAT_141666c08) and turns the phase to inGame. Status byte
// (ck2net/gen/abi.csv word 171): 0 armed, 1 already launching or already inGame, 2 not in the
// main menu (launcher or phase unknown), 3 frontend launch not armable (including an
// unresolved RNG-seed entry), 4 fault (the RNG-seed call or the launch-byte write faulted).
unsigned char __cdecl ArmFrontendLaunch() noexcept;

// The pump tick's first argument during the launcher phase is the launcher UI object
// (0x140D76F90#L19-L20 passes the object at context+0x98, built by 0x140D78610): remember it
// while the world cell is null so /game/launch can invoke the Play callback on the game thread.
void NoteLauncherUiObject(void* uiObject) noexcept;

// POST /game/launch, on the game thread: presses Play in the in-process launcher by invoking
// the Play button callback (0x140D7E1A0) with the launcher UI object. Status byte
// (ck2net/gen/abi.csv word 166): 0 accepted (Play invoked), 1 already past the launcher
// (mainMenu or inGame), 2 phase unknown, 3 launcher already exiting or launch already accepted,
// 4 launch unavailable (no launcher UI object seen, handler unresolved, or the callback faulted).
unsigned char __cdecl LauncherPlay() noexcept;

// Clears the captured launcher UI object and the accepted flag (tests).
void ResetLauncherPlayState() noexcept;

// POST /game/quit (ck2net/gen/abi.csv word 190), on the game thread: op 0 (arm) checks the
// phase (launcher, mainMenu or inGame; an unresolved world/idler cell is phase unknown) and the
// resolved SDL_PushEvent entry, then records a pending quit without touching the SDL queue; op 1
// (commit) pushes the engine's own SDL_QUIT event (type 0x100, the event the menu quit handlers
// 0x140711AE0#L42 and 0x1406507E0#L1976-L1981 push) through SDL_PushEvent, so the pump
// 0x140CF99A0#L68-L70 returns 1, the game loop 0x140C2E990#L50-L58 sets app+0x1E5/app+0x198 and
// the main loop 0x140C2ED20#L53-L111 runs POPS_Shutdown, SteamAPI_Shutdown and exit(0). Status
// byte: op 0: 0 armed, 1 already armed, 2 phase unknown, 3 exit signal unavailable; op 1: 0
// pushed SDL_QUIT, 4 not armed, 5 push failed or faulted; 6 invalid request.
unsigned char __cdecl QuitGame(int op) noexcept;

// POST /game/return-to-menu (ck2net/gen/abi.csv word 191), on the game thread: requires the
// inGame phase (the session idler at DAT_141666c08) and the resolved engine quit-to-menu entry
// 0x14064BA80, and calls it with the idler; the next idler tick 0x1406507E0#L1720-L1860 tears
// the session down and installs a fresh main-menu frontend, so the phase becomes mainMenu.
// Status byte: 0 requested, 1 launcher, 2 mainMenu, 3 phase unknown, 4 engine unavailable or
// faulted.
unsigned char __cdecl ReturnToMenu() noexcept;

// Clears the pending quit and pending return-to-menu markers (tests).
void ResetSessionControlState() noexcept;

// The by-id resolver, with a real 0x108 context cloned from the body's own; null when unresolved or faulting.
void* CharacterByIdLookup(int id) noexcept;

void CharacterLog(int level, const char* text) noexcept;

// The wired entries. An empty character answers the empty value and no byte past the validity byte is read.
int __cdecl CharacterGetId(void* character) noexcept;
unsigned char __cdecl CharacterIsValid(void* character) noexcept;
int __cdecl CharacterGetAge(void* character) noexcept;
int __cdecl CharacterGetPiety(void* character) noexcept;
std::int64_t __cdecl CharacterGetWealth(void* character) noexcept;
int __cdecl CharacterGetPrestige(void* character) noexcept;
unsigned char __cdecl CharacterIsLanded(void* character) noexcept;
// `primary_title`: the character's primary landed title through the resolved engine body
// (0x140200870, FUN_140200870). The body answers the empty-title singleton for an unlanded
// character, so the title's own IsValid (+0x40) is the gate: null means no handle.
void* __cdecl CharacterPrimaryTitle(void* character) noexcept;
// `in_command`: the engine's own test (0x1401AE040#L9-L18; the trigger inlines the same read,
// 0x140B1C8D0#L11-L25): the object at +0xcf0 answers through vtable slot 9 first, then the record's
// +0xcf8 pointer. The trigger's +0x1e9 validity gate is Alive() at this boundary.
unsigned char __cdecl CharacterInCommand(void* character) noexcept;
// IsMarried is the one-operand form: the spouse pair is non-empty (0x140B1E770#L21-L25).
// SameSex and IsOppositeSex are complements over the +0x1e9 sex bit, and answer 0 for a dead handle.
unsigned char __cdecl CharacterIsMarried(void* character) noexcept;
unsigned char __cdecl CharacterSameSex(void* character, void* other) noexcept;
unsigned char __cdecl CharacterIsOppositeSex(void* character, void* other) noexcept;
// `ai` is the record flags byte's player bit negated: `ai = yes` matches a bit clear (0x140B26090#L11-L15).
// No validity gate: the body tests only the record pointer, so a dead character still answers from its record.
unsigned char __cdecl CharacterIsAi(void* character) noexcept;
// The opinion one character holds of another, through the engine's own body; INT_MIN when either is not live.
int __cdecl CharacterOpinionOf(void* character, void* other) noexcept;
// `opinion = { who = X value = N }`: N one-point rows of the default temporary type, read back by
// CharacterOpinionOf. A negative count is not expressible there and writes nothing (0x140257E90#L57-L62).
// `modifier` is `opinion = { who = X modifier = name years = n }`: the type's own value, one row, expiring.
unsigned char __cdecl CharacterAddOpinion(void* character, void* other, const char* modifier, int value,
                                          int years, int months) noexcept;
// `add_friend`, `add_rival`, `add_lover`: the engine's own mutual relation writers (0x14024A020,
// 0x14024A3D0, 0x1401FB480).
void __cdecl CharacterAddFriend(void* character, void* other) noexcept;
void __cdecl CharacterAddRival(void* character, void* other) noexcept;
void __cdecl CharacterAddLover(void* character, void* other) noexcept;
// `add_betrothal`: the engine's one mutual betrothal writer (0x1401FACB0) - both characters' +0xcd8
// slots and the on_betrothal event, in one call. `reveal_plot`: the scope character's own plot
// (record+0x128), revealed to `discoverer` (the effect's bare right-hand character) or, with null,
// without one (0x1405A3E00#L50-L55, 0x140372190).
void __cdecl CharacterAddBetrothal(void* character, void* other) noexcept;
void __cdecl CharacterRevealPlot(void* character, void* discoverer) noexcept;
unsigned char __cdecl CharacterHasTrait(void* character, const char* name) noexcept;
void __cdecl CharacterAddTrait(void* character, const char* name) noexcept;

// TraitSet answers the live count, and the id at an index in range; a negative index is the count-only form.
int __cdecl CharacterTraitSet(void* character, int index, int* outId) noexcept;
void __cdecl CharacterRemoveTrait(void* character, const char* name) noexcept;

// A trait is a definition, not an instance: the registry holds one object, the character a u16 id.
int __cdecl CharacterTraitNamed(const char* name, int* outId, void** outTrait) noexcept;
unsigned char __cdecl CharacterHasTraitId(void* character, int id) noexcept;

// The registry ordinal of a religion object, or -1 for a null object or one the registry does not hold.
int __cdecl CharacterReligionId(void* object) noexcept;

// The five attribute totals, `tier` and `has_law`; an empty character or no record answers 0.
int __cdecl CharacterGetLearning(void* character) noexcept;
int __cdecl CharacterGetMartial(void* character) noexcept;
int __cdecl CharacterGetDiplomacy(void* character) noexcept;
int __cdecl CharacterGetStewardship(void* character) noexcept;
int __cdecl CharacterGetIntrigue(void* character) noexcept;
int __cdecl CharacterGetTier(void* character) noexcept;
unsigned char __cdecl CharacterHasLaw(void* character, const char* name) noexcept;

// A container is addressed by its ContainerKind number; count and step answer -1 for an unknown number.
// Every answer is read from the live {begin,end} pair inside __try: no cached pointer survives a reallocation.
int __cdecl CharacterContainerCount(void* character, int container) noexcept;
// The live count and, when the index is in range, the element; *outElement is cleared first.
int __cdecl CharacterContainerStep(void* character, int container, int index,
                                   void** outElement) noexcept;

// The tier of either title shape at its CTitle+0x3f0; 0 for a null, a non-title or a kind outside 1..5.
int __cdecl CharacterTitleRank(void* title) noexcept;

// The county's province id at CTitle+0x3e4; 0 for a null object or a title that is not a county.
int __cdecl CharacterTitleProvince(void* title) noexcept;
// `has_building`: scans the holding's building vector for the named definition; false for an empty handle.
unsigned char __cdecl CharacterTitleHasBuilding(void* title, const char* name) noexcept;

// `add_building` / `remove_building` in title scope: the holding's building vector, written through
// the settlement writer the effect body calls (0x14056D010#L92 add, 0x14056D5F0 remove).
unsigned char __cdecl CharacterTitleAddBuilding(void* title, const char* name) noexcept;
unsigned char __cdecl CharacterTitleRemoveBuilding(void* title, const char* name) noexcept;

// `imprison = yes` in character scope: the engine's prison action
// (0x140593610#L52-L53, the one-operand arm).
unsigned char __cdecl CharacterImprison(void* character) noexcept;

// `scaled_wealth = X` as an effect: X of the character's yearly income in Q15 (record+0x1F4),
// floored at one gold, added or removed through the engine's treasury writers
// (0x14055FC20#L58-L93, add 0x14024BAA0 / remove 0x14024BF80).
unsigned char __cdecl CharacterScaledWealth(void* character, int thousandths) noexcept;

// `scaled_wealth = X` as a trigger: true when the treasury (record+0x1B4) holds X of the yearly
// income (record+0x1F4). The body's own Q15 order and the clause's own wide clamp
// (0x140B13510#L18-L35, 0x140ACD710#L16-L28, 0x140ACEA80#L21-L22).
unsigned char __cdecl CharacterScaledWealthIs(void* character, int thousandths) noexcept;

// `society_member_of = <society>`: this character's society type is the named one. The trigger
// compares the pool object's type pointer with the resolved name's type (0x140B5B2A0#L41-L55), and
// the type carries the interned definition token, so the comparison is the token's (0x140A10700#L55).
unsigned char __cdecl CharacterSocietyMemberOf(void* character, const char* society) noexcept;

// The value `society_rank` compares: this character's rank (member+0x1c) in his own society, -1 when
// he is in none or the society does not list him (0x140B5B660#L80-L88).
int __cdecl CharacterSocietyRank(void* character) noexcept;

// `society_rank = { society = <society> rank == <rank> }`: the block form. The body resolves the
// named society and requires it to be the character's own before it asks the rank
// (0x140B5B660#L49-L88, the +0xd8 bit-3 arm at #L66). Equality only: the other operators the block
// can spell land on a different token (0x140ACE960#L10-L30) and have no member.
unsigned char __cdecl CharacterSocietyRankIs(void* character, const char* society,
                                             int rank) noexcept;

// Character asks +0x1e9 bit 1, title vtable byte 0x40, province the world table (0x1406E8780#L50-L58).
// Dynasty (kind 6) asks +0xc0 through vtable 0x48; bloodline has no proved test and answers 0 with one line.
unsigned char __cdecl CharacterIsValidScope(void* object, int kind) noexcept;

// Answers 1 and writes the three outputs; every output is cleared first, so a refusal leaves no stale answer.
int __cdecl CharacterReligionOf(void* character, int kind, int* outId, void** outObject,
                                void** outGroup) noexcept;
// The UTF-8 name, nul-terminated: the length written, or -1 for a null object, null buffer or a fault.
int __cdecl CharacterReligionName(void* object, int nameKind, char* buffer, int capacity) noexcept;
// -> 1 resolved into *outObject, 0 for a name the registry does not hold (or an empty name).
int __cdecl CharacterReligionNamed(const char* name, int nameKind, void** outObject) noexcept;

// `culture` is the object at character+0x170; 1 and the object when it passes its own IsValid (+0x30).
int __cdecl CharacterCultureOf(void* character, void** outObject) noexcept;
// The culture's name at +0xc0: the length written, or -1.
int __cdecl CharacterCultureName(void* object, char* buffer, int capacity) noexcept;
// -> 1 resolved into *outObject, 0 for a name the registry does not hold.
int __cdecl CharacterCultureNamed(const char* name, void** outObject) noexcept;

// Get answers a pool record; Name, Rank and Id accept either shape and resolve a record to its +0x30 CTitle.
// An object that is neither shape is refused with one line naming it, never read as the other shape.
int __cdecl CharacterTitleGet(int id, void** outTitle) noexcept;
// The character's own name (the std::string at character+0x38), Windows-1252 decoded to UTF-8:
// the length written or -1 refused; the empty handle answers 0 and an empty string.
int __cdecl CharacterName(void* character, char* buffer, int capacity) noexcept;
// The title route's lookup: a refused id answers 0 with no per-id line (the route logs its own 404).
int __cdecl CharacterTitleGetQuiet(int id, void** outTitle) noexcept;
// The header tuple the title world source keys its day cache on: the pool object, the entry array,
// its capacity (+0x28), the highest id (+0x2c) and the used count (+0x30). 1 when readable.
struct TitlePoolStamp {
    const void* pool;
    const void* entries;
    std::uint32_t capacity;
    std::uint32_t highestId;
    std::uint32_t used;
};
int __cdecl CharacterTitlePoolStamp(TitlePoolStamp* outStamp) noexcept;
// Walks pool ids 0..capacity-1 under TitleGet's own predicate (the entry owns the slot and the slot's
// id word is not the free marker), writing the allocated ids in id order. 0 when the pool is
// unreadable or the capacity is past idsCapacity; outStamp reports the header either way.
int __cdecl CharacterTitlePoolIds(std::uint32_t* ids, int idsCapacity, int* outCount,
                                  TitlePoolStamp* outStamp) noexcept;
int __cdecl CharacterTitleName(void* title, char* buffer, int capacity) noexcept;
int __cdecl CharacterTitleId(void* title) noexcept;
// The character pointer at CTitle+0x498; null for an unheld title, and a dead holder is still answered.
void* __cdecl CharacterTitleHolder(void* title) noexcept;
// The CTitle an event target stores at scope+0x60 (0x1406D58B0#L88-L93): a pool record is
// followed to its +0x30; null for anything else, for a record without a CTitle, and for a CTitle
// whose own IsValid (+0x40) is false. Silent: the save surface writes the one line.
void* __cdecl CharacterTitleTargetObject(void* title) noexcept;


// The variable store through the engine's find/set bodies; names are literal - no global_/local_ routing.
unsigned char __cdecl CharacterHasVariable(void* character, const char* name) noexcept;
int __cdecl CharacterGetVariable(void* character, const char* name) noexcept;
// Add: current (0 when absent) + delta; set: replace in place, create when absent, no date stamped.
void __cdecl CharacterAddVariable(void* character, const char* name, int delta) noexcept;
void __cdecl CharacterSetVariable(void* character, const char* name, int value) noexcept;

// A flag's key is the name followed by the decimal character id: "orchard1" on 23 and "orchard" on 123 collide (on purpose).
// Has and Clear only probe; the intern inserts on a miss, so only SetFlag may call it.
unsigned char __cdecl CharacterHasFlag(void* character, const char* name) noexcept;
void __cdecl CharacterSetFlag(void* character, const char* name) noexcept;
void __cdecl CharacterClearFlag(void* character, const char* name) noexcept;

// The world's flag store at world+0x68, the same container shape as a character's record+0x70.
// HasGlobalFlag and ClearGlobalFlag only probe; SetGlobalFlag interns on a miss.
unsigned char __cdecl CharacterHasGlobalFlag(const char* name) noexcept;
void __cdecl CharacterSetGlobalFlag(const char* name) noexcept;
void __cdecl CharacterClearGlobalFlag(const char* name) noexcept;

// Timed character flags: the deadline is the flag's own date word (now + days * 0x18) and a
// plugin index rebuilt after a load; the daily update sweep clears members at date <= now.
unsigned char __cdecl CharacterFlagDaysLeft(void* character, const char* name, int* outDays) noexcept;
void __cdecl CharacterSetTimedFlag(void* character, const char* name, int days) noexcept;
int __cdecl CharacterReduceFlagDays(void* character, const char* name, int days, int* outDays) noexcept;
int __cdecl CharacterExtendFlagDays(void* character, const char* name, int days, int* outDays) noexcept;

// Character artifacts: HasArtifact is type-level (has_artifact); AddArtifact creates a new instance
// through the engine create/add bodies; DestroyArtifact removes the first owned instance of the
// named definition; ArtifactSet is the live owned-list walk behind Character.Artifacts.
unsigned char __cdecl CharacterHasArtifact(void* character, const char* name) noexcept;
unsigned char __cdecl CharacterAddArtifact(void* character, const char* name) noexcept;
unsigned char __cdecl CharacterDestroyArtifact(void* character, const char* name) noexcept;
int __cdecl CharacterArtifactSet(void* character, int index, int* outId, char* outName,
                                 int nameCapacity, unsigned char* outActive,
                                 unsigned char* outEquipped) noexcept;

// The same intern table by a bare key: an event target's name alone, no character id. The read path only probes.
int __cdecl InternBareName(const char* name) noexcept;  // inserts on a miss
int __cdecl ProbeBareName(const char* name) noexcept;   // never inserts, -1 when absent

// The engine's own income mutation (FUN_14024BAA0): adds Q15 to record+0x1b4 and notifies the UI.
// A double write goes through it as the nearest whole Q15 delta, so value == current calls nothing.
void __cdecl CharacterSetWealth(void* character, double value) noexcept;

// InCommand is the engine's own one-argument test (FUN_1401AE040), resolved as kIdCharacterInCommand.

// `has_heresies`: a religion in the registry whose parent (+0x110) is this character's religion and
// whose +0x120 is not itself (0x140AD72C0#L54-L76). The body's province fallback is not a Character's.
unsigned char __cdecl CharacterHasHeresies(void* character) noexcept;

// `has_dlc = "Name"`: the game's own DLC list, never the scope - the clause body reads the clause's
// word only (0x140B3CB70, slot 6 of vtable 0x1410D0B40) and the list answers by name (0x1408E4A20#L10-L16).
unsigned char __cdecl CharacterHasDlc(void* character, const char* name) noexcept;

// `has_game_rule = { name = X value = Y }`: the selected option id for the rule's id equals the
// value's id, both interned through the token table (0x140B58FD0#L10-L14, 0x140B59310 on parse).
unsigned char __cdecl CharacterHasGameRule(void* character, const char* name,
                                          const char* value) noexcept;

// `is_friend = <scope>` / `is_rival = <scope>`: the pair's own relation rows carry the type, asked
// through the tests the bodies call (0x140B16750#L11-L21, 0x140B15DA0#L11-L21). add_friend and
// add_rival write both directions, so the answer is symmetric.
unsigned char __cdecl CharacterIsFriend(void* character, void* other) noexcept;
unsigned char __cdecl CharacterIsRival(void* character, void* other) noexcept;

// `sibling = <scope>`: a shared live father (+0xd0) or a shared live mother (+0xd8); the engine's
// placeholder parent carries the validity bit clear, which is why it is not a shared parent
// (0x140B16450#L15-L18).
unsigned char __cdecl CharacterIsSibling(void* character, void* other) noexcept;

// `is_liege_or_above = <scope>`: walking this character's liege chain (+0x1a8) reaches the
// argument, stopping at the chain's own closure or when the next liege's first realm title
// (+0xb0 -> +8 -> +0x38) is not a higher tier (0x140B19F10#L68-L91).
unsigned char __cdecl CharacterIsLiegeOrAbove(void* character, void* other) noexcept;

// `at_location = <province>`: the province object the engine's at_location resolver (0x1402026F0,
// the body 0x140B27DB0 calls for both sides) answers for the character, compared by the u16 at
// province+0xe8. An unlanded courtier resolves through its court head to the host's province.
unsigned char __cdecl CharacterIsAtLocation(void* character, int province) noexcept;

// `is_alive = yes`: the record's death bit clear (record+0xd6c bit 1) and the world date inside the
// character's [birth, death) window, which is the body's own test (0x140AD5A70#L47-L56). The
// validity byte Alive() reads is a different test: a destroyed handle answers false here.
unsigned char __cdecl CharacterIsAlive(void* character) noexcept;

// `is_powerful_vassal = yes`: the engine's whole test (0x140421BD0), one call.
unsigned char __cdecl CharacterIsPowerfulVassal(void* character) noexcept;

// The `at_location = <character>` form: the province id the at_location resolver (0x1402026F0)
// answers for the character, or -1 when it did not resolve or the read faulted.
int __cdecl CharacterLocationProvince(void* character) noexcept;

// `is_lover = <scope>`: the other handle's record+0xbac..+0xbb4 set holds this character. The
// engine's add_lover writes both directions (0x1405CD650#L84-L85), so either order agrees.
unsigned char __cdecl CharacterIsLover(void* character, void* other) noexcept;

// `is_female = yes`: bit 2 (0x04) of the +0x1e9 flags byte, the sex bit same_sex compares. The
// body's gate is bit 1, the validity byte (0x140B1B230#L9-L12).
unsigned char __cdecl CharacterIsFemale(void* character) noexcept;

// `is_patrician = yes`: the character has a family-palace title. The body asks the family_palace
// nav (0x1400B2CC0: the realm title vector's last element when its +0x9d5 bit 2 is set) for its
// IsValid (0x140B29CC0#L13-L16).
unsigned char __cdecl CharacterIsPatrician(void* character) noexcept;

// `is_heretic = yes`: the character's public religion (+0x168) has a parent religion (+0x110) that
// passes its own IsValid (vtable +0x30); a faith with no parent is not a heresy
// (0x140AD7010#L62-L63). The body's province form is not a Character's.
unsigned char __cdecl CharacterIsHeretic(void* character) noexcept;

// `is_close_relative = <scope>`: the relation-kind code between the pair is one of the codes the
// body accepts; friends, rivals and lovers are not among them (0x140AD9DF0#L49-L98).
unsigned char __cdecl CharacterIsCloseRelative(void* character, void* other) noexcept;

// `is_mother = <scope>`: the argument's mother (+0xd8) is this character, both live
// (0x140B16B00#L10-L16).
unsigned char __cdecl CharacterIsMotherOf(void* character, void* other) noexcept;

// `has_minor_title = <name>`: the name resolved in the title DB's minor hash (0x140A87680), the
// definition's u16 at +0x2bc, then the character record's byte array at +0xd0 by that index
// (0x140AE4D80#L62-L76). Unknown name, unwired database or a null array: false, one answer.
unsigned char __cdecl CharacterHasMinorTitle(void* character, const char* name) noexcept;

// `has_job_title = <name>`: the name resolved in the job-title hash (DB+0x88), the definition's u16,
// then the definition at the job-title vector's index compared with the character's held job title
// (record+0xf0), which must pass its own IsValid (0x140AE3100#L73-L98).
unsigned char __cdecl CharacterHasJobTitle(void* character, const char* name) noexcept;

// `has_plot = <name>`: the plot definition the plot manager's map (+0x28) answers, against the
// definition pointer of the character's own plot (record+0x128 -> +0x10) (0x140ADAEA0#L73-L80).
unsigned char __cdecl CharacterHasPlot(void* character, const char* name) noexcept;

// `num_of_count_titles = N`: the count of the realm title vector's entries whose tier (+0x3f0) is
// the count's 2 (the plain key's ctor argument, 0x140AB6590#L197), the same vector the Titles
// container walks (0x140B36E80#L112-L127). The comparison is the caller's.
int __cdecl CharacterNumOfCountTitles(void* character) noexcept;

// `prisoner` (character trigger): record+0xd6c bit 0x20. The body answers "matches the clause
// byte"; this member answers the bit alone, so `prisoner = no` is !IsPrisoner (0x140B265E0).
unsigned char __cdecl CharacterIsPrisoner(void* character) noexcept;

// `fertility = <delta>` (effect): base (+0x194) += the value in thousandths, then the engine's own
// setter recomputes +0x198, so the finalise that rebuilds +0x198 from the base keeps it
// (0x1405A7820#L80-L83, 0x1401EF760#L13-L22, 0x1401B9300#L1109). 0 with one line when the
// setter did not resolve.
unsigned char __cdecl CharacterAddFertility(void* character, int milli) noexcept;

// `military_techpoints`/`economy_techpoints`/`culture_techpoints` (character effect): the value in
// thousandths is added to the character's realm pool (+0x2d8/+0x2dc/+0x2e0) and floored at 0. The
// body gates on the character's validity and the realm's own IsValid (+0x30); no realm, no write
// (0x140561FE0#L15-L24, 0x1405626C0#L15-L24, 0x140562DA0#L15-L24).
unsigned char __cdecl CharacterAddMilitaryTechPoints(void* character, int milli) noexcept;
unsigned char __cdecl CharacterAddEconomyTechPoints(void* character, int milli) noexcept;
unsigned char __cdecl CharacterAddCultureTechPoints(void* character, int milli) noexcept;

// `death = { death_reason = <type> killer = <character> }`: one call carries the reason. The body
// writes the reason's token id to character+0x1bc and the killer's character id to +0x1b8, sets the
// record's dead bit and raises the world's deferred-death flag so the next tick runs the death
// (0x140591EA0#L73-L84). Absent a reason, the arm's natural-death default 0x2e55 is written. A named
// reason is interned exactly as the block reader does (0x140591DB0#L13-L20, 0x140C37D50): any name is
// accepted and the token table allocates a fresh id for one it does not hold, so the member does not
// enforce that it names a death type - it should (a .txt type or a mod's own) for the reason to render
// and be counted. The already-dead corpse branch is not reproduced.
unsigned char __cdecl CharacterDie(void* character, const char* reason, void* killer) noexcept;

// `give_nickname = <name>`: the engine's own writer (0x1401BD640) queues the nickname request on the
// character, with the scope character as the target the body resolves for a bare value
// (0x1405A6C50#L47-L58). 0 when the writer did not resolve, the scope is not live or the name is empty.
unsigned char __cdecl CharacterGiveNickname(void* character, const char* name) noexcept;

// `add_province_modifier = { name = X duration = Y }` / `remove_province_modifier = X`: the province
// object is the world table's element at the id (0x1405661E0#L110-L112, 0x140567960#L56-L58), then the
// engine's own add/remove (0x140927FD0, 0x140927BD0) resolves the name and mutates the province's
// modifier list at +0xca8..+0xcb8. `days` is the duration the add receives (negative = its default).
unsigned char __cdecl CharacterAddProvinceModifier(int provinceId, const char* name,
                                                   int days) noexcept;
unsigned char __cdecl CharacterRemoveProvinceModifier(int provinceId,
                                                      const char* name) noexcept;

// `abdicate = yes` (effect+0x60 = 1; 0 for `abdicate = no`): the engine's own CAbdicateEffect
// Execute body (0x1405B07A0). The primary title is the realm object's first +0x38 title, falling back
// to the character's own +0x70 vector then DAT_141667510; the heir is the first title+0x4B0 entry or
// the empty-character singleton DAT_141665DA0 when the count is below 1 (#L77-L106). #L107-L108 call
// 0x14021AC50/0x140211D10 with (character, heir, title); #L109-L118 run 0x140217F90 for record+0xD6D
// bit 0; #L119-L126 set bit 0x04 at (heir record+0xB0 wrapper)+0x1B3. The no-heir singleton's +0x28
// record pointer is null (0x1401B44E0#L20; 0x140263140#L14-L17), so its final write is skipped, not
// refused. 1 when the body ran, 0 for a dead handle or an unresolved body.
unsigned char __cdecl CharacterAbdicate(void* character, unsigned char value) noexcept;

// `banish = yes`: the engine's own CCharacterBanishEffect Execute body (0x140592660) with
// effect+0xB0 = 0 (the random-courtier arm, 0x140592630#L8-L9) and effect+0xB1 = 0 (not
// reverse_banish). The body draws a 30-bit random from the context's +0xC8 PRNG word
// (0x140592660#L113-L119), takes the courtier 0x14025E580 answers, and calls the banish action
// 0x140364300 (0x140592660#L133). The operand form `banish = <scope>` and `reverse_banish` have no
// member. 1 when the body ran, 0 for a dead handle or an unresolved body.
unsigned char __cdecl CharacterBanish(void* character) noexcept;

// `culture` / `religion` in a province scope: the province object from the world table is handed to
// the engine's own getter (0x140930E70, 0x140931360), and the object it answers must pass its own
// IsValid (vtable +0x30) before it is reported (0x140ADDD20#L15-L20, 0x140ADF290#L33-L39).
int __cdecl CharacterProvinceCulture(int provinceId, void** outObject) noexcept;
int __cdecl CharacterProvinceReligion(int provinceId, int* outId, void** outObject,
                                      void** outGroup) noexcept;

// `culture = <culture>` / `religion = <religion>` as an effect on a character (0x14059F840#L45-L62,
// 0x140563970#L58-L121): the engine's own setters 0x1401FA4A0 and 0x1401F90F0. The culture effect's
// independent-ruler arm refreshes the realm's title names through 0x1404A53C0; the religion effect
// refuses a Holy Order leader (the realm title carrying +0x9d3 bit 0x40) and has no `unsafe_religion`
// bypass here. 1 written, 0 refused.
unsigned char __cdecl CharacterSetCulture(void* character, void* culture) noexcept;
unsigned char __cdecl CharacterSetReligion(void* character, void* religion) noexcept;

// The definition a title-database name hash answers; hashKind 0 is the minor-title hash (+0x160),
// 1 the job-title hash (+0x88). Null for an unknown name or an unwired database.
void* CharacterTitleDefinition(const char* name, int hashKind) noexcept;

// `create_character = { ... }`: the engine's one creator call (0x1403629B0) builds and registers the
// character, which the world then owns. The scope supplies the employer and the culture, religion and
// race defaults the parsed fields leave out. Null (and a logged reason) when a required body, the
// image's dynasty cells or a named culture/religion did not resolve; the spec is read only.
void* __cdecl CharacterCreate(void* scope, const CreateCharacterSpec* spec) noexcept;

}  // namespace ck2net
