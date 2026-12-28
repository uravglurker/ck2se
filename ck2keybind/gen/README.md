# Keybind census inputs

`bindings.csv` is the shortcut census of the Crusader Kings II 3.3.3 game
interface. It is derived from the game's `interface/*.gui` files; the game
files are not redistributed. Columns: `source`, `file`, `window`,
`window_path`, `container`, `element`, `element_type`, `property`, `key`,
`bound`, `line`. Rows keep the scan order (file, then declaration line).
`key` is the raw `.gui` shortcut string; an empty `key` with `bound = no` is an
explicitly unbound shortcut.

Regenerate it read-only from a CK2 3.3.3 install:

```
dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-keybind-actions --refresh --game "<CK2 install folder>"
```

Add `--check` to compare the regenerated rows with this file without writing.
The refresh reads only `<game>/interface/*.gui` and never writes into the game
folder.

`engine-actions.csv` holds the fixed engine action rows (`id`, `label`, `kind`,
`default_chord`). The generator combines both inputs into
`ck2keybind/src/ck2keybind_action_table.h`; see `docs/generators.md`.
