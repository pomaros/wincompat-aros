## Installer path diagnosis — no VM active

Both installer runs are terminal exploratoryFAIL. Font-directory run76607 was
stopped intentionally after preserving an installer directory-error message,
zero new Native faults, live registers/stacks and gray-window frame (no usable
UI). The focused run38349 captured a real worker NtCreateFile before transport:
GENERIC_READ|SYNCHRONIZE, dispositionFILE_CREATE2, options0x200021, a non-NULL
security descriptor and a corrupt path prefix. See
`docs/desktop/bnet-directory-create-diagnosis.json`. This means mkdir alone is
not established as a solution. Next isolate Windows environment/shell-folder
resolution in a genuine public-API probe, then provide an explicit owned prefix
profile and separately implement needed directory semantics/security handling.
Current work branch `work/bnet-folder-profile`; source remains213d9ab9 unchanged.
Wine mainaa694ab and wincompat mainb43113a include the passing font/directory lot.

Four owned terminal FAILED profile runtime images/bundles were retired after
profile locks/no-open-file checks; each has `retired-runtime-files.json`. All
serial/debugger/frame/source evidence and validated references remain intact.
No publication or M1 access. Goal active; quota95%, next08:34UTC, watcher4155.

## Local batch integrated; real installer rerun active

Both genuine Windows x86 and ARM64 GDI/NT-directory probes pass, including exact
stdout, exit0 and zero pending/retained pages. Runtime receipts are linked in
`docs/desktop/wow64-gdi-font-evidence.json` and
`docs/desktop/directory-enumeration-evidence.json`. Wine owner main493d564 carries
queue167..170; wincompat mainf20579b carries its provider/profile/probes. Both are
local only; merged owner task branches were removed. No shared core or FEX edit.
Coherent packaging must include ordinary demand-loaded dos64.library.

Actual installer rerun is active in fresh locked profile
`artifacts/w-bnet-installer-font-directory`, tool76607. Command/log:
`../Build/w-bnet-night/installer-font-directory-{command.json,log}`. It consumes
frozen source213d9ab9, real system/tahoma fonts, native Win32u66b602... and DOS64.
Independent observer `tools/inspect-bnet-exception-loop.py` has Native-fault mode
and exact candidate DLL binding; runtime440s/WoW480s. Do not mutate its hashed
inputs until terminal. All prior directory/GDI runtime handles are terminal.

Next inspect exception-loop.json, serial and actual frames. Do not mistake a
successful microtest for installer or login acceptance. No publication, no M1
access; no browser/HTTPS/login proof. Quota watcher4155:95%, next08:34UTC.

## Verified font/directory progress — next ARM64 and installer

Genuine x86 GDI font probe passes (45 independently checked stdout bytes, exit0,
no retained pages): `docs/desktop/wow64-gdi-font-evidence.json`. Standalone real
x86 directory probe also passes (56bytes, exit0, no pending/pages):
`docs/desktop/directory-enumeration-evidence.json`. Its first run was refused by
a GUI-cache fixture expectation; explicit absent-cache mode now verifies the
correct cache absence. No filesystem/backend change was needed for that failure.

Current locked ARM64 directory regression is
`artifacts/w-bnet-directory-arm64-runtime`, tool20310. Inputs frozen candidate
`213d9ab9`; command/log under `../Build/w-bnet-night/directory-arm64-runtime-*`.
Previous handles63342/88272/51932/12478/3600/60415 are terminal.
Wine owner has uncommitted patches168..170, file protocol documentation and
`tools/test-directory.py`. Full170-patch isolated-index replay produces the exact
candidate tree (`../Build/w-bnet-night/directory-queue-replay/result.json`).
Existing file/read/create/write/output HOST regressions pass; file backend also
compiles for AROS. Output tool had a stale3-versus4 marker count, corrected.

Next: finish ARM64 directory/GDI regression, integrate candidate167..170 and
wincompat changes locally after review; rerun the real installer with actual
frame/debugger. No publication, no M1 access, no login/HTTPS/browser acceptance.
Quota watcher4155:95% at08:04UTC, next08:34UTC. Goal remains active.

## Full metadata follow-up — active run

The DOS64 autoload run is terminal diagnosticFAIL, not a boot failure: Wine
reached missing Native service0xbe=NtQueryFullAttributesFile. The existing
harness independently stopped the guest and retained registers/stack/instructions
in `artifacts/w-bnet-gdi-fonts-directory-autoload/runtime/stopped-*`.
Source candidate `../Build/w-bnet-directory-source` is now frozen at`213d9ab9`.
It extends copied path protocol4 and supplies genuine DOS64 EOF/allocation.
`artifacts/w-bnet-directory-metadata-host/result.json` records sanitizer-backed
file/directory tests and assembly compilation. These pass HOST only.

