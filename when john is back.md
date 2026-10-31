<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-MEM

**Integrated core main and origin review/memory-domain-substrate:**
**f83999044ef**, API24. Runtime **25812** PASS_COHERENT_AROS, supervisor
PASS/no failures, 64.3 seconds, 17,918 inputs.
[Runtime evidence](docs/memory/shared-code-runtime-evidence.json).
Ten dynamic-continuation cases and shared executable publication/rewrite in
two domains/three views pass, alongside every earlier W-MEM/W-ISO phase.
Build **7933** and package **85264** are terminal PASS. Preserve source
`../Build/w-mem-shared-code-source`, SDK `../Build/wincompat-mem-shared-code-candidate`,
image `artifacts/w-mem-shared-code-distribution/Resources`. No VM is live;
the disposable runtime disk was removed. Earlier validated references and
product pins remain intact. No Wine PE has run.

**Superseded API26 candidate:** build **94838** completed compilation, but
641e38fb7a9 has the proven outer-admission defect. Its clean detached source
`../Build/w-mem-wait-source` and SDK `../Build/wincompat-mem-wait-candidate`
were removed after terminal-state, consumer, provenance and ancestry checks.
No validated reference was removed. Cleanup **17144** is terminal PASS in
`artifacts/w-mem-wait-superseded-cleanup/result.json`; build/configuration and
admission failure receipts remain. Do not try to package/run those removed paths.

**Editable candidate:** `../Build/w-mem-commit-source`, branch
`work/w-mem-commit`, clean **bce25486287**, API28. Timed waits follow the frozen corrected API27 cohort.
The wait scenario covers two domains/four threads, early/controller/peer wake,
foreign/stale identities, native-SVC refusals, actual parked acknowledgement,
selected GP/SIMD/FP/TLS state, migration and parked close. Nine HOST controls
and five target objects pass; the guest scenario has not run.
[Guest workload evidence](docs/memory/wait-guest-evidence.json).

**Native admission correction:** d4e68e64233 fixes the outer gate through
R_RESUME. The actual filter fails its new baseline before the fix and passes
afterwards with three controls; kernel compilation passes.
[Evidence](docs/memory/admission-evidence.json). This gap was not covered by
inner-handler fixtures. New frozen source `../Build/w-mem-suspend-source` at
d4e68e64233 and `artifacts/w-mem-suspend-build/CORE.lock`/`build.py` prepare
the corrected cohort. Configuration **1071** passed for SDK
`../Build/wincompat-mem-suspend-candidate`; build **21746** has passed core compilation and is live in distribution.
Do not restart that live build. Qualification chain **49839** is live, waiting for build21746 to finish.
`artifacts/w-mem-suspend-qualification-chain/run.py` automatically packages
`w-mem-suspend-distribution` then runs `w-mem-suspend-regression`; it stops on
first failure. Do not launch those package/runtime paths separately.
The corrected runtime needs every API24
flag plus `--reserved-fault-proof --wait-proof --suspend-proof`.

**Suspension component:** API27 adds controller-only counted suspend/resume.
Running members receive a scheduling IPI; PARKED acknowledges completed save.
Ready members park under TaskSpin. Wake preserves suspension; resume preserves
waiting. Close clears both and native FreezeTasks keeps its independent freeze.
Fifteen HOST controls and five target objects pass:
[evidence](docs/memory/suspend-evidence.json). The removed API26 candidate did not contain suspension.
The guest suspension workload compiles at ddfd2b06f03 but has not executed:
[evidence](docs/memory/suspend-guest-evidence.json). A CPU1 reader publishes
ready, then loops without SVC over a shared flag. CPU0 writer publishes the
exit flag while the reader remains counted-suspended; 256 snapshots must keep
it parked through partial resume. Normal resume migrates to CPU0 and checks
selected registers/FP state. Close requires a PC inside the no-SVC region.
The wait workload also covers both wait/suspend orderings and closing both
reasons. Driver `--suspend-proof` requires `--wait-proof` and both new markers.
Real suspension qualification requires packaging and executing the corrected
API27 SDK after build21746 completes.

