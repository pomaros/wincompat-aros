<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Battle.net night goal

The goal is active: real Windows Battle.net login UI on native AROS/M1, ready
for John to enter credentials. No Battle.net window, HTTPS or M1 execution has
been qualified. Real minimal Windows x86 execution and public Winsock IPv4
resolution pass under QEMU. Compilation, HOST checks, component diagnostics
and actual application acceptance remain distinct.

## Standing directions

- Make decisions autonomously; record questions here. No decision needs John now.
- Nothing is published online, including pushes to our own/private repositories,
  until discussed with John. All commits below are local. No upstream submission.
- Quota watcher PID4155, tool session30474, checks every1800s. Read
  `~/.local/share/codex-quota/aros-watch.json` before stages. Last observed
  05:04UTC:97%, next05:34UTC. Below20%: close operations, update this file,
  pause the goal and stop. Watcher does not stop builds/VMs itself.
- QEMU first. No M1 boot/deploy/install in this batch. Earlier read-only proxy
  identity passed on `/dev/cu.usbmodemC02G906XQ6LW1`; re-read native milestones
  and target-control instructions before any further target access.
- Generic OS belongs to aros-core, Apple code stays private in pomaros-native.
  Core and product pins are unchanged by the networking work. Preserve accepted
  references; fresh locked bounded profiles only. Debug before speculative fixes.

## Accepted progress

- `artifacts/w-bnet-wow-stack-entry/result.json`: real Windows x86 PE through
  unmodified FEX WoW64 and Wine; stdout, exit0, zero resources. No x86 workers.
- `artifacts/w-bnet-arm64-regression/result.json`: actual ARM64 CPU/exception/
  console/file regression,10 joined workers and clean rundown.
- `artifacts/w-bnet-root-transfer-desktop-retry`: actual private crypt32 helper
  transport of118 public roots/127103 DER bytes, CRC315475cc; independent disk
  reread matches Python decoding exactly. Same PE rejects117-root bundle.
  This maps crypt32 unresolved and calls its private helper: no public crypto,
  chain/signature or HTTPS acceptance. See docs/desktop/CERTIFICATES.md.
- `artifacts/w-bnet-native-network/verdict.json`: actual maintained native
  bsdsocket/DHCP/example.com DNS probe, stack and observer pinnedCPU0.
- `artifacts/w-bnet-winsock-dns-start/result.json`: public Windows x86
  WSAStartup/gethostname/getaddrinfo(example.com:443)/gethostbyname/numeric IPv4,
  freeaddrinfo/WSACleanup, independently reread stdout and zero-resource exit.
- `artifacts/w-bnet-winsock-refusals/result.json`: public Windows short buffer,
  numeric IPv6/invalid address/oversized name errors, then valid lookup and clean
  exit. See docs/desktop/winsock-dns-evidence.json. CPU0-only resolver diagnostic:
  no AFD socket/TCP/encrypted TLS, unpinned SMP or M1 qualification.

## Current installer investigation

Official installer version2.0.0.4232 is I386, SHA256
f4643a2086c0cecb1ab68cc601bf38c1a0a6f7ef5914ad03375cc9449385bec6,
retained in `../Build/w-bnet-night/downloads/Battle.net-Setup.exe`.
Its62 staged I386 dependencies build, but DLL compilation is not compatibility.

`artifacts/w-bnet-installer-network` passes the former DLL-initialization failure
then terminatesc0000409. Independent payload breakpoint in
`artifacts/w-bnet-installer-network-payload-debug/call-stacks.json` captures
x86EIP6b2b47/ECX5: CRT invalid-argument fastfail. Real STARTUPINFO has
cbReserved2=2 because our absent RuntimeInfo became an allocated two-byte empty
string. The CRT reads it as an inherited descriptor table. See
`docs/desktop/bnet-startup-diagnosis.json`; frame chain is in
`../Build/w-bnet-night/installer-invalid-argument-frames.json`.

Wine patch159 preserves absent fields with zero Length/MaximumLength/Buffer in
both layouts. Sanitized process/layout tests pass and reject the old serializer.
Full159 replay matches treeba356b7c9df54846d682176b8d8b11f7934bc66f.
The first corrected run `artifacts/w-bnet-installer-startup` fails the desktop
barrier before Wine; independent stopped-guest capture PASS shows CPU idle.
It does not test the correction. Desktop startup is intermittently rejected;
no readiness gate or kernel code was weakened. Earlier failed debugger profiles
and their captures remain; two obsolete terminal disks were retired with
lock/lsof/SHA receipts. The actual termination-capture disk stays retained.

The corrected retry `artifacts/w-bnet-installer-startup-retry`, session64587,
is terminal: actual installer advances beyond the CRT fastfail, then holds
on unimplemented NtOpenEvent (native id40/protocol1). Its stopped CPU/register
capture is PASS; no GUI accepted. It uses frozen source
`../Build/w-bnet-startup-source` at4b1f9468, patched queue159. Command/log:
`../Build/w-bnet-night/installer-startup-retry-{command.json,log}`. Debugger
breakpoint0x400000bb4 is derived from the exact WineBootstrap rodata termination
branch (2f64 minus WineBootstrap23b0 plus guest400000000). The event capture `artifacts/w-bnet-installer-event-debug/call-stacks.json` is
terminal and records native id40, root350, access100002, flags0 and140-byte
UTF16 `Local\{C15730E2-145C-4c5e-B005-3BC753F42475}-once-flag...`.
No question required: implement real local event lookup/create/lifetime.

