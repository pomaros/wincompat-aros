<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-MEM

**Integrated core main and origin review/memory-domain-substrate:**
**01059346192d250afa50b23e1f1e6be06dc4de1f**. API v11 passes coherent
AROS/QEMU on two CPUs: alternate fault stack, unregister/refusal/nested faults,
guards, private TLS and the legacy W-ISO regression. Supervisor PASS, 62.3s;
402 replies, 200 callbacks, two resumptions, three cancellations, eight retired
owners and zero retained pages. [Curated receipt](docs/memory/context-runtime-evidence.json).
Build 25992, packaging 19634 and runtime 28802 are terminal PASS. No VM is live.
Keep frozen `../Build/w-mem-context-source`, SDK
`../Build/wincompat-mem-context-candidate`, and
`artifacts/w-mem-context-distribution/Resources`. Preserve the previous v9 and
original W-ISO reference cohorts and product pins.

**Next coherent cohort:** frozen `../Build/w-mem-managed-source` at
**5c95317a722**, SDK `../Build/wincompat-mem-managed-candidate`.
Configuration **20782** passed. Build session **54824** passed the core and is running the distribution;
poll this handle before packaging. Build script and lock under
`artifacts/w-mem-managed-build`. This is API v13 and excludes the later memory-region and shared-object
changes. Do not edit its source or start duplicate builds.

**Implementation worktree:** `../Build/w-mem-commit-source`, branch
work/w-mem-commit, clean **1e71821f54c** (API v16), following d33758811e1.
W-BUF uses caller-owned linked registration records and monotonic 64-bit handles;
the native space adapter is linked as well. No registry capacity remains. Native
execution domains are explicitly still R_DOMAINS=4 and channels/threads=16:
next replace their allocation records rather than merely raising constants.
Clean target kernel/service receipt: `artifacts/w-mem-owned-registry-compile`.
Freestanding one-CPU real-MMU buffer proof **17937** passed baseline + seven
negative variants: `artifacts/w-mem-owned-registry-mmu/result.json`. This is not
an AROS boot or native worker proof. HOST registry suite **47532** and adapter
suite **85444** passed; their receipts are under `artifacts/w-mem-owned-registry-host` and
`artifacts/w-mem-owned-registry-adapter-host`. Lifecycle diagnostic **89475**
passed 24 extracted controls before commit. Frozen v13 distribution build
**54824** remains live and is independent of these changes.
Fault identity now includes a monotonic reservation incarnation, preventing
release/re-reserve from recreating an accepted physical/page-generation pair.
Adapter session **32251** passed nineteen controls, including deterministic reuse;
receipt `artifacts/w-mem-reservation-identity-host/result.json`. Clean target
kernel/probe/payload receipt: `artifacts/w-mem-reservation-identity-compile/result.json`.
Two additional compiled guest cases hold the handler on native service while
the controller replaces its page, then require stale-resume refusal. The driver
`--region-fault-proof` requires this replaced-fault marker as well. No guest run
of these changes exists.
Region faults use owned resident page identity and generation, with live access
validation on resume. Scalar `PROTECT_MEMORY` repairs an owned page from the
restricted handler. The guest phase checks guarded read and RO write repair,
alternate-stack use and unrepaired-resume refusal; it is compiled, not executed.
Clean target receipt: `artifacts/w-mem-region-fault-compile/result.json`.
Adapter session **95257**, `artifacts/w-mem-region-fault-adapter-host/result.json`,
passed eighteen controls including live-PTE mismatch. A matching v16 coherent
cohort adds `--region-fault-proof` to the complete v15 flags below.
Executable publication remains blocked by missing implementation, not external
approval: `r_sync` cleans only fixed code; cloned privileged aliases also need
coordinated permissions. Do not simply enable EXEC in the region adapter.

