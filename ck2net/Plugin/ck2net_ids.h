// The CK2AL ids the plugin resolves at Load, for CK2 3.3.3.
#pragma once

constexpr std::uint64_t kIdClauseCreator = 19144;     // 0x140ACB4A0 FUN_140acb4a0
constexpr std::uint64_t kIdEffectFactory = 9909;      // 0x140544C50 FUN_140544c50
constexpr std::uint64_t kIdPushBack = 2710;           // 0x1400B21E0 FUN_1400b21e0
constexpr std::uint64_t kIdGamePump = 24172;          // 0x140CF99A0 FUN_140cf99a0
constexpr std::uint64_t kIdActionFire = 15630;        // 0x1408AD280 FUN_1408ad280
constexpr std::uint64_t kIdActionManager = 15632;     // 0x1408AEF00 FUN_1408aef00
constexpr std::uint64_t kIdActionLookup = 4374;       // 0x1401AC900 FUN_1401ac900: generic string-keyed map finder, also used on the relation manager's +0x240 map
constexpr std::uint64_t kIdTriggerCtor = 19167;       // 0x140ACD980 FUN_140acd980
constexpr std::uint64_t kIdTriggerVtable = 201684;    // 0x1410B89F0
constexpr std::uint64_t kIdEffectCtor = 9906;         // 0x140544A10 FUN_140544a10
constexpr std::uint64_t kIdEffectVtable = 200452;     // 0x14103E330
constexpr std::uint64_t kIdCustomTooltipVtable = 200921;  // 0x14104CFD0
constexpr std::uint64_t kIdHiddenTooltipVtable = 200525;  // 0x141040880
// The trigger-side custom_tooltip class (factory arm 0x140AB6590 case 0x2e77): the condition
// line a Decision.AllowTooltip wraps its allow clause in.
constexpr std::uint64_t kIdTriggerCustomTooltipVtable = 201642;  // 0x1410B7350 PTR_FUN_1410b7350
constexpr std::uint64_t kIdTriggerCustomTooltipCtor = 18599;    // 0x140AB6390 FUN_140ab6390
constexpr std::uint64_t kIdTriggerBaseDtor = 18600;   // 0x140AB6430 FUN_140ab6430
constexpr std::uint64_t kIdEffectBaseDtor = 9908;     // 0x140544AF0 FUN_140544af0
constexpr std::uint64_t kIdTriggerValueDtor = 12830;  // 0x1406DB210 FUN_1406db210
constexpr std::uint64_t kIdStringAssign = 2685;