Current locked runtime `artifacts/w-bnet-gdi-fonts-full-attributes`, tool88272,
uses the same genuine x86 GDI probe and candidate Native Win32u. Command/log:
`../Build/w-bnet-night/gdi-fonts-full-attributes-{command.json,log}`. Runtime
limit360s, WoW session320s; source/controller/runner inputs frozen until terminal.
New public NT directory Windows probes compile for x86 and ARM64 at
`artifacts/w-bnet-directory-{x86,arm64}-pe`; not yet executed. They compare actual
font directory entries with full metadata, then test restart/close. No168queue
export/integration, no Battle.net/login/HTTPS/M1 acceptance or publication.

## Directory enumeration candidate — 08:12 UTC

Goal active: no Battle.net login, browser, HTTPS or native M1 acceptance. Nothing
published and no target access. Quota watcher4155 checked08:04UTC:95%, next08:34.

Directory implementation source `../Build/w-bnet-directory-source` is frozen at
`56e678c3` (branch `work/w-bnet-directory`), with Native dispatch and real native
DOS64 enumeration. HOST sanitizer stream/lease/duplicate-handle tests pass;
assembly and i386/ARM64 directory structure layouts compile. These are mechanism
checks, not Windows runtime acceptance. Queue168 is not exported/integrated.
Wincompat branch `work/bnet-exception-loop` has uncommitted WineProcess native
provider and runner runtime-library packaging. Native NLS queue167 is a candidate.

The first directory run could not autoload dos64.library. Building the existing
shared core's DOS64 component succeeded at
`../Build/w-bnet-night/dos64-component-full/result.json`. Injecting it as a boot
resident was correctly rejected by coldstart_proof's exact resident count
(detail0x3ff). No guard/core changes made; live QMP capture and intentional stop
are in `artifacts/w-bnet-gdi-fonts-directory-dos64` (terminalFAIL).

Current isolated locked run:
`artifacts/w-bnet-gdi-fonts-directory-autoload`, tool session63342. Command/log:
`../Build/w-bnet-night/gdi-fonts-directory-autoload-{command.json,log}`.
DOS64 is staged in System/Libs and assigned to LIBS before WineRun; boot and
Wine module loading are observed. Runtime not yet qualified. Inputs must remain
unchanged until terminal. Native Win32u candidate SHA66b602... plus real Wine
system.ttf/tahoma.ttf. QMP live registers/frame saved in this profile. Inspect
result/serial and independent debugger on any stall before changing code.

Next: establish GDI font runtime result; independently inspect any new boundary;
add a public Windows directory regression and structured HOST receipt; review
and export queue168, integrate only after targeted gates. Do not touch FEX.

<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Current status — 2026-11-05, about07:38UTC

The full goal remains ACTIVE: real Battle.net login usable on native AROS/M1,
with actual UI/input/HTTPS/relaunch. It is not achieved. No Battle.net login,
encrypted HTTPS or M1 execution is qualified. No online publication/push or
native M1 deployment has occurred during this run.

Latest concrete success: real Windows x86 window AND thread timers pass under
AROS/QEMU through unmodified FEX. SetTimer wakes blocking GetMessage, replacement
and KillTimer work, window/class cleanup completes,53 stdout bytes are reread
independently, exit0 and zero retained pages/services/timers. Evidence:
`docs/desktop/window-timer-evidence.json`; terminal receipt
`artifacts/w-bnet-window-timers-gui/result.json` DIAGNOSTIC_PASS.
This is a source-bound component diagnostic, not coherent/native qualification.

Earlier accepted x86 foundations remain: real two-worker synchronization/join,
named events, Windows IPv4 resolver, public root-certificate transfer. Those do
not imply mixed-process/browser/TCP/HTTPS compatibility. W-CON/TLS means thread
local storage, not encrypted transport. All164 Wine patches replay exactly to
`e366efd7471e24e2332c11e127357afeaae9a426`.

## Current live operation and next action

Confirmed independent diagnosis:
`artifacts/w-bnet-installer-debug-write-bounded/call-stacks.json` captures
Native Unix-call handle0/op2 with original x86 args at111f778: pointer32
30003404, length113. The old64-bit decoder reads invalid pointer7130003404.
The recovered real message is an earlier unhandled execute access at address0.
Logging failure masks that original installer exception; fixing logging alone
will not make Battle.net work. See docs/desktop/wow64-debug-write-diagnosis.json.
The bounded capture is terminal (session50277 exited1, exploratory).

Candidate Wine backend bf8cd4ba, new retained source
`../Build/w-bnet-debug-source`, branch work/w-bnet-debug-write, queue165.
Native ntdll keeps handle0; loader assigns x86 ntdll handle1 and dispatcher
selects pointer32/length@4 explicitly. FEX remains unmodified. HOST Unix-helper
checks pass, all165 patches replay exactly to c6e298afcd4e44935bf4f6f4e33d8e5b7b1d76ed.
Actual x86 console diagnostic passes:
`artifacts/w-bnet-debug-write-x86-console/result.json`, session9567 exited0;
384 exact debug bytes appear once, empty write returns0, stdout31 bytes reread,
exit0, zero retained pages/services. Earlier GUI-profile attempt exited0 inside
Windows but failed the harness's class-cache fixture requirement; not accepted.

