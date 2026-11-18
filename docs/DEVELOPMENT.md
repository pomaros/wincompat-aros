<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Development procedure

Read the [plan](PLAN.md) and [roadmap](ROADMAP.md) before implementation.

1. Pick one roadmap outcome and its evidence requirements.
2. Route generic OS work to the canonical aros-core and Apple platform work to
   pomaros-native. Read that repository's AGENTS.md/CLAUDE.md before editing.
3. Keep original compatibility libraries here and Wine changes in the private
   wine-aros patch queue. Do not add a competing POSIX implementation.
4. Resolve sources from sources.lock.json; check repository URL, commit, dirty
   state and submodule requirements. Inspection clones are not complete SDKs.
5. Keep downloads, prefixes, logs and build output outside tracked sources.
   Use explicit sibling Build directories, not the retired integration checkout.
6. Review licenses before importing code. Preserve upstream notices. New
   standalone sources use SPDX-License-Identifier: MIT and Copyright (c) 2026
   John Knipper. AROS changes use its required APL header; Wine derivatives
   retain Wine's applicable licensing.
7. Run focused checks, record identities and limits, update roadmap status and
   the journal, inspect diff/check and commit to the authorized private origin.

Before any physical target access, read the native product's current milestone
and target-control documents. A target hold includes readiness probes. Do not
restart retired agents or board automation.

External upstream remotes are fetch-only. Publishing here is authorized;
changing visibility or sending upstream patches is a separate action requiring
John's authorization. Never transfer private Git ancestry into public aros-core.

## Concurrent work and iteration

Keep generic source changes in the shared `aros-core` Git repository. A
short-lived worktree on a named task branch isolates edits from other agents
and from a build that reads another checkout. It is not a separate maintained
kernel repository. Do not switch or edit a source checkout while a source-bound
build consumes it. Future qualification builds use a detached worktree at the
candidate commit so implementation can continue independently.

Use two explicit result classes:

- **Diagnostic iteration:** compile the affected targets and run the narrow
  QEMU demonstration in a disposable locked profile. Record the base SDK,
  source commit/diff hashes and rebuilt modules. Mark a mixed SDK with
  `DEVELOPMENT-DELTA.json`; never pass it to reference qualification tools or
  reuse its result as a coherent-build milestone.
- **Batch qualification:** integrate the reviewed commits, configure a coherent
  candidate SDK from a frozen commit, package its matching image, run the
  required targeted runtime gates, and retain the resulting receipt. Existing
  product pins and validated images change only through product integration.

Close the batch by integrating the work into its owning repository and removing
our superseded task branches, worktrees and builds after checking for unique
commits, uncommitted files and live consumers. Preserve the validated reference
and evidence needed to reproduce or diagnose the result. Never clean resources
owned by John or another agent. Inspect a stalled guest through the independent
debugger before adding speculative fixes.

## Persistent application iteration

Use the locked development VM for application debugging. Compile the affected
controller with `restricted-vm-diagnostic.py --wine-build-only`; deliver it or a
DLL using `wine-vm-control.py --control PATH put SOURCE VMWORK0:DEST`. The guest
WineDev agent flushes the destination volume after rename, then verifies CRC32
by rereading the final installed filename before acknowledging.
Use a fresh script filename for each running attempt: Execute can retain its
script lock while the program runs. Do not overwrite an executing script.
Use `run 'Run Execute VMWORK0:System/C/Launch.script'` with Stack262144 and a
unique stdout destination in each script. The command receipt acknowledges
submission; the application serial/framebuffer establishes its actual result.
Use repeated `--wine-argument=VALUE` for genuine application arguments. Compilation
only validates compiler/runtime inputs; packaged-image recipe validation runs
when an image is actually packaged or qualified.
Build the native development agent with `build-wine-dev.py`. Its TCP transport
is independent of Windows Winsock and provides no application networking proof.

Keep the installed application disk and running VM for controller/DLL changes.
Rebuild and reboot only the changed boot component when the failure is in it;
SDK reconstruction belongs to batch qualification. The selected Battle.net loop
uses4096MiB physical RAM and2048MiB loader reservation, with the matching
EFI loader, stage2 and one-GiB arena-capacity kernel. Native free memory and
restricted code/table arenas are distinct resources: inspect the failed API
before changing any limit. Never host-write an active VM disk. If a failing
fixture retains its output handle, use a fresh stdout name rather than rebuilding
the image. Diagnose a stopped application with the independent debugger; avoid
repeating an unchanged launch as a substitute for identifying its failure.

## Coherent restricted-task candidate

After the source-bound core and maintained `distribution.py build` targets
complete, `tools/package-restricted-candidate.py`
uses the maintained `distribution.py package` path to assemble the complete
WORK runtime and a fresh isolated disk from that SDK and its explicit EFI loader. Its
`PACKAGED_NOT_EXECUTED` receipt proves packaging only. Pass the resulting
`Resources` directory and matching frozen source/SDK to
`tools/restricted-vm-diagnostic.py --coherent`. This mode refuses diagnostic
deltas, mismatched source revisions and changed packaged inputs, and uses the
complete candidate disk without component overrides. Select `--service-proof`
or `--callback-proof` / `--fault-proof` / `--lifetime-proof` / `--retirement-proof` / `--owner-proof` only for a source cohort implementing that workload.
The single-CPU coherent result is distinct from full W-ISO acceptance.

## Native SMP prerequisite

Configure a separate frozen SDK with `configure-core.py --smp`; never reuse an
UP build for the different Exec ABI. After the core and selected desktop-driver
targets complete, `tools/candidate-boot.py --smp` packages and supervises the
native two-CPU compute/wake/teardown and CPU-widget gates. It refuses the wrong
configured ABI. Passing this gate does not enable or qualify restricted SMP.

The SMP desktop packages the CLI ABI probe; its gate requires timer, IRQ chain,
graphics IRQ and native SMP/widget evidence. The FDT/PCI platform probe belongs
to the headless UP boot gate.

Use `restricted-vm-diagnostic.py --remote-retire-proof` for the separate native
two-CPU retirement workload. Mixed SDKs must bind Exec, kernel and task.resource
to the same private bridge version; all three are overridden together. The
receipt does not qualify restricted admission or a coherent distribution.

Add `--stack-proof` to `--owner-proof` for the cohort with invalid-stack
recovery tests. It requires successful YIELD, COLLECT and STATUS termination
with all three domains drained, in addition to the full lifetime workload.

For API v8, `--lifecycle-proof --stack-proof --owner-proof` requires all 32
privileged-call refusals. Add `--smp-restricted` for the matching SMP SDK and
paired bridge modules. This launches the runner asynchronously after desktop
admission and requires each restricted client on both CPUs, positive migration
counts, remote worker/owner removal and a competing CPU-1 reaper. The 45-second
observation and 90-second harness deadline remain bounded.

Build the coherent SMP SDK from a detached source. Package it with
`package-restricted-candidate.py --smp`, which selects the maintained
`distribution.py package --smp-exec` profile: full runtime files, a bounded
120-second two-CPU desktop and no network startup. Then use the same restricted
workload with `--coherent`; no component overrides or mixed SDK are accepted.

`--probe-source` can select a clean revision changing only the selected test
directory. The driver compares both Git trees and refuses any production-input
change. SDK/image identity stays bound to `--source`; probe revision and compiled
input hashes are recorded independently. This allows stronger test assertions
against a frozen coherent candidate without relabelling its system binaries.

For API v10 and v11, add `--fault-stack-proof` to the lifecycle workload. This requires
an alternate-stack assertion plus idle unregister, active-handler refusal,
nested-fault termination and both guard faults, with all five invocations drained.
The flag does not turn compilation or HOST checks into guest qualification.

For API v13, add `--domain-proof` as well. It requires 46 native-call denials and
a separate two-domain/four-thread marker covering peer rendezvous, private TLS,
native service replies, join, retained idle domains, explicit close and stale
handles. The SMP workload additionally requires all four shared contexts to
migrate across both CPUs. Two CPU-bound cancellation cases hold worker leases
through explicit close and controller retirement, require delayed release, check
that late replies do not change data, and drain all domain/context backing.
These markers are required assertions, not evidence until the guest run passes.

For API v14 add `--memory-proof` to the domain workload. It requires the private
memory marker covering fixed reservations, zero/recommit, independent roots,
a guard fault, foreign-controller refusals and closed-region reclamation.
The v13 frozen cohort uses `--domain-proof` without this additional flag.

For API v15 add `--shared-memory-proof` to `--memory-proof`. It requires a
separate shared-memory marker for two views, shared data, independent permissions,
retained contents on recommit, orphan reclamation and zero residual pages.

For API v16 add `--region-fault-proof` to the shared-memory workload. It requires
guarded-read and readonly-write repair on the alternate stack, refusal before
repair, two resumptions and zero retained pages. This flag does not qualify
uncommitted-page repair or dynamic executable publication.

The v16 region-fault workload also requires the replaced-fault marker: two held
handlers, page replacement, one release/re-reserve and two stale-resume refusals.
Use the matching probe revision; earlier v16 compiled probes lack this phase.

For API v17 add `--dynamic-domain-proof` to the region-fault workload. It requires
twelve simultaneously created domains, twelve completed clients and zero
retained pages after teardown. Its page accounting includes domain metadata;
do not use this probe against a v16 SDK.

For API v18 add `--dynamic-thread-proof` to `--dynamic-domain-proof`. It requires
32 simultaneous contexts held by 32 native requests, complete replies, TLS
checks, joins and zero retained pages. This probe uses the extended lifetime
record with metadata accounting and must not run against an older SDK.

For API v19 add `--dynamic-table-proof` after `--dynamic-thread-proof`. Its guest
phase commits 32 sparse pages to force table replenishment, then releases all
backing through region and domain close. The lifetime table subtotal is distinct
from metadata; use the matching probe and SDK. This flag alone is not evidence.

For the task-list critical-section candidate, add `--task-list-proof` to the
SMP API v19 workload. It requires both pinned task-list readers to progress
during 128 native thread creations and joins. Use a coherent SDK containing
the task-list changes; the frozen table-allocation SDK predates them.

For API v20 add `--large-stack-proof` after `--dynamic-table-proof`. The guest
uses 17-page normal and three-page alternate stacks, yields from both, repairs
a data fault, rejects malformed sizes and terminates on each of four guards.
All five invocations must drain. This requires the matching coherent v20 SDK;
a compiled probe or a v19 image does not qualify the feature.

For API v21 add `--large-code-proof` to the v20 flags. Code moves to the separate
`0x400000000` image window, leaving data/stacks and dynamic reservations unchanged.
The guest executes code on page two, repairs faults through page three in two
domains, refuses a code write and drains all image backing. For the independent
layout inspector, set `AROS_RESTRICTED_CODE_ADDRESS=0x400000000`; its default
`0x100000000` retains the qualified W-ISO through v20 layout. No unexecuted v21
probe should be paired with the v20 SDK.

For API v22 add `--dynamic-code-proof` to the SMP v21 workload. Two domains
publish different generated code at the same address, execute on CPU 1, restore
writability, rewrite and republish, then execute on CPU 0. Both reject writable
executable permissions, scalar attempts to reopen executable pages and writes
to published code; all backing must drain. This phase covers private pages;
shared executable views and dynamic fault/callback continuations have separate
acceptance requirements. Use the matching coherent SDK, never the v20 image.

