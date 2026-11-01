<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows compatibility handover

All five coherent technical qualification profiles pass. John clarified that a
simple working Windows executable suffices; a free-form editor is not required.
The uncommitted free-editor extension was removed; accepted binaries are intact.
See docs/desktop/FINAL-QUALIFICATION.md for the executable and replay command.

Technical batch integrated/pushed in wincompat-arosd98bdb6; format-only PNG
EOF normalization1326783 preserves identical AST. Exact runtime input versions
remain reproducible atd98bdb6. Wine queue119 documentation synchronized/pushed
atde02b0e. No live operations remain.

## Authoritative state

- Canonical core: `537e7f8f9465d8e67a12d2a7b428ada366a3404f`.
  Clean detached worktree `../Build/w-gui-coherent-source`, sharing aros-core's
  Git repository; no second maintained kernel source.
- SDK: `../Build/wincompat-gui-coherent-candidate`, complete SMP distribution
  build PASS. Build supervisor63477 terminal, exit0,686s.
- Image: `artifacts/w-final-coherent-distribution/Resources`,
  `PACKAGED_NOT_EXECUTED` packaging receipt plus actual runtime passes below.
  System.img SHA256 `caff377c665c0964dcd373a4974c769845fbacfd601bf85f932ada3d1298e669`.
  Declared512MiB reservation configured before final disk assembly; component
  payloads unchanged. Product pins and golden reference images are untouched.
- Wine source: clean `../Build/w-gui-win32u-source` at392a92c, private queue119
  integrated at wine-aros9ed1b7e; full replay tree
  `b6a1a9f312211af907a14a49a18a3e71d3488f25`.
- Box64EC: unmodified sourcee86a766cbe1e147fd90ff8248e2bf9beb007ff8e,
  DLL SHA256d2c07fafc318bfe756c811b5e70e34e9b3c8ec0f1139fd9374c68f3b4af88c8a.
  No translator fork or contribution. Hardware/Apple sources untouched.
- No live VM, debugger, build or controller from this batch. Sessions30642,
  96663,73968,33843,82986 and58343 are terminal; do not restart them.

## Actual coherent passes

`docs/desktop/coherent-runtime-evidence.json` binds exact receipts and scope:

- `w-final-wcon-qualified`: actual ARM64 file/thread/stdout regression,
  two joined workers,68-byte stdout,73 TLS clears, zero owned resources.
- `w-final-combined-pair-qualified`: both dialogues and physical Close buttons,
  six resizes, overlap/uncover/peer exposure, two independent document cycles,
  bidirectional clipboard, real old-owner notification, full64 sent reply,
  stale-HWND refusal, survivor editing and clean paired teardown.
- `w-final-combined-pair-pixels-qualified`: matching alpha/beta text in eight
  captures; only a verified inverted1x14 caret column differs. Button text
  patches contain159dark pixels each; both uncover comparisons have0differences.
- `w-final-x64-accepted`: actual AMD64 PE through pinned Box64EC/Wine,
 66-byte stdout, independent32-byte Native file, two joined workers and exit0.
- `w-final-native-clipboard-accepted`: actual Windows publication and Native
  replacement/paste `Natif on AROS`, exports1/imports1, no feedback or resources.
- `w-final-native-focus-accepted`: physical switch to independent Native window
  clears focus/active/foreground; return restores identical handles/text, alongside
  dialogue/document/clipboard regression.
- `w-final-sent-host` and `w-final-queues-host`: sanitizer/layout/AROS-object
  checks pass; these remain HOST/compilation evidence, not execution.

Replay commands are under `artifacts/w-gui-coherent-preparation/`:
`wcon-command.json`, `combined-pair-command.json`, `x64-command.json`,
`native-clipboard-command.json`, `native-focus-command.json`.
Use fresh output paths and locks. Current driver selects `--wine-native-api 32`
and `--wine-native-clipboard`; no kernel/FAT/device/post-package memory overrides.
The complete image already contains the declared512MiB profile.

## Delivery scope