Native64 regression is also terminal DIAGNOSTIC_PASS, session80944 exited0.
Both accepted receipts and exact serial-byte checks are consolidated in
`docs/desktop/wow64-debug-write-evidence.json`.

Installer null inspection is terminal, with an actual captured exception at
EIP0. ESP11202b0 points to return4bd9f1: installer call eax at4bd9ef after
GetModuleHandleA("kernel32.dll") / GetProcAddress("TryEnterCriticalSection").
Both exports exist on disk. Actual unchanged Windows A/W control exits5007e:
ANSI kernel32 lookup fails126 while Unicode succeeds. Source inspection finds
our WoW64 TEB builder omitted StaticUnicodeString initialization, used by
nonallocating ANSI filename/module conversion. Canonical init_teb32 initializes
it; Native64 bootstrap already initializes its corresponding fields.
See docs/desktop/bnet-null-dynamic-call-diagnosis.json.

Candidate166 is7cb4d1b0 in a small sparse worktree
`../Build/w-bnet-ansi-source`, branch work/w-bnet-ansi-teb. It initializes the
owned32-bit per-thread522-byte buffer; HOST sanitizer/layout tests pass.
Original bf8cd4ba source remains intact as the accepted debug-write reference.
The unchanged-PE rerun is terminal DIAGNOSTIC_PASS:
artifacts/w-bnet-dynamic-critical-ansi-teb/result.json; session76027 exited0.
It resolves both ANSI modules and the real forwarded critical-section function,
actually enters recursively, balances cleanup, rereads44 stdout bytes and exits0
with no retained services/pages. Full166 replay matches
9b788a0785af5abbb3e041a43ece2b309f12e4cb. Consolidated evidence:
docs/desktop/wow64-ansi-module-evidence.json. Wine owner local main07f6c75.

Actual installer GUI-flow rerun is terminal exploratory:
artifacts/w-bnet-installer-ansi-gui-flow/result.json, session35057 exited1.
Independent observer records three successful WM_TIMER dispatch preparations,
so the first handler now passes its former null dynamic call. The actual final
frame still shows Shell only; no Battle.net window/login is accepted.
Evidence: docs/desktop/bnet-ansi-gui-flow-evidence.json. Third handler is not
observed returning; observation deliberately stops after three preparations.

The longer unknown-NT observer is terminal:
artifacts/w-bnet-installer-after-ansi/result.json, session33632 exited1
(exploratory). Its390s capture contains zero unknown generic NT hits; that
alone is no proof of a functioning application. The actual serial trace has
12241 NtContinue calls,12064 with the same arguments/context address1000411d0.
QMP snapshots find kernel contexts and cannot read low guest CPUArea; that is a
mapping/observation limitation, not evidence that those guest pages are invalid.

The first targeted session is terminal (session11010 exited1, exploratory),
with8 worker-thread events: RPC error0x6ba and C++ exception0xe06d7363. Main
CPU state was waiting in NtUserMessageCall. Its original observer was reconstructed
and verified against receipt input SHA at observer-at-run.py before adaptation.

The main-only follow-up is also terminal (session85062 exited1, exploratory):
artifacts/w-bnet-installer-main-exception-loop/exception-loop.json captures
NtContinue returning0xc0000005 to wow64!wow64_syscall_ret at24001bb7c, with x86
return sites in NtUserMessageCall and NtGdiCreateCompatibleDC. Native callback
returns at wow64!Wow64KiUserCallbackDispatcher are also present and legitimate;
raw repeated NtContinue counts alone do not prove an infinite exception loop.
Wine's wow64_syscall_handler catches Native exceptions and returns their code.
No FEX defect is inferred. Original main observer is retained/hash-verified.

Native hardware fault inspection is terminal exploratory, session21012 exited1.
It captures3 faults at Native ntdll!RtlUpcaseUnicodeChar PC20004abac, FAR0,
ESR92000006; x8 (the uppercase table pointer) is0. Native LR2406a044c resolves
through the exact DLL map to Win32u find_cached_gdi_font. This is no FEX defect.
The observer/helper sources were retained and checked against recorded hashes.

Candidate167/6f9a794f lives in ../Build/w-bnet-native-nls-source (small sparse
worktree). Before Native Win32u init_user, its guest helper initializes native
RTL translations once from actual NLS mappings published to native PEB by the
32-bit locale initializer. It uses RtlInitNlsTables/RtlResetRtlTranslations,
requires the real Unicode case table and leaves ordinary Native64 startup alone.
Native DLL candidate: artifacts/w-bnet-native-nls-candidate/win32u.dll,
SHA66b602736288fb48b23cbe153218708f6dda64bff8fb534c39cd0c7f05e008b6.
Only class.o and guest_module.o are rebuilt; all their transitive source-root
inputs match the actual graphics source except the intended3 changed files.
Link objects/libs and dependencies are hashed in its result.json.