For API v23 add `--continuation-proof` to the complete v22 SMP workload. Ten
cases execute generated faulting code, a dynamic fault handler and a dynamic
callback, then reject re-published fault code, handler, callback entry and saved
callback return. Each client must run on both CPUs and every domain must drain.
Use the v23 SDK: the frozen v22 candidate cannot run this probe. Four additional cases decommit/recommit code pages or release/re-reserve
them at the same address. This flag does not qualify shared executable views
or uncommitted-page repair.

For API v24 add `--shared-code-proof` to the complete continuation workload.
Two domains execute the same shared generated function, retain a third read-only
view, revoke execution to permit a writer, then re-publish updated instructions.
Both execute on CPU 1 and then CPU 0; four alias permission conflicts, two
write faults, two scalar refusals and zero retained pages are required. Only
a matching coherent v24 SDK can qualify this phase.

For API v25 add `--reserved-fault-proof` to the complete v24 workload. Four
cases enter the alternate-stack handler from an uncommitted reservation, reject
premature resume, then delegate commit to the native controller. First read and
write repairs resume; an extra commit cycle and a recreated reservation are
refused. Both CPUs and zero retained backing are required. Do not pair this
probe with the frozen v24 SDK.

For API v26 add `--wait-proof` after `--reserved-fault-proof`. Two domains each
contain a waiter and a peer. The workload checks early-generation refusal,
controller and peer wake after actual PARKED acknowledgement, foreign/stale
identities, native-SVC refusals, selected register/FP state, CPU migration and
close while parked. It requires its matching SDK; the API24 image cannot run
this probe. It does not cover timeout or suspend/resume.

For API27 add `--suspend-proof` after `--wait-proof`. A remote reader publishes
ready and loops without SVC while a peer controls its shared exit flag. The
controller requires PARKED, exercises counted resume and publishes the exit
flag before the last resume; 256 state snapshots must still show the reader
parked. Normal resume migrates to CPU0 and checks selected register/FP state.
Close requires a native return with its saved PC in the no-SVC region. The
existing wait scenario separately requires both wait/suspend orderings and
close with both reasons active. This needs the API27 SDK, not frozen API26.

The frozen API26 source 641e38fb7a9 has a defective outer native-service gate.
Its compilation cannot qualify wait/wake; use a corrected coherent cohort.
Run the core restricted_admission_host fixture as well as operation fixtures
when adding native SVC numbers: direct helper tests cannot prove trap admission.
[Admission defect and evidence](memory/admission-evidence.json).

For API28 add `--timeout-proof` after `--suspend-proof`. Four guest cases
exercise finite expiration, controller wake, expiry while suspended and domain
close with a pending deadline. Zero and overflowing durations are checked in
each case. CLOCK checks that expiration never precedes the requested interval;
late notification cannot overwrite the expiration latched during suspension.
The phase requires drained wait/deadline/suspension and backing counters. Use
the matching API28 SDK; the API27 suspension image cannot qualify it.

The API28 retirement probe adds a separate `timed-retirement` marker: a native
Task is removed after its finite wait is acknowledged PARKED. Deadlines and
wait ownership must clear, stale operations fail and the result buffer remain
untouched. For the frozen ab1924adc2e SDK use the test-only 7c9bc1b8ead probe
via `--probe-source`; the driver verifies identical production trees.

That probe also requires `wait-context`: x1–x30, the specified x0 result, both
lanes of all SIMD registers, FP state, NZCV, TLS and SP across nine returned
waits. Cancellation paths do not return through this checker. Its source tree
is `w-mem-full-context-probe`; retain the SDK production identity separately.

Add `--combined-proof` after `--timeout-proof` with the test-only
`w-mem-acceptance-probe` source. Two domains/four threads share one object while
keeping different values at the same private VAs. Eight guarded-read/readonly-
write repairs use private alternate stacks; all threads migrate CPU0→CPU1→CPU0.
While the four threads wait, their private pages are decommitted/recommitted;
resumed threads must observe zero. Closing with four held worker leases must
preserve four output sentinels and drain every object after acknowledgement.
The API28 SDK production inputs remain unchanged. This source also includes
the expanded task/callback/fault SIMD checks. Compilation is not qualification.

Add `--context-proof` after `--combined-proof` with that acceptance probe.
It compares pre-transition register snapshots after YIELD, callback return and
fault resumption, including both lanes of all SIMD registers and FP state.
Callbacks and fault handlers install distinct FP settings to detect a missing
restore. A dedicated marker requires 3072 yields, 200 callbacks and two resumed
faults. The production SDK remains ab1924adc2e; only the probe files differ.

The acceptance probe additionally requires `code-revisit` under `--context-proof`.
Private and shared executable clients return to CPU1 after rewriting and
executing on CPU0. That fourth request changes affinity without publishing again,
so the original execution CPU must observe the rewritten result. The qualified
older publication phase alone does not assert this revisit.

For the strengthened asynchronous-suspension probe add `--suspend-context-proof`
after `--context-proof`. Before publishing readiness, the reader snapshots all
GP, both lanes of every SIMD register, FP/NZCV/TLS and SP. Its no-SVC loop only
loads x10; the exit value must be one, while the other thirty GP registers must
match their snapshots after controller suspension and CPU migration. The writer
publishes the exit flag while the reader is acknowledged PARKED. Qualification
requires the dedicated marker as well as the full existing runtime gates.

Add `--native-context-proof` to that workload for the native caller ABI probe.
An assembly wrapper outside the copied restricted images checks x19–x29, the
preserved low halves of d8–d15, native x18/TPIDR_EL0, FPCR and SP after four
run_domain calls: three normal returns and one controller cancellation. The
wrapper restores its own caller state and returns failure on a mismatch. This
is distinct from the complete restricted GP/SIMD snapshot and makes no promise
about registers that the native C ABI permits a callee to clobber.

For the API30 cohort add `--restore-context-proof` after `--native-context-proof`.
It requires a caller-supplied context to survive the actual kernel exception
return:31 GP registers, both lanes of32 SIMD registers, SP/PC, NZCV and FP state
match all100 words of the source snapshot. A wrong-size call must refuse and
the controller must observe normal exit and no retained backing. HOST context
validation tests are separate from this runtime gate. Use the complete W-MEM
regression against the coherent API30 source/SDK/image.

## W-CON Wine DLL bootstrap diagnostic

`--wine-bootstrap-dll /absolute/path/ntdll.dll` selects a separate coherent
workload in restricted-vm-diagnostic.py. Use the qualified W-MEM source, SDK,
image, kernel and stage2 paths, a fresh output and no W-MEM proof flags. It
compiles src/aros/WineBootstrap.c with the original PE loader and a payload
embedding the specified DLL bytes; all inputs are hashed with the SDK/image.

The native controller reserves/commits the PE image, serves256-byte copied
chunks to its isolated bootstrap, publishes section permissions and returns
the relocated RtlCompareMemory export address. The payload checks equal and
unequal buffers through the actual DLL code. The controller joins it, checks
normal return and exact reply count, closes the domain and requires zero
ownership counters. A managed domain still open does not promise a bulk data
snapshot; ordinary return status/value remain available.

The scope is deliberately recorded as a Wine DLL execution diagnostic. It does
not run the console PE, initialize Wine's process loader, implement NT syscalls,
or replace the full W-CON acceptance gate. Use --debugger-script for bounded
exploratory captures, which never receive a runtime qualification verdict.

Add `--wine-dispatcher ../Build/w-con-wine-source/dlls/ntdll/aros/dispatch_arm64.S`
to exercise the patched NT transport. Apply the wine-aros series to its locked
base first. The driver hashes the supplied dispatcher and compiles it inside
the immutable bootstrap. This mode requires16 real ntdll yields, an unknown
service refusal, checked return/SP/x18, native rc0 and zero ownership counters.
It initializes only the TEB-private mailbox field, not the Wine process loader.
The previous DLL-only mode remains available without this flag.


`--low-address-proof` extends `--memory-proof` for the API29 cohort. It requires
real guest read/write, zero/recommit, guard fault, foreign-controller refusals
and closure in two domains at0x7ffe0000, plus null/window-crossing/overflow
refusals. Retain the complete W-MEM regression flags for a changed core. The
API28 frozen candidate does not supply this capability; use a fresh coherent
SDK/image built from the low-address source cohort. For the replacement
candidate use the test-only low-map probe: the driver additionally requires
`kernel_exclusions=2`, proving that native code and API data inside the low
window cannot be reserved. The older probe without this check cannot satisfy
this strengthened gate.


Add `--wine-virtual ../Build/w-con-wine-source/dlls/ntdll/aros/virtual.c` to the
Wine dispatcher diagnostic for actual NtAllocateVirtualMemory/NtFreeVirtualMemory
coverage. The driver hashes the C backend and header, links it into the native
controller, and requires four NT memory calls, zero after recommit, stack-stored
parameter copies and zero residual resources. This uses the API28 high-address
window and does not depend on the separate API29 low-address candidate. Apply
the complete wine-aros series first; it includes protocol2 pointer marshaling.

Add `--wine-heap` to the Wine virtual-memory diagnostic to execute the actual
RtlCreateHeap/RtlAllocateHeap/RtlFreeHeap exports. The driver first compiles
tests/w-con/wine-layout.c against the pinned Wine headers for Windows ARM64;
all headers are hashed with the run. It requires seven NT memory calls,
512 initially zero bytes, successful free and process cleanup after join.
Minimal TEB/PEB state and disabled debug options do not demonstrate full Wine
loader initialization. API28 is sufficient.

Add `--wine-query` to `--wine-heap` to query the actual ntdll code and heap through
NtQueryVirtualMemory. Apply wine-aros patch0004 first. After section publication,
the native controller registers copied image protections with the VM backend.
The guest checks allocation bases, current protections and image/private types,
with48-byte output on its stack and optional length present/null. This extends
the heap diagnostic; it is not the full process-loader acceptance.

The context-continuation process candidate requires API30. Its protocol14
provider admits no user-APC producers and checks the live native thread before
an alertable restore; APC delivery is unsupported. The process compile verifies
both pinned Windows CONTEXT layout and the generic kernel record offsets. This
requirement does not upgrade API29 runtime evidence to context restoration.

