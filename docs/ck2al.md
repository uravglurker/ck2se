# CK2AL - the CK2 address library

CK2AL maps stable integer ids to addresses inside the pinned Crusader Kings II
3.3.3 executable: a plugin asks for an id and gets `module base + RVA` instead of
hardcoding an engine address. The derived data ships with the repository and a
frozen ledger records every id ever published. Game build and fingerprint are
owned by [ck2se.md](ck2se.md#supported-game-build); generator inputs and order
are in [generators.md](generators.md); build and test tiers are in
[build.md](build.md) and [testing.md](testing.md).

## Layout

| Path | Role |
| --- | --- |
| `ck2al/include/ck2al.hpp` | Header-only resolver (`CK2AL::Library`, `CK2AL::Initialise`, `CK2AL::GetAddress`, `ID(id)`). Verifies the file header, the host executable's SHA-256 and PE fingerprint; refuses unknown ids instead of guessing. |
| `ck2al/dist/ck2al-3-3-3-0.bin` | The shipped address library for CK2 3.3.3. |
| `ck2al/gen/ledger.csv` | Frozen, append-only id assignment: `id,band,kind,symbol,address` (five columns). |
| `ck2al/gen/names.csv` | Curated names keyed by id: `id,address,name,role,owner,keyword,type,params,signature,summary,source,confidence,provenance`. The single curated input for canonical names and metadata. |
| `ck2al/gen/globals.csv` | Hand-curated named data symbols (global cells, registries, one `code` row). |
| `ck2al/gen/function-index.csv` | Function census for the pinned executable: entry address, symbol, size, section, kind flags. |
| `gen/out` | Generated views: `ck2al-3-3-3-0.csv` (`id,offset` with RVA), `ck2al-manifest.csv` (`id,entry,rva,best_name,source,kind,size,tu,section,role,owner,keyword,type,params,signature,summary,provenance,confidence`), `ck2al-data.csv` (`id,address,rva,name,kind,source,role,owner,keyword,type,params,signature,summary,provenance,confidence`) and the human-readable `ck2al-index.md`. |
| `gen/test/resolve_test.cpp` | Native resolver test (CMake target `ck2al_resolve_test`). |
| `../tools/Ck2se/Tools` | .NET console tool: `ck2al-generate` and its `--check` gate; `ck2al-ledger-test`; `import-ck2al-names` (names.csv drift and validation helper). |

The vtable census the generator reads is the shared engine census
`ck2net/gen/census/vtable-classes.csv`.

## Generator

`ck2al-generate` reads `ck2al/gen/function-index.csv` (91,616 functions),
`ck2net/gen/census/vtable-classes.csv` (2,245 distinct vtables),
`ck2al/gen/globals.csv` (25 globals and one `code` body), `ck2al/gen/ledger.csv`,
`ck2al/gen/names.csv` (12,805 documented ids) and the CK2 3.3.3 `CK2game.exe`
(`--exe` or `CK2_GAME_EXE`, read-only) for the PE header, image base, SHA-256 and
PE fingerprint. It writes `ck2al/dist/ck2al-3-3-3-0.bin`, the three CSV views
and `ck2al-index.md` under `ck2al/gen/out`, and the rewritten ledger (six outputs
in all); `--check` compares all six outputs byte-for-byte and writes nothing.
`--init-ledger` publishes a first assignment and refuses when a ledger exists.
Output is deterministic: rows sorted by address, ids from the ledger, stamp from
the executable bytes. `best_name` is the canonical name from `names.csv` when the
id has one, else the symbol from the inputs; for a vtable without a curated name
that is its class name, else its `vtable_label`, else `vtable_0x<address>`; `size`
is `slot_count * 8`. `source` is the name provenance token from `names.csv` for a
documented id, else the input provenance (a global's source note, the vtable
census path).

## Curated names

`ck2al/gen/names.csv` is the single curated source for names and metadata; the
generator reads no other naming input. Each row is keyed by CK2AL id and an
address that must equal the ledger row. The `name` is the canonical symbol;
`role` is one of `field`, `effect`, `trigger`, `command`, `dispatch`, `engine`,
`vtable`, `global`, `code` or empty; `owner` is the owning class or entity;
`keyword` is a `|`-separated script key list; `type`, `params` and `signature`
describe the C# or engine call shape; `summary` is one line of plain prose;
`source` is a `|`-joined token list (`ck2net-*`, `kb-*`, `findings`,
`ck2al-globals`, `curated`); `confidence` is 0.00-1.00; `provenance` is a
`0xADDR#Lx-Ly` or `0xADDR` locator. Rows with an empty `name` are intentional:
they carry metadata for a documented id whose name collides or is left on its
existing symbol.

The generator validates the file fail-closed before writing anything: exact
13-column header; rows strictly ascending by id; every id exists in the ledger
and the address matches it; a name matches `^[A-Za-z_~][A-Za-z0-9_:.]*$` and
does not start `FUN_`, `DAT_`, `PTR_`, `sub_`, `LAB_` or `Unwind@`; non-empty
names are unique case-sensitively across the ledger; `summary` is at most 160
printable ASCII characters and `signature` at most 200, `type` 100 and `params`
200, with banned tokens refused (artifact provenance markers, unshipped notes
paths, internal `ck2-` identifiers, synthetic symbol prefixes `FUN_`, `DAT_`,
`PTR_`, `sub_`, `LAB_`, `Unwind@`, image addresses, claim references and
smoke-test wording); roles, keywords, source tokens, confidence
and provenance must be well formed. A curated name that disagrees with
`globals.csv` or a vtable `class_name` for the same id is an error.

**Rename policy.** A curated name is applied to the ledger symbol in place
through the generator's rename machinery: the id, band, kind and address never
move, the run prints `[ck2al] rename id ... at 0x...: old -> new`, and the
ledger row is rewritten. Removing a name from `names.csv` reverts the symbol in
place the same way. The ledger stays at five columns and the `.bin` bytes do not
change. The manifest and data views append `role,owner,keyword,type,params,
signature,summary,provenance,confidence` after their existing columns, so
existing consumers still read the original leading columns.

`ck2al-index.md` under `ck2al/gen/out` is the human-readable index: documented
rows grouped by kind and role with columns `id | address | signature | name |
keyword | owner | summary | source | confidence`, followed by the anonymous
count per kind. It is one of the `--check` outputs.

## Byte layout

Little-endian; the header is exactly **102 bytes**, records start at offset 102.

| Offset | Size | Field |
| ---: | ---: | --- |
| 0 | 6 | magic `43 4B 32 41 4C 00` = `"CK2AL\0"` |
| 6 | 4 | format version, `2` (an unknown value is refused) |
| 10 | 16 | game version, four `uint32`: `3, 3, 3, 0` |
| 26 | 4 | pointer size, `8` |
| 30 | 8 | image base `0x140000000` (read from the PE header) |
| 38 | 4 | address count `93887` (91,616 functions + 2,271 data symbols) |
| 42 | 32 | SHA-256 of the host executable's bytes |
| 74 | 4 | host executable size `24236024` |
| 78 | 24 | PE build fingerprint, six `uint32`: machine `0x8664`, link timestamp `1632246590`, image size `0x1918000`, checksum `0x1721B89`, entry RVA `0xDC4990`, 10 sections |
| 102 | ... | records |

Each record is an unsigned LEB128 `id_delta` = `id - previous_id` (from 0), then
by band: a **function id** (`id < 200000`) followed by an unsigned LEB128
`rva_delta` (from 0; non-negative because function ids ascend by RVA), or a
**data id** (`id >= 200000`) followed by the absolute RVA as a little-endian
`uint32` (data RVAs may descend). LEB128 is 7 value bits per byte, high bit set
when another byte follows. Ids strictly ascend and the record stream must consume
the file exactly. For the pinned build: 93,887 records, 216,621 record bytes
packed from 1,502,192 bytes of raw 16-byte pairs, binary length 216,723 bytes,
SHA-256 `3937b8ba295ffb4f0877d203819bca6658edb024a7381ae7933060336a1a21b9`.

## Ids and policy

An id is a permanent name for a symbol at an address. The ledger is append-only:

- Function ids (`1..199999`) were assigned once by ascending entry address of
  the first publication and are appended only above the highest function id
  issued (this build `1..91616`). Data ids start at `200000` and cover vtables,
  globals and the one `code` row (`200000..202270`).
- An existing id keeps its address and band. A symbol or kind at a frozen
  address may be corrected in place (better name or reclassification); the
  generator rewrites that row and reports `rename` / `rekind`.
- A published row the current inputs do not produce fails generation: a symbol
  that moved fails with both addresses and the id it would take; a row that
  changed band, a duplicate or an ambiguous symbol fails. Moving an id is a
  build-level decision, never a regeneration side effect.
- A new symbol takes the next free id in its band, whatever its address. New
  function ids are assigned in entry order and must keep function RVAs
  ascending; a function below the last published one is refused. Data ids have
  no ordering constraint.

**The band is the encoding; `kind` is the label.** `CK2AL::IsFunctionId(id)` is
`1 <= id < 200000` and `CK2AL::IsDataId(id)` is `id >= 200000`. A code body
below the last published function cannot take a function id, so it is published
in the absolute-RVA band with `kind = code`: `record_is_player_flag` at
`0x140B26090` is id `202269`. A data row may not duplicate a function address;
`0x140AB6590`, `0x140544C50` and `0x14054FC60` are function ids `18601`, `9909`
and `10158`.

A future game build would be diffed, not regenerated: match by RVA
neighbourhood, call-graph shape and string/data cross-references, keep old ids
and append new ones. An id is never reused or retired.

## What is in the library

Every row of `ck2al/gen/function-index.csv`, stubs included. `kind` order: a name
starting `Unwind@` is `seh_unwind`; else an external import is `import_stub`;
else a thunk is `thunk`; else `function`. Counts: `function` 30,704, `thunk` 127,
`import_stub` 37, `seh_unwind` 60,748. Data ids (`>= 200000`) cover `vtable` 2,245
(from the shared census), `global` 25 and `code` 1.

A vtable row compares an object's vtable pointer or hooks a slot by
`table + offset`; a global row reads or patches engine state. A data id resolves
to the **slot**, not a live object: `world_pointer`, `empty_title_cell` and
`title_pool` hold 0 until the engine constructs them, so check non-null after
resolving instead of caching. `globals.csv` rows need an in-image address and a
provenance note; a missing `source` cell defaults to `undefined`.

All derived data is for CK2 3.3.3.0 and comes only from the tracked inputs and
the ledger. The binary header embeds host size, SHA-256 and six PE fields, so it
identifies the exact executable it was built for; source notes name the
justifying function or label and carry no paths outside this repository.

## Resolver contract

`CK2AL::Library::LoadFromFile(bin, module_base, host_exe_path)` re-hashes the
host executable itself, so no caller supplies a stamp it did not measure.
`LoadFromMemory` loads the same format from memory. Both clear the previous table
at entry, so a failed reload leaves no ids; every lookup then returns 0.

| Check | Status |
| --- | --- |
| library unreadable / shorter than 102 bytes | `FileOpenFailed` / `FileTooSmall` |
| magic, version, pointer size, image base, count, module base | `BadMagic` / `BadFormatVersion` / `BadPointerSize` / `BadImageBase` / `BadAddressCount` / `BadModuleBase` |
| host unreadable, wrong size, wrong SHA-256 | `HostOpenFailed` / `HostSizeMismatch` / `HostHashMismatch` |
| truncated varint, zero id delta, overflowing delta/id, trailing bytes | `CorruptRecords` |

`GetAddress(id)` is `module_base + rva`, or 0 for an unknown id or unloaded
library; there is no nearest-id fallback. `TryGetRva(id, rva)` gives the RVA;
`IsReady`, `status`, `error`, `count`, `image_base`, `module_base`, `build`,
`game_version` and `pe_fingerprint` expose the loaded state. `CK2AL::Initialise`
loads the process-global library, `CK2AL::GetAddress(id)` reads it and
`ID(n).address()` is the terse form; load it once before another thread uses it.
The caller passes the runtime module base (`GetModuleHandleW(nullptr)`), which
handles ASLR. The `game_version` fields are informational; CK2SE checks they
equal `3.3.3.0` and disables itself on another declared version.

## Regenerating and checking

Regeneration and its tests need the .NET 10 SDK and a real CK2 3.3.3
`CK2game.exe`; there is no game-free mode.

```
dotnet build tools/Ck2se/Tools -c Release
dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll ck2al-generate --exe "<path to CK2game.exe>"
dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll ck2al-generate --exe "<path to CK2game.exe>" --check
```

`--exe` is required (or `CK2_GAME_EXE`). Other flags: `--index`, `--vtables`,
`--globals`, `--ledger`, `--names`, `--out`, `--init-ledger`; see
`ck2al-generate --help`. `--names` defaults to `ck2al/gen/names.csv`. `--check`
writes nothing, recomputes the binary, the three CSV views, `ck2al-index.md` and
the ledger in memory and exits 0 when all six match, else 1 naming the first
mismatch. `import-ck2al-names --check` verifies that `names.csv`'s mechanical
columns still match the shipped ck2net tables and its own validation rules.

## Tests

Both tiers are game-required and hash the given executable; a missing or wrong
one is refused, not skipped. The root verb runs every CK2AL check as Tier B:

```
ck2se test --game "<path to CK2game.exe>"
```

It runs the resolver test against the shipped binary and ledger, the ledger test
and the generator `--check`; the executable is read-only and never launched.

- Resolver test expects `RESULT: PASS`: known function, vtable, global and code
  ids, out-of-band ids, tampered hash and format-version refusals, and a
  synthetic format-2 library with descending data RVAs. Direct:
  `ck2al_resolve_test <ck2al-3-3-3-0.bin> <CK2game.exe> [tampered.bin] [ledger.csv]`
  (exits 2 and prints usage without the executable).
- Ledger test copies the tracked inputs, `names.csv` included, into a temporary
  tree and drives the generator over append, rename, re-kind, move refusal,
  duplicate-label refusal, curated rename and revert in place, duplicate-name /
  unknown-id / address-mismatch / summary-signature refusals, manifest and data
  column assertions, the index and byte-identical reruns; expects
  `ledger test: N check(s), 0 failure(s)`.
  Direct: `ck2al-ledger-test "<path to CK2game.exe>"` (or `CK2_GAME_EXE`).
- Generator check expects `check OK: 6 committed outputs match this generation`.