The public GDI probe compiles for x86/ARM64. Baseline without installed fonts
exits224 at CreateCompatibleDC; candidate without fonts advances to225 at font
metrics. This is NOT a pass. Earlier ARM64 demos embed their own Tahoma; a real
unmodified application also needs installed fonts.

Added opt-in --wine-font NAME.ttf to the workload runner. It stages actual fonts
from the selected clean Wine tree, matching .sfd source and COPYING.LIB; registers
their FullName/absolute Windows paths in the process-owned registry. The profile
uses system.ttf and tahoma.ttf. Source6f9a794f materializes fonts in addition to
include/nls/ntdll/aros/win32u; Git remains clean. OS images remain immutable.

The system-font profile is terminal FAIL at real unimplemented NtQueryDirectoryFile
35, before metrics can be qualified. artifacts/w-bnet-gdi-fonts-system-profile;
session61206 exited1. Independent direct entry capture is also terminal:
artifacts/w-bnet-font-directory-debug, session43302 exited1 (exploratory).
It captures handle144; no event/APC; IOSB10003fe00; buffer10003ddb8;
length8192; FileBothDirectoryInformation3; stack arguments all0 (single FALSE,
pattern NULL, restart FALSE). Native NLS state is independently bound: PEB case
39510000, ANSI39520000, OEM39540000; native RTL uppercase39510004/lower39510b36.
See docs/desktop/font-directory-boundary.json. No fake empty directory is supplied.

NO Wine VM/build is live at this handover. Quota watcher remains live.
NEXT IMPLEMENTATION: real synchronous NtQueryDirectoryFile in the Wine backend,
plus Native provider. This is meaningful work available without John; do not
mark the goal blocked. Keep167/NLS candidate and font profile unchanged while
adding directory support. Actual prefix command:
../Build/w-bnet-night/gdi-fonts-system-profile-command.json.

Suggested implementation constraints/evidence:
- Use dos64.library50.1 Examine64/ExNext64 and real FileInfoBlock metadata, not
  a second filesystem or invented listing. Current SDK has proto/dos64.h,
  clib/dos64_protos.h and libdos64.a; it is ROM-resident. Classic FileInfoBlock
  overlays fib_Size64/fib_NumBlocks64. Do not truncate game-file sizes.
- Extend owned directory object/provider with retained DOS iterator and pending
  entry, preserve duplicate-handle cursor/lifetime and cancel leases on rundown.
- Marshal real FileBothDirectoryInformation (class3, filename offset94) and
  optionally FileDirectoryInformation1, using pinned-header layout assertions.
  Font scan uses NULL pattern, false single/restart. Explicit unsupported values
  must fail; no synthesized success/empty listing. Buffer alignment, partial
  capacity, end status and restart need genuine semantics and tests.
- Reuse/adapt the existing copied read transfer mechanism (file.c/file.h,
  NtReadFile protocol15) for variable output; no controller dereference of guest
  VAs. Bind continuation to channel/token/cursor and own source state. Native
  directory open/close currently expose a BPTR lock; upgrade their opaque binding
  if iteration needs state. Other directory consumers must be audited.
- Independent request capture already exists. Run HOST serialization/ABI and
  an actual Windows directory workload, then the unchanged GDI/font workload
  with installed fonts on candidate and baseline DLL, then ARM64 regression.
- Wine main is07f6c75 (166). Queue167 is a LOCAL PENDING branch work/native-gui-nls (query git log for its owner commit);
  compile/replay are good, broad GDI/font runtime is not qualified. Full167 tree
  f39ef881daaacc987ff3c5b429452fa14d7b59d5. Integrate candidate167 plus directory
  work only with targeted runtime gates; do not call candidate compiled a pass.

GUI observers now accept AROS_WIN32U_DLL to bind export RVAs to a candidate DLL.
For any candidate debug run set it to that exact profile DLL; record/check the
observer DLL hash against the runtime module, not the old baseline export map.

Exact actual Native Win32u symbol map is ready:
artifacts/w-bnet-win32u-symbol-map/win32u.map. Relink with /map produced the
identical actual DLL SHA dd4f377a47c3716626842946d2729f156e602bd8355d65310ad356bb9c7d3e83.
Use loaded module base to convert actual PC to preferred addresses in that map.

Read-only native milestone review records AVAILABLE and qualified Wi-Fi autojoin,
address/DNS/Internet on its selected installed reference. No target was probed;
M1 Wine/AFD/HTTPS acceptance remains separate. Reread target-control before access.

Own terminal sources w-bnet-debug-source, w-bnet-timer-source and
w-bnet-token-source use sparse checkouts retaining include/nls/dlls/ntdll/aros.
Their exact1351 selected file hashes and unchanged clean Git revisions were
verified before/after; full Git history is retained. Receipt:
../Build/w-bnet-night/sparse-source-retention.json. About900MiB reclaimed.
No OS/reference SDK/accepted profile was changed. Source files outside those
paths can be read via git show or materialized when needed; no duplicate OS tree.