For real loader exploration add `--wine-process /path/to/console.exe` to the
virtual backend plus heap-layout-check flags, excluding query mode. See
[the process bootstrap](console/README.md#process-loader-exploration).
With --debugger-script its receipts remain exploratory/failing; unsupported NT
services are held for independent inspection, never acknowledged as success.
Without a debugger, process qualification requires the full Windows PASS line,
native exit0 and two joined workers, independent stdout reread and zero domain
backing. The driver rejects missing/duplicate markers or controller failures. On debugger-only exits verify no disk consumer, hold the profile lock
and remove the disposable runtime/System.img after preserving captures.

The process mode also links Wine file.c/file.h and compile-checks the pinned
OBJECT_ATTRIBUTES, UNICODE_STRING, IO_STATUS_BLOCK and device-info layouts.
The directory provider maps C: to the disposable VMWORK0: volume via native DOS
locks. This is a real directory open; ordinary NT file data and section mapping
remain separate work. See [directory evidence](console/directory-evidence.json).

The process mode also links object.c/name.c/registry.c and checks partial-value
layouts. Each process owns one typed handle table and one pending-name table.
Registry profile values are provisioned before entry, then looked up by actual
Wine calls. Inspect the resulting Wine state before claiming consumption of a
successful reply. [Registry evidence](console/registry-evidence.json).

Process exploration requires a clean Wine backend tree for version provenance.
The driver binds VERSION and the backend commit to generated metadata defines,
adds the canonical SDK POSIX include path for uname, and checks the Wine-only
system-information class. [Metadata evidence](console/system-evidence.json).

Use repeated `--wine-system-dll PATH` in process exploration to install DLLs.
The driver creates windows/system32 on a disposable staged copy of the pinned
image, records its hash and directory commands, and removes that staging copy
after the harness terminates. The runtime copy is separately disposable.
This changes workload files only; the qualified OS image stays intact.

Process exploration links the Wine section backend. Its image validator uses
the shared PE parser; image-section create/query tests and actual loader
observations are recorded in [section evidence](console/section-evidence.json).

Process mode links view.c/view.h for staged image transfer and publication.
Use a bounded debugger to verify mapped bytes independently; a successful map
return alone does not prove image content, DLL initialization or teardown.

Add `--wine-nls-dir ../Build/w-con-wine-source/nls` for the initial en-US
process profile. The directory must belong to the clean Wine source used for
the backend. The driver records the four selected input hashes, injects files
into the disposable system32 directory and compile-checks NLS output/PEB layouts.
This supplies actual Wine data; it is not a general language-pack installer. Repeat
`--wine-nls-codepage N` to stage additional pinned `c_NNN.nls` files for an
application profile. Values must be 1..65535, the file must exist in the same
clean Wine tree, and its bytes enter the existing input hash/staging receipt.
The GUI CRT profile requires `--wine-nls-codepage 20127` for the C locale.
The default console profile retains its original four files.

Process exploration additionally links event.c/event.h and verifies pinned event
constants/scalar widths. Protocol17 supports unnamed NtCreateEvent and protocol1
NtSetEvent. Component tests and linkage do not establish Windows waits or thread
scheduling; see [event transport evidence](console/event-transport-evidence.json).

Process exploration links thread.c/thread.h and checks the pinned thread ABI.
Child startup uses a distinct TEB/mailbox/stack and shared PEB; the controller
waits for actual PARKED|SUSPENDED before returning NtCreateThreadEx outputs.
The bounded [thread-start evidence](console/thread-start-evidence.json) is
separate from full waits/join/stdout/process shutdown acceptance. Use a fresh
output profile for each new debugger capture.

Process exploration links wait.c/wait.h and compile-checks the wait ABI.
Protocol19 registers/collects retained event/thread waits; the guest captures
wake generation before registration and uses actual WAIT/WAIT_FOR between
collections. The native clock provider must use the API30 CLOCK epoch. The
[event-wait capture](console/wait-runtime-evidence.json) observes one successful
worker return, not both exits, native WaitAll or complete teardown.

Process thread integration obtains the actual allowed CPU mask through
QueryTaskTagList before native entry and establishes priority0 with
SetTaskPri(FindTask(NULL),0), mapped to Windows normal8. Capture scheduling
metadata before publication and retain it after join. Native EXIT returns its
argument in result.status; result.value is shared domain data. The
[basic-thread evidence](console/thread-basic-evidence.json) records the two
integration failures that established these requirements and their correction.

Process stdout is a typed inherited output stream, bound before process-parameter
serialization. Native Write returns actual counts/errors without seeking. The
Windows handle owns a borrowed lease, not the native Output() file. WineRun uses
synchronous SYS_Output redirection and owns the capture file; after child return
it closes/reopens and compares the complete bytes before emitting its verification
marker. [Output evidence](console/output-evidence.json) separates successful NT
write from independent reread and full shutdown acceptance.

Process exit links Wine exit.c/exit.h. The sole-thread shutdown profile admits
NULL-handle detach phase and current-process final EXIT, refusing live peers.
The controller checks both phases, native joins and drained wait/name/service
state before freeing objects/domain. A debugger detach can leave QEMU stopped:
query QMP status and explicitly resume before observing native cleanup. That
observation remains exploratory; acceptance runs omit --debugger-script.

Process integration links realtime.c/realtime.h for protocol20 NtQuerySystemTime.
The native provider uses shared POSIX CLOCK_REALTIME, not the counter used by
wait deadlines. The backend converts Unix UTC to signed Windows100ns ticks and
the guest stores output only after success. See [runtime evidence](desktop/realtime-evidence.json)
and wine-aros/tools/test-realtime.py for overflow/provider checks. A debugger
capture does not replace the no-debugger W-CON regression or GUI acceptance.

## Optional Wine server packet channel

`--wine-server-transport` requires `--wine-process` and a Wine source cohort with
server_channel.c/.h. It adds these files to input hashes and compiles the explicit
native service branch. Use a fresh locked runtime profile and the matching
server-packet Windows fixture. The provider is absent: expected NOT_SUPPORTED
validates refusal, not a Wine server operation. Thread retirement cancels pending
channel storage; process shutdown drains the manager. See
[transport evidence](desktop/server-channel-evidence.json).

Add `--wine-server-atoms` with `--wine-nls-dir` to enable the global and user atom provider.
The driver hashes its source and verifies its request/reply layouts against Wine
before compiling. The controller reads the same staged l_intl.nls and owns two distinct
atom tables across admitted threads. Use the global-atom fixture; the earlier refusal
fixture deliberately expects no provider. This profile does not enable
shared multi-process server state or window creation.

For API31, add `--shared-copy-proof` to `--shared-memory-proof` on the coherent
candidate. It requires controller updates visible to a read-only guest, cross-page
copies, foreign-owner and executable-view refusal, closing/stale refusal and
zero retained backing. The fixture uses real native API entry points. Its HOST
adapter receipt is separate evidence and cannot replace this QEMU gate.


`--wine-shared-session` requires a Wine process and API31. It provisions the
session name with real native backing, validates its initial extent against the
pinned Wine PE types and requires an acknowledged backing-close marker. Use
`tools/build-wgui-session.py` for the Windows open/query/rights fixture, which
also retains the original W-CON workload. The profile also maps read-only shared views, including partial ranges and
retained views after handle closure; [mapping evidence](desktop/shared-view-evidence.json).
It does not complete Win32u initialization. [Open/query evidence](desktop/named-section-evidence.json).

Use `--wine-server-classes` with atoms, transport and shared-session flags to
select the native class provider. `tools/build-wgui-server-classes.py` builds
the Windows fixture; Wine's `tools/test-server-classes.py` records separate
HOST, PE-layout and AROS-compilation checks. The native receipt requires class
and session drain in addition to W-CON. [Evidence](desktop/class-evidence.json).

The class builder also tests bounded UTF-8 conversion and real SRW reader/writer
ownership in the43-patch guest cohort. Add `--win32u-dll-proof` to include the
genuine Win32u load/export/query/unload diagnostic; inject the linked DLL and
ucrtbase with codepage20127. Use `--tls-proof` to add ordinary/expansion values across main and both workers
and the ARM64 scalar/FP state probe. Run with `--wine-tls-proof` to require
acknowledged clearing and a drained native transaction queue.
[Complete lifecycle evidence](desktop/tls-evidence.json).
[Service evidence](desktop/pe-services-evidence.json), [DLL evidence](desktop/module-evidence.json).

The Windows class fixture also checks native registry key/value state and long
partial-information queries. Successful Wine process runs require the WCONREG
marker with zero pending queries and zero retained value bytes. The dispatcher
streams owned data and immutable results; it does not expose a native pointer.
Transport fragments are excluded from the NT call count, and the supervisor
bounds runtime without an artificial1024-call ceiling. [Evidence](desktop/registry-values-evidence.json).

The class profile also enables the native window-station lifecycle provider.
Its Windows fixture checks typed root handles, Unicode names, shared flags,
process binding and both server/NT close protection paths. Successful class
runs require WCONWINSTA live0/current0 at process teardown. Desktop objects,
station enumeration and cross-process sessions are separate qualification.
[Evidence](desktop/winstation-evidence.json).

The class backend borrows the session-wide shared-object store. Native class
runs require WCONSHARED live0/slots0 after all class owners release their slots.
Use wine-aros/tools/test-server-shared.py for allocator/publication checks and
its test-server-classes.py for interleaved ownership and real NLS class behavior.
[Evidence and scope](desktop/shared-objects-evidence.json).

The class profile enables the desktop provider and validates its PE layouts.
The Windows fixture checks default/current bindings, Unicode aliases, RO shared
metadata, last-close invalidation and worker inheritance before W-CON. Native
rundown requires WCONDESKTOP live0/bindings0/default0. All service completions
check shared-store poison, including direct NtClose through the pre-close guard.
[Evidence](desktop/desktop-evidence.json); HOST write-failure tests use Wine's
 tools/test-desktop.py and do not replace native exception/fault qualification.


The desktop/class profile attaches the native USER manager and request144 root
provider. Its Windows fixture creates real Desktop/Message classes, reads
actual USER entries/window metadata through the RO shared session, checks
repeated/per-desktop/default-thread identities and last-close invalidation.
Teardown requires WCONUSER live0/roots0 in addition to the previous markers.
The controller explicitly refuses NtCreateUserProcess: the genuine Wine caller
can then use its root fallback. [Evidence](desktop/root-windows-evidence.json)
separates this diagnostic from presentation or message-queue qualification.


The class profile also links server_queue.c and checks its pinned PE layouts.
The Windows fixture reads queue/input shared state on main and workers, checks
an empty native wait, masks/status and wrong-type NtSetEvent refusal. Native
thread retirement forgets queues before desktop bindings and thread registry;
process rundown requires WCONQUEUE live0/active0 and destroys queues before
roots and their backing. [Evidence](desktop/queue-evidence.json) distinguishes
empty-queue native checks from HOST producer-bit wake tests and message delivery.


The class profile links the window property container and checks its wire layouts.
Windows verifies opaque64 values, Unicode global-atom names, window isolation,
zero values and enumeration/removal, leaving properties for native root teardown.
WCONPROP global_atoms23 requires exact global-atom drain before table destruction.
[Evidence](desktop/properties-evidence.json) separates property semantics from
display-driver initialization or presentation; an absent display GUID stays absent.


The atom profile includes protocol23/24 NtQueryInformationAtom snapshots and
its pinned layout. Windows main/workers query distinct255-character atoms,
check copied bytes/optional length/errors and drain WCONATOM pending0. Native
retirement cancels snapshots before thread registry removal. GUI-specific
private registry grants allow Wine to populate display metadata under
CurrentControlSet, CurrentControlSet/Control and Hardware/DeviceMap, without
staging device values. [Evidence](desktop/atom-query-evidence.json) records
both the independent assertion diagnosis and subsequent named-mutant boundary.


The mutant profile links the typed ownership manager and ownership-aware wait
capabilities. Actual Windows workers test abandoned-owner handoff after thread
exit; HOST fixtures additionally exercise atomic WaitAll and retained aliases.
Retirement abandons owned mutants before thread removal. The final gate requires
WCONMUTANT live0/names0 before namespace/thread destruction. Preserve the base
wait/queue regression gates. [Evidence](desktop/mutant-evidence.json) includes
real display-mutex arguments and the subsequent key-enumeration boundary.


The registry metadata profile binds native realtime before key provisioning.
Protocol27 supports QueryKey/EnumerateKey; protocol22 collection binds the NT
service as well as channel/token/cursor. Keep the registry Windows layout gate,
including Cached40-byte padding. Windows exercises time bounds, real child
statistics, fragmented enumeration and unchanged outputs on errors; preserve
65534-byte value and realtime regressions. [Evidence](desktop/key-metadata-evidence.json)
separates this service qualification from display initialization/presentation.


Protocol27 includes NtEnumerateValueKey Basic/Full/Partial; protocol22 collection
retains the original service identity. Its short-buffer status is OVERFLOW even
below the header. Required total and returned name/data lengths are distinct.
Windows543-byte results and249-byte overflow cross copied reply boundaries;
HOST additionally verifies replacement/close retention. Keep the existing key
metadata/value regressions. [Evidence](desktop/value-enumeration-evidence.json)
records the subsequent display UUID entropy refusal independently of GUI acceptance.


The class23 system-information provider calls native getentropy and copies only
complete successful output. Its required size derives from the same CPU profile
as SystemBasic/PEB, times the pinned24-byte structure. Keep provider-failure HOST
checks separate from actual Windows delivery and from entropy-quality claims.
[Evidence](desktop/system-entropy-evidence.json) records native read boundaries
and the subsequent LUID request; no presentation acceptance follows from this.


The LUID profile requires utility.library51/GetUniqueID64 from the coherent
candidate SDK. Protocol28 uses a native boot-wide provider, not a controller-
local counter. Native tasks pinned to CPU0/1 check8192 identifiers and release
CPU masks/library references after joining; require WCONLUID native_cpus2,
native_ids8192,joins2. Actual Windows main/workers additionally verify unique
LUIDs and output boundaries. [Evidence](desktop/luid-evidence.json) binds the
qualified source/SDK/image and distinguishes comment-only public integration
from rebuilding the SDK. Keep old validated cohorts and product pins intact.


The registry link profile supports CREATE_LINK/VOLATILE, final OBJ_OPENLINK and
ordinary target traversal; OpenKeyEx OPEN_LINK alone is ignored as in Wine.
Copied SymbolicLinkValue data is owned by the link node, and existing handles
remain bound to their selected target after replacement. Keep cycle/malformed
HOST checks and the genuine Windows link fixture alongside existing value/key
metadata regressions. [Evidence](desktop/registry-links-evidence.json) records
successful real video-link creation and the next value-deletion boundary.


NtDeleteValueKey uses protocol6 counted names and a status-only guest reply.
Keep native timestamp/value accounting failures atomic; deletion must not cancel
another channel's immutable query. Windows tests use260-byte names,513-byte data,
default values and link-target deletion. [Evidence](desktop/value-delete-evidence.json)
records the actual subsequent40-byte monitor topology request without treating
it as native presentation or an interactive application.


The monitor topology profile checks station-owned copied records and desktop
shared serials, including inheritance by later-created desktops. Preserve
station/queue regressions and publication-failure HOST coverage. Actual Windows
checks the read-only shared backing; topology data alone does not qualify
native presentation. [Evidence](desktop/monitor-topology-evidence.json).


The client USER profile dispatches277/278 using the native channel's thread
identity. Preserve type/generation/alias checks and the stopped-process cleanup
before the USER live0 gate. The Windows fixture deliberately retains one icon
identity for that cleanup. [Evidence](desktop/client-user-evidence.json) covers
identities only; icon pixels and presentation require separate verification.


Ordinary window qualification adds server142/143 to the desktop provider and
prepares real queues through the queue manager. Keep six desktop HOST markers,
ten window-publication failures and the queue regression. Use the full versioned
class name for window lookup: create_class replies with its base atom, which
may differ from the registered versioned atom. Windows checks real RO metadata,
class retention and main/child/owned destruction. [Evidence](desktop/window-lifecycle-evidence.json)
distinguishes server window ownership from native presentation and messages.


Window metadata qualification uses server146/147/148 in the desktop provider.
Preserve exact scalar widths, previous values, unaligned extra-byte accesses,
size/index failures and pending nonclient paint. Windows checks actual get/set
results before destroying its windows. [Evidence](desktop/window-info-evidence.json)
keeps scalar metadata separate from geometry, paint delivery and presentation.


Rectangle-query qualification adds server156. HOST populates the trusted native
geometry API for nonzero transforms/RTL/DPI and overflow tests; Windows reads
true empty initial records. Keep these evidence scopes distinct. Native geometry
storage alone does not implement server155 placement/linking/exposure. Preserve
queue/lifecycle regressions. [Evidence](desktop/window-rects-evidence.json).


Use wine-aros/tools/test-regions.py for canonical region algebra and allocator
failure tests; AROS compilation remains a separate result from execution.
server_region.h owns the shared rectangle declaration and must be included in
backend/header receipts. [Evidence](desktop/region-algebra-evidence.json).


Region integration links server_region.c into the native controller and all
relevant fixtures. Require WCONREGION boolean_ops3/preserved1 in class-profile
runs. Request160 is get_visible_region;161 is get_window_region (custom/surface).
Keep compiled opcode/layout assertions, short-buffer/empty-versus-absent checks,
HOST nonzero clipping and queue regressions. [Evidence](desktop/clipping-evidence.json)
separates Native algebra, initial Windows query execution and nonzero placement.


Placement integration adds server155 and owned per-window update regions. Keep
eight desktop and three queue HOST markers, staged rollback, valid-pixel and tiny-
surface cases, RTL anchors and the two-owner changed-bit test. Queue retirement
must drain windows before queue backing. Actual Windows checks nonzero placement
and RO QS_PAINT set/clear; these are separate from native OS presentation and
WM_PAINT delivery. [Evidence](desktop/placement-evidence.json).


Hierarchy qualification uses requests150–154 and nine desktop HOST markers.
Keep linked/unlinked tree checks, preorder lists/postorder hit candidates,
class/thread/desktop-right filters, DPI/custom/style rules and distinct short-
reply semantics. Actual Windows queries placed windows; this does not qualify
physical input. [Evidence](desktop/hierarchy-evidence.json). Immutable terminal
runtime bundles may be deduplicated only with equal SHA/mode/owner, both held
profile locks and no consumers; preserve every path/data and never reuse a
qualified profile for mutable work.

Window text157/158 is owned UTF16 data, including embedded NUL and surrogates.
Use the genuine Windows fixture for fragmented1026-byte requests, odd/zero-cap
reads, clear and independent windows; HOST also covers quota refusal preserving
old values and accounting. Storage acceptance does not establish glyph rendering.
[Evidence](desktop/window-text-evidence.json).

Window149 checks real reparent, hierarchy, cycle/root/orphan refusal and
irreversible detach through the Windows fixture; HOST checks inherited orphan
creation refusal and recursive rundown. Cross-thread input attachment is explicitly
unsupported. [Evidence](desktop/window-parent-evidence.json).

Cursor279 supports query/handle/count with real ICON identity and native input
publication; position/clip flags remain unsupported until hardware messages exist.
Use HOST publication failures to verify failed-but-drained queue cleanup and
Windows RO shared input checks. [Evidence](desktop/cursor-evidence.json).

FreeType backend changes use the pinned source build recipe, explicit static
archive/header inputs and source-bound Win32u compile/link. Keep compile,
DLL-load regression, GUI font initialization and metric/glyph execution separate.
[Evidence](desktop/font-backend-evidence.json).

Readonly raw sections are whole-file immutable snapshots, distinct from PE
images and shared session backings. Windows must verify nonimage query, exact
bytes/padding, MEM_MAPPED/PAGE_READONLY, denied write protection and mapping
lifetime after file/section close. Live writer coherence/partial views remain
unsupported. [Evidence](desktop/readonly-file-evidence.json).

Use --font-file with the class fixture builder for a licensed real memory-font
metric/glyph profile; pinned Wine Tahoma records its corresponding source notice.
--keep-runtime-image on restricted-vm-diagnostic.py retains the isolated runtime
disk for extraction. After strict PASS and QEMU exit, tools/extract-font-glyph.py
binds --fixture-manifest to the executed font PE, holds the profile lock, refuses
live disk consumers, verifies before/after disk
SHA and preserves raw pixels alongside a scaled preview. Clean our retained disk
under the same lock after extraction. Preserve reference SDK/images.
[Font evidence](desktop/font-glyph-evidence.json).

The GUI probe builder accepts --font-file while keeping its baseline-header pin.
It embeds the unmodified font and records the corresponding SFD notice when
available. This is an application-supplied Windows font, separate from system
font deployment/directory enumeration. Debug actual editor initialization with
the selected frontend DLL; [latest observation](desktop/editor-font-evidence.json).

The redraw regression is recorded in [native paint ownership evidence](desktop/redraw-evidence.json); its Windows fixture checks invalidate/validate and shared QS_PAINT reassertion before the W-CON resource gates.

The native-window bridge fixture uses the same ARM64 packet exchange as the Wine driver. Acceptance requires `[WGUIWINDOW] rundown live=0 forced=0` and matching open/close counts, in addition to the console resource gates. See [native ownership](desktop/NATIVE-WINDOWS.md).

Posted-message runs require `[WCONMSG] pending=0 bytes=0 PASS`; payload, overflow, filtering, quit and destruction-purge checks run in the Windows class fixture before the W-CON regression. [Evidence and limits](desktop/posted-message-evidence.json).

The [layered metadata fixture](desktop/layered-evidence.json) checks get/set, initialization/reset, first-set paint and hidden/subsequent updates before the posted-message and W-CON resource gates.

The [update-region fixture](desktop/update-region-evidence.json) verifies short/no-region preservation, validation and generated WM_PAINT before W-CON. [The tick-data diagnosis](desktop/tick-data-diagnosis.json) records the separate next editor failure and an independent live page-table inspection.

Shared-clock qualification uses wine-aros/tools/test-kuser.py plus the Windows class fixture. Require WCONKUSER readonly/closed and positive updates alongside all W-CON gates. [Evidence](desktop/kuser-evidence.json) separates polling publication from independent realtime continuity.

## Isolated filesystem component diagnostic

Use `tools/build-fat-cache-candidate.py --sdk-build <frozen-build> --core
<clean-aros-core> --baseline-source <frozen-source> --cross <target-clang>
--out <fresh-directory>` to rebuild the FAT transfer object and link retained
unchanged objects. The tool requires matching production headers/sources outside
ops.c and proves original/recompiled baseline allocated sections and canonical
relocations equal. Its receipt proves component construction, not execution.

WORK mounts `L:fat-handler` from the SYS ramdisk. Replace that file in a disposable
SYS copy, verify the extracted replacement hash, and override both SYS and
fat-handler. A bundle-only override leaves the mounted handler unchanged.
For the stopped persistent lab image, `install-lab-kernel.py --keep-kernel`
accepts `--component fat-handler=FILE --sys-file L/fat-handler=FILE` to replace
both copies with verified readback while preserving the latest boot slot as
rollback. `--sys-file` replaces an existing relative path in SYS; it refuses
missing paths and directory traversal.
Use repeated `restricted-vm-diagnostic.py --diagnostic-component NAME=PATH` with
a verified `--coherent` base. Overrides are hashed and classify success as
`DIAGNOSTIC_PASS`, never coherent qualification. Preserve original SDK/image
files and product pins. The [FAT evidence](desktop/fat-cache-diagnosis.json)
binds before/after Native probe, console regression and editor observations.

## Editor lifecycle profile

Build the GUI workload with `build-wgui-probe.py --keyboard-proof
--lifecycle-proof` and the licensed application font. The application checks the
retained EDIT text, real key dispatch, system-close/destroy counts and normal
message-loop termination before writing its exact stdout proof. Source and
import dependencies are bound by the PE receipt.

Select `restricted-vm-diagnostic.py --wine-gui-lifecycle` with the native keyboard,
classes, process PE and physical input observer. Enable `AROS_NATIVE_CLOSE=1`;
omit `AROS_CLOSE_PROBE`, because the application pages are reclaimed at exit.
Bind the observer to the new PE with `locate-wgui-frontend.py --editor`. A successful
observer permits the controller to resume all remaining cleanup; the final
verdict requires independent stdout reread, exit0 and the common zero-resource
gates. Console-specific worker/output/cache-count fixtures retain their original
checks outside this explicit profile. Successful editor lifecycle alone does not
qualify mouse, resize/exposure, clipboard, documents or concurrent applications.

The GUI builder's `--pointer-proof` additionally requires actual EDIT mouse-move,
left-button down/up and focus equality on button-up before lifecycle stdout. It
requires the lifecycle and keyboard proof options. Its appended exported counters
preserve the keyboard observer's offsets. Compilation alone does not qualify
mouse delivery or focus transitions; use the [source audit](desktop/mouse-path-audit.json)
for the native/driver/server implementation boundaries.

For physical mouse qualification select `--wine-native-pointer`, use the
pointer-proof PE and its matching frontend-location receipt, and set
`AROS_NATIVE_POINTER_PROOF=1`. Keep the keyboard/lifecycle options and Native
close enabled. The observer requires move/down/up plus focus-on-release before
closing; app lifecycle checks and generic zero-resource gates still apply.
The [pointer evidence](desktop/native-pointer-evidence.json) records the exact
cohort and independent source/display pixel comparison.

## Modeless dialogue and window-retired input

Build with `--dialogue-proof` plus keyboard/pointer/lifecycle proof options. F2
opens a genuine CreateDialogIndirectParamW dialogue with STATIC and BUTTON
controls. `AROS_NATIVE_DIALOGUE_PROOF=1` directs the observer to read the actual
Windows button rectangle, click it through virtual USB and wait boundedly for
creation/command/destruction counters. The application also checks those counts
before emitting its lifecycle output.

GUI hardware accounting requires enqueued=accepted+discarded and
discarded=window_retired, with pending0. Only the native target-window teardown
path increments window_retired; other discards fail qualification. W-CON
requires discarded0/window_retired0. The debugger diagnosis in the
[dialogue evidence](desktop/dialogue-evidence.json) explains why a mouse move
queued for a destroyed target cannot be delivered. All common zero-resource
gates remain required.

`AROS_NATIVE_DISCARD_INSPECT=1` is an exploratory observer mode. It binds the
loaded Native text through physical relocation scanning and verifies the
hardware_remove prologue through stopped CPU virtual translation. It records
real input removal arguments and callers; no guest service is fabricated. The
locator can reuse an existing QMP connection, since opening another monitor
connection while the observer owns it can block. Physical text pages must not
be assumed contiguous. Trace breakpoints are removed before ordinary observation
resumes. Compilation, debugger observation and strict runtime verdicts remain
separate result classes.

## Keyboard-driven resize and sampled exposure

Build with `--resize-proof` plus dialogue/pointer/keyboard/lifecycle proof options.
Actual F3 input invokes Windows MoveWindow for640x400,360x240 and480x320. The
application verifies main-window and EDIT geometry and rereads preserved text
after each move; final stdout also requires all three completed states.

Set `AROS_NATIVE_RESIZE_PROOF=1` for the observer. It binds each fresh root-surface
flush, captures its actual page translations on the stopped guest CPU, and saves
`resize-N` snapshots. Wine rounds backing extents to128-pixel blocks; visible
window geometry is checked separately. Each stage requires a new observed flush,
so a stale mapping cannot satisfy the capture. The bounded profile allows the
three resize/repaint workloads without changing ordinary console timing.

Use `compare-wgui-pixels.py --snapshot resize-N --window-rect ...` for each
visible viewport. `--reference-capture` additionally compares a nonblank text
patch with a qualified capture of the same logical text. `--exposure-reference`
and `--exposure-rect` compare an uncovered desktop strip with its pre-growth
screenshot. A grown-frame control must differ in that strip while reduced and
restored frames match. References are read-only and every compared file is
hashed. [Evidence](desktop/resize-evidence.json) records exact cases and limits;
this does not qualify resize-handle dragging or every overlap arrangement.

## Native shared clipboard substrate

Build with `tools/build-native-clipboard-probe.py --build <frozen-build>
--source <matching-clean-core> --cross <target-clang> --out <fresh-directory>`.
The receipt binds SDK/core identity, compiler, dependent headers/archives and
clipboard.device. It proves compilation only. Stage the probe and the exact SDK
device in a fresh locked product-check profile; invoke the probe with the full
VMWORK device path. Unit1 isolates this test from the primary clipboard.

Require the unique WCLIPNATIVE PASS marker and the bounded supervisor verdict.
The runtime command and input hashes in the [Native evidence](desktop/native-clipboard-evidence.json)
record the qualified invocation. Four independently opened reader tasks check
two publications in chunks and reach EOF, then join. Device/current-version
queries must not be confused with the active read-session handle. This run
does not exercise Wine clipboard requests, Unicode conversion or delayed I/O.

## Windows clipboard failure/acceptance workload

`build-wgui-probe.py --clipboard-proof` requires pointer/lifecycle/keyboard proof
options and compiles the pinned clipboard wire/probe ABI checks. The observer's
`AROS_NATIVE_CLIPBOARD_PROOF=1` sends real Ctrl+Home/Ctrl+Shift+End, confirms the
selection, then sends Ctrl+C. It records clipboard format/sequence state before
Delete and Ctrl+V. The application requires the corresponding clear/paste states
and exact text before final stdout; no clipboard contents are injected directly.

The independent packet trace awaits only clipboard execute responses; ordinary
queue calls can defer and must not be held waiting for a diagnostic return
breakpoint. It records the first actual unsupported clipboard opcode and resumes
bounded observation for application state. Breakpoints are removed only while
armed, including early-refusal paths. [Boundary evidence](desktop/clipboard-boundary-evidence.json)
binds the failed execution, selection, response and PE. Failure remains failure
until an implemented shared provider and the complete workflow pass.

## Clipboard service component build

Run `python3 tools/build-native-clipboard-service.py --build SDK --source SOURCE
--cross CLANG --out FRESH_OUTPUT` with the matching frozen source/SDK pair.
The receipt records generation, compilation and link commands plus dependency
hashes. `NATIVE_LIBRARY_LINKED_NOT_EXECUTED` is compilation evidence only;
Windows copy/paste and Native interprocess execution have separate runtime gates.

Build the Native client gate with `tools/build-native-clipboard-service-probe.py`
using the same four arguments. Then run `tools/run-native-clipboard-service.py
--library LIBRARY_BUILD --probe PROBE_BUILD --resources RESOURCES --out FRESH_RUN`.
It revalidates dependency and binary hashes, holds a fresh profile lock and uses
a bounded two-CPU TCG run. The installed component hashes, stdout and strict
harness verdict are retained. The test empties its shared formats and detaches
all clients; the resident library's code/base intentionally survive last close.

Build the Wine wire-adapter Native gate with
`tools/build-native-clipboard-protocol.py`, the four Native build arguments and
`--wine CLEAN_WINE_CANDIDATE`. It links the actual downstream clipboard adapter
against the original provider contract. Run the same bounded supervisor with
`--protocol --probe PROTOCOL_BUILD`; this proves a Native protocol workload,
not a Windows application. Preserve unsupported replies for unimplemented
notifications/rendering instead of accepting them silently.


## Windows clipboard runtime diagnostic

Add `--wine-clipboard-library LIBRARY_BUILD/pomclipboard.library` to the strict
GUI or W-CON diagnostic. It requires server classes, validates the provider build
receipt against the frozen SDK/source cohort, freezes provider inputs and installs
the library. The provider header uses `-iquote` to avoid the coordinator's unrelated
service.h. Require the unique `[WGUICLIPBOARD] attached=0 library=0 PASS` marker
along with ordinary application/domain gates.

Use the clipboard-enabled PE and `AROS_NATIVE_CLIPBOARD_PROOF=1` for physical
selection/copy/delete/paste observations. Actual availability and exact final text
are asserted. Bounded supervision is150 seconds for the debugger and190 for the
runtime. `AROS_NATIVE_CLIPBOARD_TRACE=1` separately enables diagnostic packets;
each trace iteration restores its short receive timeout after run_to resets it.
The final acceptance run disables that trace. Reproduce with the exact argv/env
in `artifacts/w-gui-clipboard-provider-pe/acceptance-command.json`.


## Native clipboard text conversion

`tools/test-clipboard-text.py --out FRESH_HOST_OUTPUT` runs the strict framing,
Unicode and negative corpus under HOST ASan/UBSan. Build the actual Native gate
with `tools/build-native-clipboard-text.py --build SDK --source CLEAN_SOURCE
--cross CLANG --out FRESH_NATIVE_BUILD`. Run it through
`tools/run-native-clipboard-text.py --probe NATIVE_BUILD --resources RESOURCES
--device SDK_DEVICE --out FRESH_NATIVE_RUN`. The runner validates build inputs,
source/package cohort and binary hashes, holds its profile lock throughout the
bounded two-CPU TCG gate and records the strict harness verdict. Unit1 fixtures
are cleared; production unit0 and delayed CBD_POST behavior are separate work.
A Native text gate does not replace the real Windows EDIT clipboard gate.


## Posted clipboard cancellation component

Build the controlled Native probe with `tools/build-native-clipboard-delay.py`
and the Native build/source/cross/out arguments. Run the SDK device with
`tools/run-native-clipboard-delay.py --probe PROBE --resources RESOURCES
--device SDK_DEVICE --out FRESH_BASELINE`. It starts paused, qualifies independent
RSP interruption, then observes the actual posted waiter before calling AbortIO.
The baseline must remain blocked and require a real clipboard publication to
finish; all task-owned ports close in the owning reader before join completes.

`tools/build-clipboard-abort-candidate.py --sdk-build SDK --core CLEAN_CANDIDATE
--baseline-source SDK_SOURCE --cross CLANG --out FRESH_COMPONENT` rebuilds both
variants using unchanged generated entry/end objects and the resident entry.
It refuses a mismatch against the SDK's allocated ELF sections/relocations.
Retain the SDK and images unchanged. The component receipt binds sources,
headers, compiler, archives and reference binary. Pass its fixed device and
`--device-receipt RECEIPT --expect-abort` to the delay runner. The same reader must
finish aborted without rescue; repeat the Native text gate with this receipt
using the optional `--device-receipt` flag. These are component diagnostics.
A rebuild after integration may replace an obsolete task worktree only after
its full binary hash matches the component actually executed under QEMU.


## Asynchronous clipboard worker and Windows publication

Build `tools/build-native-clipboard-worker.py` with the Native SDK/source/cross/out
arguments. Pass the result to `tools/run-native-clipboard-delay.py --worker` with
the qualified device and `--device-receipt`. The independent debugger observes
both posted waiters; the fixture checks copied input, Unicode import, early
cancellation, cancellation of one waiter while the other receives Native text,
malformed input recovery and stop during a posted read. Ports close in their
owning Native tasks and both workers join.

For WineProcess add `--wine-clipboard-device DEVICE --wine-clipboard-device-receipt
RECEIPT` alongside the resident library option. This is an explicit component
delta even if its base SDK/image is coherent. The Native publication hook only
copies/queues; the coordinator polls completion and normal exit drains accepted
exports, stops the worker and checks zero task-owned resources before joining.
Use `--wine-clipboard-native-proof` only with the strict clipboard GUI fixture.
WineRun then performs the independent Native primary-unit read after the Windows
producer exits; its expected text is a test fixture, not a production clipboard
implementation. Exact commands: `artifacts/w-clp-worker-probe/windows-publish-command.json`
and `wcon-device-command.json`. The latter exercises zero-publication startup and
shutdown without weakening W-CON's file/thread/stdout checks.


## Native import transaction gate

Rebuild the resident library after provider contract changes. Build the import
fixture with `tools/build-native-clipboard-import.py` and the Native SDK/source/
cross/out arguments. Run `tools/run-native-clipboard-service.py --import-proof`
with library/probe/resources/out plus the qualified device and device receipt.
It performs real worker/device reads, exercises conditional replacement against
another service client and checks cleanup. Rebuild the Native protocol fixture
against the clean Wine candidate and run the same supervisor with `--protocol`;
its publisher records prove imported reads do not trigger feedback. These are
component gates, not Windows application execution. Preserve the outbound GUI
and W-CON runtime regressions with the new library ABI; exact commands are in
`artifacts/w-clp-import-probe/windows-qualified-command.json` and `wcon-command.json`.


## Asynchronous Native clipboard refresh

WineProcess holds copied server execute records for clipboard open, format and
metadata queries while its Native worker samples unit0. Other restricted work
continues. Accepted Windows exports take priority and cancel an outstanding
import. The service sequence is captured before reading; replacement uses
PC_EXTERNAL only against that same sequence. A changed sequence discards the
sample. Open or foreign unacknowledged local contents are delegated to existing
Wine ownership semantics without being overwritten. Own acknowledged Native
versions are not re-imported. Inactive channels retire held records; normal
shutdown cancels reads, drains exports and joins the worker.

The [coordinator regression evidence](desktop/clipboard-refresh-evidence.json)
records actual Windows EDIT copy/delete/paste, outbound independent Native
reread and W-CON. Those workloads preserve the original text. The
[inbound acceptance workload](desktop/clipboard-inbound-evidence.json) uses
`build-wgui-probe.py --native-clipboard-proof` in addition to clipboard, pointer,
lifecycle and keyboard options. Regenerate its frontend locator against the
new PE. Add `--wine-clipboard-roundtrip` to the strict Native-verification runtime
and set `AROS_NATIVE_CLIPBOARD_ROUNDTRIP=1`. WineRun starts an independent Native
worker which waits for the Windows export then publishes Natif on AROS. The
observer waits boundedly for its real publication marker before physical paste;
EDIT and the independent post-exit Native reader both require the replacement.
Require exactly one import and one export, joined workers with zero task-owned
resources, the ordinary strict process verdict and a terminal supervisor pass.


## Windows document workflow

Build the GUI PE with `--document-proof` alongside ordinary clipboard, pointer,
lifecycle and keyboard proof options. It adds F4 Open, F5 Save and F6 Reload
for w-gui-document.txt. Regenerate its inspection locator. Enable the strict
runtime `--wine-document` and observer `AROS_NATIVE_DOCUMENT_PROOF=1`. WineRun
creates a 24-byte UTF-16LE fixture in the fresh profile before Windows starts.
The observer opens it, types a character, saves, selects/erases the control and
reloads. It requires actual counters and exact text, including an empty control
before reload. WineRun independently reads and compares all26saved bytes after
the Windows process exits. Require the WGUIDOCUMENT marker and the full bounded
supervisor/process/resource verdict, then compare the captured surface/display.
[Evidence](desktop/document-evidence.json) records the diagnosed admission failure,
patch106 HOST/layout/AROS checks and the actual successful Windows workload.
No arbitrary filename, encoding or large-document support is implied.


## Session-qualified Windows document launch

Build the document fixture with `--session-proof`, regenerate its frontend
locator and run the strict document diagnostic with `--wine-session alpha`.
WineRun and WineBootstrap accept the validated identity as a Native CLI argument.
The editor must retrieve the same identity through real Windows GetCommandLineW
and use its suffixed document. Require WGUISESSION together with document and
ordinary strict resource/exit verdicts. Source inputs include src/aros/session.h.
The [session evidence](desktop/session-evidence.json) proves one launch; follow
the [pair acceptance](desktop/PAIR.md) for concurrent-instance qualification.


## Native deactivation and focus proof

Build the document GUI with `--focus-proof` and enable observer
`AROS_NATIVE_FOCUS_PROOF=1`. Rebuild/link the actual Win32u DLL from the selected
Wine source and bind a fresh frontend locator to its map and the exact PE.
The observer clicks the Native CPU-load window then EDIT. Post-activation
messages sample genuine GetFocus/GetActiveWindow/GetForegroundWindow only after
Wine callbacks run. Require zero on loss, identical restored handles and
unchanged text. Use `--dialogue-proof` plus `AROS_NATIVE_DIALOGUE_PROOF=1` for
the composite parent/dialogue/document/clipboard regression. Verify strict
process/native event/resource rundown and surface/display pixels, with W-CON
as a separate regression. [Evidence](desktop/native-focus-evidence.json).


## Hybrid startup observation

Use --wine-arm64ec only with the pinned Box64EC DLL and matching hybrid system
DLLs. tools/inspect-ec-startup.py checks actual Ldr entry code against
AROS_EC_REFERENCE_IMAGE, PEB bitmap and TEB CPU-area/stack state, captures
private RWX allocation and anonymous SEC_COMMIT requests, and records actual
termination. A zero termination still requires the ordinary strict console
stdout/file/thread/resource gates. A captured loader entry is not x64 program
execution. Exact diagnostic commands and limits are linked from
[hybrid startup evidence](desktop/hybrid-startup-evidence.json).

Darwin workload staging uses an APFS copy-on-write clone with a distinct inode
and identical initial hash. The supervisor creates its separate runtime disk
and holds the profile lock; references are never modified. Terminal failed disk
copies may be retired only after lock, open-file and hash/receipt checks.


The Native anonymous section factory owns actual zero-filled AROS shared
backing. Writable mappings attach that backing with read/write Native access;
readonly session mappings keep read-only permissions. Views retain their section
until acknowledged unmap. The controller requires zero anonymous backing leases
after view/section teardown. EC CPU state uses TEB+0x5000 and its context+0x5100,
beyond Wine's TEB32/debug_info storage and the syscall mailbox. The pinned
layout gate checks those extents before the bootstrap is assembled.
[Anonymous-section evidence](desktop/anonymous-section-evidence.json) separates
creation/mapping/translator startup from completed Windows x64 execution.


Large synchronous Windows reads use copied128-byte fragments with a retained
Native file lease, trusted work channel, monotonic token and exact cursor.
Native WineProcess requires the read list/count empty before normal teardown.
A handle closed during an accepted read does not revoke the lease. Writes keep
the separate explicit128-byte limit. The [streamed-read evidence](desktop/streamed-read-evidence.json)
covers the debugger-confirmed loader boundary, HOST/assembly/AROS checks, actual
hybrid startup progress and the plain ARM64 W-CON runtime regression separately.


## Translated console acceptance

The x64 console profile requires the pinned AMD64 PE and Box64EC DLL, matching
hybrid system DLLs, exact66-byte stdout, two synchronized workers with values
100/101 joined with zero exits, process exit0 and no retained service/domain
resources. WineRun independently reopens the32-byte file on the Native volume
after Windows exits. The strict supervisor requires the unique WXLTFILE marker.

ThreadTerm queries use actual process-owned thread object access/counts. The
headless x64 fixture imports no user32: its pre-teardown class/shared cache must
be absent, while the Native provider's28 initial user atoms remain until atom
destruction. Final resource zero checks apply to both architectures. The optional
--wine-tls-proof requires positive process-wide TLS clear activity and belongs
to an exercised TLS scenario; it is retained in the ARM64 regression. It does
not apply to the minimal x64 fixture, whose pending TLS transactions must drain.
Observer termination stacks are captured in bounded16-byte chunks; inaccessible
stack suffixes are omitted rather than causing a false runtime rejection.


## Windows process identity diagnostic

Native process admission projects the supported utility boot sequence into a
nonzero Windows PID without truncation/reuse. Thread registry, main/child TEB,
window and client-owned USER metadata use the same identity. The pair observer
requires distinct actual TEB PIDs before physical editing/survivor checks.
The [identity evidence](desktop/process-identity-evidence.json) binds pair and
ARM64/TLS/x64 regression receipts; historical PE references stay unchanged.

For the pinned IME identity fault only, tools/inspect-user-identity.py observes
imm32 at the recorded load base/RVA, verifies real instruction bytes and records
TEB PID/TID plus the context pointer before dereference. Supply the exact pinned
DLL in AROS_IDENTITY_IMM32. This is a diagnostic observation, not GUI acceptance.
See [the shared identity contract](desktop/USER-IDENTITY.md) before implementing
foreign clipboard-owner mappings; canonical HWND allocation and foreign-message delivery have separate gates.

Native thread admission supplies a globally allocated nonzero32-bit TID to the
Wine registry. The registry rejects zero, reused/backward and oversized IDs;
Native domain channels remain independently scoped. Pair inspection requires
distinct real TEB PIDs and TIDs. Rebuild server-classes fixtures against this ABI:
main-thread expectations come from the actual TEB rather than a literal1.
See [thread identity evidence](desktop/thread-identity-evidence.json) for the
backend checks and runtime regressions.


## Canonical USER registry check

Run `python3 tools/test-user-identity.py --out FRESH --sdk SDK --cross CLANG`.
SDK is the selected Developer directory. The tool records compiler/source/header
hashes, commands and actual exits, runs ASan/UBSan ownership and exhaustion checks,
and compiles the same registry to an AROS object. Its result is explicitly
HOST_PASS_AROS_OBJECT_NOT_EXECUTED. This gate cannot qualify a resident broker,
foreign HWND publication, message delivery or cross-instance clipboard.


## Resident USER identity gate

Build the library with build-native-clipboard-service.py and the probe with
build-native-clipboard-service-probe.py using the same frozen SDK/source and
cross compiler. run-native-clipboard-service.py revalidates both receipts and
runs the fresh locked, bounded two-CPU TCG profile. The probe uses vector6
from three attached clients on parent/worker tasks, checks canonical metadata,
foreign-release and PID-change refusal, generation reuse, detach invalidation
and an authoritative final zero-live count, alongside clipboard contention and
persistent contents. This is Native resident-service execution, not Windows
cross-instance lookup or clipboard acceptance. The resident registry allocation
intentionally survives client closure; its entries must not remain live.


## Wine canonical USER provider regression

GUI/server-class profiles require the resident clipboard/USER library. Wine
USER initialization takes explicit allocate/release operations; fixtures supply
an explicit HOST provider and Native binds vector6 to the attached client. Keep
that client/library alive until desktops and USER entries are retired, including
normal rollback and stopped-client failure cleanup. No process-local allocation
fallback supplies handles when the resident provider is absent.

Run test-user-handles.py, test-desktop.py and test-queues.py against the clean
Wine candidate, replay the entire queue, then the advanced ARM64 W-CON/TLS
runtime and paired editor. Pair inspection requires distinct actual main/EDIT
handles as well as distinct PID/TID and private physical mappings. All document,
focus, survivor, independent Native reread and zero-resource checks apply.
[Evidence](desktop/shared-user-allocation-evidence.json) records exact commands,
source/receipt identities, screenshot and qualification limits. Foreign HWND
metadata and synchronous cross-process messages require their own runtime gate.


## Fresh Native identity resolution gate

The resident USER probe also calls PU_RESOLVE from a foreign attached client,
checks scalar owner PID/TID and complete canonical handle for odd/truncated and
wildcard-generation aliases, and refuses complete retired identities. Require
resolve1 and users_left0 in the strict service marker. HOST identity checks
retain separate canonical PU_QUERY/release refusal of aliases. Build both the
library and probe after this contract changes; old source-bound receipts must
not be relabelled as the new resolver. [Evidence](desktop/user-resolution-evidence.json)
separates this Native gate from Wine foreign-query integration.


## Fresh Windows foreign identity gate

Build the advanced server-classes fixture against the query-enabled Wine source:
its23 get_user_handle_info assertions cover five client object types, complete,
truncated/odd/wildcard aliases, wrong types and stale generations. Preserve the
W-CON/TLS/file/thread/stdout/rundown gates.

Build the paired editor with --foreign-identity-proof plus pair/session/focus/
document/pointer/lifecycle/keyboard proof options. Bind a fresh inspection locator
to its exact PE and the matching Win32u DLL/map. Enable AROS_PAIR_IDENTITY_PROOF=1
for the pair observer. Physical F8 snapshots actual EDIT text, physical hex input
supplies the peer HWND, and F7 calls real GetWindowThreadProcessId then restores
that captured text. Require exact peer PID/TID while alpha lives and zero for the
same complete HWND after alpha exits. The application itself requires both query
states before beta's lifecycle stdout; document/survivor and zero-resource checks
are retained. [Query evidence](desktop/foreign-user-query-evidence.json) distinguishes
this from clipboard-owner message delivery, which has its own pending gate.


## Copied Native message broker gates

Run tools/test-user-messages.py with fresh out/SDK/cross arguments. It exercises
sanitized source/recipient ownership, copied64-bit values, early/final replies,
timeout and cancellation, stale tokens/generations, window/client/thread retirement,
FIFO across slot reuse and bounded token/capacity exhaustion. AROS object output
is compilation only.

Rebuild the resident library and native service probe, then run the locked
run-native-clipboard-service.py gate. Its marker requires messages1/messages_left0
alongside clipboard persistence/contention, USER ownership, resolve and client
rundown. Parent and child really exchange a copied envelope/result through vector7;
controlled Native clock samples qualify expiry mechanics, not Wine timeout timing.
Keep W-CON/TLS as the library regression. [Evidence](desktop/sent-message-evidence.json)
records exact receipts, including the rejected host-ENOSPC run and fresh successful
rerun. [Source audit](desktop/sent-message-source-audit.json) and
[transport contract](desktop/SENT-MESSAGES.md) define the pending Wine adapter.

## Trusted queue activity primitive

Run tools/test-user-queue-activity.py with a fresh --out and optional paired
--sdk/--cross arguments. Sanitized HOST tests cover the strict five-second hung
threshold for a signaled queue, canonical WINDOW owner/thread lookup, invalid
clock samples, bounded capacity and client/thread retirement. AROS object output
is compilation only. [Evidence](desktop/queue-activity-evidence.json) separates
this primitive from resident publication and actual Wine abort-if-hung delivery.
Native coordinators must publish the real queue access time and signal state;
Windows request fields cannot supply either value.

For a responsive Windows abort-if-hung pair, add --sent-abort-if-hung to the
--sent-proof fixture build and regenerate its exact locator. Preserve the accepted
SMTO_NORMAL baseline. Require full64 reply, same-HWND refusal after peer exit,
survivor documents and ordinary zero-resource/supervisor gates. This responsive
case does not establish refusal of an actually hung Windows message procedure;
that needs a distinct workload with queued signaled work and more than five
seconds without message access, measured from Native state.

## Complete SDK desktop qualification

Follow the [declared memory/API/device profile](desktop/COHERENT-PROFILE.md) and
[full requirement matrix](desktop/FINAL-QUALIFICATION.md). The pair observer's
AROS_PAIR_DESKTOP_PROOF=1 adds genuine dialogue open/button/close and three resize
cycles in each editor to the bidirectional clipboard/document/sent-message pair.
Its independent framebuffer checks require visible overlap, restored parent
pixels after uncover and restored desktop/peer pixels after alpha shrinks.
Pointer parking excludes the cursor; at most32 changed pixels allow one caret.
The shared PNG decoder is a frozen input of observation and pixel comparison.
PE construction and HOST PNG checks do not establish runtime acceptance.

Run tools/check-combined-desktop-pixels.py against a terminal coherent paired
capture and an accepted matching alpha/beta reference screenshot. It checks
both full text patches in the initial and six resized windows and the central
button text patches. Only a contiguous1x14 fully inverted caret column may differ;
other glyph pixels must match. Initial checker/reference mistakes and the early
WM_INITDIALOG observation failure are preserved alongside their diagnosed runs.

## Synchronous exceptions (API33)

Build the kernel delta from a detached candidate worktree with
`tools/build-restricted-domain-kernel.py`; pass its package as `--kernel-delta`
to `restricted-vm-diagnostic.py` together with the SDK reference `--kernel`.
Every guest build then compiles against the delta header: a controller built
against the SDK header reads a shorter result record than the delta kernel
writes. The restricted workload proof is `--exception-proof` with a
`--probe-source` that changes only the restricted VM fixture. The Windows
fixture is `tools/build-wcon-probe.py --exceptions` (ARM64 or x64), run with
`--wine-native-api 33 --wine-exceptions`; the console expects
`av=1 brk=1` in its output and declares no user32 class cache.
[Evidence](desktop/exception-evidence.json) records the accepted ARM64 run,
the W-CON regression and the diagnosed x64 continuation gap.

## JIT pages (API34)

The kernel delta from aros-core 7e54061c21 onward provides restricted API 34:
commit/protect with read+write+execute give private D-135 JIT pages when the
kernel has a JIT mode (RWX on VM guests, SPRR switching on the faulting
access on Apple silicon), the thread-info call returns the executing CPU, and
backing-page alias refusal is constant-time. Profiles on that delta pass
`--wine-native-api 34`; the controller checks the API version exactly, so
API33 profiles need the API33 delta. The restricted workload proof adds
`--jit-proof` (written, flushed and rewritten code, data/code transitions).
With API 34 the controller sets the Wine VM's `jit` flag (PAGE_EXECUTE_READWRITE
as native JIT pages), serves NtAllocateVirtualMemoryEx and records ranges
allocated with the ARM64EC code attribute in the EC code bitmap.
It also sets `vm.lazy`: MEM_COMMIT charges pages and every thread's bootstrap
fault repair (command 40) backs them on first access; refused repairs decline
into Windows access violations. The bootstrap parameter region stays eager
because the kernel writes it as service output. x64 profiles use the observer
reference `artifacts/w-jit-ec-graph/before-1.bin` for the rebuilt hybrid
ntdll; `AROS_EC_OBSERVER_SECONDS` extends the observer deadline (FEX: 420).
The controller also adds the kernel's high window [0x1000000000,0x2000000000)
to the Wine pool. Run FEX profiles with `--x64-translator fex` and the
`w-fex-xlt` / `w-fex-cpu` arguments of the x64 profiles; verify on an idle
host, since TCG starvation fails the boot-time SMP self-test.
[JIT evidence](desktop/jit-evidence.json), [FEX evidence](desktop/fex-evidence.json).

