<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Battle.net night goal

John authorized work toward the actual Windows Battle.net login screen on
native AROS/M1, ready for him to enter credentials. The goal is active; a login
screen, HTTPS, physical input and a relaunch procedure are required for success.
Real minimal x86 execution and public Winsock IPv4 resolver execution pass under
QEMU. No Battle.net login screen or HTTPS is established.

## Current Windows networking checkpoint

`artifacts/w-bnet-winsock-dns-start/result.json` is DIAGNOSTIC_PASS:
actual Windows x86 WSAStartup, gethostname, getaddrinfo(example.com:443),
gethostbyname, numeric IPv4 lookup, freeaddrinfo and WSACleanup; independently
reread stdout, exit0, no pending services or retained pages. The actual native
DHCP/DNS gate also passes. This is IPv4 resolver execution, not TCP/HTTPS.
See docs/desktop/winsock-dns-evidence.json. Networking and the Wine controller
are deliberately CPU0-pinned; broader SMP socket use is not qualified.
The maintained probe builder reproduces the exact accepted PE SHA256.

Official installer `artifacts/w-bnet-installer-network` passed the former DLL
initialization failure but terminatesc0000409 before a window. Independent
payload breakpoint `artifacts/w-bnet-installer-network-payload-debug` captured
EIP6b2b47,ECX5 (invalid-argument fastfail). The actual STARTUPINFO has
cbReserved2=2 because our absent RuntimeInfo received a two-byte empty string.
Its CRT treats this as an inherited descriptor table. See
`docs/desktop/bnet-startup-diagnosis.json` and captured x86 frame chain under
`../Build/w-bnet-night/installer-invalid-argument-frames.json`.

Wine correction4b1f9468 in `../Build/w-bnet-startup-source` preserves absent
optional fields with zero Length/MaximumLength/Buffer for both Windows layouts.
Sanitized HOST tests pass and reject unchanged pre-fix code. Patch159 is exported
but not yet committed in wine-aros. The first corrected installer retry
`artifacts/w-bnet-installer-startup`, session58715, failed the desktop barrier
before Wine; stopped-guest capture PASS shows CPU idle. It does not test the
CRT correction. command/log in
`../Build/w-bnet-night/installer-startup-{command.json,log}`. Sources for ongoing runs stay frozen.

Wine owner queue158 is integrated locally on mainfee3013 (no push); replay
matches developmentc1c79528/treeb88d512f83aaa16110f3705ed45c7012a41dad65.
Wincompat network branch still has uncommitted implementation and evidence.
The public API refusal probe initially exits132: nonnumeric getaddrinfo error
triggers Wine's local-FQDN fallback; Windows computer-name configuration needs
separate qualification. A numeric-only refusal probe is compiled in
artifacts/w-bnet-winsock-errors-numeric-pe and passed in `artifacts/w-bnet-winsock-refusals`, session47282 terminal. It covers
short buffers, IPv6/numeric/oversized input errors and successful recovery.
Quota latest observed check:03:04UTC,98%; next scheduled03:34UTC.
Historical checkpoints below are superseded where this section differs.

## Standing directions for this run

- Make implementation choices autonomously; record unresolved questions here.
- Nothing is published on the internet, including pushes to our own/private
  repositories, until discussed again with John. Local commits are retained.
- The quota watcher is running as session30474 (PID4155), checks every1800s,
  and writes `~/.local/share/codex-quota/aros-watch.json`. Below20%, close active
  operations, update this handover and stop. The first30-minute refresh also reports99% remaining.
- QEMU first, then M1. The target is declared AVAILABLE; John confirmed it is
  running the proxy. Read-only identity observation on
  `/dev/cu.usbmodemC02G906XQ6LW1` passed with the native `.venv/bin/python`
  and `tools/m1n1-identity`. No M1 boot or installation in this batch.

## Network/browser scope to retain

The accepted W-CON/TLS gate tests thread-local storage, not TLS encryption.
There is no HTTPS acceptance evidence in this batch. Source inspection confirms
Wine ws2_32 uses native AFD device IOCTLs and a Unix helper, and secur32's
Schannel uses a GnuTLS Unix helper. Our AROS backend does not yet provide those
services. Building the PE DLLs does not provide networking. Once x86 execution
is qualified, implement and test the native socket/DNS and encrypted-transport
boundary with real certificate validation before attempting user login. Do not
claim the old TLS fixture covers this. Battle.net's browser/child-process path
also requires actual qualification; no credentials or M5 prefix are copied.

