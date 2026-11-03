<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows compatibility delivery

The first Windows ARM64 application and translated x64 console milestone passes
its requirement audit in docs/desktop/FINAL-QUALIFICATION.md. John clarified that
a simple working executable suffices; no general-purpose editor extension is
required. No question or decision blocks this delivery. No live operation remains.

## Demonstration

From wincompat-aros:

```sh
python3 tools/replay-windows-demo.py --out artifacts/john-windows-demo
```

Use a fresh output path. This starts a bounded, locked, independently observed
QEMU scenario, exercising two real Windows ARM64 executables before closing them.
It uses the retained local SDK/image/DLL artifacts, not a standalone installer.
The selected PE is artifacts/w-upstream-rect-subset-clean-pe/window.exe, SHA256
3bc077b45a156dc2b6522e05a19275b8868ff3bebe0db962a0130152867bbe7f.
It is an instrumented small Windows application, not a general-purpose editor.

## Accepted evidence and source identities

- docs/desktop/coherent-runtime-evidence.json binds all actual runtime receipts.
- Corrected paired GUI: artifacts/w-position-vone-coherent/result.json,
  PASS_COHERENT_AROS, supervisor218.9s; both dialogues, six resizes, independent
  overlap/uncover, documents, bidirectional clipboard/notification, sent reply,
  independent PIDs/TIDs/HWND/backing, survivor and zero-resource paired shutdown.
- Independent text/button pixels: artifacts/w-position-vone-pixels/result.json,
  MATCH, with only an exactly inverted1x14 blinking caret column permitted.
- Corrected-backend W-CON: artifacts/w-position-vone-wcon-accepted/result.json,
  PASS_COHERENT_AROS, supervisor62.5s;68-byte stdout/file/two joined workers.
- Pinned translated AMD64 console: artifacts/w-final-x64-accepted/result.json,
  PASS_COHERENT_AROS;66-byte stdout,32-byte Native independent file,2 joined
  workers and clean exit. Box64EC sourcee86a766cbe1e147fd90ff8248e2bf9beb007ff8e,
  unmodified DLLd2c07fafc318bfe756c811b5e70e34e9b3c8ec0f1139fd9374c68f3b4af88c8a.
- Native focus and clipboard coherent targeted profiles remain recorded separately.
- Four source-exact Wine uitools functions execute36 assertions per instance,
  before the combined GUI. Fail-fast adapter, not complete winetest runner;
  FillRect and other suites unexecuted. docs/desktop/wine-subset-evidence.json.
- Generic frozen core537e7f8f9465d8e67a12d2a7b428ada366a3404f;
  detached Build/w-gui-coherent-source and full Build/wincompat-gui-coherent-candidate.
  Complete artifacts/w-final-coherent-distribution/Resources with declared512MiB
  loader reservation/API32/packaged clipboard device; no component overrides.
- Wine source Build/w-gui-win32u-sourceabfbf7bf, queue120 integrated privately
  in wine-aros60893a8. All120 patches replay from pinned Wine11.0 to source tree
  c190abecb153326268bf2475996c7dfc92af1a00 using a fresh Git index; receipt
  artifacts/w-position-vone-link/full-queue-replay.json. Win32u DLL SHA256
  b56d6385042f45c0b245d7da5215382cc686e49cc4ad7d36d23cb02284f1440f.

## Diagnosed failures and cleanup

The first subset run failed beta exposure: Windows focus and native depth
mismatched. The Wine driver discarded insert-after/flags. Position-v1/action13
preserves those fields; supported top/bottom/notopmost intents now reach AROS,
while SWP_NOZORDER preserves depth. The failed receipt, debugger registers/maps
and screenshots remain; docs/desktop/window-stacking-diagnosis.json records both
failure and correction. Unsupported topmost/sibling insertion returns an error.

Two W-CON packaging attempts failed before QEMU admission. Exact packaging
reproduction captured Errno28; this was disk exhaustion, not a Wine runtime
failure. Terminal failed disks and five superseded exploratory W-ISO disks were
retired only under their actual profile locks, lsof checks, hashes and extracted
root logs/text plus directory listings. Each retired-disk.json preserves identity.
No accepted reference was removed. Free space recovered to~2GB before the passing
console run; no live VM/debugger/build from this batch. Prior sessions38310,
91655 and80021 are terminal. Preserve accepted cohorts and selected source/SDK.

## Separate future work

Complete CPU exception/atomic/SIMD/JIT/callback compatibility, broader thread and
capture semantics, topmost/sibling Native ordering, arbitrary applications and
games are separate milestones. Box64EC here is an interpreter prototype, not a
performance claim. No M1/GPU/Apple source changes, product CORE.lock update,
external upstream submission or visibility change occurred. No translator fork.

## User-requested build cleanup

Superseded Wine SDK/worktrees are retired; reconstruct historical SDKs from their
recorded source commits and saved config/log metadata as needed. Selected current
Wine/QEMU, native development/recovery and VM SDKs plus translation toolchains
remain. Build/README.md documents roles. Exact cleanup actions and verification:
artifacts/build-cleanup-20261101/. Build87GiB→22GiB; xsysinfo-upstream-compat
10GiB→658MiB; filesystem~73GiB free. All selected runtime inputs still exist,
retained PE/Win32u/Box64EC hashes match, demo --check passes. No VM/build process
from this cleanup remains. xSysInfo retains archive/SDK/source/logs/screenshots
and extracted guest application/startup files; see its RETENTION.md.

## Box64 downstream queue (2026-11-01)

The W-CPU workload found LLP64 width bugs in Box64EC (POPCNT/LZCNT with
REX.W, 64-bit ROL/ROR/RORX). The fix lives in a new local patch queue,
`../box64-aros` (one patch, replay verified); it has no remote yet.
Answered 2026-11-02: the private origin `pomaros/box64-aros` exists. John's
rule: we keep our own patch queues and a list of the upstream bugs we fix
(`docs/BUGS.md` in each queue), and submit upstream only where the project
accepts LLM-written code. Box64, Wine and FEX refuse it, so nothing is
submitted; see docs/SOURCES.md.

## JIT pages for Windows translators (2026-11-02)

FEX's ARM64EC JIT (the realistic path to playable x64 performance) loads and
initializes on AROS/QEMU, then asks for a read-write-execute code buffer.
Restricted domains are strictly W^X and the generic mapping engine refuses
the JIT class there (`arch/aarch64-all/kernel/mapping.h`). Proposal, in line
with D-135: allow the JIT page class in restricted domains when the kernel
JIT mode permits it; genuinely RWX on VM guests (as for native JITs), and on
the M1 an SPRR write/execute switch per thread taken on the faulting access,
because Windows translators never toggle. Ordinary pages keep W^X.
Answered 2026-11-02: John said go. Done as restricted API 34 (aros-core),
Wine patches 0129-0131 and the controller; QEMU proof and every console
regression pass (docs/desktop/jit-evidence.json). The JIT execute identity
proves ownership and generation rather than being refused, so exceptions in
JIT code can resume. On the way FEX also needed lazy commit (it commits whole
reserved regions on first touch); that is done through the kernel fault
repair. Then NtDuplicateObject and a high reservation window (FEX reserves
about 784 MiB per thread). Unmodified FEX now runs the x64 console and the
full W-CPU workload to a clean exit with output identical to Box64EC, and
every regression passes (docs/desktop/fex-evidence.json). QEMU only: the M1
SPRR path is written but has not run on hardware.