## W-CPU workload

Build `tools/build-wcon-probe.py --cpu --machine x64|arm64` (implies
`--exceptions`; adds ntdll qsort and the memory imports). Run with
`--wine-exceptions --wine-cpu MASK`, where MASK is the four-digit hex set the
fixture prints (`0000` on ARM64, `1fff` for the patched Box64EC). x64 runs with
a patched translator pass `--box64ec-evidence` naming the evidence that binds
its DLL hash, here `docs/desktop/box64ec-patched-build-evidence.json`; the
default evidence stays bound to the accepted W-XLT receipts. The controller
joins eight Windows threads for this workload.
[Evidence](desktop/cpu-evidence.json).

## x64 translator selection

`--x64-translator box64ec|fex` registers the ARM64EC emulator DLL under
`HKLM\Software\Microsoft\Wow64\amd64`; the matching `--box64ec-evidence` or
`--fex-evidence` binds its hash to the pinned source in `sources.lock.json`.
FEX is built unmodified from `Build/w-fex-source` with LLVM-MinGW on PATH
(`docs/desktop/fex-build-evidence.json`). Kernel deltas built by
`build-restricted-domain-kernel.py` now recompile every changed kernel source
and export every changed Apple header; every guest build compiles against
them. For exploration, `tools/inspect-exceptions.py` (with
`AROS_EXCEPTION_ENTRY` set to the guest address of
`__wine_aros_exception_entry`) records the first delivered exceptions.