constexpr std::uint64_t kIdWitnessAgeEvaluate = 19872;       // 0x140B1C040, IsValid, Age
constexpr std::uint64_t kIdWitnessWealthTrigger = 19783;     // 0x140B132B0, GetWealth
constexpr std::uint64_t kIdWitnessWealthEffect = 10333;      // 0x14055E6A0, the wealth effect
constexpr std::uint64_t kIdWitnessPietyTrigger = 19744;      // 0x140B0FCF0, GetPiety
constexpr std::uint64_t kIdWitnessPrestigeTrigger = 19740;   // 0x140B0F8A0, GetPrestige
constexpr std::uint64_t kIdWitnessLandedTrigger = 19888;     // 0x140B1D1A0, IsLanded
// The engine's own in_command test, one character argument (0x140B1C8D0#L11-L25 is the trigger's
// copy of the same read): the +0xcf0 object through its vtable slot 9, then record+0xcf8.
constexpr std::uint64_t kIdCharacterInCommand = 4403;       // 0x1401AE040 FUN_1401ae040
constexpr std::uint64_t kIdWitnessHasTraitTrigger = 19726;   // 0x140B0E450, HasTrait
constexpr std::uint64_t kIdWitnessAddTraitEffect = 10772;    // 0x14059D810, AddTrait
constexpr std::uint64_t kIdWitnessIdLookup = 4868;           // 0x140232600, GetId
constexpr std::uint64_t kIdWitnessNumOfTitles = 20111;       // 0x140B36E80, Titles
constexpr std::uint64_t kIdWitnessAnyVassal = 19444;         // 0x140AEA7E0, Vassals
constexpr std::uint64_t kIdWitnessAnyChild = 19924;          // 0x140B210E0, Children
constexpr std::uint64_t kIdWitnessAnyCourtier = 19510;       // 0x140AF68B0, Courtiers
constexpr std::uint64_t kIdWitnessAnySibling = 19930;         // 0x140B22820, Siblings
constexpr std::uint64_t kIdWitnessAnyDynastyMember = 19436;   // 0x140AE8FD0, DynastyMembers
constexpr std::uint64_t kIdWitnessAnyRealmCharacter = 19434;  // 0x140AE88F0, RealmCharacters
constexpr std::uint64_t kIdWitnessAnyCourtierOrVassal = 19512;  // 0x140AF6FB0, CourtiersOrVassals
constexpr std::uint64_t kIdWitnessMarriedTrigger = 19903;    // 0x140B1E770, is_married
constexpr std::uint64_t kIdWitnessSameSexTrigger = 20268;    // 0x140B49B40, same_sex
constexpr std::uint64_t kIdWitnessOppositeSexTrigger = 20286;  // 0x140B4C270, is_opposite_sex
constexpr std::uint64_t kIdAiEvaluate = 202269;               // 0x140B26090, the `ai` clause's Evaluate
constexpr std::uint64_t kIdWitnessLearningTrigger = 19713;   // 0x140B0CBA0, GetLearning
constexpr std::uint64_t kIdWitnessMartialTrigger = 19701;    // 0x140B0B0E0, GetMartial
constexpr std::uint64_t kIdWitnessDiplomacyTrigger = 19705;   // 0x140B0B9D0, GetDiplomacy
constexpr std::uint64_t kIdWitnessStewardshipTrigger = 19709; // 0x140B0C2B0, GetStewardship
constexpr std::uint64_t kIdWitnessIntrigueTrigger = 19717;    // 0x140B0D490, GetIntrigue
constexpr std::uint64_t kIdWitnessTierTrigger = 20027;       // 0x140B2D550, GetTier
constexpr std::uint64_t kIdWitnessHasLawTrigger = 20066;     // 0x140B32DE0, HasLaw
constexpr std::uint64_t kIdLawMapFind = 4122;                // 0x14017C760 FUN_14017c760
constexpr std::uint64_t kIdBuildingRegistry = 4272;          // 0x14018B690 FUN_14018b690
constexpr std::uint64_t kIdCharacterPrimaryTitle = 4761;     // 0x140200870 FUN_140200870
constexpr std::uint64_t kIdCharacterResolveNamed = 12916;    // 0x1406E9390 FUN_1406e9390
constexpr std::uint64_t kIdTraitInsert = 4680;               // 0x1401E8E50 FUN_1401e8e50
constexpr std::uint64_t kIdTraitErase = 4681;                // 0x1401E93B0 FUN_1401e93b0
constexpr std::uint64_t kIdCharacterAddWealth = 4968;        // 0x14024BAA0 FUN_14024baa0
constexpr std::uint64_t kIdCharacterOpinion = 8289;         // 0x1404124C0 FUN_1404124c0
constexpr std::uint64_t kIdOpinionAdd = 5042;               // 0x140257E90 FUN_140257e90
constexpr std::uint64_t kIdAddMonths = 4379;                // 0x1401ACC30 FUN_1401acc30
constexpr std::uint64_t kIdRelationAddFriend = 4958;        // 0x14024A020 FUN_14024a020
constexpr std::uint64_t kIdRelationAddRival = 4961;         // 0x14024A3D0 FUN_14024a3d0
constexpr std::uint64_t kIdRelationAddLover = 4733;         // 0x1401FB480 FUN_1401fb480
// The two read-back tests the trigger bodies call: (character, other) -> is this pair friends/rivals.
constexpr std::uint64_t kIdRelationIsFriend = 4957;         // 0x140249F70 FUN_140249f70
constexpr std::uint64_t kIdRelationIsRival = 4960;          // 0x14024A320 FUN_14024a320
constexpr std::uint64_t kIdBetroth = 4731;                  // 0x1401FACB0 FUN_1401facb0: the one mutual betrothal writer (both +0xcd8 slots)
constexpr std::uint64_t kIdDivorce = 4811;                  // 0x14020F540 FUN_14020f540: divorce one side from its last spouse (the betrothal effect's pre-step)
constexpr std::uint64_t kIdCharacterPlot = 3118;            // 0x1400EBE30 FUN_1400ebe30: a character's plot at record+0x128, 0 when none
constexpr std::uint64_t kIdRevealPlot = 7133;               // 0x140372190 FUN_140372190: reveal a plot, optionally to a named discoverer
// The `fertility` effect body's setter (0x1405A7820#L80-L83): writes the base at record+0x194 and
// recomputes the effective slot, which the finalise rebuilds from the base (0x1401B9300#L1109).
constexpr std::uint64_t kIdFertilitySet = 4704;             // 0x1401EF760 FUN_1401ef760
// The death, nickname and province-modifier effect writers (0x140591EA0, 0x1405A6C50, 0x1405661E0,
// 0x140567960): the death body at 0x140591EA0 is not called (it needs its own effect object), so the
// death member reproduces its field writes; the nickname and province-modifier members call the
// engine writers below.
constexpr std::uint64_t kIdNicknameSet = 4529;              // 0x1401BD640 FUN_1401bd640
constexpr std::uint64_t kIdProvinceModifierAdd = 16275;     // 0x140927FD0 FUN_140927fd0
constexpr std::uint64_t kIdProvinceModifierRemove = 16274;  // 0x140927BD0 FUN_140927bd0
constexpr std::uint64_t kIdVariableStoreResolver = 10807;    // 0x1405A13E0 FUN_1405a13e0
constexpr std::uint64_t kIdVariableFind = 8810;              // 0x140462070 FUN_140462070
constexpr std::uint64_t kIdVariableSet = 21404;              // 0x140BD6690 FUN_140bd6690
// The intern inserts on a miss: only SetFlag may call it.
constexpr std::uint64_t kIdFlagProbe = 13010;                // 0x140701770 FUN_140701770
constexpr std::uint64_t kIdFlagProbeBody = 13015;            // 0x140701980 FUN_140701980 (witness)
constexpr std::uint64_t kIdFlagIntern = 13009;               // 0x1407016E0 FUN_1407016e0
constexpr std::uint64_t kIdFlagSet = 13005;                  // 0x140700D00 FUN_140700d00
constexpr std::uint64_t kIdFlagClear = 13006;                // 0x140700E70 FUN_140700e70