Shared objects now have controller-owned monotonic handles, attach/commit/close,
physical accounting once per object, retained release acknowledgement and orphan
reaping. Clean target kernel/probe/payload compilation passes at
`artifacts/w-mem-shared-api-compile/result.json`. Lifecycle suite **29848**
passed 24 semantic controls, including foreign/stale shared handles; receipt
`artifacts/w-mem-shared-api-lifecycle-host/result.json`.
The compiled shared-memory guest phase checks two roots, shared counter values,
independent permissions, recommit preservation, pending close and orphan reclaim.
It has not executed. A matching v15 coherent cohort needs
`--shared-memory-proof --memory-proof --domain-proof --fault-stack-proof` plus
all existing SMP lifecycle flags. Frozen v13 build **54824** uses domain proof
only and must finish separately; its core passed, distribution is live.
Next implementation gaps include dynamic domain/thread storage, executable
publication, broader fault repair, suspend/resume and wait/wake/cancel. Preserve
all qualified references. [Shared adapter evidence](docs/memory/shared-backing-evidence.json).
Private reserve/commit/decommit/protect/release is included in v15. Direct
restricted-payload allocation syscalls remain pending. Prior private component
receipts remain linked from [region evidence](docs/memory/private-region-evidence.json).
This candidate is not integrated or publicly published yet. It contains:

- ffac1545b75: anonymous reserve/commit/decommit, distinct RESERVED state, actual
  zero-pager HOST checks (five controls), mapping regression (17), adapter (three).
- ba3e318239e: guarded alternate fault stack and handler lifetime policy; HOST
  lifecycle checks and compiled guest guard/nested-fault cases.
- 0a4f901730d: separate domain allocation records and execution slots.
- be937ceb325: distinct per-context stack/fault/TLS addresses and private zeroed
  TLS backing; native API v11. HOST controls and target objects pass.
- 01059346192: actual production close helper extracted into the lifecycle suite;
  thirteen sanitized controls pass. Session 96120 completed.

- 8a3184266b9: API v12 explicit managed domain create/run/close, controller
  ownership, handle generation, per-context detach/unmap and orphan reap. Eighteen
  extracted lifecycle HOST controls and actual space-generation adapter checks
  pass; target kernel/C/assembly objects compile. Sessions 85778/89396 completed.
  [Evidence](docs/memory/managed-domain-evidence.json). New guest phase has two
  domains/four pthreads and four replies; it is unexecuted. The qualified v11 cohort excludes this code.

- 5c95317a722: API v13 adds coordinator-authorized last-closing-context
  snapshots (`snapshot_valid`). Guest tests require four shared-context migrations
  plus explicit-close and orphan cases with non-cooperative spinning clients,
  held workers, cancelled output sentinels and final zero backing. Twenty HOST
  controls and clean target objects pass; guest cases are not executed. Session
  51390 completed. `--domain-proof` now requires all those markers, and 46 denials.

[Memory design and evidence](docs/memory/README.md) records component limits.
The v11 runtime qualification does not qualify API v13 or dynamic allocation.
Inspect guest failures through the independent debugger before fixes.

**Next implementation/qualification:** API v13 needs its own coherent cohort
and driver `--domain-proof` in addition to `--fault-stack-proof`; expected legacy
denials are 46. The compiled probe now contains shared-context migration, CPU-bound close,
controller retirement and held-service cancellation; these must pass in the guest.
The implemented scheduler-save cancellation path has component/compile evidence only. Continue
with dynamic guest allocation/shared views, wait/suspend operations and scalable
record storage (current cap four domains/sixteen contexts). `RestrictedDomain`
owns tables/code/data/space; `Restricted` owns continuation/frames/stacks/TLS/channel.
The legacy run wrapper still creates one domain per invocation; explicit shared
attachment is implemented but unqualified. Keep allocations outside the coordinator.

Core main has advanced beyond the W-ISO probe revision. For replaying the old
W-ISO frozen image, use clean 833972704cc as `--probe-source`, not current main.
The original goal remains active in full; no Wine PE execution is claimed.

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
