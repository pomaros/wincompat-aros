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

## Changed-hunk and configuration review

The reviewed range is the qualified W-ISO baseline through the API28 combined
probe. Production input identity is recorded in combined-runtime-evidence.json;
the later suspension probe changes only guest assertions. These findings classify
candidate changes; they do not claim builds of every upstream configuration.

- `rom/kernel/mapping` remains allocation-free and architecture-neutral. Exact
  reservation preflights overlap before insertion; decommit refuses live pins
  and returns physical ownership only after the remove callback acknowledges it.
  Anonymous eager RW commit avoids depending on a prior user write fault.
  Buffer registry storage is caller-owned and generations refuse exhaustion;
  service requester identity is separate from the domain's buffer principal.
  These are source/API changes, so consumers must move together.
- `arch/aarch64-all/kernel/mapping` contains no Apple register or device access.
  Executable admission requires a readonly user leaf with UXN clear. Privileged
  alias remapping rejects EL0 aliases and keeps physical identity validation.
  Root preflight uses the same descriptor walk as cloning and counts repeated
  source subtrees separately. Snapshot locking and backing retention remain
  caller obligations, not properties supplied by this helper alone.
- The native scheduler additions are guarded by `CORE_SCHEDULER_PARK`; its only
  definition is the existing AArch64 restricted adapter. Without that macro the
  extra selection/park path is absent. The adapter has explicit SMP and UP list
  operations. Task lock precedes list locks; incoming selection releases the
  ready-list lock before parking. No domain coordinator is acquired by the
  scheduler hook. Only the SMP QEMU configuration is qualified by this cohort.
- `rom/task` uses a common Disable/spinlock/Enable critical section, with the
  spinlock conditional on SMP. `TASKRES_ENABLE` is defined by task_intern.h.
  Allocation/free happens outside the list lock; removal marks entries while
  readers hold list leases. Initialization now initializes TaskListSpinLock.
  This can be reviewed separately from isolated domains. Returned Task pointers
  are not a newly introduced reference-counted public lifetime guarantee.
- The legacy `arch/aarch64-apple` changes reviewed here add generic restricted
  state, allocator-arena membership, alias coordination and dispatch validation.
  The task execution record reuses reserved space and retains its size assertion.
  The timer changes add the restricted expiry callback at existing interrupt
  exits; the VM hook runs after IRQ handling. The hardware timer hook is not a
  hardware qualification claim and should be excluded from an initial generic
  upstream series until its owning platform integration is reviewed.
- `setprotection` couples privileged alias updates to the page-map/coordinator
  protocol. It cannot be offered independently of backing retention and root
  registration: partial multi-root failure must retain the page for retry.
  Restricted code publication similarly needs the rendezvous/cache operations;
  QEMU validates results and ordering contracts, not physical M1 cache behavior.

The restricted subsystem and its public experimental function table remain a
PomAROS unit. Separate generic mapping and task-list patches are candidates for
review, not an automatic proposal to upstream the entire subsystem. No firmware,
Apple device driver or private repository ancestry was added by this range.
Non-AArch64, UP, Hosted and hardware timer integration need their own builds and
review if those configurations are proposed for deployment or upstream delivery.

## Low-address extension review

The API29 extension adds a second reservation window and an exact privileged-leaf
unmap primitive. The native adapter retains the loaded kernel image and the
validated allocation containing the boot EL1 stack, then removes inherited low
leaves only in domain-private table clones. This is generic isolation work in
existing public sources, with no imported native overlay or hardware driver.
The primitive covers4K/16K and39/48-bit HOST tables; actual execution is qualified
only on the4K QEMU cohort. Full memory regression and the Wine heap consumer
pass in [the extension evidence](../console/low-address-evidence.json). The
conservative retained ranges and unsupported block mappings remain review
limitations. No external upstream submission is implied.
