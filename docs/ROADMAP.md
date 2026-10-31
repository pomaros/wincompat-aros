<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Roadmap

Status is tracked here; architecture lives in the [plan](PLAN.md).
All runtime milestones require exact source/SDK/binary identities and a bounded
machine-readable PASS/FAIL/BLOCKED result. HOST tests, cross-compilation,
VM/QEMU runs and native hardware runs are distinct evidence classes.
Milestone IDs are stable descriptive codes, not sequence numbers. Row order is
for reading; the dependency column determines execution order. Add or reorder
milestones without renaming existing IDs. Historical artifact directories and
recorded receipt text retain their original names and identities.

| ID | Outcome | Depends on | Acceptance | Status |
|---|---|---|---|---|
| W-STR | Private project setup | — | Plan and roadmap committed, private remotes verified, references cloned and pinned, ownership documented | PASS — bootstrap only; see journal |
| W-AUD | Host capability and Wine dependency audit | W-STR | Every required facility maps to an implementation, missing capability or tested refusal; core/SDK cohort selected; same-address and service-bridge experiment specified | PASS — bounded host audit and W-ISO specification; [evidence](w1/README.md) |
| W-SVC | Trusted AROS service path | W-AUD | Two native client tasks, actual coordinator and worker, exact replies, cancellation before/during work, stale-token refusal, continued heartbeat and drained/joined teardown in a supervised VM | PASS — 200 replies, four cancellations, four distinct tasks, parent-observed exit 0; [acceptance](w2/GOAL-ACCEPTANCE.md) |
| W-BUF | Owned buffer access boundary | W-SVC | Actual generic copy/admission code validates domain ownership, bounds, permissions and lifetime; valid copies and deterministic rejection/no-late-write cases pass sanitized HOST and real-MMU QEMU checks | PASS — nine HOST and seven real-MMU negative controls; [evidence](buffers/README.md) |
| W-ISO | Isolated execution and service bridge proof | W-BUF | Two processes map different bytes at the same VA; isolation, invalid-pointer rejection, callback/reentry, cleanup and native-process coexistence pass in generic AArch64 runtime | PASS — [coherent two-CPU AROS evidence](isolation/coherent-smp-evidence.json), [acceptance](isolation/ACCEPTANCE.md), [P0–P8 audit](isolation/EXPERIMENT-AUDIT.md); 33 semantic controls, no Wine execution |
| W-MEM | Memory, faults and thread substrate | W-ISO | Reserve/commit/decommit, private/shared mappings, guards, resumable faults, TLS/x18, thread contexts, waits and teardown pass with negative controls and SMP coverage | IN PROGRESS — [implementation and acceptance](memory/README.md); reservation/commit/decommit components pass sanitized HOST tests; space/channel split and alternate fault stacks/private TLS pass coherent two-CPU AROS regression; two domains/four migrating threads and close/orphan cleanup pass coherent AROS; dynamic domain/context/table allocation passes [coherent v19 AROS](memory/tables-runtime-evidence.json); explicit stack sizing and task-list churn pass [coherent v20 AROS](memory/stacks-runtime-evidence.json) after an unexplained firmware timeout; private executable publication and multi-page images pass [coherent v22 AROS](memory/publication-runtime-evidence.json); dynamic continuation identities and shared executable views pass [coherent v24 AROS](memory/shared-code-runtime-evidence.json); reserved-page repair, wait/wake and counted suspension pass [coherent v27 AROS](memory/suspend-runtime-evidence.json); [timed waits, waiter retirement and full wait contexts](memory/timeout-runtime-evidence.json) pass coherent API28 AROS; private/shared regions and fault repair pass one coherent v16 run; historical intermittent firmware/task-list issues and final W-MEM acceptance remain open; the [expanded combined/context/code-revisit probe](memory/combined-runtime-evidence.json) passes coherent API28 after debugger-guided test corrections; final requirement/configuration review and cleanup remain |
| W-CON | Minimal ARM64 Wine console | W-MEM | Pinned build loads an ARM64 PE, writes/reads a file, runs and joins two threads, returns checked output/exit status; Wine server exits without leaks | TODO |
| W-GUI | ARM64 desktop integration | W-CON | Native window, input/focus, resize, clipboard and clean close pass; targeted Wine tests have a recorded result inventory | TODO |
| W-CPU | x64 CPU translation | W-CON and translator audit | Select and port translator; x64 PE exceptions, atomics, SIMD, JIT invalidation, callbacks and multithreaded execution pass | TODO |
| W-WOW | WoW64 and Battle.net prerequisites | W-CPU | 32-bit probe and mixed-bitness process tree pass; launcher dependencies, TLS/certificates, fonts, DNS/HTTPS and child lifetime qualified | TODO |
| W-GFX | Vulkan / Direct3D integration | W-GUI, W-CPU | Required Vulkan features audited; DXVK and D3D12/vkd3d microtests render checked results, synchronize and tear down without leaks | TODO |
| W-BNET | Battle.net workflow | W-WOW, W-GFX | Versioned self-contained profile provisions checked dependencies; user-authorized sign-in, installer/update/import, launch handoff and clean restart pass with redacted diagnostics | TODO |
| W-DIA | Diablo IV playable target | W-BNET | Version-pinned gameplay and resource/performance criteria in the target card pass on native hardware | TODO |
| W-REL | Maintainable release | W-DIA for Diablo claim | Rebuild/install/remove, profile upgrade/rollback and clean-prefix regression pass; notices/source obligations met; limits and supported versions recorded | TODO |