## Source state and ownership

- wincompat local main integration includes the timer observers, explicit WoW64
  debug-handle loader, real32/64 diagnostic probes and null-execute observer.
  Query git log for the final local integration commit; no publication.
- wine-aros local main07f6c75; queue166 exported, HOST12 groups/layout and real
  Windows timer gate pass. Clean frozen Wine source:
  `../Build/w-bnet-timer-source` f4073287, branch work/w-bnet-timers. Do not edit
  it while the current VM consumes it; preserve validated source references.
- Shared aros-core main be6ff43dc6671bb30d9e53d7b672fd83663c0281 is unchanged by
  the network/thread/token/event/timer batches. SDK Build/w-gfx-main-sdk plus
  recorded API35/component deltas; no duplicate OS tree. Apple code stays private.
- FEX d321f49fb5551b7e7ad0e09eee73940bf236e370 remains unmodified. No upstream
  submissions. Keep all work local until John discusses publication.

## Important diagnosis corrections and remaining questions

The earlier STATIC/custom-class microtests used a console profile WITHOUT
--wine-server-classes/atoms. Independent Native entry/return and packet tracing
proved successful allocations and create_class203 transport NOT_SUPPORTED.
Adding the correct GUI profile makes the same registered-class test pass.
Those failures prove no missing module or broken STATIC implementation.
Harness now rejects --wine-server-refusals without GUI classes.

Native GUI last-error propagation still deserves a scoped follow-up: the failed
class call set Native50 while x86 retained stale126. Unix Wine's
RtlSetLastWin32Error (dlls/ntdll/unix/env.c:2428) updates both TEBs; PE
ntdll/error.c updates only Native. A PE-mode Win32u-local adapter could preserve
that Unix contract. Do not blindly copy errors around all WoW64 calls or patch
FEX. The correctly configured timer probe passes; this concern affects error reporting.

Generic custom-console receipts previously inherited standard fixture-only
file_roundtrip/worker_values/worker_exit_codes. The harness now omits those for
custom probes. Raw accepted receipts are immutable; timer evidence explicitly
excludes those irrelevant fields. API semantics require the actual probe source,
stdout, exit and relevant independent checks, not a generic metadata flag.

No D4Mac/Diablo/Battle.net installation was found in the workspace Mac's standard
/Applications, ~/Applications or ~/Library/Application Support roots. Question
for later: where is the working D4Mac prefix on John's M5? Its installed client
binaries could help compare dependencies or avoid bootstrap-only work; do not
copy login tokens/credentials. Useful independent work continues meanwhile.

Before any M1 access, reread native milestones/hold and target-control procedure;
John owns GPU/M1 work and this task owns QEMU. No assumption that a running proxy
means an available hardware lease. No hardware change is needed for current work.

## Quota and cleanup

Quota watcher PID4155/session30474:
`python3 ~/.local/share/codex-quota/aros-watch.py`.
State `~/.local/share/codex-quota/aros-watch.json`; last07:34UTC95%, next08:04UTC,
interval30min. Below20%: close current operations, update this handover, pause the
goal and stop, as John explicitly requested. Verify the watcher/process is live.

Completed owner task branches are locally merged and deleted. Terminal failed
installer/class diagnostic disks are retired only under their profile locks,
after no lsof consumer, with SHA receipts. Logs, packet/allocation/stack captures,
original source-at-run archives and accepted references remain intact. Positive
microtest disks were removed by their maintained harness. No other agent's
branches, builds or worktrees have been touched.

## Historical notes

The material below records earlier states; current status above supersedes it.

## Earlier Windows demonstration handover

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

## Latest installer diagnosis after token opening

Actual artifacts/w-bnet-installer-token serial confirms NtOpenProcessToken
success in the installer workers, then TokenGroups2 returns NOT_SUPPORTED.
Do not assume that refusal is the fatal boundary: the exact logged abort is
`unimplemented function advapi32.dll.SystemFunction036`. Read-only independent
QMP observation is retained in that profile/intermediate-qmp.json. The exported
function is a forwarder to cryptbase.SystemFunction036; cryptbase.dll was absent
from this runtime profile (import-only closure did not include this forwarder).
Compiled unchanged original Wine cryptbase from frozen PE sourcee476e630 with
make -j4 dlls/cryptbase/i386-windows/cryptbase.dll. Its three imports are present.
Build-only receipt: ../Build/w-bnet-night/cryptbase-build-receipt.json. No new
Wine patch needed. Existing Native SystemInterruptInformation23 already fills
Wine's random buffer using native getentropy; runtime still needs qualification.
Fresh profile artifacts/w-bnet-installer-cryptbase, session13855, is live with
this extra DLL and same backend e6c554dd. Previous session30739 is finishing
its bounded observer. Both runtime inputs are frozen. No visible login or HTTPS.
Next inspect actual progress/capture, then consider TokenGroups only with its
real call context. The builder's query-token mode currently harmlessly defines
PROBE_CPU too; remove that accidental flag after runs and check PE equality.
Terminal old installer thread disks were retired under locks with SHA receipts;
logs/captures kept. No accepted reference or source worktree removed.