## Graphics main integration review

Use a fresh matching SDK and experimental lock for the candidate commit. Preserve
its source while the build consumes it. Run the native lavapipe/Venus gates,
ARM64 and FEX x64 D3D12 offscreen/window checks, the wrong-reference control and
CPU/exception/console regressions sequentially in fresh locked profiles.
`tools/capture-gfx-triangle.py --run artifacts/<window-profile>` observes the
actual framebuffer during presentation and checks the visible4096-pixel image.
The64-pixel triangle uses reference diagonal63; the explicit native-reference
option62 must fail with48 differences per frame, with the Windows PE unchanged.

After an upstream DOS64 ABI change, check the independent AFS+ translator against
both source headers and the built SDK. `tools/test-dos64-consumers.py` tests the
actual core packet cases against sparse host IO/models and fails on the old
handlers. It is HOST evidence. Main promotion requires the new runtime receipts;
product pins, Native AGX admission and hardware tests have their own gates.

Use `tools/build-venus-linux.sh MESA-26.2.5.tar.xz OUT LIBVULKAN.SO.1`
on the AArch64 musl builder to produce `OUT/runtime`. The [runtime staging
helper](../tools/stage-venus-linux-runtime.py) resolves the ICD and loader's
shared libraries, checks each ELF dependency and records hashes. Install the
whole directory in the LinuxHost root and set `VK_DRIVER_FILES` to its
`window-icd.json` and `LD_LIBRARY_PATH` to its `lib` directory. Use the same
root for a Vulkan smoke test before starting Wine.