## Latest network checkpoint and source routing

Native network profile `artifacts/w-bnet-native-network` is PASS (18.2s):
bsdsocket, DHCP and actual example.com DNS, CPU0 stack/observer alongside the
normal two-CPU Exec gate. No Windows networking or HTTPS claim. All sessions
are terminal except the quota watcher. See docs/desktop/network-native-evidence.json.
The maintained packager rejects combined SMP/network qualification; this is an
explicit separate BSP-only diagnostic delta over the unchanged accepted image.
An experimental maintained packaging option can be proposed after TCP/lifetime
qualification; no guard was removed or reference image changed.

Root service integrated locally: wincompat main4f5df6e; wine-aros main83c045f.
Both owners develop on work/bnet-network. No pushes. Frozen wincompat reference:
../wincompat-root-reference at4f5df6e. Frozen Wine root source remains
../Build/w-bnet-wine-source atfa766b49; new network development source is
../Build/w-bnet-network-source on work/w-bnet-network, also starting atfa766b49.
Use frozen snapshots for source-bound tests so development can continue without
changing their input hashes. These are compatibility-source worktrees, no OS copy.

Next implementation: real typed Winsock helpers and AFD sockets using existing
native bsdsocket APIs. Preserve explicit unsupported errors; do not make a
fake network provider merely to pass DLL attach. BSP-only operation is the
qualified network scope; use a dedicated pinned actor or an explicit diagnostic
process affinity, and keep unpinned/SMP/network claims separate.
WatcherPID4155 reports98% at02:34UTC; next03:04UTC. M1 remains untouched.
Older sections below are historical.

## Current checkpoint: root transfer passed, Winsock next

No active QEMU/build session. Wine development source is fa766b49 (queue157),
full replay matches tree4d9a4931083a365b1145115bdcf11987a8d11e03. The real root
provider and x86 fixture pass:118 roots,127103 exact DER bytes independently
reread from the Windows file; stale helper revoked after module unload, exit0,
zero retained pages. The unchanged PE rejects117 roots with exit90.
See docs/desktop/certificate-bundle-evidence.json and the linked receipts.
These are private helper/data/lifetime checks, not X.509 or HTTPS validation.

Actual installer `artifacts/w-bnet-installer-cert-helper` passes crypt32 helper
attach (id1002/func0 for handle4352000031450001), then exits c0000142 at the
WS2_32 host-helper query (base329f0000/class1001). No window. Next: native
network qualification, typed Winsock resolver helpers and AFD sockets. Existing
SDK includes AROSTCP/virtionet and RS_getaddrinfo/RS_getnameinfo in bsdsocket;
POSIX netdb entries in core posixc.conf are commented, so use native APIs.
Do not register a fake networking provider or bypass crypto checks.

Local foundation integration: wincompat main9c46f6a, wine-aros main470ed3e;
new owner branches are work/bnet-host-helpers. Root service batch is being
committed there; nothing is pushed. Build/w-bnet-wine-source remains the selected
Wine worktree on work/w-bnet. Quota watchdogPID4155 is live:98% at02:04UTC,
next02:34UTC. M1 has not been booted, installed or touched since its read-only
proxy identity check. Older sections below are historical and superseded.

## Current stage: Wine crypto host helpers

All QEMU/build observers are terminal. Last diagnostic:
`artifacts/w-bnet-unix-helper-debug/call-stacks.json`, two matching class1001
queries (bcrypt and crypt32), no debugger error. The full installer profile
`artifacts/w-bnet-installer-full-dlls` fails c0000142 at crypt32 initialization;
no window. The static62-module I386 dependency set is compiled and retained.
The ARM64 CPU/exception/file regression passes with ten joined workers.

Original certificate store code in src/certs plus tools/test-certs.py passes
HOST sanitizers and independent decoding for118 pinned public roots. Receipt:
Build/w-bnet-night/cert-store-atomic/result.json. This does not verify X.509,
signatures, HTTPS or user login. The next implementation is typed host-helper
admission and a real certificate enumeration provider; PFX/other unavailable
services must fail explicitly. Preserve Wine PE DLLs, certificate checks and
source ownership; do not make crypt32 attach succeed via a fake service.
No active VM consumes the wincompat source. Publication stays prohibited.