constexpr std::uint64_t kIdReligionRegistry = 16758;           // 0x140990F20 FUN_140990f20
constexpr std::uint64_t kIdReligionFind = 16866;               // 0x1409A6760 FUN_1409a6760
constexpr std::uint64_t kIdReligionGroupFind = 16767;          // 0x140992720 FUN_140992720
constexpr std::uint64_t kIdReligionOfCharacter = 4725;          // 0x1401F8E40 FUN_1401f8e40
constexpr std::uint64_t kIdWitnessReligionTrigger = 19355;      // 0x140ADF290, `religion`
constexpr std::uint64_t kIdWitnessReligionGroupTrigger = 19359;  // 0x140ADF930, `religion_group`
constexpr std::uint64_t kIdReligionOrdinalReader = 12907;        // 0x1406E8990 FUN_1406e8990
constexpr std::uint64_t kIdReligionLoader = 16764;               // 0x140991880 FUN_140991880
// `has_dlc`: the engine's own name -> "the game holds it" test over the DLC list (0x1408E4A20).
constexpr std::uint64_t kIdDlcPresent = 15978;                   // 0x1408E4A20 FUN_1408e4a20
// `has_game_rule`: a script word's token id, then the rule's selected option id.
constexpr std::uint64_t kIdTokenId = 22057;                      // 0x140C37D50 FUN_140c37d50
constexpr std::uint64_t kIdSuccessionVotingFind = 17709;      // 0x140A2E3A0 FUN_140a2e3a0: token id -> succession_voting object
constexpr std::uint64_t kIdTokenProbe = 4204;                    // 0x1401849A0 FUN_1401849a0 (-1 when absent)
constexpr std::uint64_t kIdTokenNameMap = 202246;                // 0x14165CBC8 name_to_id_map
constexpr std::uint64_t kIdGameRuleSelected = 13357;             // 0x140730F40 FUN_140730f40
// `at_location`: the engine's own location body, (character, null) -> the province object the
// character is in; the trigger 0x140B27DB0 calls it for both sides, resolving an unlanded
// courtier through its court head (+0x130, 0x1402026F0#L721-L812).
constexpr std::uint64_t kIdCharacterLocation = 4773;           // 0x1402026F0 FUN_1402026f0
// `is_alive`: the clock the window test reads - world+0x34c, or the debug clock's +0xcc.
constexpr std::uint64_t kIdCurrentDate = 13722;                 // 0x140780A60 FUN_140780a60
// The world day update the daily tick calls after bumping the date word: the timed flag sweep hook.
constexpr std::uint64_t kIdDailyUpdate = 13736;                 // 0x140788A10 FUN_140788a10
// Character artifacts (0x14017C760 is also the law map finder, id 4122).
constexpr std::uint64_t kIdArtifactLookup = 4113;               // 0x14017C380 FUN_14017c380
constexpr std::uint64_t kIdArtifactFinder = 4122;               // 0x14017C760 FUN_14017c760
constexpr std::uint64_t kIdArtifactFree = 5193;                 // 0x140269670 FUN_140269670
constexpr std::uint64_t kIdArtifactAdd = 7190;                  // 0x14037C110 FUN_14037c110
constexpr std::uint64_t kIdArtifactRemove = 7191;               // 0x14037C8D0 FUN_14037c8d0
constexpr std::uint64_t kIdArtifactHasScan = 7192;              // 0x14037CDA0 FUN_14037cda0
constexpr std::uint64_t kIdArtifactCreate = 13947;              // 0x14079D710 FUN_14079d710
// `is_powerful_vassal`: the whole test, (character) -> bool.
constexpr std::uint64_t kIdPowerfulVassal = 8336;               // 0x140421BD0 FUN_140421bd0
// `is_patrician`: the family_palace nav body, (character) -> the family-palace title.
constexpr std::uint64_t kIdFamilyPalace = 2744;                 // 0x1400B2CC0 FUN_1400b2cc0
// `is_close_relative`: (character, other) -> the relation-kind code.
constexpr std::uint64_t kIdRelationKind = 4785;                 // 0x1402099B0 FUN_1402099b0
// `has_plot`: the plot manager whose +0x28 map answers a plot name.
constexpr std::uint64_t kIdPlotManager = 7070;                  // 0x1403699B0 FUN_1403699b0
// `give_minor_title`'s Execute body's grant call: (character, definition, 1, 0) sets the byte the
// read tests. The minor-title route calls it for grant; the harness's give proof calls it too.
constexpr std::uint64_t kIdMinorTitleGrant = 4685;              // 0x1401E9FF0 FUN_1401e9ff0
// The engine's revoke writer: (character, definition, 0) clears the ordinal byte and the holder
// list entry (0x1401EAAB0#L94-L110, #L254) - the mirror of the grant call.
constexpr std::uint64_t kIdMinorTitleRevoke = 4686;             // 0x1401EAAB0 FUN_1401eaab0