**Timeout component:** de0df32198a/API28 adds WAIT_FOR and CLOCK. Timers
expire after handlers/EOI and before scheduling; expiry clears WAIT only,
retaining suspension. A result is delivered once during save/dispatch and
close wins by restoring the native frame. Deadline ownership is cleared on
finish, close and context retirement; lifetime reports waits/timed_waits/
suspended_threads. 21 wait, four dispatch, three admission and 41 lifecycle
controls pass with exact input hashes, plus six target compilations:
[evidence](docs/memory/timeout-evidence.json). Guest scenario ab1924adc2e
compiles: zero/overflow, elapsed expiry, controller wake, suspended expiry,
late wake preserving the expiration, close with a deadline and zero accounting.
[Compile evidence](docs/memory/timeout-guest-evidence.json). Driver accepts
`--timeout-proof` after `--suspend-proof`; no guest execution yet.
Frozen `../Build/w-mem-timeout-source` is ab1924adc2e; configuration **99390**
passed for `../Build/wincompat-mem-timeout-candidate`. Its lock/build script
are in `artifacts/w-mem-timeout-build`. Configuration is terminal PASS; the API28 build has not started. Launch
that script after the API27 heavy build completes. Dedicated idle-only and broader race coverage remain open.
A fifth, separate context-retirement case compiles at bce25486287; its frozen
test-only probe is `../Build/w-mem-timeout-probe`. Use that path as
`--probe-source` against the unchanged ab1924adc2e API28 SDK. The only difference
is RestrictedTasks.c. Driver `--timeout-proof` requires both timed markers.
[Retirement compile evidence](docs/memory/timeout-retirement-evidence.json).
The live build21746 excludes all timeout changes.

**Next implementation:** guest deadline qualification, then full combined W-MEM
acceptance and independent layout inspection with CODE=0x400000000.
[W-CON contract](docs/memory/W-CON-CONTRACT.md) and
[preliminary upstream classification](docs/memory/UPSTREAM-REVIEW.md) are written;
reconcile them against final qualified behavior and finish hunk/configuration
review before claiming those audits complete. Keep all goal requirements.
Scheduler lock order is coordinator → TaskSpin → list locks. Never acquire
the coordinator from a scheduler hook holding TaskSpin: context save already
acquires the coordinator. Parking occurs after full save; wake serializes flags
and list transitions with TaskSpin. Incoming dispatch re-parks a native signal
wakeup. External FreezeTasks retains its freeze, but wake changes its eventual
thaw destination so the wake is not lost. Context retirement clears ownership
before task/context memory is freed; do not keep unprotected raw Task pointers.

**Open native TaskListSpinLock stall:** initial run **6548** failed its orphan
assertion; debugger **47363** showed a live owner context after pthread_join,
so probe 57e waits boundedly for the native retirement hook. Replay **37181**
then stalled before ISOVM markers in task.resource RemTask's TaskListSpinLock
(`0x40099fe8`, recorded owner `0x40142640`, CPU0 PC `0x731389c0`).
Stopped/live captures: `artifacts/w-mem-regions-regression-retirement`.
`both-cpu-capture.json` selected CPU0 twice; do NOT use it as CPU1 evidence.
Debugger **95529** (`artifacts/w-mem-regions-lock-debug`) did not reproduce
that stall and reached all guest markers; its RSP thread enumeration only read
one page. Pagination is now fixed in
`artifacts/w-mem-regions-debug-tools/locks.py`. [Diagnosis/evidence](docs/memory/region-retirement-debug-evidence.json).
Candidate ae5a854781e masks local preemption before list-lock acquisition,
detaches before FreeMem, and serializes list publication/iterator links. Clean
HOST **62388** PASS with three semantic controls, and six AArch64 objects compile:
[component evidence](docs/memory/task-list-evidence.json). It is in the qualified v20 replay; the exact historical stall cause and
its elimination remain unproven.
Probe **57a0d0f3813** adds two pinned task-list readers during 128 native
thread lifetimes. Clean AArch64 compilation passes in
`artifacts/w-mem-task-churn-compile-clean/result.json`. The v20 replay passes it.
The driver flag `--task-list-proof` requires a future coherent task-list cohort,
not the qualified frozen b508 build.
Indexed debugger **2356** captured both CPUs idle with an unlocked list and
did not reproduce the stall. The complete passing replay does not close this
intermittent coexistence issue or establish full W-MEM reliability. Inspect both
CPUs and the owner task before any lock fix; task_support.c and task_execfuncs.c
contain the observed path; frozen v16 has FreeMem inside its critical section.