Deliver the accepted simple Windows executable and bounded replay. No extra
free-editor implementation or guest rerun is needed to justify existing results.
Keep the instrumented workload limitation explicit. Final audit found one
engineering evidence gap: targeted upstream Wine tests have no executed-result
inventory. The provider inventory and custom fixture are not that inventory.
Select a bounded source-bound subset and record actual results/unsupported cases
before full goal completion; no general-purpose editor extension is required.

Broader W-CPU exceptions/atomics/SIMD/JIT/callbacks, actually blocked Windows
receivers, capture edge cases, arbitrary application compatibility and games are
separate work. Keep this goal's first x64 milestone distinct from complete W-CPU.
No upstream submission, visibility change, M1/GPU work or product pin update.

## Diagnosed issues and cleanup

Failed preflight `w-final-wcon-accepted` consulted boot-only inputs for a WORK
clipboard device; checker now uses actual distribution bytes/SHA256 manifest.
No guest started in that rejected attempt.

First combined GUI run `w-final-combined-pair-accepted` observed WM_INITDIALOG
before geometry/first redraw completed. Independent debugger/actions/images and
old observer/fixture sources are retained. Geometry publication/observation now
waits for real completion. No OS/Wine backend patch was needed. Its failed disk
was retired under lock/lsof/hash checks after extracting all generated documents
and stdout; binaries, probe/registers, screenshots and reproduction seed remain.

Disk space is tight (last~710MB free after all successful runs). No parallel QEMU
runs. The build initially stopped safely at its headroom guard; APFS deduplication
of58599bit-identical SDK files allowed completion. Additional obsolete component
bundles were retired or identically cloned only after actual profile.lock/lsof/
hash checks, with manifests. Coherent accepted reference bundles/disks/SDKs remain.
Historical narrative and source audits live in NOTES.md and linked evidence;
this handover replaces obsolete live-session notices.

## Upstream assertion subset preparation

`tools/build-wine-rect-subset.py` builds source-exact Wine user32 uitools
SubtractRect/EqualRect/IsRectEmpty/SetRect functions ahead of the accepted paired
GUI workload. All 36 assertions execute via a fail-fast adapter (exit240 on
assertion failure,241 on wrong assertion count); this is not the full winetest
runner. Generated source preserves LGPL notice, upstream source SHA is recorded.
`artifacts/w-upstream-rect-subset-pe/subset-result.json` reports compilation PASS
only. No guest run yet. Next: fresh frontend locator against new PE/current
win32u map, then replay paired coherent command with new PE/locator/output.
Never reuse the accepted PE locator, and do not infer execution from compilation.

## Upstream subset executed; stacking regression found

Session68494 is terminal exit1, not live. New PE3bc077b4…bbe7f reached both
Windows GUI loops after36 assertions per process. This proves the source-exact
rectangle assertions executed successfully, but the full run is FAIL, not PASS.
At beta's largest resize, alpha remains above beta over(460,250)-(500,350), so
expected exposure difference is absent. Actual and accepted reference screenshots
were inspected: reference beta is above alpha. Debugger register/maps and trace
are preserved in w-upstream-rect-coherent/pair-failure.json and debugger.log.
See docs/desktop/wine-subset-evidence.json. Do not bypass the failed desktop gate.
Next diagnose focus/activation/native z-order synchronization before a fresh run.
No OS/Wine fix has been made. Failed runtime disk retained; ~250MB free. Before
another run retire only this terminal run's disk under its actual profile.lock,
lsof and SHA receipt, preserving screenshots/debugger/binaries/source evidence.

### Stacking cause localized in source

Both failed/reference action traces restore beta foreground/active and clear
alpha. But aros_WindowPosChanged discards after/owner/flags, sending only
{31,3,hwnd}; native_window_dispatch only fronts a newly shown window. Later
geometry changes intentionally preserve native order. Windows activation/position
semantics therefore never synchronize that native order. See
`docs/desktop/window-stacking-diagnosis.json` for hashes and correction contract.
Implement a versioned copied position operation (avoid current4..12 operations),
carry flags/insert-after, validate ownership/canonical identities, honor
SWP_NOZORDER and implement explicit supported order cases. Do not fix by raising
all windows on resize or changing OS core; this is Wine/native adapter ownership.
Wine changes belong in wine-aros patch queue, MIT integration here. No fix yet.
