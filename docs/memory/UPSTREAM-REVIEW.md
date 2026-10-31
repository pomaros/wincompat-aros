<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-MEM review classification

This is a proposed decomposition for review, not an upstream submission or a
claim of maintainer acceptance. PomAROS remains the supported owner of these
facilities. The previous refusal of the POSIX work does not make an independent
compatibility library a substitute for missing kernel semantics.

The inventory compares the qualified W-ISO baseline with the W-MEM candidate;
it does not imply that the entire candidate has runtime qualification. Exact
revisions and evidence state belong in the [roadmap](../ROADMAP.md) and journal.

| Change group | Proposed disposition | Benefit beyond Wine | Evidence and review still needed |
|---|---|---|---|
| `rom/kernel/mapping`: reservations, commit/decommit, owned service buffers, space/thread identity | Generic upstream candidate, split by invariant | Explicit mapping lifetime and safe copied native services for any isolated client | Mapping and buffer HOST controls, coherent memory/service regressions; review exported interfaces and non-AArch64 integration before offering |
| `arch/aarch64-all/kernel/mapping.*`: descriptor permissions, retained roots and alias publication | Generic AArch64 upstream candidate | SMP-safe mapping changes and executable publication | AArch64 HOST controls and coherent publication runs; independent relocated CODE layout inspection is recorded in layout-evidence.json |
| `rom/task/*`: task-list publication, removal and iteration locking | Independently reviewable generic fix | Native task enumeration and teardown under SMP churn | Task-list semantic controls and coherent churn; preserve the unexplained historical stall evidence rather than claiming its cause eliminated |
| Restricted-domain coordinator, controller API, guarded stacks, service channels and scheduler bridge | PomAROS-maintained experimental subsystem; propose selected generic primitives after final qualification | Optional isolation while native AROS retains its shared-address model | Combined W-MEM runtime, all-context audit, ABI/lifecycle review; do not present the complete experiment as an upstream-ready patch |
| Native scheduler park/wake, counted suspension and timed-wait hooks | PomAROS-maintained until coherent qualification, then assess separately | Correct saved-context parking and independent wait/suspend ownership | HOST controls and corrected API27/API28 coherent guest results pass. Review lock ordering, native FreezeTasks behavior and timer integration |
| Mapping, lifecycle, admission, wait and dispatch fixtures under `developer/debug/test/kernel` | Accompany their generic changes | Reproducible failure controls without proprietary applications | Explain modeled operations and extraction boundaries; keep runtime evidence distinct from HOST results |
| Private wincompat harness, SDK locks, packaging receipts, Wine adapter and patch queue | Private integration | Repeatable product qualification | Retain in their owning private repositories; no automatic publication as core code |
| Apple hardware-specific source, drivers or native overlay | Private native product only | Outside this QEMU workstream | Excluded from transfer or submission; legacy directory names require hunk-level provenance review |

## Review conditions

Prepare small dependency-ordered changes, preserving official AROS ancestry and
per-file APL licensing. Do not copy private native history. Generic source is
maintained once in aros-core; QEMU consumes it through its core pin. Keep product
pins and validated reference SDKs unchanged until their own integration passes.

Each proposed submission needs its concrete trigger, ownership/locking rule,
ABI effect, affected configurations, test commands, negative controls and actual
runtime evidence. A timer hook or scheduler macro needs configuration review,
not just a successful build of the selected AArch64 guest. Experimental function
table version changes are not a promise of stable public ABI.

For paths under the legacy `arch/aarch64-apple` directory, review changed hunks
and dependencies: a generic algorithm can be a candidate, while hardware
initialization and Apple-specific dependencies remain private. Relocation into
a generic directory is a possible follow-up design change, not evidence that
source provenance or platform dependencies have already been audited.

No upstream action is authorized by this classification. Obtain John's explicit
instruction for a concrete submission after review; the port can continue
against PomAROS regardless of the maintainer's response.