The [Linux Venus EOF test](../tests/linux/test-venus-vtest-eof.py) closes a
local vtest connection after the pinned client's startup frames. Run
`python3 tests/linux/test-venus-vtest-eof.py ICD.json vulkaninfo --summary`
with a loader manifest pointing to the freshly built Venus ICD. The client must
terminate within five seconds of EOF. The test disables core dumps.


## IPv4 Winsock resolver diagnostic

Run `tools/test-dns-wire.py --out FRESH --wine PINNED_WINE --cross CLANG`
for sanitized Windows32/64 serialization and independent pinned-header layout
checks. This gate performs no network lookup. Build the public Windows workload with `tools/build-winsock-dns-probe.py
--out FRESH --wine PINNED_WINE --toolchain LLVM_MINGW_BIN`. It compiles
`tests/w-con/winsock-dns.c` with i386 import libraries and emits an I386 PE.
Compilation evidence and runtime evidence remain separate.

`restricted-vm-diagnostic.py --wine-process PE --wine-unix-helpers
--wine-network-bsp NETWORK_PACKAGE` enables the explicit CPU0-only profile.
The package receipt must bind the selected core, all binary/configuration hashes
and all source inputs. Its native launcher waits for the desktop, starts the
existing AROSTCP stack on CPU0 through the core SMP launcher, and runs the
maintained VM DHCP/DNS probe. Only successful completion publishes the native
network readiness variable. WineRun waits for that variable before starting
WineBootstrap. Neither the accepted disk nor the maintained packager's combined
SMP/network qualification guard is modified.