// The society clauses (society_member_of, society_rank): the pool's id -> object read, and the two
// member-list leaves the ranks come from (0x140B5B2A0#L41-L55, 0x140B5B660#L80-L86).
constexpr std::uint64_t kIdSocietyById = 3637;                  // 0x1401524D0 FUN_1401524d0
constexpr std::uint64_t kIdSocietyMember = 17473;               // 0x140A0B7C0 FUN_140a0b7c0
constexpr std::uint64_t kIdSocietyMemberAt = 17454;             // 0x140A08CD0 FUN_140a08cd0
// The token id -> interned definition name array (&DAT_141667590, 0x1fffe cells). 0x141667588 is
// the static table's last id only; interned names sit above it. The name a society type was
// registered under, not the localised text at type+0x318 (0x140A10700#L60-L63).
constexpr std::uint64_t kIdTokenNameArray = 202252;             // 0x141667590 id_to_name_array
constexpr std::uint64_t kIdTokenNameMax = 202251;               // 0x141667588 static_max_token_id

constexpr std::uint64_t kIdCultureRegistry = 8766;            // 0x14045BB80 FUN_14045bb80
constexpr std::uint64_t kIdCultureFind = 8809;                // 0x140461F80 FUN_140461f80
constexpr std::uint64_t kIdCultureGroupFind = 8770;           // 0x14045C690 FUN_14045c690
constexpr std::uint64_t kIdWitnessCultureTrigger = 19338;     // 0x140ADDD20, `culture`
constexpr std::uint64_t kIdWitnessCultureCtor = 8779;         // 0x14045DD90 FUN_14045dd90
// The province culture/religion reads (0x140ADDD20#L15-L20, 0x140ADF290#L33-L39) and the two
// character-scope effect writes (0x14059F840#L45-L47, 0x140563970#L119-L121), with the culture
// effect's independent-ruler title-name refresh (0x14059F840#L54-L59).
constexpr std::uint64_t kIdProvinceCulture = 16309;             // 0x140930E70 FUN_140930e70
constexpr std::uint64_t kIdProvinceReligion = 16311;            // 0x140931360 FUN_140931360
constexpr std::uint64_t kIdCharacterSetCulture = 4729;          // 0x1401FA4A0 FUN_1401fa4a0
constexpr std::uint64_t kIdCharacterSetReligion = 4727;         // 0x1401F90F0 FUN_1401f90f0
constexpr std::uint64_t kIdRealmCulture = 9069;                 // 0x1404A53C0 FUN_1404a53c0
// The abdicate and banish effect Execute bodies (0x1405B07A0, 0x140592660).
constexpr std::uint64_t kIdWitnessAbdicateEffect = 10897;      // 0x1405B07A0 FUN_1405b07a0
constexpr std::uint64_t kIdWitnessBanishEffect = 10676;        // 0x140592660 FUN_140592660

