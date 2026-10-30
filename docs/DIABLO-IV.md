<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Stretch target: Diablo IV through Battle.net

## Goal

Run John's owned Windows Diablo IV on native AArch64 AROS through Wine and an
open CPU/graphics translation stack. [jonx/D4Mac](https://github.com/jonx/D4Mac)
is the macOS reference for dependency discovery and comparison.

D4Mac is a SwiftUI launcher around Wine and graphics translation components;
it is not a native ARM64 port of Diablo IV. Its README reports Wine 11.0,
GPTK 3.0 for 64-bit D3D, DXMT for the 32-bit Battle.net CEF path, and MoltenVK.
Those are reference-project claims, not independently reproduced evidence.
The exact inspected revision is in [the source lock](../sources.lock.json).

## What to investigate from D4Mac

- Battle.net's process tree, bitness and embedded-browser requirements. Include
  32-bit support in the dependency audit even if the game itself is x64.
- Prefix preparation, DLL overrides, fonts, FreeType/GnuTLS, VC++ dependencies,
  installation/import behavior, path handling and launcher restart logic.
- The reported FindNextFileNameW export fix: locate the actual Wine patch and
  test the required semantics. An exported stub is not proof of correctness.
- The reported synchronization setting and download/gameplay hangs: reproduce
  with minimal tests before copying a workaround into AROS.
- Launch handoff and independent child lifetime after the launcher exits.
- Shader cache persistence, first-launch behavior and reproducible diagnostics.

D4Mac's README reports a successful 3.1.0.72698 run and substantial memory
requirements; treat both as historical observations. Record the actual client
build, server requirements, disk footprint and peak memory for each future run.
Do not turn its inconsistent installation-size estimates into capacity promises.

## Replacement map

| macOS reference component | AROS direction |
|---|---|
| SwiftUI launcher | Small native AROS launcher/CLI after runtime qualification |
| Wine macOS host backend | wine-aros |
| Rosetta execution environment | Selected open x86/x64 translator |
| GPTK / D3DMetal | vkd3d-proton for D3D12; evaluate DXVK for other paths |
| DXMT / Metal for launcher graphics | Qualified Wine/DXVK path, including required 32-bit modules |
| MoltenVK / Metal | Native AROS Vulkan/Mesa |
| macOS installation and signing | AROS package/runtime lifecycle |

No dependency on Apple proprietary runtime redistribution is assumed. D4Mac's
MIT license covers its launcher, not the bundled runtime. Preserve individual
licenses for any code actually reused; no game files, credentials, authentication
tokens or private Wine prefixes belong in source control.

## Acceptance ladder

1. **Dependency record:** actual PE architectures, imported APIs, CPU features,
   D3D/Vulkan requirements, launcher dependencies and memory/storage budget.
2. **Launcher:** install/import using user-owned files, render the login UI,
   authenticate with the user, download/update and restart without corruption.
3. **Game initialization:** resolve imports, initialize graphics, reach the menu,
   select a character and enter the world. Menu-only success is not playable.
4. **Gameplay:** proposed threshold is 30 continuous minutes at 1280x720 Low,
   median at least 30 FPS and 99th-percentile frame time at most 100 ms after
   warmup, with working input, audio, combat, area transitions and logout.
   Record cold shader compilation separately. These are targets to validate
   against selected hardware, not predicted performance.
5. **Repeatability:** three launches including a fresh prefix where practical,
   clean shutdown, persistent settings/cache, reconnect behavior and resource
   measurements showing no unbounded growth or system instability.

Record game/launcher/runtime versions, scene, resolution/settings, frametimes,
peak committed memory, storage and cache state, failures and clean teardown.
Use reproducible instrumentation and an independent debugger. macOS performance
can inform expectations but is not AROS acceptance.

An online-service incompatibility, required unsupported driver, or unavailable
CPU/GPU feature is a blocker to classify. No authentication or anti-cheat bypass
is in scope. The target does not justify weakening the foundational gates.