Queue160 in `../Build/w-bnet-event-source`ceaf2665 adds per-open handle rights,
controller-local ASCII names, Local aliases, OPENIF, fragmented protocol6,
NtResetEvent and bounded named-event lifetime. Actual Windows x86 public API
probe `artifacts/w-bnet-named-events/result.json` is DIAGNOSTIC_PASS:81 stdout
bytes independently reread, named aliases/rights/reset/waits/recreation, exit0
and zero resources. See docs/desktop/named-events-evidence.json. HOST event,
wait, thread and named-capacity tests pass; thread tool's stale8-marker count
was corrected to9 after inspecting all successful assertions. Full160 replay
matches treebafc0c202718a35e4a792b006a09e367cbed98a4.

The ARM64 multiworker regression in
`artifacts/w-bnet-arm64-event-regression/result.json` is terminal DIAGNOSTIC_PASS:
10 joined workers,105 stdout bytes independently verified, exit0 and zero resources.
Event batch is locally integrated and its owner branches deleted: wincompat
main285054a, wine-aros maine32acbf; no publication. The initial generic observer
`artifacts/w-bnet-installer-events` stopped too early at known NtFreeVirtualMemory
(id1e), so it did not test installer advancement. Its filter was corrected.
The retry `artifacts/w-bnet-installer-events-retry`, session68947, is terminal:
the observer also intercepted known NtAreMappedFilesTheSame (id6c). The filter
now derives known protocol1 services from the actual controller source, with
main termination retained as an observation point. These early exploratory
stops are tool limitations, not installer regressions.
The controller-bound run `artifacts/w-bnet-installer-events-controller-debug`,
session25510, is terminal exploratory FAIL: it advances beyond NtOpenEvent,
creates Native window objects, calls NtCreateThreadEx (id85/protocol18), then
loops on NtQueryPerformanceCounter. Stopped CPU/register capture PASS.
Screenshots show only AROS Shell, including after its depth gadget was clicked;
no visible Battle.net/login claim. See docs/desktop/bnet-startup-diagnosis.json.
It used backend source
`../Build/w-bnet-event-source`ceaf2665 with `--wine-named-events`; command/log in
`../Build/w-bnet-night/installer-events-controller-debug-{command.json,log}`. Observer derives
fallthrough/termination addresses from the exact ELF and source-bound service
exclusions, captures first unknown
native service or termination with registers/x86 context/OBJECT_ATTRIBUTES.
The small x86 request capture `artifacts/w-bnet-x86-threads-debug` is terminal:
NtCreateThreadEx protocol18 has flags1, ZeroBits7fffffff, default stack sizes and
valid two PS_ATTRIBUTE outputs. The old parser rejected that mask. New source
`../Build/w-bnet-thread-source`254bfde1 admits explicit2/4GiB masks, builds
owned TEB64/TEB32/CPU snapshots and guarded low stacks in the existing VM ledger.
Child bootstrap uploads its6-page snapshot before ready/suspended publication;
joined retirement frees both reservations. Native ARM64 zero-mask path stays
separate; native helper threads in a WoW64 process/default-nonzero stack hints
are not admitted by this initial profile.

The first low-thread run creates both real children but reaches unsupported
NtAlertMultipleThreadByThreadId. Independent capture
`artifacts/w-bnet-x86-threads-alert-debug/call-stacks.json` records count1,
reserved0/0 and actual TID4. Queue162 adds bounded owned raw-array transport,
validates every TID before signaling existing protected alert events and polls
real waiters. HOST data/fragment/lifetime tests pass.

**Accepted:** `artifacts/w-bnet-x86-threads-alerts/result.json` DIAGNOSTIC_PASS:
actual x86 file roundtrip, two worker functions publish100/101, synchronize,
join, exit0,66-byte stdout independently reread, zero pages/pending services.
See docs/desktop/wow64-thread-evidence.json. This does not qualify mixed-bitness
process trees, browser/HTTPS or native hardware.