**v20 coherent runtime:** session **65794** terminal FAIL before AROS (92.5s), `artifacts/w-mem-stacks-regression`.
Build **30389** and package **10282** passed; frozen **f4bb4241fb6**,
source `../Build/w-mem-stacks-source`, SDK `../Build/wincompat-mem-stacks-candidate`,
image `artifacts/w-mem-stacks-distribution/Resources`. All v19 flags plus
`--task-list-proof --large-stack-proof`; no later code phases. Capture places CPU0 in UEFI MetronomeDxe, no guest marker. Loader/firmware
hashes match v19; the X64 warning is also in the passing reference, not a cause.
Diagnostic **92354** is terminal exploratory: unchanged v20 booted and all
ISOVM markers passed. RSP enumerated both CPUs, but the optional screenshot
call raised AttributeError before saving records; no complete capture exists.
The helper has been corrected to save register records without that call.
Normal coherent replay **72518** is terminal PASS in
`artifacts/w-mem-stacks-regression-replay`, with all expectations satisfied.
[Failure evidence](docs/memory/stack-boot-evidence.json).

**v22 build:** session **95918** terminal BUILD_PASS_NOT_EXECUTED; package
**62580** terminal PACKAGED_NOT_EXECUTED. Runtime **82034** is terminal PASS_COHERENT_AROS in
`artifacts/w-mem-publication-regression`. Image `artifacts/w-mem-publication-distribution/Resources`. Frozen **a1c105b1e8a**, source
`../Build/w-mem-publication-source`, SDK `../Build/wincompat-mem-publication-candidate`.
Configuration **43521** passed. `artifacts/w-mem-publication-build/build.py`
completed core and distribution. Do not mutate the frozen tree. Future package
and runtime require the v20 flags plus `--large-code-proof --dynamic-code-proof`.
This includes native alias propagation, multi-page images and private code
publication. [Component evidence](docs/memory/publication-native-evidence.json).
HOST wrapper (7 controls) and lifecycle (37 controls) pass; five target objects
compile. Dynamic-PC continuations, shared executable views, synchronization and
full W-MEM acceptance remain open. No Wine PE has run.

**Executable identity component:** b2c8b68023a adds EXEC admission to the
actual page walker and owning-space identity query. Eleven mapping controls
and the adapter suite pass; kernel/service target objects compile.
[Evidence](docs/memory/execute-identity-evidence.json). Initial mutant survival
exposed a missing RO/NX test, corrected before the passing run. API v23 candidate bdd3097abdb captures/revalidates code identities for fault
PCs, registered handlers, pending callback entry and saved callback return.
Guest candidate **1730b925201** compiles ten dynamic-continuation cases: valid
fault/handler repair and callback, stale fault PC, registered handler, callback
entry and saved return after controller re-publication. All require both CPUs
and drained backing. Add `--continuation-proof` to v22 flags for a future v23
coherent SDK. Do not run this probe against v22. Four added variants decommit/recommit code pages or release/recreate their
reservations at the same VA. Compilation passes in
`artifacts/w-mem-continuation-replacement-compile`; guest execution is pending. The HOST fixture extracts
actual SVC cases and helpers; eight intended semantic controls pass in the
initial run. Clean stricter-assertion replay **43869** is terminal HOST_PASS in
`artifacts/w-mem-continuation-transitions-clean`. Kernel/probe/payload compile
in `artifacts/w-mem-continuation-compile`. [Evidence](docs/memory/continuation-identity-evidence.json). Frozen v22 build
95918 excludes this later component and must not be retargeted.

**Shared executable candidate:** d00de4d3d4f/API v24 checks every shared view
before EXEC/WRITE admission, retains RO native aliases while any view executes,
and serializes failed object publication until retry or publishing-view detach.
31 adapter and 38 alias/lifecycle controls pass; five AArch64 objects compile.
[Evidence](docs/memory/shared-publication-evidence.json). Guest **f83999044ef** compiles two domains/three views with shared code 51→77,
four permission conflicts, two write faults and scalar refusals; both migrate
CPU 0→1→0. Add `--shared-code-proof` to all continuation/v22 flags. Latest
probe is API v24 and cannot run on frozen v22. After v22
qualification, select a new coherent v24 build including continuations and the
shared guest phase, rather than retargeting any frozen source/SDK. Build 95918
completed; detailed build log is in
`../Build/wincompat-mem-publication-candidate/vm-distribution.log`.

