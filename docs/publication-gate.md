# Publication gate

`tools/publication-gate` (.NET 10, no external packages) scans every tracked
file for content that must not be published.

## Usage

    dotnet run --project tools/publication-gate -c Release -- --root .

- `--root <dir>`: repository root (default: current directory); files come from
  `git ls-files -z`, so untracked files and build output are never scanned.
- `--allowlist <file>`: default `tools/publication-gate/allowlist.txt`.
- `--artifact <dir|zip>`: scan a directory tree or `.zip` instead of tracked
  files, with the same patterns and allowlist; binary files are skipped by
  extension or NUL byte. This is the check `ck2se package`, `release` and
  `verify-artifacts` run.
- `--self-test`: in-memory test cases only; `--help` / `-h`: usage.

Files with known binary extensions or a NUL byte are skipped; the allowlist file
itself is never scanned.

## Output and exit codes

Each unallowlisted hit prints `path:line:pattern-id: matched-text`, sorted by
path and line (whitespace collapsed; matches over 120 characters truncated with
`...`), followed by a per-pattern summary. Exit `0` clean, `1` unallowlisted
hits, `2` usage or configuration error (including a malformed allowlist or a
failed `git ls-files`).

## Patterns

Patterns are data in `Patterns.cs`: id, one-line description and a compiled regex
(case sensitivity set per regex).

- `machine-path`, `machine-name`: absolute user profile, dev drive, Steam
  library, personal Documents or HIP mod paths; personal hostname. Generic
  environment-variable paths and generated bracketed keys are ignored.
- `owner-name`, `worker-name`: the owner handle used as author, owner, actor or
  possessive (quoted values on unrelated keys, the game's interface-definition
  extension, lower-case UI namespace and uppercase UI prose are allowed);
  internal persona names as capitalized tokens.
- `personal-email`, `card-id`: personal email addresses (third-party copyright
  contacts on their own domains allowed); internal work-item ids.
- `process-tracker`, `process-tracker-cli`, `process-mode`, `process-worker`,
  `process-card`, `process-coordination`, `process-run-date`: issue-tracker and
  development-process terms; worker-thread, worker-variable and common English
  senses are allowed.
- `unshipped-path`, `unshipped-mod`, `unshipped-tool`: an unshipped working
  directory or notes tree (needs a trailing slash/backslash, so `app+0x001`
  offsets pass); an unshipped sample mod/pack; an unshipped development tool.
- `save-name`, `api-key`: dated personal save names (undated test names allowed);
  API key or private key material (token prefixes, bearer tokens, key assignments,
  PEM markers).
- `decompiled-marker`: `FUN_`, `sub_`, `DAT_`, `LAB_`, `PTR_` names and `0x14`
  image addresses - `--artifact` scans only; tracked docs may cite addresses.

## Allowlist

`tools/publication-gate/allowlist.txt` holds entries of the form:

    pattern-id | path-glob | reason

Blank lines and lines starting with `#` are comments. A missing or empty reason,
an unknown pattern id or a malformed line is an error (exit 2). Paths are
repository-relative with forward slashes; `*` matches within one path segment,
`**` across segments and `?` one character. Fix the content first; allowlist only
genuine third-party, generated or fixture matches with a concrete reason, and
keep `allowlist.txt` to such justified entries.
