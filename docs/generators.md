# Generators

The `tools/Ck2se/Tools` .NET 10 console project builds the committed tables from
tracked CSV inputs. No generator needs a game install, a build output or the
original analysis directories. Every generator accepts `--check`: it writes
nothing and fails when a committed output differs from what it would write.

The `ck2al-generate` subcommand reads `ck2al/gen/function-index.csv`,
`globals.csv`, `ledger.csv`, `names.csv`, the shared census `vtable-classes.csv`
and a CK2 3.3.3 `CK2game.exe` (`--exe` or `CK2_GAME_EXE`). It writes
`ck2al/dist/ck2al-3-3-3-0.bin`, the views under `ck2al/gen/out` (`ck2al-3-3-3-0.csv`,
`ck2al-manifest.csv`, `ck2al-data.csv`, `ck2al-index.md`) and the frozen ledger;
`ck2al-ledger-test` drives it over temporary copies of those inputs
([ck2al.md](ck2al.md)).

## Data layout

- `ck2net/gen/`: hand-curated contract tables `abi.csv`, `kinds.csv`,
  `fields.csv`, `enums.csv`. `fields.csv` accepts the closed field types and
  writers, including `action-list` with its `job-title-action-list` writer,
  `parent-name` with the `parent-name` writer (shape D parent references),
  `const-int32` with the `constant-int32` writer (keys the engine parser maps
  to a fixed word), `event-modifier-name` with the `event-modifier-name` writer
  (an `event_modifier` name resolved to its engine pointer by `FUN_140874D00`),
  `graphical-culture-list` with the `graphical-culture-list` writer (names resolved
  through `FUN_1407BA2E0` into the 8-byte pointer vector), `graphical-culture-ref`
  with the `graphical-culture-single` or `graphical-culture-append` writer (one name
  replacing or appending to that vector), `name-list` with the `culture-name-list`
  writer (the culture name lists and their weight total) and `culture-ref` with the
  `culture-ref` writer (a culture name resolved through the culture finder into the
  `parent` pointer), `clause-trigger-pointer` with the `pointer-trigger` writer (a pointer-stored
  trigger clause whose 0x60 block is created or reused at the descriptor offset by the clause
  seam), `weighted-block` with the `weighted-block` writer (a 0x90-byte weighted block applied
  through the shared block writer at the descriptor offset; the int-factor entry `SetContentWeightedBlock`
  writes an int at `+0x88`, the float-factor entry `SetContentWeightedBlockFloat` writes the 32-bit
  float at `+0x88`), `bit-flag` with the `bit-flag` writer (a width-0 field at one byte whose `bit`
  index is carried in the generated `Ck2NetFieldDesc`; the writer does read-modify-write on that bit
  and `can_build_holdings` writes its four bits together), `holding-index-list` / `tier-list` with
  their writers (names interned and mapped through `FUN_1409FA640` / `FUN_140A4E9D0` into an int
  vector), `council-voting-list` with
  the `council-voting-list` writer (a pointer vector of `council_voting` objects resolved through
  `FUN_1401AC900` on manager `+0x28`, a miss storing the sentinel `DAT_141665E40`), `trigger-map`
  with the `trigger-map` writer (the keyed council_voting trigger map: `Ck2NetValueType::TriggerMap`,
  C# `IList<CouncilVotingTrigger>`, entries sent as `triggers.<key>` through the clause seam)
  and `special-troop-name` with the `special-troop-name` writer (a special-troops registry name
  resolved through `FUN_1401AC900` on `DAT_1416674C0` into the 8-byte type pointer at `+0x60`),
  `cost-flag` with the `cost-flag` writer (a `bool` row at a shared cost-enum slot: yes stores
  1 for `costs_prestige` / 2 for `costs_piety` at `+0x4d8`, no leaves the slot unchanged; width 0
  so the two rows share the slot without an overlap audit failure), `token-list` with the
  `token-list` writer (a custom 0x18 collection of interned token ids, deduplicated, grown through
  `FUN_140C09450`; wonder/wonder_upgrade `flags`), `upgrade-ref-list` with the `upgrade-ref-list`
  writer (wonder `available_upgrades`: names resolved against `DAT_14185A708` into the pointer
  collection at `+0xB8`), and the refused first-cut `stage-list` / `string-map` rows (wonder
  `stage` and `background_overrides`),
  `retinue_subunit` (`retinue_subunits` family, **shape A2**: the heap `std::vector<RetinueSubunit*>`
  behind `rva:0x1667448` indirect, no hash, `count=0/bucket=0/buckets=0/begin=0/end=0x8/cap=0x10`;
  size `0x4e0`, ctor 17095, loader 17107, push 2710, `find=name-scan` 17108, save name, no finaliser;
  10 field rows: the `RetinueUnitType` enum types at `+0x30/+0x34`, amounts `+0x38/+0x3c`, the
  create-only `special-troops` name at `+0x40`, the Q15 `hire_cost`/`maintenance_multiplier` at
  `+0x4c8/+0x4d0`, the shared-enum `costs_prestige`/`costs_piety` rows at `+0x4d8` through the
  `cost-flag` writer (one value per declaration, both refused), and the `potential` clause at
  `+0x468`; the embedded modifier block at `+0x48` is the `retinue_subunit` row in
  `modifier-kinds.csv` and `kModifierBlockKinds` with `blockOffset=0x48`),
  plus `wonder` / `wonder_upgrade` (`wonders` / `wonder_upgrades` families, **shape A3**: the
  database objects at `rva:0x185a680` / `rva:0x185a708` indirect have a plain vector at
  `+0x30/+0x38/+0x40` and no name hash; the new `find=linear-scan` token is the plugin-side walk
  of that vector comparing the name at `+0x10`, because no engine finder function exists;
  `wonder` size `0x280` ctor 21629 loader 21744, `wonder_upgrade` size `0x970` ctor 21752 loader
  21791; both use the reversed `$ordinal,$name` ctor path, `id_rule=next_ordinal`, push 2710,
  save name, no finaliser; `wonder` `requires=wonder_upgrades`; 13 + 10 field rows: the new
  `token-list` / `upgrade-ref-list` / `stage-list` / `string-map` types and writers, the
  create-only `flags`/`available_upgrades`/`stage`/`background_overrides` rows (stage and
  background_overrides refused first cut), wonder's `default_picture_stage` +1 writer store,
  plus `trade_route`, `offmap_power`, `offmap_policy` and `offmap_status` (`trade_routes` /
  `offmap_powers` / `offmap_policies` / `offmap_statuses` families; 6 + 26 + 4 + 4 field rows):
  `trade_route` is A1 `rva:0x1667538` with `count=0x10`/`begin=0x20`, size `0x880`, ctor 18351,
  insert 18381, find 18382, name `0x18`, save none, and the new `int-list` / `int-list-list`
  writers (`start` create-only; `path` refused first cut) plus the `+0x50` modifier-kind row;
  `offmap_power` is A2 `rva:0x1667380`, modify-only (a new name is refused at Configure; the
  descriptor keeps the create path for a future engine-registration card), size `0x508`, ctor 15554 with `$id`, find `token-scan`
  15563 (the plugin calls the 2-arg `FUN_1408A2500` directly instead of TokenSearch's 3-arg call),
  save name, the `token-id-string` / `date-string` / `int-token-list` writers, `object-list` /
  `sub-object` / `pointer-ref` refused rows and the title/government after-insert hook;
  `offmap_policy`/`offmap_status` are A1 on `rva:0x185a8c0`/`0x185a8c8` (`count=0x18`,
  `begin=0`), size `0x440`, ctor 15264 with a `ContentConstruct` loader tail, insert 4121,
  find 4122, name `0x368`, save name. The census corrections: `offmap_powers` `file` ->
  `name` (token `0x1b`, key-token-map names it `name`), and `offmap_policies` shipped count 9 -> 3
  (3 definitions ship in `00_offmap_policies.txt`). `artifact`/`bloodline` are A1 on
  `rva:0x1665d78`/`rva:0x1665d80` with the vector at `+0` and the **name hash at `+0x18`**
  (`count=0x18`), sizes `0x480`/`0x4c0`, ctor 15264 (the named block ctor) with a
  `ContentConstruct` defaults pass (artifact vtable `0x141004F60` and defaults at
  `+0x420..+0x478`; bloodline vtable `0x141005678`, default picture, `+0x458..+0x45c`, active
  clause built with ctor 18599), insert 4121, push 2710, find 4122, name `0x368`, save name;
  11 + 7 field rows including the `int-token-list` flag lists, the `token-id-string` slot, the
  `clause-trigger-pointer` artifact clauses, the `bloodline_inheritance` enum and the base-block
  `is_visible`/`static_modifier_cap` rows; `artifact` ships 416 definitions (the two `slots`
  blocks excluded). `objective` is shape C (`rva:0x176c2b0`, indirect, pair 0 offsets
  `count=0x0/bucket=0x4/buckets=0x8/begin=0x10/end=0x18/cap=0x20`; the hand fan-out
  `ContentAfterInsertObjective` picks the category pair from the name prefix, sets the category
  flag and the per-category ordinal at `+0x398`), size `0x8a8`, ctor 7050, loader 7075, insert
  4121, push 2710, find 4122, save `ordinal` (so `Order` is required), 32 field rows and the new
  `trait-list` type/writer (`Ck2NetValueType::TraitList`, trait names resolved through the trait
  finder into `std::vector<int>`), the `objective_type` 15-value enum, the `weighted-block` chance
  and membership rows and the clause rows; `objectives` adds the `modifier-kinds.csv` row for the
  shared block at `+0`. `execution_method` is shape A2 (`rva:0x13d6bf8` direct, vector
  `+0x10/+0x18/+0x20`), size `0x168`, ctor 6923 with empty `ctor_args` (no name: a `ctor_args`
  row may be empty, with `name_offset` 0), loader 6933, insert `vector` push 2710, find `none`,
  save `none`, 4 field rows (death token, trigger, int-factor `weight_multiplier`, extra_effect);
  the declaration key is only the mod-side handle and the surface is append-only.
  wonder_upgrade's milli gold costs and its `ai_will_do` int-factor weighted block at `+0x170`;
  wonder_upgrade's `local_modifier`/`owner_modifier` blocks at `+0x218`/`+0x5b0` are hand
  `ModifierBlock` members with prefixed keys and named-block rows, and `wonder_stage` has a base
  row only so its `+0x10`/`+0x3a8` blocks have `modifier-kinds.csv` evidence),
  `religion_feature_group` / `religion_feature` (`religion_features` family, shape A3 / shape D
  on the religion DB vector at `rva:0x17742a8` indirect `+0x40/+0x48/+0x50`; group size `0x48`,
  ctor 16771, loader 16765, push 2900; child size `0x1e8`, ctor 17014, insert parent, find
  `token-hash` 16768, `requires=religion_feature_group`, `parent_field` 0 because the link callback
  pushes the child into `group+0x18` instead of storing a pointer; the new `feature-list`
  type/writer is a hand C# nested list, refused in the scalar field bag),
  `religion_modifier` (the opinion manager's second A1 registry at
  `+0x268`; ctor `15649`, insert `4373`, push `2710`, `id_rule=next_ordinal` because the
  loader passes its running `r12d` index at `0x1408B39BD`), plus
  `religion`/`religion_group` (`kinds.csv` rows `16772`/`16782`, the shared
  `religions` family, `religion` requires the `religion_group` kind because the family is shared:
  `religion` is the 0x1a50 source, its insert helper `16760` (`FUN_140991270`) clones it into the
  0x1aa0 DB-visible object and its finaliser `16819` (`FUN_14099EB30`) runs on the clone; the
  single-string `parent`/`reformed` fields and `intermarry` are `modify+create-only`; the five embedded
  0x420 blocks at `+0x338/+0x758/+0xbb8/+0xfd8/+0x13f8` are hand `ModifierBlock` members on the
  base type rather than `fields.csv` rows, and their declaration keys are `<block>.<slot>` routed
  by the plugin's named-block table to that block's base offset), plus `council_position`
  (`council_positions` family, the shared manager registry at `rva:0x1665e38` +0, no finaliser and
  no save; its pointer trigger fields and weighted blocks look their offsets up in the descriptor
  and are applied by the generic clause and weighted-block entries rather than per-kind slots),
  plus `council_voting` (`council_voting` family, `A1` on the shared manager `rva:0x1665e38` indirect
  `add=0x28` (second pair: hash `+0x28`, vector `+0x38/+0x40/+0x48`), size `0x60`, `ctor_id` 0 and
  `$name` (inline creation in `ContentConstruct`: vtable `0x1410292D0`, class `0x18E`, name `+0x10`,
  icon 1 `+0x30`, pattern_type 3 `+0x34`), loader 8247, dir `0x33`, insert 4373, push 2710, find
  4374, save none; 3 field rows: icon int32, the new `pattern_type` enum (`for`/`against`/`abstain`)
  and the `trigger-map` row `triggers` at `+0x38`),
  plus `cb_type` (`cb_types` family, `A1` on the 0xb0 manager `rva:0x1665d90` indirect; size `0xcd8`,
  ctor 4361, insert 4373, push 2710, find 4374, no finaliser, save none; the extra `is_permanent`
  vector at `+0x28` and the 14 cached pointers `+0x40..+0xa8` are a hand after-insert fan-out in
  `ContentAfterInsertCbType` for new objects only, like trait; 79 field rows carrying 5 trigger and
  18 effect clause rows and 5 `weighted-block` rows whose float factor is written by the
  `SetContentWeightedBlockFloat` entry; `is_permanent`, `is_revolt_cb` and `can_call_vassals` are
  `mod+create-only`; `third_party_portrait`/`threatening`/`attacker_can_call_allies` are not
  fields), plus `mercenary` (`mercenaries` family, `A1` on the 0x28 manager `rva:0x1666d38`
  indirect; size `0x80`, ctor 14899, insert 14912, push 2710, find 8446, no finaliser, no fan-out,
  save none; 11 field rows: the x1000 `levy_size` + six unit counts + `galleys`, the raw
  `num_subunits` default 3, and the create-only special-troop pair `special_troop_count` (+0x54)
  and `special_troop` (+0x60, the `special-troop-name` writer); the census `father` row is
  corrected to unresolved because token `0x2725` is an unproved runtime link),
  plus `government` (`governments` family, `A1` on the shared
  0x328 decision manager `rva:0x176dad8` indirect at `add=0x240`/vector `+0x250`; size `0x1978`, ctor
  14070 `FUN_1407AE330(obj, name, feudal, republic, theocracy, tribal, nomadic)` with five ctor fields
  and a `ContentConstruct` wrapper, insert 4121, push 2710, finder 4122 `name-hash`, save name, no
  finaliser; 88 field rows: the 5 section ctor flags, 2 strings, 6 ints, 7 holding-index lists, 12
  string lists, 4 tier lists, 40 `bit-flag` rows in `0x196c..0x1971`, the `can_build_holdings` alias,
  the 9 inherited base clauses and the `demesne_size`/`vassal_limit` base scalars; the base
  event_modifier block is the `government` modifier-kind at offset 0 and the three extension blocks
  at `+0xc88/+0x10a8/+0x14c8` are hand `ModifierBlock` members `UnitModifier`, `UnitHomeModifier` and
  `CharacterModifier` routed by the plugin named-block table; `color`, `offmap_power` and `group` are
  refused first cut; the five section flags are create-only and a new government defaults to feudal;
  `requires` empty and `engine_after_insert=parse:vtable3`),
  `enum:cb_de_jure_tier` rows 0..5, and the syntax-family census correction: the
  `FUN_1400d38a0` key-token-map rows are one id ahead of the parser arms, so `name` is token 27
  (0x1b) and `sprite` is token 61 (0x3d); the cb_type/mercenary `name` and cb_type `sprite`
  content-fields rows and members follow the shipped keys (`File` -> `name`/`TitleKey`, `Sprites`
  -> `Sprite`)
  and the `create-only` access token for fields that cannot
  change on an existing definition. Width-0 alias rows may use the
  `trait-visibility` writer (the two visibility spellings sharing `+0xe88`) or
  the `trait-string-alias` writer (the `child_compliment_adj` alias of
  `female_compliment_adj` at `+0x520`), `int32-alias` (stores the int at the shared offset
  another script key owns, as `religion_modifier` `authority` on the `opinion` `+0x54`
  slot), `years-alias` (stores `value * 12` into the shared `months` `+0x58` slot for
  `religion_modifier` `years`) or `graphical-culture-append` for a
  `graphical-culture-ref` alias; a trait row's shape C carries no
  `category_*` columns because its loader fan-out is hand-written
  (`ContentAfterInsertTrait`) rather than a single category byte. `ctor_args` accepts
  `$name`, `$ordinal`, `$id` and `$group`; `$group` is the shape D parent pointer
  the culture and religion ctors take and `ContentLinkParentCulture` fills after the construct.
  `kinds.csv` names each
  registry's finder shape in `find` (`none`, `name-hash`, `name-scan`, `token-hash`, `token-search`,
  `linear-scan`, `token-scan`) and its CK2AL id in `find_id`, so one data-driven `ContentFindName`
  serves every kind instead of per-kind branches; `name-scan` is the linear-scan finder whose result is checked
  against the name because a miss returns the default sentinel; `linear-scan` is the plugin-side
  A3 vector walk that needs no engine finder id (`find_id` is empty); `token-scan` is the 2-arg
  `FUN_1408A2500` token scan (`offmap_power`, `find_id` 15563) whose miss returns the sentinel
  `DAT_14185A6D8` (rva 0x185a6d8) and is rejected by name so a new definition is not treated as
  an existing one. A kind whose base type carries
  hand `ModifierBlock` members for named embedded blocks records its keys in the bag as
  `<block>.<slot>`; the plugin routes those prefixes to the block base offset before descriptor
  validation, so the bare block key stays an unlisted field and refuses. `engine_after_insert`
  accepts `after-insert: culture alias maps` for the culture name-alias fan-out
  (`ContentAfterInsertCulture`), beside `none` and `parse:vtable3`. Which fields the generic `ReadContentFields` entry can read back is derived
  from the same field row: a plain scalar/enum/bool/float/`std::string`/string-list type stored at
  a declared offset (including the width-0 trait visibility and string aliases); clause delegates,
  weighted blocks, option/action lists, parent links and `constant-int32` mode words are
  write-only. `insert` also accepts `slot` for a fixed-slot descriptor (`holding_type`: the applier
refuses it, so the kind is modify-only and only its clause row is used) and `token-hash+vector` for an A1 registry
  keyed by the u32 token id at the object (no name string, no shared hash helper): the host
  prepends a 0x10-byte bucket node and pushes the vector itself. `kinds.csv` shape D rows form a
  parent and
  child pair: the parent row leaves `parent_*` empty, the child row names
  `parent_kind`, `parent_create_id`, `parent_container` and `parent_field` and
  uses `insert=parent`, which emits the `Ck2NetParentDesc` fields of
  `Ck2NetKindDesc` and runs the link callback before the child's hash+vector
  insert. A `requires` entry may name a kind by its descriptor kind (`law`
  requires `law_group`) or by its manifest family (`job_title` requires
  `job_actions`, which resolves to the `job_action` kind): the applier applies
  the required kind first and refuses the dependent when it is refused, even
  when the dependent sorts before it. Any other kind missing from `kinds.csv`
  refuses the dependent kind.
- `ck2net/gen/base/`: inputs `bases.csv`, `overrides.csv`, `seeds.csv`,
  `shared-paths.csv`, `modifier-kinds.csv`, `enums.csv`, `exemptions.csv`;
  generated `members.csv`, `modifier-keys.csv`, `native-keys.csv`. A content
  override row with `status=proved` adds or upgrades a generated bag member
  (the optional `path` supplies its read path); `status=hand` adds a hand
  member the partial C# file declares. `modifier-kinds.csv` names content
  kinds beyond the census `applies_to` list that accept the shared modifier
  vocabulary (and supplies the row locator/note for their generated
  `modifier-keys.csv` rows); `job_action` adds its 415 rows that way, `governments` adds the base decision/law block at
  offset 0, `retinue_subunits` adds its 415 rows for the embedded modifier block at `+0x48`, and
  `wonder_upgrades` / `wonder_stage` add theirs for the two named blocks at `+0x218`/`+0x5b0` and
  `+0x10`/`+0x3a8`.
  The optional `entity` column selects a specific `bases.csv` entity when several
  bases share the kind's `content_kind` (`cultures` maps to `culture_group` by
  the census owner, so the `culture` row names `entity=culture`).
- Content kinds map to `Base` types through two keys, not through `family`.
  `bases.csv` `content_kind` is the census kind a base belongs to; several
  bases may share it (`culture_group` and `culture` are both `cultures`,
  `religion_group` and `religion` both `religions`), and each row carries its
  own `save` form and evidence. When a census kind has more than one base,
  `census_fields=yes` marks the one base whose members the census
  `content-fields` rows describe (the census parser's object);
  `import-base-members`, `check-base-coverage` and `gen-base-types` resolve
  that owner through `CensusKindMap` and refuse a shared kind with no owner or
  two owners; `gen-content` maps each kind to its base entity directly and
  refuses a duplicate base. `kinds.csv` `family` is the manifest family label
  and the runtime `requires` alias (a requires entry may name a kind or its
  family), so a requires target must be unambiguous: two kinds may share a
  family only while no requires names that family by name, and `gen-content`
  refuses a requires token that matches more than one kind or family. A
  descriptor kind names its base in the optional `base` column (a bases.csv
  `entity`; it defaults to `kind` when the column is absent), one kind per
  base, and `gen-base-types` checks the kind's `save` form equals the base's.
- `ck2net/gen/census/`: LF-normalized evidence censuses (SHA-256 over the
  tracked bytes). Some columns carry legacy analysis-corpus locator labels and
  note ids for bodies that are not shipped; the bodies are never read.
- `ck2al/gen/names.csv`: curated CK2AL names and metadata keyed by id; the
  single naming input `ck2al-generate` reads (names applied to the ledger in
  place, metadata appended to the manifest/data views, index generated).
- `ck2al/gen/out` (e.g. `ck2al-manifest.csv`, `ck2al-index.md`): tracked CK2AL
  id to entry address and documented names; the generators use the manifest for
  witness and vtable class ids.
- `ck2net/data/`: Surface offline-check evidence. `save-member-map.csv` joins a
  save to members (derived evidence, placeholder save name shared with the corpus
  fixture); `definition-references-2026-12-02.csv` is the definition-kind parse
  the offline definition pass reads.
- `ck2keybind/gen/`: keybind inputs `bindings.csv` (the CK2 3.3.3 shortcut census
  derived from the game's `interface/*.gui`; game files are not redistributed),
  `engine-actions.csv` (fixed engine action rows) and `README.md` (provenance and
  refresh command). Generated `ck2keybind/src/ck2keybind_action_table.h` holds
  the 107 actions: 101 GUI `<element>.<property>` groups folding 224 declarations
  plus 6 engine actions.

| Census file | Bytes | SHA-256 |
| --- | ---: | --- |
| `content-fields-2026-11-30.csv` | 91747 | `688ca5af8afbce8c671fe91ee5afcac38586d9b720f9d3888ce6e68fd0f23848` |
| `content-kinds-2026-11-30.csv` | 12086 | `0a8575ad65b0c779fd4b3c8687cc45233c747e147061796ca817214ea65e95a6` |
| `events-decisions-2026-12-01.csv` | 25917 | `21daf85c5d4cb89a73eec70f55b246b297fc62415f1cdd855906c2cfce6d8592` |
| `factory-arms.csv` | 20998 | `2b06ad3201c607393c6fd353b707377bcc09d6ed50a8e3775872574a20969d40` |
| `key-dispatch.csv` | 808861 | `b9cb232c9ff35b31435840f19f8614868461fcfdec1cf6bc4882287d6edafc4b` |
| `key-token-map.csv` | 242030 | `41c19cb523d90d883d05245456147212da22d093477a7c931d6313dfb2501c04` |
| `modifier-keys-2026-12-01.csv` | 145946 | `88d73d6706fda2ad71f749c6dcae081a9445dba77fa7dde05c73328c79379668` |
| `runtime-members-2026-11-30.csv` | 2388890 | `24085dad770ed8e41d1e9e42a9142ce52b5182f0031c21498fedf99ea59f9dc1` |
| `scope-links-2026-11-30.csv` | 75113 | `2d50f7674807bf9e22b2e41babf82a6f15dab4ce16f89043ecbc7ea866589338` |
| `vtable-classes.csv` | 7792429 | `f30c8faabd4702a2d2bc67fd347083afa1a1099e6d521c25c9e3592c0f814064` |
| `writer-bodies.csv` | 240 | `6e5dff223daee21ffe29a7f19dcbfd0a381d3d447505cf9f8f3e011e4faf2a7b` |

Total tracked size of `ck2net/gen/census/`: 11,604,257 bytes.

## Commands

Every command resolves inputs from the repository root (the parent of `tools/`).
Tables marked "native, C#" exist under `ck2net/Host/native/gen/` and
`ck2net/Api/` (plus Surface and test-host copies for `gen-abi`).

| Command | Inputs | Outputs |
| --- | --- | --- |
| `gen-abi` | `ck2net/gen/abi.csv` (every non-empty `docs` key must be a heading in `ck2net.md`, or in `ck2net-http.md` for an HTTP route key; every function word checked in `ck2net/Plugin/ck2net.cpp`) | ABI tables (native, C#, Surface, test-host) and the bounded body of `docs/ABI.md` |
| `gen-content` | `kinds.csv`, `fields.csv`, `enums.csv`, `base/bases.csv` | content tables (native, C#) |
| `import-base-members` | censuses (`runtime-members`, `content-fields`, `content-kinds`, `scope-links`, `modifier-keys`, `events-decisions`), `base/` inputs (`bases`, `overrides`, `seeds`, `shared-paths`, `modifier-kinds`, `enums`, `exemptions`), `enums.csv`, `fields.csv`, the manifest | `base/members.csv`, `base/modifier-keys.csv` |
| `gen-native-keys` | `key-dispatch.csv`, `vtable-classes.csv`, `key-token-map.csv`, `writer-bodies.csv`, `base/members.csv`, `bases.csv`, `exemptions.csv`, the manifest | `base/native-keys.csv` |
| `gen-base-types` | `base/bases.csv`, `members.csv`, `enums.csv`, `modifier-keys.csv`, `native-keys.csv`, `enums.csv`, `kinds.csv`, `fields.csv`, `events-decisions`, `key-dispatch.csv`, the manifest | `Provenance.g.cs`, `Enums.g.cs`, `<Base>.g.cs`, `ModifierBlock.g.cs`, `DynamicModifierBlock.g.cs`; native provenance, base and modifier tables |
| `gen-scope-links` | `scope-links-2026-11-30.csv` | `ck2net_scope_link_table.h` |
| `gen-override-table` | `key-dispatch.csv`, `vtable-classes.csv`, `factory-arms.csv`, the manifest | `ck2net_override_table.h` |
| `gen-key-precedence` | `key-dispatch.csv` | `ck2net_key_precedence.h` |
| `gen-keybind-actions` | `ck2keybind/gen/bindings.csv`, `ck2keybind/gen/engine-actions.csv` | `ck2keybind/src/ck2keybind_action_table.h` |
| `import-ck2al-names` | ck2net tables (members, native-keys, vtable-classes, key-dispatch, scope-links), `ledger.csv`, `globals.csv`, `names.csv` | `ck2al/gen/names.csv` (`--check` drift and validation gate) |
| `ck2al-generate` | `ck2al/gen/{function-index,globals,ledger,names}.csv`, `vtable-classes.csv`, `CK2game.exe` | `ck2al-3-3-3-0.bin`, the views under `ck2al/gen/out` (`ck2al-3-3-3-0.csv`, `ck2al-manifest.csv`, `ck2al-data.csv`, `ck2al-index.md`), ledger |

`gen-base-types` lives in `GenBaseTypesModel.cs`, `GenBaseTypesRules.cs` and
`GenBaseTypesRender.cs`; `import-base-members` in `ImportBaseMembersSources.cs`,
`ImportBaseMembersRows.cs` and `ImportBaseMembersOutput.cs`; `gen-keybind-actions`
in `GenKeybindActions.cs` and `GuiBindingsCensus.cs` (all under
`tools/Ck2se/Tools/`).

`gen-keybind-actions` folds declarations by exact `(element name, property)`:
the action id is `<element>.<property>`, the `group` is the shared declaration
window path (`window_path`, else `container` for `eu3dialogtype` rows) or
`"multiple"`, the default chord is the most frequent bound chord with ties in
census order, and divergent groups keep each declaration's own chord. Keyboard
input is canonicalized to the keybind chord grammar (`ESCAPE`, `V`, `SHIFT+V`,
`PAGE_UP`, `SHIFT+SLASH`, ...); malformed keys fail the generator, and
case-colliding ids are refused because the live element-name lookup is
case-insensitive. The same command's refresh mode rebuilds `bindings.csv` read-only
from `<game>/interface/*.gui`:

```
gen-keybind-actions --refresh --game "<CK2 install folder>" [--out <csv>] [--check]
```

Derived censuses: `factory-arms.csv` (`factory`, `token_id`, `overwrites`)
records per factory arm whether the arm block writes a derived vtable (trigger
855 cases, 111 overwrite; effect 486, 124; 1341 rows, 235 overwrite arms).
`gen-override-table` emits 1261 keys: 1007 resolved, 254 unbound, with 111
trigger and 86 effect overwritten arms omitted. `writer-bodies.csv` records the
locator path and line count of the eight writer bodies `gen-native-keys` cites;
`--coverage` checks each cited line exists.

Gates: `check-base-coverage` (no writes) fails when a key or field has neither a
Base member nor a reasoned exemption row; `gen-native-keys --coverage` enforces
the native-key rules; `gen-base-types --coverage` checks every event/decision
census key has a manifest row.

## Regenerating

Build once, then run the DLL from the repository root:

```
dotnet build tools/Ck2se/Tools -c Release
dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll <command>
```

Regenerate in this order: `import-base-members`, `gen-native-keys`,
`gen-base-types`, `gen-content`, `gen-abi`, `gen-scope-links`,
`gen-override-table`, `gen-key-precedence`, `gen-keybind-actions`.
`import-base-members` writes the
manifests `gen-native-keys` and `gen-base-types` read; `gen-native-keys` writes
the file `gen-base-types` reads. `gen-base-types --scaffold` creates a missing
hand partial (`<Base>.cs`) once; every other generated file is rewritten
wholesale. Do not edit generated files by hand.

Check every gate: `gen-abi --check`, `gen-scope-links --check`,
`gen-override-table --check`, `gen-key-precedence --check`,
`gen-keybind-actions --check`, `gen-content --check`,
`import-base-members --check`, `gen-base-types --check --coverage`,
`gen-native-keys --check --coverage`, `check-base-coverage`.

CK2AL is game-required (`--exe` or `CK2_GAME_EXE`): edit `ck2al/gen/names.csv`
(verify with `import-ck2al-names --check`), then regenerate with
`ck2al-generate --exe <CK2game.exe>` (`--check` for the gate) and run
`ck2al-ledger-test <CK2game.exe>`. Tool tests: `dotnet run --project
tools/Ck2se/ToolsTests -c Release`. `ck2se build` runs the same generator gates
before compiling; `ck2se test` runs the tool tests and the publication gate.