## Accepted minimal x86 checkpoint

`artifacts/w-bnet-wow-stack-entry/result.json` is DIAGNOSTIC_PASS. The genuine
I386 program produces34 independently verified stdout bytes, exits0 and drains
all pages. Unmodified FEX, Wine155, API35, corebe6ff43dc6, QEMU only. No workers,
Battle.net UI, networking or M1 application qualification. Session52642 is done.
The exact initial ESP correction (StackBase-16) is verified in this receipt.
Next: retain this checkpoint locally, rerun the actual installer with its built
I386 DLL set, and qualify x86 threads plus native64 regression when appropriate.
Nothing is published. WatcherPID4155 reports98% at01:34UTC; next02:04UTC.

## Live continuation update: initial x86 stack correction

The entry debugger captured EIP3804d05c (I386 RtlUserThreadStart), write fault
at1121008 with ESP1121000. Bootstrap ESP equalled StackBase; Wine's ARM64 WoW64
and i386 initial-thread code both use StackBase-16. The controller now applies
that exact ABI. Active run: session52642, `artifacts/w-bnet-wow-stack-entry`;
its source inputs are frozen. The previous debugger session83415 is terminal.
No execution/exit PASS yet. Source queue155 and publication hold stay as below.

## Current continuation: queue155 and second exception investigation

The active QEMU run is session83415, `artifacts/w-bnet-wow-entry-debug`.
Its source inputs are frozen: Wine development HEADff0b4fec, tree
bded1962a654b361c6674ac9df9927e39a2d0e47, full155-patch replay PASS.
The owning wine-aros branchwork/bnet-night is clean at470ed3e, local only.
The observer stops at native NtRaiseException/NtTerminateProcess and records
x86 CPU state. Current source/build/run commands are in Build/w-bnet-night.

The prior x86 fault was located precisely at ntdll32 locale_init+0x5a,
EIP3802f4da, reading412b0010: a native NLS mapping pointer was truncated.
The bootstrap now uses a separate low data arena39000000..40000000.
That exposed missing sort/normalization data in native KernelBase init_locale;
`w-bnet-wow-nls-fault/call-stacks.json` independently captures that failure.
Queue154 maps actual pinned sortdefault/norm* tables, with HOST controls.
The next hold was NtTestAlert f8. Queue155 invokes the existing live-channel APC
provider rather than unconditionally succeeding. Its HOST checks pass.

`w-bnet-wow-smoke-minimal` includes no GUI/clipboard fixtures and reaches those
initialization steps, but still terminates with c0000005 before expected stdout.
Do not claim x86 application completion, networking, Battle.net UI or M1 runtime.
This current section supersedes live handles and queue revisions below.
Quota refresh at01:34UTC reports98%, next check02:04UTC; watcherPID4155 stays live.

## Latest diagnostic checkpoint

Wine queue147–153 is committed locally in wine-aros at eefdd86 on
work/bnet-night. Full replay matches the development source (including graphics
145/146), HEADaea2e2d2, treea41c6272b08af519981f9ec61dc7355412833d0b.
Component sanitizer/layout checks pass; compilation and replay are not runtime
acceptance. See [groundwork receipts](docs/desktop/wow64-groundwork-evidence.json).

The actual installer reached x86 Wine loader code through unmodified FEX.
The initial profile was missing32-bit kernel32; SysWOW64 staging and a separate
low-address image arena now open/map kernel32 and kernelbase. Queue153 handles
the observed ZeroBits7fffffff image-map request, validates the complete placement
and retires high provider placements before copying/publishing.

The minimal x86 smoke program is compiled at artifacts/w-bnet-wow-smoke-pe.
Its first guest run artifacts/w-bnet-wow-smoke terminates with c0000005 before
expected stdout; no Windows application PASS. The active follow-up is session47045,
artifacts/w-bnet-wow-smoke-debug, with native NtRaiseException/NtTerminateProcess
breakpoints and captured x86 CPU context. Preserve this live run's source inputs.
The earlier observation, SysWOW64 trial and DLL builds are terminal.
Build/w-bnet-night retains exact commands, logs and32-DLL compilation hashes.

