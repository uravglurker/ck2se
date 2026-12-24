# CK2SE @VERSION@

## Highlights

- First public release: CK2SE launcher and plugin loader, CK2AL address library, the CK2NET C# mod runtime and the Port 1066 local HTTP API.
- Run `CK2SE.exe` from your Crusader Kings II folder; the archive ships the runtime files only, with no mods or sample content.
- Windows x64 and Crusader Kings II 3.3.3 (Steam) are required.

## Artifacts

- `ck2se-@VERSION@.zip` - complete release package (CK2SE.exe, CK2SE.dll, ck2al-3-3-3-0.bin, plugins/, README, LICENSE, NOTICE, SHA256SUMS)
- `ck2se-@VERSION@.zip.sha256` - SHA-256 of the archive in `sha256sum` format

Archive SHA-256: `@SHA256@`

## Verify

```
Get-FileHash @ZIP@ -Algorithm SHA256
# compare with @ZIP@.sha256, then extract the archive and run:
sha256sum -c SHA256SUMS
```

## Install

The archive holds one top-level `ck2se-@VERSION@/` folder with the runtime
files at its root (`CK2SE.exe`, `CK2SE.dll`, `ck2al-3-3-3-0.bin`, `plugins\`)
plus `README.md`, `LICENSE`, `NOTICE` and `SHA256SUMS`; there is no bundled
`mods\` folder or `runtime\` prefix folder. See the README inside the archive
and `docs/build.md` in the repository for the exact layout and launcher
options.

## Compatibility

- Crusader Kings II 3.3.3 (Windows x64)
- CK2SE plugin ABI and CK2NET host ABI table versions are listed in the
  repository release documentation; the release version above does not change
  either contract.

## Notes

- CK2SE is a work in progress; see the README for the disclaimer, licence and installation details.
- Do not use untrusted DLL mods: plugins run arbitrary native and managed code.