**Reserved-fault candidate:** 5ecb0379ece/API v25 admits owned, unmapped
reservations and resumes only after exactly one commit in the same incarnation.
36 adapter and nine continuation controls pass; kernel, service, probe and
assembly compile. Four guest scenarios repair read/write faults or reject an
extra commit and release/re-reserve. [Evidence](docs/memory/reserved-fault-evidence.json).
Add `--reserved-fault-proof` to all v24 flags only on a later matching coherent
SDK. Live build **7933** remains API v24/f839 and excludes this change.
Next kernel work: suspension/resume and wait/wake with cancellation. Native
`Wait()` explicitly forbids supervisor use; do not call it inside the SVC
coordinator. Audit scheduler save/TaskSpinLock ordering before introducing a
park transition (native Wait retains TaskSpinLock across context save).

**Editable implementation:** `../Build/w-mem-commit-source`, branch
`work/w-mem-commit`, clean **5ecb0379ece**, API v25 (dynamic contexts at a891133f355). Domain and thread
records allocate on demand from the non-waiting page arena. The fixed four-domain
and sixteen-thread arrays are removed. Per-domain stack/TLS intervals remain
owned until release acknowledgement; lifetime accounting includes metadata.
Clean target kernel/probe/payload objects pass in
`artifacts/w-mem-dynamic-thread-compile-clean/result.json`. The clean strengthened
HOST model passed 32 threads and 28 negative controls: session **51918** is
terminal PASS, `artifacts/w-mem-dynamic-thread-lifecycle-clean/result.json`. The compiled guest holds 32 native
requests simultaneously, then replies/joins/closes. Add `--dynamic-thread-proof`
and `--dynamic-domain-proof` to all v16 flags for the eventual matching cohort.
The v19 coherent run supplies guest evidence for these assertions. The next implementation work is
scalable code storage, executable publication and the remaining synchronization APIs.
The root-count preflight (312ec70efd8) now feeds native replenishable table
chunks (b508b642a61), replacing R_TABLES=1024. Clone preparation, thread
attachment and private/shared commits report shortages; native code allocates
outside mapping/coordinator locks and retries after owner-validated transfer.
Clean allocation rollback/release tests PASS and target objects compile:
`artifacts/w-mem-tables-allocation-clean/result.json` and
`artifacts/w-mem-tables-compile-clean/result.json`. Clean lifecycle run **36074**
is terminal HOST_PASS in `artifacts/w-mem-tables-lifecycle-clean/result.json`:
31 controls and a 2051-table model.
The guest sparse-commit growth phase passes in coherent run 21702. Add
`--dynamic-table-proof` to the preceding flags when replaying the qualified v19 cohort.
Candidate f4bb4241fb6 removes the one-page stack limit through native
`run_domain_stacks`: explicit page-aligned normal/alternate sizes, guarded VA
intervals retained until release ACK, table replenishment and partial unmapping.
HOST lifecycle/mapping checks and target compilation are recorded in
[stack evidence](docs/memory/stack-size-evidence.json). Its guest 17/3-page
repair/four-guard phase passes the coherent v20 replay. The qualified v19 build excludes
this change; a future coherent v20 cohort requires `--large-stack-proof` and
`--task-list-proof`. Candidate 09ae4b3bd36 additionally removes the one-page
image limit, with CODE moved to `0x400000000`, per-page native cache aliases,
rounded ownership/accounting and actual-byte callback bounds.
[Image evidence](docs/memory/code-size-evidence.json) records clean component
checks and compilation. Its three-page/two-domain guest phase is unexecuted.
Future coherent v21 qualification adds `--large-code-proof`; frozen f4bb/v20
contains neither this image change nor 9349556baf3's alias propagation.
Executable publication prerequisite: sanitized HOST diagnostic
`artifacts/w-mem-alias-audit/result.json` confirms that native protection changes
do not propagate into existing privileged cloned roots. Explicit per-root
updates preserve EL0 denial and correct the sequential model. Candidate
9349556baf3 adds arena-only production propagation under map lock/rendezvous/
coordinator, excluding reaping roots and refusing mismatched or user aliases.
Clean HOST bridge (4 controls) and mapping engine (9 controls) checks pass;
three target objects compile. [Evidence](docs/memory/alias-propagation-evidence.json).
No native run; frozen f4bb build 30389 excludes this change. Arbitrary native
mappings and user executable aliases are outside this helper. See [alias audit](docs/memory/alias-publication-evidence.json)
for lock order, lifetime and cache obligations; do not simply enable EXEC bits.
Candidate 44f670d4450 adds the private publication transaction component.
Clean HOST adapter checks PASS (25 controls), target kernel/service compile.
[Evidence](docs/memory/publication-transaction-evidence.json). It revokes guest
access, advances page generation once, calls a supplied native-alias callback,
then grants permission; failures retain pending/no-access state for same-page
retry or detach. Native EXEC remains disabled: this helper is not wired to SVCs.
Next integration: provide a native arena protection entry usable with the
coordinator already held (avoid recursive acquisition in the alias bridge);
acquire PageMapLock then complete remote rendezvous before SVC/coordinator;
resolve cache synchronization to dynamic backing, and route code-to-write
transitions through the publication transaction. Ordinary data repair must
retain its existing generation behavior. Shared executable views and dynamic
callback/fault-PC identity binding remain required; do not claim full publication
from private immutable-image tests.
Next implement dynamic executable publication,
suspend/resume and wait/wake/cancel. Keep full W-MEM scope.