Require native DHCP/DNS, public Windows gethostname/getaddrinfo/gethostbyname,
numeric IPv4, freeaddrinfo/WSACleanup, independent stdout reread, exit0 and
zero pending/page resources. Record CPU0 affinity and component-delta scope.
The typed backend rejects reverse/nameinfo/IPv6 and bounds hostname/service
inputs; these explicit limits are not general Winsock acceptance. AFD sockets,
TCP, asynchronous completion, encrypted TLS with certificate/hostname validation,
Battle.net UI and native hardware require separate gates. See the
[resolver evidence](desktop/winsock-dns-evidence.json).


## ntdll debug-output diagnostic

`build-debug-write-probe.py --gdi-fonts --machine x86|arm64` builds a public
hidden-window/DC/font-metrics/Unicode-extent workload. It uses installed fonts,
not an embedded fixture. `restricted-vm-diagnostic.py --wine-font system.ttf
--wine-font tahoma.ttf` stages the selected clean Wine tree's fonts, corresponding
SFD sources and COPYING.LIB, and seeds their real absolute paths in the standard
Fonts registry key. The profile requires GUI classes/NLS. Directory discovery
requires real NtQueryDirectoryFile support; missing support is a failure.

`inspect-bnet-exception-loop.py` observes the main thread's Native exception
raises/continuations after the first timer and retains worker samples separately.
AROS_BNET_NATIVE_FAULT=1 selects the actual ELF-bound hardware exception entry,
with raw context, ESR/FAR, frames and pointed data. Native callback returns are
ordinary NtContinue calls; inspect status/context before calling them a fault.
Set AROS_WIN32U_DLL to the exact candidate DLL so the reused GUI observer resolves
its real export RVAs. `inspect-font-directory.py` captures the first Native
FileBothDirectoryInformation request and its actual stack parameters/NLS state.
All these debugger sessions are exploratory, never application acceptance.

