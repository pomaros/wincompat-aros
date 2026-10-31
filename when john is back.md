<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-MEM

**Follow-on component:** clean `../Build/w-mem-commit-source`, branch
work/w-mem-commit, **01059346192**, contains production lot be937ceb325 and anonymous-memory lot ffac1545b75 and descends
from candidate 8c5673b1e49.
Later lots: **0a4f901730d** separates domain allocation records from execution
contexts; **be937ceb325** gives every context distinct stack/fault/TLS VAs and a
private zeroed TLS page (API v11). Clean HOST checks pass ten then eleven controls;
clean target object compilation passes. See
[receipts](docs/memory/thread-layout-evidence.json). No coherent v11 SDK exists.
Session 19868/82669 completed. Latest test-only commit 01059346192 extracts
actual `r_close` as well: thirteen HOST controls pass, including refusal to close
a shared domain or an undrained space. Receipt `artifacts/w-mem-domain-close-host`;
session 96120 completed. No production change after be937ceb325. The wrapper still creates one domain per run;
next implement generation-tagged create/attach/close plus per-context detach,
with stack/TLS unmap acknowledgement before release. Do not infer shared-root
execution from these component checks.

The earlier lot ba3e318239e adds a guarded alternate fault stack, active stack-bound checks,
idle-handler unregister and API v10. Clean HOST receipt
`artifacts/w-mem-altstack-policy-host/result.json` passes nine controls;
`artifacts/w-mem-altstack-compile/result.json` compiles kernel/probe/payload
against the candidate SDK (component compilation only, not coherent linkage).
Session 43254 completed. Native payload adds five policy/guard cases, unexecuted;
a later coherent v11 run must add `--fault-stack-proof`. No v11 SDK is built yet.

Adds anonymous virtual reserve/commit/decommit with a separate RESERVED state,
physical release after acknowledged removal and generation advancement.
Clean sanitized HOST checks pass: virtual semantics (five controls), mapping
regression (17), actual space/channel adapter (three). See
[receipt](docs/memory/virtual-commit-evidence.json). No guest allocator wiring or
actual SMP TLB result is claimed. Sessions 18943/43345/24662 have completed.
Keep this worktree for follow-on implementation; it is not consumed by the live
8c build. Integrate only after the ancestor regression; its changed mapping
layout needs its own later coherent cohort, not a relabelled 8c binary.


**Active candidate/build:** worktree `../Build/w-mem-domain-source`, branch
work/w-mem-domain, clean commit **8c5673b1e49**, not yet integrated into main.
It splits AROSRestrictedSpace from per-thread channels, with persistent channel
generations, independent close/drain and API v9 (`Work.channel`). Full execution
domains still need their own allocation records and multiple attached contexts.
HOST actual-adapter receipt `artifacts/w-mem-space-channel-host/result.json`
passes three semantic controls; slot lifecycle diagnostic also passes.

**Live session 65800** builds the coherent SMP SDK
`../Build/wincompat-mem-domain-candidate` (core passed; distribution live). Configuration
session 82396 completed successfully. Build state and logs are in
`artifacts/w-mem-domain-build`; poll the same session, never restart from an
observation timeout. Keep this source worktree unchanged until the build ends.
No VM is live. Once both stages pass, package a fresh image with
`package-restricted-candidate.py --smp`, then run the full W-ISO driver with
`--coherent --smp-restricted --owner-proof --stack-proof --lifecycle-proof`,
the new SDK/source and resulting Resources. The SDK header and probe must both
be API v9. Inspect any guest failure through the retained independent debugger
before changing code. Integrate/push the candidate only after that regression.

Latest integrated core main and origin review/memory-domain-substrate:
**0ab4863efd4**. W-BUF domain authority and service thread requester are separate
arguments/fields. All native and fixture consumers were updated. Receipts:
`artifacts/w-mem-request-identities-host` (PASS, eleven controls),
`artifacts/w-mem-request-identities-mmu` (PASS, seven controls), and
`artifacts/w-mem-request-identities-native-syntax.json` (syntax only).
Sessions 53775/68647 completed; work/w-mem-identities and its worktree are gone.
No new full AROS binary/SDK has been qualified for this source or the candidate.

W-MEM is active and incomplete. [Implementation/acceptance](docs/memory/README.md)
preserves the full objective: two multi-thread domains, dynamic private/shared
memory, guarded alternate fault stacks, context/wait operations and teardown
under in-flight work, qualified in coherent two-CPU AROS with W-ISO regression.

First integrated lot: core commit **9777796652d** adds KrnMappingReserveAt. Clean sanitized HOST receipt
`artifacts/w-mem-fixed-reservation/result.json` passes 17 semantic controls,
including overlap and range refusal. No W-MEM guest or physical-backing result
is claimed. Session 19787 completed; work/w-mem-map and its temporary worktree
were removed after integration. The newer build session above is active.

After candidate regression: continue the production domain/thread split using the documented
[contract](docs/memory/README.md#domainthread-integration-contract). Restricted
currently owns one context/root plus an embedded space. The candidate service
references that space and has its own channel. Buffer registration retains the domain
independently of execution members; thread exit must cancel only its own
requests, not close that registry entry. The candidate already gives worker
channels persistent generations independent of the shared domain handle.
Shared-view validation and backing/alias retention remain to implement. Rebuild
both restricted and restricted_service consumers together: request layout changed.
The full remaining acceptance is in the W-MEM document; do not stop at the
reservation helper or report HOST results as guest support.

Core main has advanced beyond the W-ISO probe revision. For the W-ISO replay
below, use a clean detached checkout of 833972704cc as `--probe-source`, not
current main. The frozen SDK/image remains unchanged.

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