**Terminal:** ARM64 CPU/exception/console10-worker regression passes at
`artifacts/w-bnet-arm64-wow-thread-regression/result.json`:105 independently
reread stdout bytes, exit0, zero retained pages/pending services. Full162-patch
replay matches tree dab9de667e51e1a2c0847ae0c3f81f875ca95e4c.
Source254bfde1 contains queues161/162. No publication. Locally integrated: wincompat mainf8eec49, Wine owner maind34def1; task
branches removed. The first installer rerun
artifacts/w-bnet-installer-threads terminated as exploratory FAIL: the110s
observer deadline expired during actual loading/NLS before thread creation,
with zero unknown-call hits. Do not claim this run passed creation.
The longer rerun is terminal exploratory FAIL with a useful independent capture:
artifacts/w-bnet-installer-threads-long/call-stacks.json. Actual installer now
creates two suspended x86 workers and its real NtAlertMultipleThreadByThreadId
calls succeed. The second worker reaches missing NtOpenProcessToken0xb5,
process=-1, desired_access=TOKEN_QUERY8, output1000e2578, TEB1ae0000.
Native PE service table confirms the function identity. Current token backend
supports only TokenUser on pseudo-handles; next implement owned query-only
token handles, rights, real query/close lifetime and refusal tests, then rerun.
Do not substitute fabricated administrative privileges. More token queries may
follow; capture them before choosing their semantics. Still no Battle.net UI,
login, encrypted HTTPS or native M1 acceptance. No VM left running from this lot.
Command/log: ../Build/w-bnet-night/installer-threads-long-{command.json,log}.

## Current query-token batch

Queue163 source ../Build/w-bnet-token-source e6c554dd adds owned query-only
current-process token handles to the common process handle table, reuses the
existing native-user TokenUser identity, enforces per-open rights and normal
close/duplicate lifetime, and transports the real output handle through Native
ARM64 ntdll. No privilege adjustment/impersonation/admin authority is admitted.
HOST sanitizer/layout tests: ../Build/w-bnet-night/token-handles-host/result.json
passes. Full163 replay matches b7fa35582e504d9e3f4e43a06fb47f6d2c30b4ae.
Real Windows x86 test artifacts/w-bnet-token-handles serial shows PASS:
58-byte independent stdout, correct SID, short length, denied access and stale
handle refusals, exit0, zero pages/services. Terminal result.json confirms DIAGNOSTIC_PASS, session39149 exit0. Public PE builder supports --query-token.
Actual installer exploratory rerun is live: artifacts/w-bnet-installer-token,
session30739, same backend; observer390s / VM480s. Runtime inputs frozen.
Locally integrated: Wine owner maind0da15b, wincompat main742ab75;
task branches removed.
No publication, no M1 access, no visible Battle.net login or HTTPS acceptance.

W-OBJ is added to the roadmap: a common typed namespace/broker must qualify
cross-process identity, event/mutant cross-type name collisions, inheritance
and wake/close lifetime before the Battle.net browser/agent tree. This local
provider does not supply those semantics; Global/non-ASCII/security/QoS and
generic-access mappings are explicitly outside its diagnostic profile.

## Source routing and continuation

- wincompat-aros local main285054a, work/bnet-threads carries live controller/observer/
  handover edits; wine-aros local maine32acbf. Networking batch
  integrated, owner work/bnet-network branches deleted, no publication.
- Frozen Wine sources: `../Build/w-bnet-wine-source`fa766b49 (queue157),
  `../Build/w-bnet-network-source`c1c79528 (158), startup source4b1f9468 (159).
  These are compatibility worktrees, never a second generic OS tree. Accepted
  root baseline `../wincompat-root-reference` remains detached4f5df6e.
- Shared core/mainbe6ff43dc6671bb30d9e53d7b672fd83663c0281 unchanged. SDK
  `../Build/w-gfx-main-sdk`; resources/kernel delta/clipboard from matching
  `../Build/w-gfx-main-review`. Component-delta/API35 QEMU evidence, no coherent
  full application or native hardware acceptance.
- Pinned unmodified FEX source `../Build/w-fex-source`d321f49f, WoW64 DLL in
  `../Build/w-bnet-fex-wow64/Bin/libwow64fex.dll`. Never patch or submit FEX.
- Public root bundle metadata: docs/desktop/certificate-bundle-evidence.json.
  No private keys/keychain, credentials or M5 prefix copied. D4Mac reference is
  local `../references/d4mac-wincompat`0b5dc10c; no GPTK/macOS runtime on AROS.
- Native package `../Build/w-bnet-night/network-wine` has source-bound receipt
  and binaries; standard maintained SMP/network packaging guard is unchanged.
  Probe stack/controller CPU0 affinity is an explicit separate diagnostic.
- `tools/build-winsock-dns-probe.py` builds the public I386 resolver workload;
  `--refusals` selects errors/recovery. Original positive PE SHA256 is
  544c33dc6587b779497a919d176217bc0f9cf9f5c9da1444fbdb7394939c5834;
  the maintained recipe reproduced it byte-for-byte. `tools/test-dns-wire.py`
  records sanitizers and pinned Windows32/64 header layout checks.

Next: inspect the small x86 thread request and implement/qualify the observed
thread boundary, then rerun the real installer.
AFD sockets, encrypted TLS/Schannel, x86 child threads, mixed/child processes,
browser/GUI and native AGX/interface4 remain genuine work. Nonnumeric resolver
failure can enter Wine's local-FQDN fallback: Windows computer-name registry
configuration is not qualified. W-CON/TLS means thread-local storage, never
TLS encryption. The SDK supplies mbedcrypto but no complete TLS library.
Credentials and interactive login stay with John. Close batches with local
integration, focused gates and cleanup of our obsolete resources only.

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