constexpr std::uint64_t kIdEmptyTitleCell = 202256;     // DAT_141667510
constexpr std::uint64_t kIdTitlePoolCell = 202255;      // DAT_14185a618
// Reads 0 until a world is constructed.
constexpr std::uint64_t kIdWorldPointerCell = 202250;   // DAT_141666ca0
// The active-session idler: set only by its ctor (0x14063F2C0#L2560), cleared in its destructor
// (0x140649920#L64-L65), created when the frontend launches a session (0x140710A00#L281-L287).
constexpr std::uint64_t kIdGameSessionIdler = 202270;   // DAT_141666c08
// The evaluation context's default cells the engine's fresh-context initialiser writes
// (0x1406D5250#L15-L31); a route fire reads them at fire time because the singletons are built
// after the plugin loads.
constexpr std::uint64_t kIdContextField58Cell = 202257;   // DAT_141666C68: +0x58 and +0x60
constexpr std::uint64_t kIdContextField20Cell = 202258;   // DAT_141666C70: +0x20
constexpr std::uint64_t kIdContextFieldA0Cell = 202259;   // DAT_141666C78: +0xa0
constexpr std::uint64_t kIdNullCharacterCell = 202260;    // DAT_141666C80: +0x48 and +0x50
constexpr std::uint64_t kIdContextField28Cell = 202261;   // DAT_141666C90: +0x28
constexpr std::uint64_t kIdWorldCtor = 13699;           // 0x14077D110 FUN_14077d110
// The menu's local save load: the loader (world, std::string* "save games/..."), its post-load pass
// and the active-player restore (0x140767550#L102-L121, 0x14074FDA0#L2729-L2749).
constexpr std::uint64_t kIdSaveLoad = 13709;              // 0x14077E900 FUN_14077e900
constexpr std::uint64_t kIdSavePostLoad = 13741;          // 0x14078AD20 FUN_14078ad20
constexpr std::uint64_t kIdSaveApplyPlayers = 13765;      // 0x14078F5D0 FUN_14078f5d0
// The frontend launch's controller reassignment pass (0x140710A00#L252), run after the player
// restore on an inGame load.
constexpr std::uint64_t kIdSaveReassignControllers = 13748;  // 0x14078C950 FUN_14078c950
// The menu load's controller reset (0x140767550#L54), the launch's AI control rebuild (idler
// ctor 0x14063F2C0#L2714) and the set_controller command the menu executes after a load
// (0x14074FDA0#L3996-L4025): object resolve (0x1400D3FA0), command alloc/build/execute.
constexpr std::uint64_t kIdSaveClearControllers = 13749;  // 0x14078D010 FUN_14078d010
constexpr std::uint64_t kIdSaveAiStart = 13755;           // 0x14078DB90 FUN_14078db90
constexpr std::uint64_t kIdObjectResolve = 2972;          // 0x1400D3FA0 FUN_1400d3fa0
constexpr std::uint64_t kIdControllerCommandBuild = 8209; // 0x1404055A0 FUN_1404055a0
constexpr std::uint64_t kIdControllerCommandExecute = 8210; // 0x140405660 FUN_140405660
// The mainMenu restore fallback when 0x140405660's guard (world+0x50C / world+0x62A / the human
// record's +0x54 download_status) returns early before the game UI is active: the same human
// record bind and controller/player write the command body and the console `play` 0x1403D7F00
// perform (record find/ctor/bind/add, local record, set-controller write).
constexpr std::uint64_t kIdSaveSetController = 13747;     // 0x14078C3C0 FUN_14078c3c0 (world, char, 1)
constexpr std::uint64_t kIdHumanRecordAdd = 13757;        // 0x14078E410 FUN_14078e410 (world, record)
constexpr std::uint64_t kIdHumanRecordFind = 13759;       // 0x14078E7A0 FUN_14078e7a0 (world, localId)
constexpr std::uint64_t kIdHumanRecordLocal = 13760;      // 0x14078E890 FUN_14078e890 (world)
constexpr std::uint64_t kIdHumanRecordCtor = 14227;       // 0x1407C67A0 FUN_1407c67a0 (buf, name, localId)
constexpr std::uint64_t kIdHumanRecordBind = 14230;       // 0x1407C6A60 FUN_1407c6a60 (record, softref)
// The main-menu launch session of 0x14075DED0#L96-L152: engine allocation, the session ctor
// ("Launch", "localhost") and the frontend slot-0xE8 installer that frees the old session and
// sets its +0x3a8/+0x3b0 callbacks.
constexpr std::uint64_t kIdSessionAllocate = 26477;       // 0x140DC423C operator_new(size)
constexpr std::uint64_t kIdSessionCreate = 22079;         // 0x140C39C80 FUN_140c39c80
constexpr std::uint64_t kIdSessionInstall = 12031;        // 0x14064F2F0 FUN_14064f2f0
constexpr std::uint64_t kIdSessionFree = 26486;           // 0x140DC4520 _free_base(ptr), create-fault rollback
// The in-process launcher's Play button callback (bound at 0x140D78610#L601-L603): sets the
// launcher UI exit flag +0x88 = 1 and result +0x30 = 0 (0x140D7E1A0#L19-L20).
constexpr std::uint64_t kIdLauncherPlay = 25505;          // 0x140D7E1A0 FUN_140d7e1a0
// The menu load-and-play RNG-state command body (0x14106D138 slot 6, built as token 0x28e1 by
// 0x1407CE0E0): reads the seed at command+0x80 and counter at command+0x84, writes
// DAT_141767580 / DAT_14166758c, seeds the global MT19937 at DAT_14165CC10 (0x140C47C30 ->
// 0x140C47A00) and stores the pair at *(world+0x408) (0x14078C340).
constexpr std::uint64_t kIdRandomStateSeedApply = 14292; // 0x1407CE150 FUN_1407ce150
// The engine's in-game Quit-to-Menu action (0x14064BA80, called by the end-game QUIT_TO_MENU
// AgreeButton handler 0x14068A3E0#L9): sets idler+0x6611 = 1 so the next idler tick
// (0x1406507E0#L1720-L1860) stops the session transport, installs an InitialSession, rebuilds
// the world (0x140389BB0) and installs a fresh main-menu frontend (0x14070A750 via 0x140C2E910).
constexpr std::uint64_t kIdReturnToMenu = 12014;          // 0x14064BA80 FUN_14064ba80
// The in-game Quit-to-desktop action (idler vtable slot 82, sets idler+0x6610): its tick block
// (0x1406507E0#L1962-L1981) tears the session down and pushes SDL_QUIT; /game/quit pushes the
// same SDL_QUIT event directly so it works in every phase.
constexpr std::uint64_t kIdQuitToDesktop = 12011;         // 0x14064B830 FUN_14064b830
// The Present wrapper (0x140C4D7A0#L11-L16): captures the backbuffer at entry before the
// original Present, after EndScene has returned for the current frame.
constexpr std::uint64_t kIdPresent = 22318;               // 0x140C4D7A0 FUN_140c4d7a0
constexpr std::uint64_t kIdCharacterById = 12905;       // 0x1406E8480 FUN_1406e8480
// A record and a CTitle are different classes: the vtable at +0 tells them apart.
constexpr std::uint64_t kIdTitleRecordVtable = 201202;  // 0x141089CF0 PTR_FUN_141089cf0
constexpr std::uint64_t kIdTitleCtitleVtable = 201250;  // 0x14108FA18 PTR_FUN_14108fa18