## Buffer boundary: W-BUF

Implement a generic owned-buffer boundary used by the service coordinator.
Keep request tokens separate from validated domain handles and derive caller
identity from trusted state. Check every page's ownership, permission and
lifetime before copying; resident translation alone is insufficient.

Acceptance requires:

- Valid bounded copies between owned EL0 mappings and trusted staging storage.
- Deterministic rejection of overflow, guard/unmapped ranges, foreign ownership,
  writes to read-only pages and stale domain/request identities.
- Cancellation and close/unmap ordering that prevents a late response from
  writing into retired or reassigned backing; resources drain after workers.
- Sanitized HOST tests of the actual implementation and a supervised real-MMU
  QEMU run with two distinct EL0 domains, exact identities and semantic negative
  controls. Clearly distinguish the freestanding mechanism from an AROS boot.

W-BUF supplies the buffer mechanism for W-ISO. It does not itself qualify the
production scheduler, complete restricted-process isolation or a Wine PE.
W-ISO retains its full acceptance, including restricted service admission,
callback/reentry, native coexistence and SMP teardown.

The [W-MEM requirement audit](memory/ACCEPTANCE-AUDIT.md) distinguishes
qualified requirements, compiled assertions and missing final proof.

## Next work package: W-MEM

W-ISO qualifies the bounded restricted execution and service experiment on a
coherent two-CPU QEMU distribution. Extend that substrate into the general
memory/fault/thread contracts needed by Wine: reserve/commit/decommit, views,
guards, alternate fault stacks, TLS/context operations and synchronization.
Keep its broader acceptance separate from W-ISO's fixed resident mappings.
No Wine PE has run; W-CON remains downstream of that work.

## Early parallel assessments (no extra agents required)

- Inspect FEX's ARM64EC build, Linux dependencies, memory model, thread/context
  hooks, atomics and required CPU instructions. Compare alternatives if host
  coupling dominates. Do not defer this risk discovery until W-CPU.
- Extract D4Mac's exact application profile, CrossOver patch dependencies and
  per-bitness runtime inventory; separate reusable setup from backend-specific
  workarounds. See [target card](DIABLO-IV.md).
- Audit required Vulkan extensions and memory budgets before committing to W-GFX.
  Graphics implementation can follow the substrate once interfaces stabilize.

## Upstream review opportunities

The [W-MEM review classification](memory/UPSTREAM-REVIEW.md) records a preliminary
source-group disposition; qualification and submission review remain open. The
[W-CON consumer contract](memory/W-CON-CONTRACT.md) records the API boundary and
unsupported Windows semantics.

After W-MEM and again after W-CON, classify generic patches as suitable for upstream,
PomAROS-maintained, or private integration. Prepare standalone tests and describe
benefits beyond Wine. Record prior POSIX refusal and review each change on its
own merits. Actual submission requires separate authorization and is never a
prerequisite for advancing this roadmap.

## Evidence and stop conditions

Every gate records workload/version, source and patch hashes, core/SDK identity,
architecture/bitness, environment, result, elapsed time, diagnostics and cleanup.
Tests must detect a known wrong result or failure mode; a boot marker or screenshot
alone is insufficient. Timing out is a classified failure, not a pass.

Pause dependent implementation for an unresolved address-space boundary,
incorrect exception resumption, unsafe ownership, or an unimplementable required
CPU/GPU capability. Reduce the milestone or record an alternative design;
do not report a successful build as successful execution.

Native target access follows pomaros-native's current holds and target-control
procedure. This roadmap is not authorization to release a target hold.
