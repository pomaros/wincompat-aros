<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Roadmap

Status is tracked here; architecture lives in the [plan](PLAN.md).
All runtime milestones require exact source/SDK/binary identities and a bounded
machine-readable PASS/FAIL/BLOCKED result. HOST tests, cross-compilation,
VM/QEMU runs and native hardware runs are distinct evidence classes.

| ID | Outcome | Depends on | Acceptance | Status |
|---|---|---|---|---|
| W0 | Private project setup | — | Plan and roadmap committed, private remotes verified, references cloned and pinned, ownership documented | PASS — bootstrap only; see journal |
| W1 | Host capability and Wine dependency audit | W0 | Every required facility maps to an implementation, missing capability or tested refusal; core/SDK cohort selected; same-address and service-bridge experiment specified | PASS — bounded host audit and W2 specification; [evidence](w1/README.md) |
| W2 | Isolated execution and service bridge proof | W1 | Two processes map different bytes at the same VA; isolation, invalid-pointer rejection, callback/reentry, cleanup and native-process coexistence pass in generic AArch64 runtime | IN PROGRESS — [MMU, HOST ownership and trusted AROS service path passed](w2/README.md); AROS integration open |
| W3 | Memory, faults and thread substrate | W2 | Reserve/commit/decommit, private/shared mappings, guards, resumable faults, TLS/x18, thread contexts, waits and teardown pass with negative controls and SMP coverage | TODO |
| W4 | Minimal ARM64 Wine console | W3 | Pinned build loads an ARM64 PE, writes/reads a file, runs and joins two threads, returns checked output/exit status; Wine server exits without leaks | TODO |
| W5 | ARM64 desktop integration | W4 | Native window, input/focus, resize, clipboard and clean close pass; targeted Wine tests have a recorded result inventory | TODO |
| W6 | x64 CPU translation | W4 and translator audit | Select and port translator; x64 PE exceptions, atomics, SIMD, JIT invalidation, callbacks and multithreaded execution pass | TODO |
| W7 | WoW64 and Battle.net prerequisites | W6 | 32-bit probe and mixed-bitness process tree pass; launcher dependencies, TLS/certificates, fonts, DNS/HTTPS and child lifetime qualified | TODO |
| W8 | Vulkan / Direct3D integration | W5, W6 | Required Vulkan features audited; DXVK and D3D12/vkd3d microtests render checked results, synchronize and tear down without leaks | TODO |
| W9 | Battle.net workflow | W7, W8 | Versioned self-contained profile provisions checked dependencies; user-authorized sign-in, installer/update/import, launch handoff and clean restart pass with redacted diagnostics | TODO |
| W10 | Diablo IV playable target | W9 | Version-pinned gameplay and resource/performance criteria in the target card pass on native hardware | TODO |
| W11 | Maintainable release | W10 for Diablo claim | Rebuild/install/remove, profile upgrade/rollback and clean-prefix regression pass; notices/source obligations met; limits and supported versions recorded | TODO |

## First work package: W1

1. Select the canonical core and SDK from the native product's milestone record;
   distinguish source-only work from actually qualified runtime features.
2. Trace Wine's ntdll host paths, loader, server, synchronization and ARM64
   exception code. Inventory mmap/mprotect, context APIs, process creation,
   descriptor passing, waits, TLS and dynamic loading by call site.
3. Inspect existing AROS mapping objects, pager/domain helpers and fault code;
   reuse them where semantics fit. Do not substitute historical proposals for
   runtime evidence. Include shared CRT/pthread state and DLL lifetime.
4. Produce a capability matrix with source links, test evidence, owner,
   proposed fix, fallback/refusal, and core-versus-library placement.
5. Specify W2's smallest freestanding experiment and public interface proposal.
   No Wine-sized build is needed to establish its acceptance criteria.

W1 delivers an auditable gap report and a focused W2 implementation proposal.
It does not establish a release date or change the OS architecture by itself.

## Early parallel assessments (no extra agents required)

- Inspect FEX's ARM64EC build, Linux dependencies, memory model, thread/context
  hooks, atomics and required CPU instructions. Compare alternatives if host
  coupling dominates. Do not defer this risk discovery until W6.
- Extract D4Mac's exact application profile, CrossOver patch dependencies and
  per-bitness runtime inventory; separate reusable setup from backend-specific
  workarounds. See [target card](DIABLO-IV.md).
- Audit required Vulkan extensions and memory budgets before committing to W8.
  Graphics implementation can follow the substrate once interfaces stabilize.

## Upstream review opportunities

After W3 and again after W4, classify generic patches as suitable for upstream,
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