constexpr std::uint64_t kIdWitnessAddCharacterModifier = 10380;   // 0x140566A10, add Execute
constexpr std::uint64_t kIdWitnessRemoveCharacterModifier = 10395; // 0x140568BB0, remove Execute
constexpr std::uint64_t kIdModifierManager = 15271;               // 0x140870CB0 FUN_140870cb0
constexpr std::uint64_t kIdModifierFind = 15290;                  // 0x140874D00 FUN_140874d00
constexpr std::uint64_t kIdCharacterAddModifier = 4507;           // 0x1401B8160 FUN_1401b8160
constexpr std::uint64_t kIdCharacterRemoveModifier = 4508;        // 0x1401B8410 FUN_1401b8410
// Initialize refuses the engine unless slot 12 is that class's Execute (10380/10395).
constexpr std::uint64_t kIdAddModifierVtable = 200589;            // 0x141042838 CAddProvinceModifierEffect (character)
constexpr std::uint64_t kIdRemoveModifierVtable = 200923;         // 0x14104D0C0 CRemoveCharacterModifierEffect

constexpr std::uint64_t kIdDecisionCtor = 8838;          // 0x140464340 FUN_140464340
constexpr std::uint64_t kIdDecisionVtable = 200356;      // 0x14102C7D8
// `filter`/`ai_target_filter`/`third_party_filter`/`ai_third_party_filter`: a scope word's token id
// -> the int the parser writes (0x140466370#L269, #L285, #L302, #L306).
constexpr std::uint64_t kIdDecisionTargetFilter = 8873;  // 0x140469990 FUN_140469990
constexpr std::uint64_t kIdDecisionMapInsert = 4121;     // 0x14017C680 FUN_14017c680
constexpr std::uint64_t kIdDecisionVectorPush = 2900;    // 0x1400CEFF0 FUN_1400ceff0
constexpr std::uint64_t kIdDecisionManager = 8880;       // 0x14046AB90 FUN_14046ab90
constexpr std::uint64_t kIdDecisionAlloc = 26477;        // 0x140DC423C operator new(size)
constexpr std::uint64_t kIdDecisionFree = 26486;         // 0x140DC4520 _free_base(ptr)
// The decision HTTP routes (GET /game/decisions, POST /game/decisions/{name}): the engine's
// own find-by-name, potential/allow evaluators, target enumerator and click command.
constexpr std::uint64_t kIdDecisionMapFind = 4122;        // 0x14017C760 FUN_14017c760: name -> decision in a section map
constexpr std::uint64_t kIdDecisionFind = 8890;           // 0x14046D880 FUN_14046d880: name -> decision (decisions/vassal/holy_order/plot/society)
constexpr std::uint64_t kIdDecisionPotential = 8855;      // 0x140465B70 FUN_140465b70: potential (+0x3b8) in a context
constexpr std::uint64_t kIdDecisionAllow = 8857;          // 0x140465C70 FUN_140465c70: allow (+0x428, +0x3c0 gate) in a context
constexpr std::uint64_t kIdDecisionTargetList = 8865;     // 0x140467060 FUN_140467060: character targets for a filter int
constexpr std::uint64_t kIdDecisionCommandCtor = 8932;    // 0x14046FEC0 FUN_14046fec0: execute_decision_command ctor (0x1b0 bytes)
// Decision row tooltips (GET /game/decisions?tooltips=1): the three headless hover builders and
// the localisation lookup FUN_140474930 uses for the CONDITIONS / MODIFIERS / HIGH_PRIO_* labels.
constexpr std::uint64_t kIdDecisionTooltipDescription = 8849;  // 0x1404654C0 FUN_1404654c0 (name hover)
constexpr std::uint64_t kIdDecisionTooltipEffects = 8850;      // 0x140465890 FUN_140465890 (select_button hover)
constexpr std::uint64_t kIdDecisionTooltipModifiers = 15240;   // 0x14086DF90 FUN_14086df90 (decision slot 0x70)
constexpr std::uint64_t kIdDecisionLocalize = 12405;           // 0x1406996A0 FUN_1406996a0 (key -> text)