## Current live wait diagnosis

Both previous installer profiles are terminal exploratory FAIL. Cryptbase loads,
Native entropy class23 succeeds, and a worker exits0; the main remains in QPC.
Unknown-call observer returned zero hits. See bnet-startup-diagnosis.json for
scope. QMP HMP low-stack reads failed; do not use that snapshot as a complete
Windows call stack. Actual wait/clock cause is not established.
New tools/inspect-bnet-wait.py derives the exact protocol32 boundary from the
compiled WineBootstrap and matches observed main counter output1000424d8.
HOST derivation succeeds at guest400000584; not runtime acceptance.
Fresh locked artifacts/w-bnet-installer-wait-debug, session48064, is live with
this observer. Command/log: ../Build/w-bnet-night/installer-wait-debug-{command.json,log}.
Runtime inputs frozen. Next inspect its stopped main Windows stack before any
fix. Backend sourcee6c554dd unchanged; Wine ownermain d0da15b, wincompat main
38fabd7 before this handover. No publication/M1 access/login/HTTPS acceptance.
The incidental PROBE_CPU builder flag has been removed; rebuilt token PE is
byte-identical (SHA9645f186d9f7a215613f18ac77878f7fd62ece6925dc430d695c8a050ad413e3).
Quota watcher confirmed live and checked05:04UTC:97%, next05:34UTC; threshold20%.

## Main message-pump diagnosis and live server observation

Previous wait capture session48064 is terminal exploratory FAIL with a successful
independent breakpoint: TEB30000000, NativeQPC31, main counter1000424d8.
GDB reads both720-byte CPU snapshot and4096-byte Windows stack successfully
(the earlier live HMP reads were insufficient). x86 EIP320f1d3c, ESP1120a78,
EBP1120ad8; actual installer return4105e2. Original installer IAT6f45f0 resolves
to USER32!PeekMessageW, followed by TranslateMessage/DispatchMessageW; its
4105d4..410627 loop exits on WM_QUIT12. QPC itself is not proven defective.
See docs/desktop/bnet-message-pump-evidence.json for exact stack/capture hashes.
No gated breakpoint rewrite was needed; the original targeted capture succeeded.

work/bnet-server-observer adds opt-in --wine-server-refusals: unchanged server
execution plus bounded copied-header snapshots of NOT_SUPPORTED,
NOT_IMPLEMENTED and INVALID_PARAMETER. At most64 unique op/status/channel
records; no guest pointer dereference or per-iteration flood. This follows the
independent stack diagnosis and is diagnostic instrumentation, not a semantic
fix or a GUI acceptance claim. Default mode keeps observations off.
Fresh locked artifacts/w-bnet-installer-server-refusals, session51727, is live;
command/log ../Build/w-bnet-night/installer-server-refusals-{command.json,log}.
Backende6c554dd plus original cryptbase; observer unknown390s / VM480s.
Runtime inputs frozen. Next inspect the server refusal records and worker/UI
progress before selecting a timer/message/other implementation. Do not infer a
missing timer from static code alone. Current source changes are uncommitted.
Both preceding cryptbase/wait-debug disks retired under locks with SHA receipts;
logs, stopped captures and accepted references retained. No publication/M1 access.

## Next concrete service: real window timers

