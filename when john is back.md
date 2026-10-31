<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-MEM

**Qualified/integrated core main and origin review/memory-domain-substrate:**
**5c95317a722998fda30a11e072374528761744f6**, API v13. Coherent two-CPU
AROS qualification PASS, supervisor PASS/no failures, 66.3 seconds, 17,918
input hashes. Two domains/four threads all migrate (33/41/38/42 moves), share
within their domain, preserve TLS, exchange native replies and join. Explicit
close and creator retirement cancel CPU-bound clients with held workers,
prevent late writes and reclaim all pages. Legacy W-ISO/fault-stack regression
also passes. [Runtime evidence](docs/memory/managed-runtime-evidence.json).
Build **54824**, package **44803**, runtime **57078** are terminal PASS. No VM is live.
Preserve frozen `../Build/w-mem-managed-source`, SDK
`../Build/wincompat-mem-managed-candidate`, and
`artifacts/w-mem-managed-distribution/Resources`. Earlier qualified W-ISO,
v9 space/channel and v11 context cohorts stay intact; product pins are unchanged.

**Active next build:** session **35472**, distribution stage (core passed), from frozen detached
**2dd3267decf** at `../Build/w-mem-regions-source` (API v16). Configuration
**85742** passed. SDK `../Build/wincompat-mem-regions-candidate`; script, lock,
state and logs in `artifacts/w-mem-regions-build`. Poll the same handle; do not
edit the frozen source or duplicate its build. After core/distribution pass,
package a fresh `--smp` image, then run matching source/SDK/Resources through
`restricted-vm-diagnostic.py --coherent --smp-restricted --owner-proof
--stack-proof --lifecycle-proof --fault-stack-proof --domain-proof --memory-proof
--shared-memory-proof --region-fault-proof`. All flags describe required guest
assertions, not completed evidence. Inspect failures via the independent
debugger before speculative fixes.

**Editable implementation:** `../Build/w-mem-commit-source`, branch
`work/w-mem-commit`, clean **b508b642a61**, API v19 (dynamic contexts at a891133f355). Domain and thread
records allocate on demand from the non-waiting page arena. The fixed four-domain
and sixteen-thread arrays are removed. Per-domain stack/TLS intervals remain
owned until release acknowledgement; lifetime accounting includes metadata.
Clean target kernel/probe/payload objects pass in
`artifacts/w-mem-dynamic-thread-compile-clean/result.json`. The clean strengthened
HOST model passed 32 threads and 28 negative controls: session **51918** is
terminal PASS, `artifacts/w-mem-dynamic-thread-lifecycle-clean/result.json`. The compiled guest holds 32 native
requests simultaneously, then replies/joins/closes. Add `--dynamic-thread-proof`
and `--dynamic-domain-proof` to all v16 flags for the eventual matching cohort.
These assertions are not guest evidence. The next implementation work is
scalable table/code/stack storage and the remaining synchronization APIs.
The root-count preflight (312ec70efd8) now feeds native replenishable table
chunks (b508b642a61), replacing R_TABLES=1024. Clone preparation, thread
attachment and private/shared commits report shortages; native code allocates
outside mapping/coordinator locks and retries after owner-validated transfer.
Clean allocation rollback/release tests PASS and target objects compile:
`artifacts/w-mem-tables-allocation-clean/result.json` and
`artifacts/w-mem-tables-compile-clean/result.json`. Clean lifecycle run **36074**
is terminal HOST_PASS in `artifacts/w-mem-tables-lifecycle-clean/result.json`:
31 controls and a 2051-table model.
The guest sparse-commit growth phase is compiled but unexecuted. Add
`--dynamic-table-proof` to the preceding flags for a future v19 cohort.
Next replace fixed code/stack capacities and implement executable publication,
suspend/resume and wait/wake/cancel. Keep full W-MEM scope.


Frozen build **35472** remains at API v16/2dd3267decf. It excludes the
non-waiting metadata fix, dynamic domains/contexts and new accounting. Its
matching probe must retain its own expected counts; do not use the v18 probe.
Commits after 5c are not integrated or publicly published pending coherent
qualification. The v16 candidate contains:

- Private fixed reservations, eager zero commit, decommit/recommit, guards and
  retryable detach with retained backing. Controller-owned native memory API.
- Shared anonymous backing, monotonic controller handles, attached views,
  separate physical ownership, pending close and orphan reclamation.
- Region guard/permission faults on alternate stacks; continuation checks bind
  physical page, page generation and monotonic reservation identity. Scalar
  own-domain protection repairs pages. Compiled replacement tests hold a fault
  handler while its page is decommitted or its reservation recreated, then
  require stale-resume refusal.
- Caller-owned linked W-BUF registrations and service channels, removing those
  adapter caps. Thirty-two spaces and thirty-two channels pass HOST checks;
  freestanding single-CPU real-MMU buffer regression also passes.

Latest clean adapter **16769**: twenty controls; target kernel/service objects
compile. [Channel evidence](docs/memory/owned-channel-evidence.json),
[registry evidence](docs/memory/owned-registry-evidence.json), and
[memory evidence index](docs/memory/README.md). Lifecycle diagnostic **29646**
passed 24 extracted controls. None of these component checks qualifies the
later features in AROS; only the frozen v13 cohort has the runtime PASS above.

**Outstanding full-goal work:** replace
fixed code/stack limitations with managed scalable storage; implement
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
