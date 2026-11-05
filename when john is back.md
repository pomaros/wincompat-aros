<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Current status — 2026-11-05, about06:45UTC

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

No Wine VM/build is live at this handover. Quota watcher remains live.
Next: use the recorded installer-ansi-gui-flow-command.json as the base for a
fresh locked longer installer profile with tools/inspect-unhandled-nt.py and
explicit outer440, VM480/WoW420; inspect the next unsupported Native operation
or captured main exit independently. Do not keep tracing hot timer calls as a
substitute for longer application progress. Capture actual framebuffer via QMP
while live. Keep backend7cb4d1b0/queue166 and original cryptbase/full GUI profile.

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
State `~/.local/share/codex-quota/aros-watch.json`; last06:34UTC96%, next07:04UTC,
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