Frozen v16 SDK **35472** is complete at API v16/2dd3267decf. It excludes the
non-waiting metadata fix, dynamic domains/contexts and new accounting. Its
matching probe must retain its own expected counts; do not use the v18 probe.
The v19 cohort is integrated through e844; subsequent task-list/stack changes
are not publicly published pending their coherent qualification. The v16 candidate contains:

- Private fixed reservations, eager zero commit, decommit/recommit, guards and
  retryable detach with retained backing. Controller-owned native memory API.
- Shared anonymous backing, monotonic controller handles, attached views,
  separate physical ownership, pending close and orphan reclamation.
- Region guard/permission faults on alternate stacks; continuation checks bind
  physical page, page generation and monotonic reservation identity. Scalar
  own-domain protection repairs pages. The qualified replacement tests hold a fault
  handler while its page is decommitted or its reservation recreated, then
  require stale-resume refusal.
- Caller-owned linked W-BUF registrations and service channels, removing those
  adapter caps. Thirty-two spaces and thirty-two channels pass HOST checks;
  freestanding single-CPU real-MMU buffer regression also passes.

Latest clean adapter **16769**: twenty controls; target kernel/service objects
compile. [Channel evidence](docs/memory/owned-channel-evidence.json),
[registry evidence](docs/memory/owned-registry-evidence.json), and
[memory evidence index](docs/memory/README.md). Lifecycle diagnostic **29646**
passed 24 extracted controls. These component checks do not qualify later candidates. The separate v16
coherent pass above covers its included region/fault/registry implementation.

**Outstanding full-goal work:** replace
fixed code/stack limitations with managed scalable storage; resolve the native
TaskListSpinLock stall; implement
executable publication including privileged aliases (`r_sync` still cleans only
fixed code); native suspend/resume and wait/wake/cancel with teardown; broader
fault/handler lifetime and payload allocation integration; then the complete
combined private/shared-memory, multi-thread, repair, synchronization and SMP
shutdown scenario. Document the W-CON interface/upstream classification and
clean only our superseded resources. Do not reduce W-MEM to passed components.
No Wine PE or Diablo execution is claimed. No question currently needs John.

## Result and limits

W-ISO's bounded experiment passes on a coherent two-CPU AROS QEMU distribution.
[Acceptance](docs/isolation/ACCEPTANCE.md), [P0–P8 audit](docs/isolation/EXPERIMENT-AUDIT.md)
and [bound receipt](docs/isolation/coherent-smp-evidence.json) contain the evidence.
Wine has not run. W-MEM is now active following John's explicit new-goal request.
John owns Ferail/Zed/M1; no physical hardware or GPU work occurred here.

## Exact candidate

- Production source: frozen `../Build/w-iso-smp-qualified-source`, core
  `4ce0003ac32b50851c172353172850ba5ffc2ecb`.