Disk cleanup completed:121 identical lavapipe files in terminal profiles share
immutable backing. Paths and SHA256 contents are preserved. Manifest:
`../Build/w-bnet-night/immutable-lavapipe-dedup.json`; about12GiB available.
No accepted SDK, profile reference, source or Apple build was deleted.

The following detailed bootstrap history predates this checkpoint; source
commits/export state in it are historical. No publication is authorized.

## Concrete inputs and work

- Official installer: `../Build/w-bnet-night/downloads/Battle.net-Setup.exe`,
  version2.0.0.4232, PE32/I386. SHA and434 direct imports from17 libraries:
  [installer evidence](docs/desktop/bnet-installer-evidence.json).
- D4Mac reference is already pinned at0b5dc10c. John's M5 successfully ran
  Diablo IV using D4Mac. Its launcher uses a32-bit Battle.net/CEF path and x86
  VC++ dependencies; macOS's runtime is a reference, not an AROS binary provider.
- Pinned unmodified FEX d321f49 builds `libwow64fex.dll` for native ARM64,
  importing wow64.dll and ntdll.dll. [Build receipt](docs/desktop/fex-wow64-build-evidence.json).
  Build `../Build/w-bnet-fex-wow64`; compilation is not x86 execution evidence.
- Wine's x86 ntdll and ARM64 wow64/wow64win DLLs built in
  `../Build/w-bnet-wine` from e476e630. Host tools remain in w-con-wine-tools.
- Wine backend worktree `../Build/w-bnet-wine-source`, branchwork/w-bnet:
  8b51e2ab adds PE32 image metadata;2e5af0fb adds bounded normalized32-bit
  process parameters. Both HOST checks pass under sanitizers and compile-time
  ABI checks. Export into the private Wine patch queue after the batch passes.
- wincompat branchwork/bnet-night: PE32 header/relocation/import support,
  exact four-byte IAT stores,4GiB bounds and HIGHLOW fixups. Sanitizer fixtures
  and actual Battle.net/ntdll32 materialization pass in
  `artifacts/w-bnet-pe32-wine`; old PE64 fixture regression passes in
  `artifacts/w-bnet-pe64-regression`. WoW64 startup integration is exploratory.
- First actual-installer attempt `artifacts/w-bnet-installer-start` stops at
  native memory reservation before Wine. Independent debugger reproduction
  `artifacts/w-bnet-address-debug/call-stacks.json` captures ntdll at8GiB,
  the PE32 main image at0x400000, then the refused TEB at0x70000000, inside
  the QEMU loader's retained allocation. No kernel protection was relaxed.
- The revised profile places TEB/PEB at0x30000000/0x30100000 and ntdll32 at
  0x38000000. The low-address attempt passed reservation, then refused publication because
  the VM allocation pool included the main image. The pool begins after the
  main image (at least16MiB). Native Wine enters its real WoW64 loader.
- New Wine commits84ccd752 and8121af26 provide architecture enumeration,
  emulation basic information and the owned32-bit PEB query. HOST checks pass.
  06feea91 adds copied address constraints and contiguous ZeroBits masks; HOST
  VM tests pass. The real FEX WoW64 module loads under AROS and allocates its
  native caches in the high window.
- The FEX allocation attempt stops after ThreadWow64Context queries. Its
  stopped debugger state is retained in `artifacts/w-bnet-fex-allocate`.
  Wine commit783c961d implements get/set of selected x86 context groups for
  the current owned WoW64 thread. New experiment session27068 is terminal;
  context experiment is `artifacts/w-bnet-fex-context` (launcher session handle
  recorded in the chat). Poll current handles/result before restarting.
- The private patch queue branchwork/bnet-night carries patches147..151.
  Full149-patch replay passes; replay151+ and export the context patch before
  closing the batch. Nothing has been pushed.
- The frozen core/main SDK remains be6ff43dc6; retained diagnostic package,
  matching clipboard and equivalence-checked kernel are in
  `../Build/w-gfx-main-review`. Product pins and accepted references are intact.

## Questions

No question currently requires John. Credentials and interactive sign-in are
reserved for him. The native AGX interface4 integration and full Battle.net
browser/network/process closure require their own actual-runtime evidence.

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
