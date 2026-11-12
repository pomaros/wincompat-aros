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

## Self-contained application profile

Deliver a versioned Diablo IV/Battle.net profile with a native launcher, a
qualified Wine/translator/graphics combination, and a dedicated prefix. Bundle
or explicitly provision the complete permitted dependency closure. The user
workflow is install, sign in, import/install the owned game, and play; it must
not require manually assembling DLL overrides and environment variables.

The profile manifest records runtime commits and patch hashes, per-bitness
DLL providers, native library dependencies, prerequisite versions and hashes,
fonts, environment, registry/configuration changes, prefix schema, shader-cache
ownership and required OS capabilities. Keep writable game/prefix/cache state
separate from replaceable runtime files. Upgrade with a checked migration and
rollback path; reject unknown runtime combinations and report missing required
components before launching. Validate actual installed components rather than
trusting a success-marker file alone.

Use one qualified combination to reduce the product test matrix. Preserve the
shared generic OS/runtime architecture: application profiles cannot substitute
for memory isolation, exception delivery or correct synchronization.

### Inspected recipe and portability disposition

Evidence below is from the locked jonx/D4Mac source, specifically
[WineProcess and Battle.net launch](https://github.com/jonx/D4Mac/blob/0b5dc10cd3f74696a90e7b8dcee85fdc3c890751/Sources/D4Mac/BNetLauncher.swift),
[prefix preparation](https://github.com/jonx/D4Mac/blob/0b5dc10cd3f74696a90e7b8dcee85fdc3c890751/Sources/D4Mac/BottleManager.swift)
and its
[component inventory](https://github.com/jonx/D4Mac/blob/0b5dc10cd3f74696a90e7b8dcee85fdc3c890751/THIRD_PARTY_LICENSES.md).
Comments describe intended effects; only future runtime tests can establish
which settings our port needs. The upstream project's
[license inventory](https://github.com/MichaelLod/D4Mac/blob/main/THIRD_PARTY_LICENSES.md)
is a separate moving reference, not a replacement for the locked fork.

| Observed configuration | AROS disposition |
|---|---|
| CrossOver 26.1-derived Wine 11.0 | Locate the exact corresponding source and compare needed patches; stock Wine 11.0 is an inspection baseline, not an equivalent runtime |
| WINE_SIMULATE_WRITECOPY=1, described as CrossOver hack 22996 | Inspect loader/virtual-memory changes and reproduce the CEF failure; an environment variable alone adds no capability |
| WINEMSYNC=0 and WINEESYNC=0 by default | Use correct server-mediated waits as the initial reference; evaluate AROS optimization with tests rather than copying the macOS failure explanation |
| Dedicated WINEPREFIX; winemenubuilder.exe, mscoree and mshtml disabled | Candidate application-profile settings; verify installer and launcher behavior |
| wineboot initialization, font deployment, x86 and x64 VC++ installers | Reuse the setup sequence concept; qualify both architectures and each dependency's install state |
| --in-process-gpu and --use-gl=swiftshader | Candidate CEF launch settings; measure actual renderer and graphics calls rather than inferring that no GPU backend is needed |
| WINE_LARGE_ADDRESS_AWARE=1 and WINE_HEAP_ZERO_MEMORY=1 | Locate the implementation in the selected Wine build and test necessity and memory impact |
| ROSETTA_ADVERTISE_AVX=1 | Replace with truthful translator CPU-feature support; never advertise instructions we cannot execute |
| DOTNET_EnableWriteXorExecute=0 | Investigate whether it is consumed; do not weaken AROS executable-memory policy merely to reproduce a macOS recipe |
| CX_* D3DMetal paths, DYLD_FALLBACK_LIBRARY_PATH, Metal HUD and D3DM_* GPU identity | macOS/backend-specific; replace with AROS loader and Vulkan configuration, truthful capabilities and native diagnostics |
| Prefix-scoped wineserver termination and Battle.net configuration seeding | Validate child lifetime and first-login flow; avoid importing unrelated prefix/user state |
| Bundled FreeType/GnuTLS dependency chain | Build/provision the dependency closure for the chosen AROS host ABI; macOS dylibs cannot be copied as native providers |
| Source Han Sans and other font prerequisites | Record the selected font files and notices; distinguish reusable font data from OS-specific libraries |

DXMT and D3DMetal supply different bitness/graphics paths in the reference
bundle. MoltenVK is described as an optional Vulkan fallback, not a mandatory
link between D3DMetal and the GPU. The AROS profile substitutes native Vulkan
providers and qualifies each path separately. Redistribution decisions use the
actual component terms, not the launcher's MIT license alone.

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

### Installation observation

Before a download, verify the selected Wine/controller/kernel identities and
large-file behavior through Wine. Check the actual guest filesystem's per-file
limit rather than relying on Wine's reported filesystem name. Check both guest
free space and the host volume backing the sparse VM disk, including room for
staging and logs. A small past-EOF read is not a large-write qualification.

Set explicit bounds covering the whole attempt on the VM, session runner,
client wrapper and diagnostic relay. Record them with the run artifacts: an
expired harness must be distinguishable from an application crash.

Use `tools/observe-bnet.py` for timestamped CEF responses, independent QMP
screenshots, host free-space samples and controller logs copied to the host.
Controller file failures include operation, offset, count and native/Linux
error codes; the observer preserves event logs on a new failure. Deploy
`install-snapshot32.exe` from `tests/linux/win-install-snapshot.c` and use the
observer's `--install` option to retain guest space and bounded Agent log tails
alongside these samples. Use `--out` with a fresh directory on the Mac's internal
disk to keep this evidence accessible if the external VM disk disconnects.
This reserves the runner's auxiliary slot. Preserve Agent
logs across client restarts, and treat counter resets as phase changes rather
than negative download rates. Observe resume behavior before treating downloaded
data as reusable.

On a failure, retain the last progress sample, controller/Wine/Agent logs,
serial output, screenshot and exact process identities before restarting.
Inspect an unresponsive guest through the independent debugger. The periodic
host copies bound evidence loss; an abrupt crash can still lose the interval
since the last copy. Avoid high-volume syscall/HTTP-body tracing during the
download unless a specific failure calls for it.

For a loading animation, `tools/observe-bnet-display.py --seconds 210 --out
FRESH_HOST_DIRECTORY` samples the framebuffer without input or injected
JavaScript. Its center rectangle follows the loading spinner. A controller
with the display-frame ring also records received/drawn timestamps and the
served-handler admission delay. Match the visual phase and window identity
before interpreting gaps: unchanged static content is not a low frame rate.
QMP sampling is diagnostic and can perturb timing.

`tools/observe-bnet-network.py --out FRESH_INTERNAL_DIRECTORY` enables Network and Runtime on one connection
per target. It retains statuses, request timing, failure codes, exception
classes and classified console errors, excluding raw error values, headers,
bodies and URL queries. Browser timestamps distinguish cached console history
from new errors. Use first-load evidence as well as a successful reload when
checking content/authentication deadlines.

For a local authentication bridge delay, `tools/trace-bnet-auth.py --seconds 90
--reload-product --out FRESH_HOST_DIRECTORY` records routing metadata in the
root and Diablo webviews. It observes the mutable native service behind the
nonextensible facade and the emitter before existing handlers. Original
arguments, callback identities and return values are preserved; token data is
never read. The optional reload is one recorded action. Future-document hooks
and their notifications share one persistent DevTools session per target.
Wrappers expire after120seconds and explicit cleanup acknowledgements are
retained. A timed-out cleanup may execute later; verify stopped state rather
than claiming failure or replaying mutations. Correlation uses message type,
source and target without a request ID. Compare clock domains before attributing
precise cross-renderer delay. HOST tool controls live in
`tests/test-bnet-auth-trace.cjs`; they do not establish application acceptance.
The capture pairs a controlled console timestamp with Date.now/performance.now
in each renderer to record the clock-domain offset.

For the recognized CEF108 allocator/loader inversion, the Python lab session
API accepts cef_mem_reset=True with a Wine build containing Linux patch0013.
Require the actual-process AROS_CEF selection marker
and the matching ntdll identity. The diagnostic changes mapped data before CEF
initializers; it leaves vendor DLLs intact. File deployment receipts alone do
not prove the loaded variant, because vendor files can be replaced during a run.
The independent qt_timer_yield=True session option requires Wine Linux
patch0014 and an actual AROS_QT selection marker. It applies the source-bound
Qt timer-loop correction before module initialization through Wine protection
and cache-invalidation APIs. Require both markers for a combined trial;
component controls and successful selection are separate from startup speed,
visible-error and reload acceptance. Retire the old Wine session completely
before deploying a new ntdll; the same VM can host the next session.

### Functional gates

1. **Dependency record:** reproducible application profile and full dependency
   manifest, actual PE architectures, imported APIs, CPU features,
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