- Coherent SMP SDK: `../Build/wincompat-iso-smp-qualified`.
- Image: `artifacts/w-iso-coherent-smp-distribution/Resources`.
- Test source: core `833972704ccb0f6493083b066dab869eca8419b7`, retained at
  origin review/restricted-domain-services. Only the probe directory
  differs from the production commit (SIMD checks and probe documentation).
- Runtime: `artifacts/w-iso-coherent-smp/result.json`, PASS_COHERENT_AROS;
  supervisor PASS, no failures, command return zero, 62.4 seconds. Session 86554
  completed. Core/distribution build 96422 and package 62326 also completed.
- Full workload: 24/20 migrations; 32 denied calls; 402 replies; 200 callbacks;
  two resumed faults; three cancellations; CPU-0 removal of CPU-1 worker and
  eight CPU-1 owners, 167 competing reaper polls; zero retained pages. All three
  invalid-stack cases drain. Heartbeat 4046, including 2060 after confined fault.
- 17,918 exact input hashes rechecked after execution; 33 semantic controls
  bound to the production source. Independent debugger layout and restricted
  SIMD/TLS evidence are linked from acceptance.

## Reproduce

Keep the SDK, image and frozen production checkout intact. Select a clean core
checkout at the test revision above (create a temporary detached worktree if
canonical main has advanced). Run with a fresh output directory:

```sh
python3 -B tools/restricted-vm-diagnostic.py \
  --coherent --smp-restricted --owner-proof --stack-proof --lifecycle-proof \
  --build ../Build/wincompat-iso-smp-qualified \
  --source ../Build/w-iso-smp-qualified-source --probe-source ../aros-core \
  --resources artifacts/w-iso-coherent-smp-distribution/Resources \
  --kernel ../Build/wincompat-iso-smp-qualified/bin/apple-aarch64/AROS/boot/apple/Devs/kernel.resource \
  --stage2 ../Build/wincompat-iso-smp-qualified/bin/apple-aarch64/gen/arch/aarch64-apple/bootstrap/aros-apple-stage2-test.bin \
  --out artifacts/FRESH
```

The driver refuses changes outside the selected probe directory, checks complete
package identity, locks an isolated disk, qualifies independent debugger access
before starting and retains failure captures. It does not modify the candidate
image. For layout-only inspection add the documented debugger script; that
intentionally stopped session is not a full workload PASS.

## Integration and cleanup

Generic OS changes are integrated in canonical aros-core and its authorized
review branch; official upstream remains fetch-only. Private tooling/docs are
in wincompat-aros. Maintained distribution tooling commit **98d1847** is integrated
locally in pomaros-vm, with four profile/closure checks passing, but is **not
published** pending the public tooling publication review. Product pins are
unchanged; no AROS upstream submission was made.

The integrated task branch/worktree and two superseded mixed diagnostic SDKs
were removed after checking their state and live consumers. Cleanup identities
are in `artifacts/w-iso-cleanup/result.json`; historical receipts remain. Preserve
coherent UP admission source/SDK/image at 06ca9a527f8, the c412 SMP baseline,
older coherent entry SDK/EFI, original product reference at 9b25c2456d7 and the
qualified SMP candidate above. No qualification VM remains live.

## Questions and next work

The bounded API has four fixed resident domains, one code/data/guarded stack
page each, one outstanding service request and a kernel-retained callback/fault
continuation. Fault handlers use the owned guarded task stack. General memory
operations, alternate stacks, nested Windows exceptions, arbitrary process
workloads and Wine are W-MEM/W-CON work. These limits are explicit in the audit;
the proposed operation names were not adopted as a stable public ABI.

An older callback cohort at 1cb failed the idle-wake compute gate before the
workload (return 0x25/detail 0x40d); its same-source repeat passed. Its debugger
capture remains and the cause is not claimed fixed. The current coherent run
passes that native gate; inspect the predicate if the old symptom recurs.

Earlier startup failures were diagnosed: synchronous Initial CLI prevented CPU-1
startup; duplicate stdout redirection was rejected by Shell; a requested
libtask.a was unnecessary because Task calls are inline. Retained captures and
receipts distinguish these setup failures from kernel failures.

Ferail Preferences overlap belongs to John's other thread. No action was taken
on the M1 or on the GPU source changes owned by John/other agents.