constexpr std::uint64_t kIdEventManager = 12712;          // 0x1406CC120 FUN_1406cc120
constexpr std::uint64_t kIdEventCtor = 12670;             // 0x1406C6610 FUN_1406c6610
constexpr std::uint64_t kIdEventVtable = 201034;          // 0x141062080
constexpr std::uint64_t kIdEventLookup = 12723;           // 0x1406CF1B0 FUN_1406cf1b0
constexpr std::uint64_t kIdEventCopyOver = 12716;         // 0x1406CD890 FUN_1406cd890
constexpr std::uint64_t kIdEventFire = 12719;             // 0x1406CE130 FUN_1406ce130
constexpr std::uint64_t kIdEventSchedule = 5069;         // 0x14025F090 FUN_14025f090
constexpr std::uint64_t kIdEventIndexBuild = 12727;      // 0x1406CF630 FUN_1406cf630
constexpr std::uint64_t kIdEventAvailable = 12690;       // 0x1406CAA70 FUN_1406caa70
constexpr std::uint64_t kIdCourtiersMtthEvents = 202268; // 0x14166601C DAT_14166601c
constexpr std::uint64_t kIdEventNamespaceFind = 12730;    // 0x1406CFB10 FUN_1406cfb10
constexpr std::uint64_t kIdEventNamespaceInsert = 12729;  // 0x1406CFA70 FUN_1406cfa70
constexpr std::uint64_t kIdEventOptionCommandCtor = 12703;   // 0x1406CB940 FUN_1406cb940 (select_event_option command ctor)
constexpr std::uint64_t kIdEventOptionCommandSubmit = 22087; // 0x140C3AE70 FUN_140c3ae70 (session command hand-off)
constexpr std::uint64_t kIdActiveEventAlloc = 26477;         // 0x140DC423C operator_new(size)
constexpr std::uint64_t kIdActiveEventMessageOk = 12942;     // 0x1406F3D70 FUN_1406f3d70 (Message_Ok click delegate)
constexpr std::uint64_t kIdActiveEventOptionTooltip = 12682; // 0x1406C7520 FUN_1406C7520 (option tooltip builder)
constexpr std::uint64_t kIdActiveEventStringDestroy = 2640;  // 0x1400AF430 FUN_1400AF430 (MSVC string destructor)
constexpr std::uint64_t kIdEventOptionCtor = 12653;       // 0x1406C5140 FUN_1406c5140
constexpr std::uint64_t kIdEventOptionVtable = 201033;    // 0x141062050
constexpr std::uint64_t kIdEventTextCtor = 12741;         // 0x1406D0980 FUN_1406d0980
constexpr std::uint64_t kIdEventTextVtable = 201037;      // 0x141062468
constexpr std::uint64_t kIdEventPickerCtor = 12657;       // 0x1406C53D0 FUN_1406c53d0
constexpr std::uint64_t kIdEventPickerVtable = 201032;    // 0x141062020
constexpr std::uint64_t kIdEventPreTriggerCtor = 2647;    // 0x1400AF5D0 FUN_1400af5d0
constexpr std::uint64_t kIdEventPreTriggerVtable = 200000; // 0x140FF2D40 PTR_FUN_140ff2d40
constexpr std::uint64_t kIdScopeResolver = 12832;       // 0x1406DB5B0 FUN_1406db5b0
constexpr std::uint64_t kIdScopeCloneContext = 12776;   // 0x1406D5510 FUN_1406d5510
constexpr std::uint64_t kIdScopeDestroyContext = 12762; // 0x1406D3BC0 FUN_1406d3bc0
constexpr std::uint64_t kIdScopeSetCharacter = 3106;    // 0x1400EBA10 FUN_1400eba10
constexpr std::uint64_t kIdScopeChainCopy = 12765;      // 0x1406D3F90 FUN_1406d3f90
constexpr std::uint64_t kIdScopeContextVtable = 200010; // 0x140FF6C78 PTR_FUN_140ff6c78
constexpr std::uint64_t kIdEventTargetSave = 12778;     // 0x1406D58B0 FUN_1406d58b0

constexpr std::uint64_t kIdTier2TriggerVtable = 201307;  // 0x1410ABF00 PTR_FUN_1410abf00, 17
constexpr std::uint64_t kIdTier2EffectVtable = 200739;   // 0x141047498 PTR_FUN_141047498, 15
constexpr std::uint64_t kIdTier2TriggerCtor = 18599;     // 0x140AB6390 CClause base ctor
constexpr std::uint64_t kIdTier2ParseTrigger = 19184;    // 0x140ACECB0 slot 7 of 0x1410ABF00
constexpr std::uint64_t kIdTier2ParseEffect = 10226;     // 0x140557830 slot 6 of 0x141047498
constexpr std::uint64_t kIdTier2NameArray = 202252;      // 0x141667590 id_to_name_array
constexpr std::uint64_t kIdTier2NameMax = 202251;        // 0x141667588 static_max_token_id

constexpr std::uint64_t kIdScriptedTriggerTable = 17216;      // 0x1409E3E10
constexpr std::uint64_t kIdScriptedTriggerFind = 17219;       // 0x1409E4930
constexpr std::uint64_t kIdScriptedTriggerVtable = 201196;    // 0x141089A18
constexpr std::uint64_t kIdScriptedTriggerEvaluate = 19149;   // 0x140ACC080 slot 6
constexpr std::uint64_t kIdScriptedTriggerClauseVtable = 201346; // 0x1410AD3D8, the clause a scripted trigger key builds
constexpr std::uint64_t kIdScriptedEffectClauseVtable = 200732;  // 0x141047108, the clause a scripted effect key builds
constexpr std::uint64_t kIdScriptedEffectTable = 17191;       // 0x1409E17D0
constexpr std::uint64_t kIdScriptedEffectFind = 17194;        // 0x1409E22A0
constexpr std::uint64_t kIdScriptedEffectVtable = 201191;     // 0x141089768
constexpr std::uint64_t kIdScriptedEffectExecute = 10196;     // 0x1405546D0 slot 12
constexpr std::uint64_t kIdScriptedTechCount = 17769;          // 0x140A37070
constexpr std::uint64_t kIdScriptedTechRecord = 17774;         // 0x140A37480
constexpr std::uint64_t kIdScriptedNameEquals = 2720;          // 0x1400B2750
constexpr std::uint64_t kIdScriptedTraitFind = 18438;          // 0x140AAAF50
constexpr std::uint64_t kIdScriptedTraitRegistry = 202265;     // 0x141667540
constexpr std::uint64_t kIdTraitFindName = 18444;              // 0x140AAB200 FUN_140aab200 trait name finder

