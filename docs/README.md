# Documentation

Start with the root [README.md](../README.md) for install and the overview;
contribution rules are in [CONTRIBUTING.md](../CONTRIBUTING.md).

Reading path for a new reader:

1. Install and run: root [README.md](../README.md).
2. C# mod: [ck2net-templates.md](ck2net-templates.md), the worked [Hearthlight
   sample](samples/hearthlight.md), the [CK2NET Verify sample](samples/ck2net_verify.md),
   then the [C# API](ck2net.md).
3. Native plugin: [plugins/wasd-pan.md](plugins/wasd-pan.md).
4. Build and test: [build.md](build.md), then [testing.md](testing.md).
5. Reference tables below.

## Guides

| Document | Contents |
| --- | --- |
| [build.md](build.md) | Build entrypoint, requirements, verbs, configuration, output layout and solution notes |
| [ck2net-templates.md](ck2net-templates.md) | C# mod scaffold `ck2se new-mod`, `mod.cmd`, build config keys and `dotnet new` |
| [ck2net.md](ck2net.md) | C# mod API manual: scopes, registry, content, keys, threading, HTTP routes |
| [testing.md](testing.md) | Testing against a running game: launch, tiers, route map, verification recipes, logs |
| [samples/hearthlight.md](samples/hearthlight.md) | Worked C# sample mod: feature map, build/test, script keys |
| [samples/ck2net_verify.md](samples/ck2net_verify.md) | Verification sample mod: probe registry, HTTP routes, traits and character modifier probes |
| [plugins/wasd-pan.md](plugins/wasd-pan.md) | Native plugin tutorial and the `wasd_pan` example |
| [plugins/enginefixes.md](plugins/enginefixes.md) | EngineFixes plugin: high-DPI mode, resizable windowed window, config file keys, defaults, log lines and build target |
| [ck2ui/README.md](../ck2ui/README.md) | CK2UI module: pinned WebView2 SDK build, flat host ABI, browser capture/render path and module limits |
| [ck2keybind/README.md](../ck2keybind/README.md) | CK2KEYBIND module: action table, chord grammar, overrides and persistence, flat host ABI, custom actions |

## Reference

| Document | Contents |
| --- | --- |
| [ck2se.md](ck2se.md) | CK2SE core reference: launcher, hook engine, plugin ABI and discovery, diagnostics |
| [user-data.md](user-data.md) | User data layout: `<CK2 user dir>\ck2se\{config,logs,cache}` and which component writes where |
| [ck2al.md](ck2al.md) | CK2AL address library: files, byte layout, id policy, resolver contract, tests |
| [ck2net-http.md](ck2net-http.md) | HTTP API contract: route registration, game-thread dispatch and the `/game/*` route reference |
| [ck2net-webui.md](ck2net-webui.md) | Web UI API contract: views, placement helpers, anchors, z-order, input, bridge and assets |
| [ABI.md](ABI.md) | Generated CK2NET native/managed host ABI contract |
| [generators.md](generators.md) | Generator commands, tracked inputs and data layout, gates, regeneration order |
| [releasing.md](releasing.md) | Version sources, bump/tag procedure, release workflow, artifact rules |
| [publication-gate.md](publication-gate.md) | Publication gate usage, output, patterns and allowlist |