The live bounded observer now captured op126/channel1 NOT_SUPPORTED:
set_win_timer(window10024, msgWM_TIMER113, rate10ms, id0, lparam0).
Pinned Wine server_protocol.h and server/queue.c confirm the exact request and
ownership semantics. Evidence: docs/desktop/bnet-window-timer-boundary.json.
This is a concrete prerequisite; not proof it alone produces login.
Next implement queue-owned window timers126/kill127 with real monotonic due
state, queue wake bits, low-priority synthesized WM_TIMER and periodic rearm,
filter/non-consuming peek, cancellation at kill/window/thread teardown and
clean lifetime. Preserve same-process window ownership and scoped refusal of
foreign process cases. Thread timers require allocated collision-free IDs;
window timer id0 is a valid stored key (Wine's public API maps reply0 toTRUE).
Do not fabricate periodic messages without actual due state or skip cleanup.
Host clock/layout/ownership/coalescing/refusal tests plus a public Windows timer
probe should precede the real installer rerun. No kernel change identified.
Current observer session51727 is still live and inputs frozen. Diagnostics only
are on work/bnet-server-observer; no semantic timer implementation started yet.

## Observer batch closed, timer worktree ready

Session51727 is terminal exit1 after deliberately interrupting its debugger
with SIGINT once the actual timer refusal had been captured. See profile
observer-stop-reason.json; do not present its zero generic hits as a completed
390s observation or an app acceptance gate. Its isolated disk is retired under
lock after no lsof consumer; serial, captures, receipts and stop reason retained.
The bounded observer is verified compiled (marker in binary) and exercised by
the genuine installer op126 record. No semantic compatibility change in this lot.
Prepared clean ../Build/w-bnet-timer-source, branch work/w-bnet-timers, base
e6c554dd (queue163); no timer code changes yet. Accepted source references stay
unchanged. Next add timer126/127 support there, its owned queue/poll integration
in wincompat, HOST/layout/public Windows timer gates and the installer rerun.
No live VM left from this lot; quota watcher remains live. No publication.

## Window timer implementation pending runtime verification

Clean source ../Build/w-bnet-timer-source now f4073287, branch work/w-bnet-timers,
queue164 exported in wine-aros. Owned queue timers support126/127, real monotonic
expiry and QS_TIMER/event readiness, low-priority synthesized messages, periodic
coalescing, filter/non-consuming peek, thread timer IDs, same-process window
thread routing, replacement/kill and window/thread retirement. Coordinator poll
and126/127 routing are on wincompat work/bnet-timers, uncommitted.
HOST sanitizer queue suite12 groups plus pinned header/layout assertions pass:
../Build/w-bnet-night/window-timers-host/result.json. Exact164-patch replay tree:
e366efd7471e24e2332c11e127357afeaae9a426. This is HOST-only; runtime pending.
Public x86 PE artifacts/w-bnet-window-timers-pe/console.exe builds and checks
window and thread timers through actual SetTimer/GetMessage/KillTimer, replacement
and closure. Builder --window-timers. First runtime w-bnet-window-timers failed
before timer entry: product linger45s ended during GUI DLL loading; independent
stopped guest receipt retained. No source fix inferred from that timeout.
Fresh locked artifacts/w-bnet-window-timers-long, session60023, is live with
same source/PE, maximum linger300s and WoW session240s. Runtime inputs frozen.
Command/log ../Build/w-bnet-night/window-timers-long-{command.json,log}.
Next inspect terminal proof, independently debug any failure, then rerun actual
installer with timer source and original cryptbase. Timer queue marker is
[WCONTIMER] live=0 PASS and now required by the harness alongside prior gates.
No source/core/kernel or FEX modification outside owning compatibility code.
Wine owner work/bnet-timers has marker-count tool/patch164/series uncommitted;
wincompat work/bnet-timers has controller/payload builder/probe changes.
No online publication or native M1 access; no Battle.net login/HTTPS proof.

## Current timer runtime attempts (latest supersedes earlier live entry)

Session60023 / w-bnet-window-timers-long is terminal FAIL: the original probe
returns exit180 at CreateWindowExW(STATIC), before any timer call. No timer
runtime acceptance. Builtin STATIC failure is unresolved; last-error was not
captured. Do not patch it speculatively or claim this probe qualified builtins.
Exact original C/builder/user32 exports are archived under
artifacts/w-bnet-window-timers-pe/{source-at-build.c,builder-at-build.py,user32-at-build.def};
all three hashes equal the original PE receipt. Native source remainsf4073287.

The revised public probe uses its own RegisterClassW/DefWindowProcW class, like
the actual installer. It preserves timer/wake/replacement/kill checks, unregisters
the class and reports actual GetLastError in encoded exit status if creation fails.
PE: artifacts/w-bnet-window-timers-registered-pe/console.exe. Fresh locked
artifacts/w-bnet-window-timers-registered, session77128, is live with the bounded
server observer enabled; linger300 / WoW240. Actual installer also has a fresh
separate locked profile artifacts/w-bnet-installer-timers, session89174, backend
f4073287 and original cryptbase, unknown observer390 / VM480. Both inputs frozen.
Commands/logs: ../Build/w-bnet-night/window-timers-registered-{command.json,log}
and installer-timers-{command.json,log}. Check both real handles before retry.
No source/core/kernel/FEX semantic changes outside the owning compatibility
repos. No publication, native M1, visible Battle.net login or HTTPS acceptance.

## Latest timer test status: registration boundary, no runtime timer pass yet

Session77128 / w-bnet-window-timers-registered is terminal FAIL. The revised PE
returns131198 =0x20000|126 at RegisterClassW: ERROR_MOD_NOT_FOUND. No timer call
has executed in either failed public window probe. Preserve this distinction.
The bounded copied-server observer has no refusal record in this probe, so do
not assume a backend timer error or infer the exact missing module yet.
Actual installer session89174 remains live; Native windows are created and
op126 refusal is absent with queue164, but no timer-delivery or UI claim yet.

Next independently debug the failed registration before semantic fixes. Existing
tools/inspect-wgui-surfaces.py lines85+ contain a working Native PEB/Ldr module
walker: TEB+60 -> PEB+18 -> Ldr+10 list, entry name+58/+60, base+30,size+40.
Current WoW Native TEB30000000, PEB30100000. The actual Native ntdll syscall
map is ../Build/w-bnet-night/native-service-names.json; Native basic-system query
entry200064da0 was used by the older inspector as a loaded-Win32u gate.
Resolve Native Win32u RegisterClassExWOW export RVA from artifacts/wv-4-link;
match custom class PomTimerProbe, capture Native arguments/return and both
TEB64/TEB32 last errors. Inspect owned server packet replies if it reaches the
class RPC. Avoid guessing module/base addresses. Actual installer reaches real
window creation, so compare profile/module setup as well as callback/class path.
Probe profile stages62 x86 DLLs; installer stages63 including original cryptbase
plus --wine-unix-helpers, CA bundle and BSP networking. The probe lacks those
extra features; their causal relevance is unproven. Stronger thread-only timer
diagnostic can supplement, but must not replace the requested full window gate.

Wincompat candidate commit d1b7141 is on work/bnet-timers; Wine sourcef4073287,
queue164 exported but Wine owner branch changes remain uncommitted. Both VM
runtime input sets were frozen; only docs/provenance archival changed. All
original STATIC probe source/builder/exports were reconstructed and hash-checked
against its receipt. No publication/M1 access. Next quota refresh05:34UTC.

## Timer gate PASSED; earlier class failures were an incomplete test profile

artifacts/w-bnet-window-timers-gui/result.json is terminal DIAGNOSTIC_PASS,
session5620 exit0, backendf4073287/queue164. The genuine public Windows x86
window/thread timer test passes blocking GetMessage, replacement/peek/kill,
class/window closure, independent53-byte stdout, exit0 and zero resources.
Two Native windows are closed without forced teardown. Evidence:
docs/desktop/window-timer-evidence.json. HOST12 groups/layout and full164 replay
match. Exact DLL/runtime configuration now matches the actual installer.

The earlier probe commands derived from a console fixture omitted
--wine-server-classes AND --wine-server-atoms; independent inner-call trace
artifacts/w-bnet-wow-class-inner-debug/wow-class-capture.json proves calloc
succeeds and create_class203 is refused at transport execute. The actual
installer profile always enabled those features. No missing-module/STATIC
semantic bug was demonstrated. Native50 and stale x86LastError126 remain a real
separate PE-mode error-propagation concern: Unix Wine's RtlSetLastWin32Error
(dlls/ntdll/unix/env.c:2428) updates both TEBs, PE ntdll/error.c only Native.
A future Win32u PE-local adapter should preserve that Unix contract, not blindly
copy stale errors around every WoW64 call. No fix made yet; don't modify FEX.

Harness --wine-server-refusals now requires GUI server classes and rejects the
old incomplete command before any build/VM (negative check passed). Also fixed
generic receipt metadata: custom console programs no longer inherit standard
fixture file_roundtrip/worker_values/worker_exit_codes. The raw timer receipt
remains immutable; its evidence explicitly excludes those three irrelevant
fields, retaining the actual stdout/thread-count/exit/resource proof.

All sessions5620/34017/75725/89174 are terminal. Actual installer with timers no
longer logs the missing126 service or an unknown generic call; main busy QPC
output subsides after a worker exits0, but no screenshot/delivery/login proof.
Next inspect actual WM_TIMER dispatch/wait and capture the real framebuffer.
Wine owner candidatebc78c1f is ready for local integration; wincompat candidate
contains timer coordinator/probe, bounded diagnostic guards and precise receipts.
Quota05:34UTC96%, next06:04UTC. No publication or M1 access; login/HTTPS unproved.

## Actual installer timer preparation captured; next GUI flow is live

Session17037 is terminal exploratory FAIL with useful independent evidence:
actual Native NtUserMessageCall(msg113, kind3001) for window10024, timerID0,
lparam0 returnsTRUE and resolves Unicode WndProc412480 inside the installer.
Exactly one preparation observed. Both real frames show only AROS Shell; no
visible Battle.net UI or handler-completion claim. See
`docs/desktop/bnet-timer-dispatch-evidence.json`. Source analysis shows the app
also handles timerID1; do not infer wrong-ID semantics from a deduplicated first
request (there may be multiple timers). No timer-ID patch made.

Current fresh locked profile `artifacts/w-bnet-installer-gui-flow`, session14558,
process5014, uses `tools/inspect-bnet-gui-flow.py`. It observes actual Native
SetTimer arguments/returns, GWL_USERDATA get/set, callback preparation, bounded
interruption snapshots and framebuffer. Same frozen backendf4073287/queue164.
Command/log `../Build/w-bnet-night/installer-gui-flow-{command.json,log}`.
Do not modify its hashed inputs until terminal. New source/tool commits are on
work/bnet-timer-dispatch; owner timer batch is already locally integrated.
All previous VM handles are terminal. Quota watcher remains active; no publication.