`tools/build-wcon-probe.py --machine x86 --dynamic-critical` builds the public
module lookup and critical-section gate. It compares the actual kernel32
TryEnterCriticalSection forwarder to ntdll's resolved target, then calls it
twice with checked recursion and balanced cleanup. An ANSI lookup failure uses
Unicode as a negative control: exit0x5007e means kernel32 is found with W but
not A, with error126. Use the identical PE before/after a TEB correction and
require `[W-DYN] module=1 forward=1 recursive=1 PASS`, independent44-byte stdout,
exit0 and zero retained pages/services in the console profile.

Build `tools/build-debug-write-probe.py --machine x86|arm64 --wine PINNED_WINE
--out FRESH --llvm-bin LLVM_BIN`. This compiles an actual PE against clean pinned
headers. Run it through the corresponding console profile with custom marker
`[W-DBG] write=384 empty=0 PASS` and zero worker threads. A console without
user32 imports must not use a GUI fixture that requires builtin-class creation.
Require exact384-byte debug text in the independent serial stream, the marker
independently reread from Windows stdout, exit0 and zero retained resources.
The32-bit loader must assign its explicit ntdll Unix handle; retain the native
64-bit regression. Compilation/HOST checks alone do not qualify this boundary.

`tools/inspect-wow-debug-write.py` binds the actual bootstrap ELF and captures
operation2 arguments plus the main32-bit TEB diagnostic buffer. Configure the
outer debugger timeout explicitly longer than its330-second bound. The observer
does not grant application acceptance. `tools/inspect-wow-null-execute.py`
captures the original null-address exception at Native NtRaiseException, saved
x86 context/stack and loaded32-bit module identities; use it to separate an
application failure from a secondary diagnostic marshalling fault.

## Controller-local named event diagnostic

Build `tools/build-wcon-probe.py --machine x86 --named-events --wine PINNED_WINE
--out FRESH --llvm-bin LLVM_MINGW_BIN --linker LLD_LINK`. Run that actual PE
with `restricted-vm-diagnostic.py --wine-process PE --wine-named-events`, the
matching queue160-or-later backend, unmodified WoW64 FEX and the declared API35
component cohort. Require exact stdout reread, exit0, no residual named events,
transfers, waits or pages. Do not infer a shared/global object broker from this
controller-local mechanism. Event/mutant cross-type name coalescing, inherited
handles and cross-process lifetime/wakes require W-OBJ acceptance.

`wine-aros/tools/test-event.py --named` records sanitized local lifecycle,
Local alias, OPENIF, per-handle rights, retained wait state, refusal and4096-object
capacity checks. Keep unnamed event, wait and thread regressions and a real
ARM64 multiworker regression when changing shared event representation. A
thread test's extra validated marker must be reflected in its tool's strict
count; source-bound evidence distinguishes tool mismatch from workload failure.

## Isolated Windows prefix profile

`restricted-vm-diagnostic.py --wine-prefix-profile profiles/windows-local.json`
loads a schema2 environment, standard relative directories, explicitly
owned Software registry keys and typed factory registry values. The driver validates the manifest, prepares a
private image copy and freezes both the manifest and generated controller
header. Explicit --wine-env pairs override profile variables. The total
ASCII environment is bounded by the controller's1024-unit buffer.

The profile supplies WINEUSERNAME as required by Wine GetUserNameW; USERNAME
alone does not satisfy that internal contract.

Owned registry keys receive full rights inside this private Wine registry;
Wine populates their actual values through ordinary registry calls. Other
machine branches retain their provisioned rights. The profile supplies Windows
base folders, never application-specific Battle.net folders or canned API
responses. Process-local volatile registry state does not qualify a persistent
shared prefix or a mixed-bitness child process tree. Folder resolution, creation
security, real installation and login have independent runtime gates.

Custom console programs may use --wine-console-class-cache observe when their
APIs initialize only part of user32. This requires an explicit stdout contract;
the controller records actual classes/slots and then requires normal class
teardown and zero shared objects. Standard W-CON retains its complete-cache
assertion. Neither absence nor a full-cache threshold is inferred for arbitrary
programs from their use of a console subsystem.

## Installed application diagnostic

Use --wine-image-path 'C:\apps\application\program.exe' together with
--wine-application-dir SOURCE and --wine-process SOURCE/program.exe. The driver
checks the entry matches the selected PE, rejects links/special files and
case-colliding destinations, bounds the tree to8192 entries/1GiB, records all
file hashes, and stages it under the image's parent directory. The Windows PEB
image path, quoted command line and current directory use the declared identity.
Without these options the existing console identity is preserved.

Choose sufficient private WORK capacity when packaging, for example
package-restricted-candidate.py --work-size 2048. Packaging regenerates the volume and WORK.mount bounds;
resizing the image alone is insufficient. --loader-reservation retains its own
memory contract. This prepares application inputs; it grants no application
acceptance and changes no reference disk.

For a focused FindFirstFile diagnosis use inspect-call-stack.py with
AROS_BREAK_MATCH=x7=0x3f and AROS_BREAK_DIRECTORY_MASK=1 at the exact Native
NtQueryDirectoryFile export. It captures the real counted mask on the Native
stack; the class63 layout and wildcard semantics require their own backend
implementation. Debugger entry captures are separate from returned-status or
client-operation evidence.

`inspect-call-stack.py` can observe an application for an extended bounded run:
AROS_CAPTURE_STOPS=1 records periodic independent debugger stops;
AROS_BREAK_FRAME=1 captures the real QEMU framebuffer; AROS_BREAK_MODULES32=1
reads the known main WoW64 PEB module list. AROS_BREAK_PER_ADDRESS caps breakpoint
captures per address, then removes that breakpoint while periodic observation
continues. AROS_BREAK_PROCESS_PARAMS=1 is specifically for NtCreateUserProcess
entry and decodes the actual Native process image/command/current-directory
strings. Match each flag to the corresponding exact exported function.

Do not classify every NtCreateUserProcess as an application child requirement.
Wine win32u get_desktop_window attempts explorer.exe /desktop, permits that failure
and retries native desktop creation with force1. The implemented root provider
already supports that fallback. Preserve the ordinary failed process result.

`inspect-file-opens.py` independently records Native NtOpenFile/NtCreateFile
names, modes, shares, descriptors and returned status. AROS_FILE_PREFIX focuses
a namespace; AROS_FILE_STOP_STATUS=0xffffffff collects beyond ordinary refusals.
AROS_READ_TARGET=battle.net.dll additionally follows reads/close of the successful
file handle, records bounded returned bytes/IOSB and x86 module/caller snapshots.
A failed optional file lookup is not by itself the cause of a later client error.
Match the call chain to the actual visible failure before choosing a correction.

Schema2 prefix manifests include registry_values entries with key/name/type/data.
REG_SZ accepts bounded printable ASCII encoded by the backend as terminated
UTF16LE; REG_DWORD accepts actual integers0..0xffffffff. Every value key must be
inside an explicitly owned Software key. Case-colliding duplicates, out-of-scope
keys, unsupported types, booleans and oversized values fail before output or
runtime creation. The generated header and original manifest are frozen per run.

The local profile provisions standard Wine PE SIP registrations for WINTRUST.DLL
and the Microsoft Enhanced RSA/AES provider Type24 / Image Path defaults. The
latter requires the genuine matching-architecture rsaenh.dll to be packaged.
This enables the real CryptSIPLoad dispatch; it does not verify or trust a file by
itself. The actual client reads its embedded signed-data block after this factory
configuration. Signature/chain verification, client UI and HTTPS need their own
results. Historical schema1 evidence replays with its recorded source revision.

Build LinuxHost for a selected native SDK with `AROS_BUILD=/path/to/sdk` and
`API_INCLUDE=/path/to/matching/source/arch/aarch64-apple/include` when invoking
`tools/build-linux-host.sh OUTPUT`. The default SDK remains the graphics lab.
Retain the SDK/source identities with the binary; compilation is not execution.