// create_character: the engine creator and the writers the execute body applies
// after it. The two dynasty cells are reached by RVA from the pinned image, not by id.
constexpr std::uint64_t kIdCreateCharacter = 7033;       // 0x1403629B0 FUN_1403629b0
constexpr std::uint64_t kIdDynastySet = 4799;            // 0x14020D440 FUN_14020d440
constexpr std::uint64_t kIdCharacterFinalise = 4515;     // 0x1401B9300 FUN_1401b9300
// The dirty flush of the character recalculation (InvalidateModifiers): runs FUN_1401B9300 only
// when the record's stale bit 0x10 is set (0x1401B8100#L17-L20).
constexpr std::uint64_t kIdCharacterDirtyFlush = 4506;   // 0x1401B8100 FUN_1401b8100
constexpr std::uint64_t kIdDnaInsert = 16172;            // 0x140906AE0 FUN_140906ae0
constexpr std::uint64_t kIdDnaMove = 4865;               // 0x140232250 FUN_140232250
constexpr std::uint64_t kIdVectorFree = 2691;            // 0x1400B1800 FUN_1400b1800
// The console `play <id>` command handler (0x1403D7F00): POST /game/character/{id}/play runs the
// same engine handler the console command does, with a one-argument vector and a scratch result.
constexpr std::uint64_t kIdConsolePlayCommand = 7888;   // 0x1403D7F00 FUN_1403d7f00
// The engine console executor (0x1403F1050, ConsoleCmdManager.cpp): POST /game/console runs one
// console line through it with the session's console command table.
constexpr std::uint64_t kIdConsoleExecute = 8061;       // 0x1403F1050 FUN_1403f1050

// The scripted score-value storage: the singleton at 0x141855d68, the name map lookup and
// insert, the score object vtable and the multiplicative modifier class vtable.
constexpr std::uint64_t kIdScoreValueSingleton = 17206;   // 0x1409E2CD0 FUN_1409e2cd0
constexpr std::uint64_t kIdScoreValueInsert = 17195;      // 0x1409E2320 FUN_1409e2320
constexpr std::uint64_t kIdScoreValueFind = 17211;        // 0x1409E3B50 FUN_1409e3b50
constexpr std::uint64_t kIdScoreValueVtable = 201193;     // 0x141089900 PTR_FUN_141089900
constexpr std::uint64_t kIdScoreValueMultVtable = 201101; // 0x141072330 PTR_FUN_141072330

// The sprite texture seam: the texture handler's in-memory registration, lookup and release
// (texturehandler.cpp), the sprite-type name map finder for the duplicate check, and the game
// allocator pair the wrapper must use because FUN_140d54250 frees it with _free_base.
constexpr std::uint64_t kIdSpriteTextureRegister = 23164; // 0x140C973C0 FUN_140c973c0
constexpr std::uint64_t kIdSpriteTextureRelease = 23166;  // 0x140C97570 FUN_140c97570
constexpr std::uint64_t kIdSpriteTextureLookup = 23163;   // 0x140C97250 FUN_140c97250
constexpr std::uint64_t kIdSpriteMapFind = 4374;          // 0x1401AC900 FUN_1401ac900
constexpr std::uint64_t kIdSpriteOperatorNew = 26477;     // 0x140DC423C operator_new
constexpr std::uint64_t kIdSpriteFreeBase = 26486;        // 0x140DC4520 _free_base
// Sprite-type registration: the 0x188 class constructor that sets vtable
// 0x1410E1A90 and its defaults, the map inserter, the frameAnimatedSpriteType vtable copied
// with slots 0x00 and 0xb0 patched, its engine destructor, and the animated instance ctor and
// vector registration the patched factory (design 5.3) calls.
constexpr std::uint64_t kIdSpriteTypeCtor = 23200;         // 0x140C9A550 FUN_140c9a550
constexpr std::uint64_t kIdSpriteMapInsert = 4373;         // 0x1401AC860 FUN_1401ac860
constexpr std::uint64_t kIdSpriteAnimatedVtable = 202133;  // 0x1410E1998 PTR_FUN_1410e1998
constexpr std::uint64_t kIdSpriteAnimDestructor = 23217;   // 0x140C9C540 FUN_140c9c540
constexpr std::uint64_t kIdSpriteAnimInstanceCtor = 23017; // 0x140C83950 FUN_140c83950
constexpr std::uint64_t kIdSpriteAnimInstanceRegister = 23016; // 0x140C838B0 FUN_140c838b0
// The GFX_<name> interface texture helper detoured by design 3.5.
constexpr std::uint64_t kIdSpriteGfxHelper = 12289;        // 0x1406849F0 FUN_1406849f0
// The animated instance tick detoured by design 5.1 (per-frame delay schedule).
constexpr std::uint64_t kIdSpriteAnimTick = 23026;         // 0x140C83FC0 FUN_140c83fc0
