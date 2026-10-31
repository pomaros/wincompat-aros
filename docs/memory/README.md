<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-MEM: memory, faults and threads

The complete two-domain/four-thread scenario passes coherent AROS on two QEMU
CPUs, with zero residual resources. The later asynchronous-suspension probe
also passes the full regression. The final native-return probe passes too; W-MEM is qualified for its QEMU
scope. Wine PE and games belong to later milestones.

The authoritative receipt is [final W-MEM qualification](final-runtime-evidence.json).
Earlier qualified evidence includes [combined execution](combined-runtime-evidence.json)
and [asynchronous context preservation](suspend-context-runtime-evidence.json).
Production inputs remain the API28 SDK/image; test-only probe overrides verify
identical production trees. Earlier component/compile receipts below retain
their original narrower scope and are not the current milestone status.

The [W-CON consumer contract](W-CON-CONTRACT.md) describes the native table,
scalar service boundary, ownership and unsupported Windows semantics.
The [review classification](UPSTREAM-REVIEW.md) separates generic candidates,
experimental PomAROS facilities and private integration without submitting them.

The [requirement audit](ACCEPTANCE-AUDIT.md) records the requirement-by-requirement completion audit;
[current-source control evidence](final-controls-evidence.json) binds refreshed
HOST and freestanding regressions independently of coherent AROS results.

## Source audit and ownership

`rom/kernel/mapping` already supplies ordered reservations, page generations,
fault/populate/writeback states, range retirement, domain membership and pins,
and the W-BUF copied-service boundary. Reuse these mechanisms; do not create a
second POSIX memory subsystem. The AArch64 mapping helpers supply descriptor
operations; the production coordinator owns locking, allocation, publication,
CPU acknowledgements and reclamation.

The former W-ISO `Restricted` record combined one owner/context, a root, three pages,
callback/fault frames and a service. `AROSRestrictedService` embeds its own domain,
single creator and one-page arena. W-MEM separates these lifetimes: managed domains own address spaces, while
execution contexts own stacks, TLS, register state and service channels.

Generic OS work belongs in aros-core. Compatibility-specific adapters and
qualification tools belong here; Wine-specific integration remains wine-aros.
Physical hardware and GPU work are outside this goal.

## Implementation sequence and acceptance

| Work package | Contract and required evidence |
|---|---|
| Address reservations | Exact-address and first-fit reservations, collision/overflow refusal, unchanged metadata on failure; reservations do not allocate backing |
| Domain and thread ownership | Domain owns root, arena, handles and mappings; threads own register state, TLS, guarded stacks, fault/callback continuations and wait state; creator exit cannot reclaim another live member |
| Backing and views | Commit zeroed backing, decommit while retaining reservation, recommit zeroes, final release; private data isolated, explicitly shared objects retained until every view and worker lease drains |
| Permissions and publication | Range validation before mutation; guarded access, W^X including aliases, instruction-cache publication, remote TLB acknowledgement before physical reuse |
| Fault delivery | Separate guarded alternate stack; validated one-shot full-context return; repair/retry; defined nested-fault, invalid-continuation and handler-destruction behavior |
| Threads and waits | Create/start/exit/join within a domain; full context and TLS/x18 preservation; suspend/resume; atomic waiter registration and wakeup with cancellation, timeout and close ordering |
| Services and lifecycle | W-BUF requests/callbacks remain bound to their caller and domain; mapping changes and domain/thread close cannot publish stale replies or free retained backing |
| Integrated qualification | Two domains, multiple threads each, private identical VAs plus explicit shared view, runtime protection/guard changes, alternate-stack repair, native exchanges, two-CPU migration and shutdown under in-flight work; no residual pages, requests, threads or waiters |

All kernel allocations and blocking native services stay outside the coordinator
spinlock. Handle lookup and state transitions retain their objects before
dropping locks. No guest pointer supplies identity, root, native Task or trusted
continuation. A valid native context remains available for resource retirement.

## Domain/thread integration contract

One registered buffer space owns the domain arena and retains the domain until
explicit close/unregister. Execution threads join separately. Their departure
does not close admission while the registered space remains; the existing
last-member rule needs no bypass. Domain close must stop admission, terminate
or join execution participants, cancel/drain requests, retire mappings after
CPU acknowledgement, then unregister and reclaim.

Buffer authority is a kernel-derived domain identity. Request ownership is a
kernel-derived thread identity. `KrnBufferServiceSubmit` takes both explicitly;
collection/cancellation validates the requester and copying uses the retained
buffer authority. [Component evidence](request-identity-evidence.json) verifies
two requesters sharing a domain/queue, one leaving after cancellation while the
other collects, foreign-request refusal and final drain. Production thread/root
sharing is not yet implemented by this component change.

The integrated production adapter replaces its embedded domain/arena with an
`AROSRestrictedSpace` reference. Each service channel has its own membership,
queue/request, requester identity, worker lease and persistent channel generation.
Native work identifies the channel separately from the buffer-space handle.
Channel close cancels only its own request and detaches after acknowledgement;
it does not call `KrnServiceClose`, which stops the entire domain. Explicit space
close stops admission and waits for every channel before unmapping. The internal
native control API is v9; all its probe consumers are updated together.

[HOST evidence](space-channel-evidence.json) executes this actual adapter and
the AArch64 table helpers with synthetic PTE memory, including stale-channel and
early-unmap controls. The [coherent two-CPU AROS regression](space-channel-evidence.json) passes and
the space/channel lot is integrated. This is not multi-thread root execution yet:
the run wrapper still embeds one space per invocation. The next production step
must give the address space its own allocation/lifetime record and attach
multiple execution contexts, each with private native continuation, TLS, guarded
stack and callback/fault frames.

The follow-on execution candidate stores `RestrictedDomain` separately from
`Restricted`: page tables, code, domain data and `AROSRestrictedSpace` belong to
the domain; native continuation, callback/fault frames, stacks, TLS and service
channel belong to a context. Mapping callbacks retain the domain record.
Accounting counts common pages once and context pages individually. Allocation
and release hold exclusive claims in both pools; exhaustion does not partially
claim a domain. Whole-domain release refuses a remaining second context.

The API v13 candidate adds explicit native `create_domain`, `run_domain` and
`close_domain`. The handle is the buffer registry's generation-tagged space
handle; lookup requires a live managed domain. Attachment retains a context
before allocation/publication, and validates its native owner. A thread closes
only its channel and unmaps its stack/TLS before physical release; its domain
stays retained even after the last thread exits. Bulk result snapshots are omitted
while peers may write. Snapshot permission is decided under the coordinator for
the last context of a closing domain, after worker drain; `snapshot_valid`
identifies the resulting stable copy. Other exits retain a scalar observation.

Only the creating native context may close the domain. Close stops admission and
requests cancellation; active payloads return at the next trap or scheduler
save. Root/backing wait for every thread's native release acknowledgement and
service drain. Controller retirement clears its identity and triggers orphan
reaping. Allocation and reclamation stay outside the coordinator. Static capacity
is four domains and sixteen contexts; expandable storage remains a requirement
for broader application workloads.

[Component evidence](managed-domain-evidence.json) checks real extracted lifecycle
helpers with modeled allocation/table acknowledgements, actual buffer-space
handle generation reuse, and target compilation. The compiled guest workload
creates two domains with two pthread callers each, checks same-domain rendezvous,
separate domain data at identical VA, TLS/SIMD, native replies, join, idle-domain
retention and explicit close. It also rejects stale and foreign-controller
handles. The SMP probe requires all four contexts to migrate. Two further cases hold
worker leases while a client spins without syscalls: explicit close and creator
retirement must cancel it, retain backing until worker acknowledgement, preserve
a cancelled output sentinel and leave no domain/context pages. A positive spin
counter is mandatory. These scenarios are compiled assertions; no v13 guest
result exists yet. Use `--domain-proof` with the full fault/lifecycle workload
to require all three markers and 46 denials.

Shared backing needs explicit object/view retention and an alias ledger before
relaxing the buffer adapter's current refusal of shared mappings. An available
native alias is not ownership. Allocation and reclamation remain outside the
coordinator; exclusive publication/reaping claims cover those intervals.

## Anonymous reservation states

`KrnMappingReserveVirtual` reserves an exact or first-fit VA range without physical
allocation. `KMAP_RESERVED` is deliberately distinct from the committed,
demand-pageable `KMAP_ABSENT`: a decommitted page must fault instead of silently
loading again. `KrnMappingCommitRange` preflights the range before changing
reserved pages, preserves already committed data/protection, and rejects W+X.
The native coordinator must supply zero-backed pages through `KPAGER_ZERO`.

`KrnMappingDecommitPage` refuses retained or busy mappings and requires successful
removal/invalidation before returning backing to the caller. It preserves the
VA reservation and advances the page generation, rejecting stale completions.
The caller owns physical release after that acknowledgement. These helpers apply
only to private anonymous reservations; shared/file objects need separate backing
and alias ownership. Range-level physical rollback belongs to the coordinator.

[Sanitized HOST evidence](virtual-commit-evidence.json) exercises the actual zero
pager, deliberate backing reuse, pinned/decommit refusal, failed removal,
commit preflight and stale completion. It also retains the mapping and actual
space/channel adapter regressions. This component is not wired to guest allocation
or a qualified SMP invalidation path yet.

## Alternate fault stack candidate

Each execution context owns separate zeroed RW/NX stack, fault-stack and TLS
pages. Slot zero uses stack `0x100003000`, fault stack `0x100005000` and TLS
`0x100007000`; subsequent slots use a 64 KiB stride, preserving absent guards. Fault delivery retains the interrupted
frame in kernel storage, switches SP and native Task bounds to the alternate
stack, then restores both on validated resume. Scheduler stack checks select
the active stack; the interrupted continuation must remain on its ordinary
stack. Nested faults terminate the invocation. Idle handler removal uses zero;
replacement or removal during a delivered fault is refused. Immutable executable
backing retains handler code through request drain and invocation teardown.

[Component evidence](alternate-stack-evidence.json) covers the actual extracted
stack/lifecycle helpers under sanitizers and target object compilation. The API
v10 probe also contains five guest assertions for idle unregister, active removal
refusal, nested fault and both guards. These guest cases have not run yet. A
coherent runtime must use `--fault-stack-proof` to require their independent
marker, in addition to the existing callback/resume/SMP workload. The API v11 candidate supplies those distinct per-thread ranges and private TLS;
its [component checks](thread-layout-evidence.json) include cross-slot stack
refusal, TLS-address uniqueness and target compilation. Shared-root execution
still requires explicit attach/detach admission.

## Evidence and completion

The first source change adds `KrnMappingReserveAt` to the existing engine. Its
[sanitized HOST evidence](fixed-reservation-evidence.json) passes. The suite checks ordering, collisions, independent arenas, failure
atomicity and boundary arithmetic, with deliberate overlap/range mutations.
It does not establish physical allocation or guest behavior.

The identity split passes sanitized HOST and freestanding real-MMU buffer tests;
the AArch64 production adapter passes a target syntax check. These results do
not qualify a new AROS kernel or multi-thread address-space execution.

Final qualification uses a frozen coherent SDK/image, isolated locked QEMU
profiles and independent debugger preflight/captures. Bind source, binaries,
payloads, inputs and expected failures. Retain a W-ISO regression, classify
upstream candidates without submitting them, document the W-CON-facing contract
and audit every goal requirement. No Wine or game execution follows from a
memory-substrate result.

## Private region adapter

`AROSRestrictedRegion` binds an exact-address reservation and native backing
ledger to its registered space. Eager commit publishes caller-owned zeroed pages
with their requested read/write/no-access permissions. Private physical aliases
are rejected across registered spaces. W-BUF can retain ranges crossing these
pages and validates the live translations before copying.

Decommit transfers backing to the caller after acknowledged unmap, retaining
the reservation. Detach closes admission and waits for pins; a failed partial
unmap retains all metadata and backing until retry succeeds. Space close refuses
attached regions. Native allocation and freeing belong outside the coordinator.
Executable pages require the separate publication protocol and are refused. The API v14 candidate exposes controller-only reserve/commit/decommit/protect/
release operations; direct restricted-payload allocation syscalls remain pending.
[Component evidence](private-region-evidence.json) covers eleven adapter controls,
seventeen mapping regressions, five virtual-memory controls and target objects.

The native controller reserves an aligned fixed range; commit, decommit and
protection operate on one page. Native memory allocation and release happen
outside the coordinator, with the controller protected by its existing Forbid
transaction. The coordinator validates handle generation and controller identity,
then publishes or detaches backing. Domain retirement detaches all owned regions
before reclaiming them; failed detach retains the domain and its page accounting.
A failed region release can have begun draining, so the caller must retain its
reservation and retry. API version and all probe consumers change together.

The compiled v14 probe exercises private identical VAs, zeroed/reused backing,
a real guard fault, five foreign-controller refusals, native-packet SVC refusal
from restricted code, explicit release and automatic region reclamation at close.
These are pending guest assertions, not runtime evidence.

[Controller memory evidence](controller-memory-evidence.json) binds the clean
source to lifecycle controls and target compilation.

## Shared anonymous backing

A registered backing object owns a zeroed native page array independently of
any domain. Each attached region retains the complete object until its views
are unmapped and buffer pins drain. Native private commits cannot steal these
pages. Different domains can map the same backing with independent RW/RO/guard
permissions. Decommitting a view transfers no physical ownership; recommit
preserves shared data. Closing the object stops new attachments and commits,
then returns physical ownership only after the last view detaches.

The mapping engine's `shared` flag describes file writeback; anonymous shared
views use its anonymous resident state with the separate backing ledger as
owner. This does not add file writeback or permit executable aliases. The ledger
and all views use the same native coordinator. Kernel allocation/free and the
controller handle API remain outside this adapter. API v15 supplies controller handles and explicit attach/commit/close operations;
coherent guest qualification is pending.

[Shared backing evidence](shared-backing-evidence.json) records the seventeen
HOST controls and target compilation separately from runtime qualification.

Shared-object handles come from a monotonic counter and never repeat; exhaustion
refuses creation. The controller must own both the object and destination domain.
Attach accepts an empty reservation of matching size; each page is committed
separately. Decommit/release reuse the memory API but transfer no shared backing
ownership. Physical pages are counted once per object, independently of its views.
The controller closes the object, releases views (or closes their domains), then
retries close. Creator retirement stops admission and the native reaper claims
objects after every view detaches. A release claim retains metadata/accounting
until native page freeing and its coordinator acknowledgement finish.

The compiled v15 guest assertions share a counter between two isolated roots,
recommit without clearing shared contents, fault one read-only view while the
other remains writable, retain pages through pending close, reject stale handles
and reap creator-orphaned backing. Both memory-control SVCs are denied to the
restricted payload. These tests require execution in a matching coherent cohort.

[Shared controller evidence](shared-controller-evidence.json) binds twenty-four
coordinator semantic controls and target compilation to the API v15 candidate.

## Region fault identity and repair

API v16 admits owned resident data-page permission faults and guarded level-3
translation faults. The saved continuation records the physical page, mapping generation and
monotonic reservation identity. Resume checks the original read/write access against both ownership
metadata and the live PTE, rejects an unrepaired or replaced page/reservation, and retains the
existing saved PC/token/stack checks. Nested faults and unsupported exceptions
terminate the restricted invocation. Fault frames never come from guest memory.

`AROS_RESTRICTED_PROTECT_MEMORY` changes a page in the caller's own domain to
read/write/no-access; it takes an aligned address and scalar permissions, not a
native packet. A fault handler can repair a committed region and retry on its
guarded alternate stack. Missing/uncommitted pages are not supplied implicitly;
allocation from a restricted payload remains a separate integration requirement.

Executable publication must cover native privileged aliases as well as guest
views. The image `r_sync` callback cleans only its owned immutable image pages;
enabling EXEC on region mappings without a region-aware callback and coordinating
alias permissions would be incorrect. Region EXEC remains refused pending that
protocol and its two-CPU qualification.

[Region fault evidence](region-fault-evidence.json) separates adapter controls
and compilation from pending guest qualification.

Reservation identity prevents an ABA reuse: freeing a reservation and recreating
it with the same address, physical page and local page generation cannot revive
an old fault continuation. The identity counter never wraps; exhaustion refuses
new reservations. The compiled stale-continuation guest phase holds a fault
handler on a DATA-page service request while the controller replaces the faulted
page, once by decommit/recommit and once by release/re-reserve. Each resumed
handler must refuse its old continuation and drain normally.

[Reservation identity evidence](reservation-identity-evidence.json) records the
reuse control and the pending guest assertions.

## Registry storage

The W-BUF registry stores caller-owned records, unlinks them after their leases
and mappings drain, and uses a monotonic 64-bit identity across record reuse.
Registration allocates nothing and has no fixed number of spaces. Each native
space embeds its registration record; the adapter's physical-ownership list is
linked rather than indexed by a handle. The model checks 32 simultaneous spaces
and complete retirement, plus handle reuse and exhaustion refusals.

This removes the registry's four-space limit only. Dynamic native contexts have their separate candidate below; increasing
constants is not their completion criterion. The freestanding one-CPU MMU proof
passes with the changed registry; full AROS/SMP qualification remains separate.

[Owned registry evidence](owned-registry-evidence.json) binds HOST, freestanding
MMU and compilation results separately.

Channels likewise use caller-owned linked records and a monotonic handle counter,
without an adapter slot cap. Close unlinks only after worker acknowledgement,
request cancellation and membership drain. The fixture admits 32 channels in
one space, cancels alternating requests, completes the others and drains all
records. Native execution-thread allocation has separate evidence below.

[Owned channel evidence](owned-channel-evidence.json) records the adapter checks
and target compilation.

[Managed-domain runtime evidence](managed-runtime-evidence.json) qualifies the
API v13 two-domain/four-thread cohort on coherent two-CPU AROS, including all
four contexts migrating, held-worker cancellation and CPU-bound/orphan teardown.
Later region/registry/fault changes require their separate coherent cohort.

## Metadata allocation and accounting

Native reservation and shared-object metadata uses the non-waiting page arena,
with checked page-rounded size and exact release length. Exec `AllocVec` can
invoke low-memory callbacks that Wait and invalidate a Forbid-only unpublished
ownership transaction; it is not used by these paths. Metadata page ownership
transfers on successful publication and rolls back on failure. Domain accounting
includes reservation metadata, and shared-object accounting includes its own
metadata once independently of views. Payload backing, table backing and
metadata have separate accounting so assertions do not depend on structure
sizes or a fixed number of tables.

[Metadata allocation evidence](metadata-allocation-evidence.json) injects failure
at each page allocation and at publication, checks exact cleanup and exclusion,
and compiles native targets. The earlier frozen v16 cohort predates this fix;
its runtime result cannot qualify non-waiting metadata allocation/accounting.
The [coherent v19 run](tables-runtime-evidence.json) exercises the integrated fix.

## Dynamic execution domains

The API v17 candidate allocates each domain record from the page arena before
coordinator publication. Managed creation registers a privately owned record;
legacy run passes its prepared domain into the thread claim. Failure to claim
retains native ownership for rollback. Lookup traverses registered records;
there is no domain array or fixed domain-count limit.

Retirement cancels admission and waits for threads, service pins and region
unmaps. The release acknowledgement unlinks and clears the domain; native code
then frees its metadata page using the saved size. Accounting retains metadata
until that acknowledgement. The original v17 cohort retains 1027
pages per idle domain with its fixed table slab. Replenishable tables below
replace that layout; explicit stack sizing is described below. Thirty-two domains pass the HOST lifecycle model; the
twelve-domain AROS phase passes in the [coherent v19 run](tables-runtime-evidence.json).

[Dynamic domain evidence](dynamic-domain-evidence.json) separates the HOST
lifecycle model and target compilation; the v19 runtime evidence supplies guest qualification.


## Dynamic execution contexts

API v18 allocates thread metadata from the non-waiting page arena before
coordinator publication. The registered list replaces the sixteen-context
array. Stack, alternate-stack and TLS addresses are selected within each domain;
other domains can reuse those addresses. A context retains its interval through
REAPING until release acknowledgement unlinks its record. Native release then
frees metadata using the saved size. No allocator runs under the coordinator.
The reserved interval ends before dynamic user regions; exhaustion is refused.

Lifetime `pages` includes metadata; `metadata_pages` identifies that subset so
backing assertions do not assume the compiled context structure's page count.
The HOST model covers 32 simultaneous contexts in one domain, distinct TLS and
stack addresses, retained reaping addresses, alternating unlink and reuse after
acknowledgement. Its callbacks model backing; it is not an SMP execution proof.

The guest phase holds 32 native worker requests before completing any, checks
32 live contexts, then replies, joins and closes the domain with zero retained
pages. Payloads check private TLS/x18 and vector sentinels across scheduling.
This phase passes in the [coherent v19 run](tables-runtime-evidence.json).
That context cohort retains fixed-size code and stacks. The explicit stack-size
API below supersedes its stack limit; full W-MEM synchronization is separate.
[Dynamic context evidence](dynamic-thread-evidence.json) binds the checks.


## Table sizing preflight

`AArch64CountPrivilegedRoot` uses the same traversal and descriptor validation
as cloning, without allocation, cache cleaning or source writes. It counts
required destination tables, including separate clones of a repeated source
subtree. Caller-provided traversal budget bounds work and refusal preserves the
output count. Only a resolver callback is needed.

The native caller must freeze and pin source tables while counting. If it
releases that lock to allocate, the count becomes an estimate: it must recheck
before cloning and replenish owned storage outside the coordinator as needed.
Partial clone storage must remain owned through cleanup. Runtime mappings and
new threads also need replenishment; reducing the initial slab size alone does
not remove the capacity limit.

[Preflight evidence](root-count-evidence.json) records sanitized HOST checks
with six exact negative controls and target kernel compilation. The preflight alone does not replace storage; the native integration follows.


## Replenishable table ownership

API v19 replaces the 1024-page slab with a linked chain of owned chunks. Each
chunk records its backing, capacity and used pages. Clone preflight requests
its exact table count plus capacity for initial user mappings; thread admission
and private/shared commits request capacity for their worst-case table walks.
The coordinator reports missing capacity before those operations consume it.
Native code drops mapping locks, allocates a chunk and its metadata under
Forbid, transfers ownership through a privileged SVC, then retries. Domain
identity, caller context and admission state are revalidated on transfer.

No allocator runs under the coordinator. Rejection leaves chunk ownership with
the caller for rollback; acceptance charges every retained page, including
unused capacity and metadata. Cloning is re-counted under PageMapLock after
native allocation. A successful partial clone or mapping allocation is never
freed independently of its domain. Domain drain precedes releasing the complete
chunk chain, including partially used chunks. Lifetime table and metadata
subtotals remain charged until release acknowledgement.

HOST checks allocate 2051 modeled table pages, reject foreign/overlapping
transfers, exercise shortages and closing-domain refusal, and verify accounting.
Extracted native wrappers inject allocation/publication failure and release
full and partial chunks with exact lengths. The guest scenario commits 32 pages
at 2 MiB intervals, requires table backing to grow, releases the region and
closes the domain with zero retained pages. The [coherent v19 run](tables-runtime-evidence.json)
passes this phase alongside the full prior regression.
[Table ownership evidence](dynamic-table-evidence.json) retains the component checks.


## Region runtime evidence and open coexistence issue

[Region runtime evidence](regions-runtime-evidence.json) records a complete
coherent two-CPU API v16 pass for private/shared regions, protection, recommit,
shared-object orphan cleanup, alternate-stack repair and stale continuation
refusal after page or reservation replacement, together with the legacy
migration/service/domain-close regressions. The probe waits boundedly for native
creator-context retirement after pthread completion; join alone is an earlier
notification. The production image and test-only probe identities are separate.

A preceding run stalled in task.resource's TaskListSpinLock before ISOVM markers.
[Independent captures](region-retirement-debug-evidence.json) preserve that
unresolved issue and the orphan diagnosis. A complete passing run does not
establish absence of the intermittent stall. This cohort excludes non-waiting
metadata allocation and dynamic domain/context/table changes; their HOST checks
remain distinct from pending coherent execution. Full W-MEM is incomplete.


## Native task-list critical sections

The task-list candidate masks local preemption before acquiring the SMP list
spinlock. List removal and cleanup detach entries under the lock and reclaim
them afterwards. Publication, iterator registration/removal and traversal share
the same short lock. This prevents an unmasked local lock owner from being
preempted by a contender and removes memory reclamation from the critical
section. Returned raw Task/TaskListEntry pointers gain no new lifetime guarantee.

[Component evidence](task-list-evidence.json) records extracted HOST helper
checks, three semantic controls and AArch64 compilation. The precise cause of
the observed intermittent stall remains unproven: the corrected all-CPU debugger
capture did not reproduce it. Coherent native task churn/iteration and W-MEM
coexistence qualification are required before closing this issue. The frozen
v19 build predates these task-list changes.

## Explicit guarded stack sizes

`run_domain_stacks` accepts nonzero page-aligned normal and alternate stack
sizes. Each invocation owns eager zeroed backing, a private TLS page and
unmapped guards. The per-domain address allocator excludes the full interval
of every retained context, including contexts whose native release is in
progress. Stack bounds, fault entry/resume and lifetime totals use those sizes.

Preparation preflights table capacity for every range and maps each page.
Partial failure and close unmap only matching physical identities before any
backing release; refusal preserves the context for retry. The allocation arena
can refuse contiguous backing under memory pressure. This API does not provide
automatic stack growth or dynamic code publication.

[Component evidence](stack-size-evidence.json) distinguishes sanitized HOST
checks and target compilation from the unexecuted guest scenario. The latter
requires a coherent API v20 cohort and `--large-stack-proof`.

## Executable alias publication prerequisite

The native protection adapter changes the active trusted root. Restricted roots
contain independent privileged copies, so subsequent native protection changes
do not update those copies. A HOST diagnostic confirms both stale writable
permissions after RX publication and stale read-only permissions after RW
restoration. The privileged aliases deny EL0; this observation alone does not
show a payload-accessible writable alias.

[Alias evidence](alias-publication-evidence.json) records the production-walker
reproduction and the required synchronization/ownership contract. Updating each
copy explicitly works in the sequential model. The diagnostic predates the arena propagation candidate below. Full SMP
executable publication remains required before enabling dynamic executable regions.

The arena propagation candidate updates each retained privileged leaf when the
native arena protection changes. PageMapLock excludes cloning, remote rendezvous
arrival precedes coordinator acquisition, and the arena supplies pre-split
identity leaves. Exact physical identity, UXN and no EL0 access are required;
no allocation or block splitting occurs during propagation. Writable native JIT
leaves retain privileged NX policy. A refused update returns failure and cannot
authorize backing release; retired roots are excluded from iteration because
their table storage can already be undergoing native release.

[Propagation component evidence](alias-propagation-evidence.json) covers the
actual bridge/iteration and generic leaf engine. It does not qualify the native
rendezvous/cache behavior or arbitrary native mappings outside the page arena.
User-region executable transitions use the private-page transaction below.

## Multi-page immutable images

The API v21 image window starts at `0x400000000`, disjoint from legacy data,
thread stacks and dynamic regions. Image sizes round up to pages after checked
arithmetic and the native protection-length limit. Native backing starts zeroed;
actual image bytes are copied and the full allocation is protected before the
root is prepared. Table preflight covers the whole image, and each mapped page
synchronizes its own native alias. Callback/handler PCs are bounded by the
actual byte length, while accounting and release use the rounded allocation.

[Image evidence](code-size-evidence.json) separates HOST checks, target
compilation and the unexecuted three-page guest phase. Images are immutable;
this does not implement dynamic executable regions or JIT publication.

## Private executable publication transaction component

`AROSRestrictedRegionPublish` orders a private resident page transition under
a caller-owned quiescence interval: revoke guest access, advance its generation
once, acknowledge native-alias protection, then grant the guest permissions.
RX requires native RO/NX aliases; non-executable targets restore native RW/NX.
Pinned, shared or malformed operations are refused before mutation.

A failure after revocation retains no-access metadata, pending state and all
backing. The same page can retry without advancing generation again, or the
region can detach and return backing to its native owner. Ordinary protection,
commit and decommit cannot bypass a pending transaction, and ordinary protection
cannot turn an executable page writable outside this protocol.

[Transaction evidence](publication-transaction-evidence.json) covers synthetic
PTEs and a modeled native callback.

The API v22 native controller acquires PageMapLock and completes remote
rendezvous before entering the coordinator. A context identity authorizes
publication inside that interval and is cleared before peers resume. The native
alias helper requires existing arena leaves, allocates nothing and does not
recursively acquire the coordinator. Dynamic instruction-cache cleaning resolves
the owning private backing page and checks its physical identity; it never
cleans an inactive user virtual address. Scalar payload protection cannot reopen
an executable page.

[Native integration evidence](publication-native-evidence.json) binds serialized
HOST wrapper/alias checks and lifecycle controls to the candidate. Target kernel,
service, protection adapter, guest and assembly compilation pass. The compiled
guest phase publishes and rewrites private code in two domains with forced CPU
migration, then checks write/scalar refusals and cleanup. This is not guest
qualification until its matching coherent runtime passes. Shared executable views have a separate candidate below. Dynamic continuation
identity integration is described below.

## Coherent explicit-stack qualification

[API v20 runtime evidence](stacks-runtime-evidence.json) qualifies the 17-page
normal/three-page alternate stack phase, four guards and repair, plus two
concurrent task-list readers across 128 native thread creations/joins. The full
preceding memory, domain, context, table and W-ISO workload passes with zero
retained pages. The initial attempt stopped in firmware before AROS; the
unchanged-image diagnostic booted and the complete normal replay passed.
[Boot investigation](stack-boot-evidence.json) preserves that limitation. One
passing churn workload does not establish elimination of the historical stall.
This cohort excludes the later alias/image/private-publication changes.

## Executable continuation identity prerequisite

The generic inactive-root query accepts EXEC access separately from READ/WRITE.
It requires a valid EL0 read-only leaf with UXN clear, correct normal-memory
index and unrestricted parents. The owning-space adapter additionally checks
its backing ledger, physical identity, generation and reservation incarnation.
These read-only queries do not install or retain a continuation themselves.
[Component evidence](execute-identity-evidence.json) covers RX admission and
RO/NX and malformed writable/executable refusals in synthetic 4 KiB/16 KiB
page tables. Dynamic fault/callback continuation admission requires capturing
this identity and revalidating it before entry or restoration; that integration
is separate from the query component.

## Dynamic continuation identity integration candidate

API v23 captures physical page, page generation and reservation incarnation for
dynamic executable PCs. Immutable image PCs use the retained image backing and
domain identity. Registered fault handlers are checked before fault dispatch;
faulting PCs are checked again before restoration. Pending callback entries are
checked at collection, and saved callback return PCs are checked before restoring
the complete frame. A refused submission leaves the pending identity intact.

Replacement, permission revocation or re-publication invalidates saved dynamic
identities. A stale handler causes ordinary terminal fault handling; stale callback
entry/return terminates with status -4. A stale fault-resume request is denied
without restoring the frame. Active handler unregister remains refused.
[Transition evidence](continuation-identity-evidence.json) tests extracted actual
SVC cases with modeled page/service providers. A compiled ten-case guest workload covers dynamic fault/handler repair, valid
callbacks and re-publication of fault PC, handler, callback entry and saved return.
Four variants replace pages or release/recreate reservations at the same
addresses. Each client must execute on both CPUs and all backing must drain. Runtime
qualification requires its matching v23 SDK; the frozen v22 publication SDK
excludes this integration.

## Shared executable publication candidate

API v24 applies private-page publication to shared views only after checking all
views of the same backing page. RX refuses writable peers. A writer, including
a newly committed view, refuses executable peers. The controller explicitly
revokes conflicting permissions; publication does not silently alter another
view. Native aliases stay RO/NX until the last executable view is revoked.

An interrupted publication retains the object transaction owner and blocks
commit, decommit and protection changes through other views. Retry preserves
the page generation; complete detachment of the publishing view releases the
transaction claim. Shared backing remains owned by its object until all views
are detached. Cache cleaning verifies both view metadata and shared backing
identity.

[Shared publication evidence](shared-publication-evidence.json) covers three
views, conflicting permissions, native alias policy, failure/retry and cleanup
in HOST tests. The compiled guest
phase executes generated values 51 then 77 in two migrating domains, with a
third read-only view, four conflicting-permission refusals and zero retained
backing. Native shared execution and SMP cache behavior require the matching
coherent runtime proof.

## Coherent private publication qualification

[API v22 runtime evidence](publication-runtime-evidence.json) qualifies the
three-page immutable image phase and two private generated-code domains. Each
publishes, executes on CPU 1, restores writability, rewrites, re-publishes and
executes on CPU 0 with checked results. Direct writes and scalar attempts to
reopen RX pages are refused, and all backing drains. This coherent cohort
contains the privileged arena-alias propagation protocol and passes the full
preceding stack, memory, context, table, task-list and W-ISO workloads. It
excludes the later dynamic-continuation and shared-executable candidates.

## Reserved-page fault repair candidate

API v25 admits data translation faults on an owned RESERVED page only when both
its backing ledger and hardware mapping are empty. The snapshot records zero
physical backing, the current page generation and reservation incarnation.
A repair must commit exactly once: resume requires an owned accessible physical
page at generation N+1 in the same reservation. An additional commit cycle or
release/re-reserve is refused. Resident-page repairs retain their stricter
same-physical-page/same-generation rule.

The handler uses its guarded alternate stack and asks the native controller to
commit through the service channel. Exception admission allocates nothing.
[Evidence](reserved-fault-evidence.json) covers actual adapter checks and extracted
resume transitions, plus compilation of four guest scenarios; the matching
coherent runtime has not yet run.

## Dispatch cancellation prerequisite

The dispatch restore path validates restricted stack bounds and domain closure
after the scheduler releases the task lock, and before return-root/TLS selection.
A domain closed after the outgoing save must return through its retained native
frame when dispatched again. Register/SIMD restoration precedes this check;
current interrupt masks and the selected frame's SP are applied afterwards.
The coordinator is not acquired while the scheduler holds the task lock.

[Component evidence](dispatch-close-evidence.json) binds extracted production
restore/validation code, four semantic controls and AArch64 compilation. It does
not qualify a scheduler interleaving or the future parked-thread close workload.
Native wait/wake, suspension and their integrated cancellation tests remain open.

## Generation-based native waiting

API v26 uses the retained service channel as a thread identity. THREAD_INFO
returns that channel and its wake generation. WAIT compares the caller's observed
generation atomically under the domain coordinator; an older generation returns
without parking. Peer WAKE requires the same domain; native wake_thread requires
the domain controller. Generation exhaustion refuses further wake/park rather
than reusing a token. This is a coalesced notification, not a counting semaphore.

Wait admission marks kernel-owned context flags under the task lock. The
outgoing scheduler parks only after the full register save, without acquiring
the coordinator. Wake serializes flag clearing and wait-to-ready list movement
under that same task lock. Incoming dispatch re-parks an unsatisfied waiter made
ready by an ordinary native signal. An external Exec freeze remains in force;
a wake updates the eventual thaw destination, without thawing the task itself.
Domain close wakes parked members so dispatch can restore their native returns.

[Component evidence](wait-evidence.json) covers extracted production transitions
and eight semantic controls with modeled locks/lists, plus target compilation.
It does not qualify real SMP scheduling. Guest peer/controller wake, parked
close, ownership negatives and full-context/retirement assertions are required.
The API supplies indefinite waits only; timeout and suspend/resume are separate
unimplemented parts of the W-MEM acceptance contract.

The controller's `thread_state` snapshot distinguishes an admitted wait from a
completed save on the scheduler wait list. Ready and externally frozen tasks
are not reported PARKED. The [guest workload evidence](wait-guest-evidence.json)
binds the two-domain/four-thread scenario and nine HOST controls. Compilation
does not establish runtime behavior; use `--wait-proof` with a matching image.

## Coherent shared-code and continuation qualification

[Runtime evidence](shared-code-runtime-evidence.json) qualifies API24 on two
QEMU CPUs: supervisor PASS with no failures, 64.3 seconds, 17,918 bound
inputs. Ten dynamic-continuation cases repair/return correctly or reject stale
fault, handler, callback-entry and callback-return identities. Two domains and
three shared views execute generated code, revoke writers/executors before
rewriting, re-publish it on the other CPU, reject conflicting permissions and
drain all backing. Every preceding W-MEM/W-ISO workload also passes.

The retained source, SDK and image are a qualified reference. API25 reserved
fault repair, API26 dispatch cancellation and wait/wake require their own
coherent runtime proof. Timeout, suspend/resume and the complete W-MEM contract
remain open; this result does not run Wine.

## Counted suspension and independent wait reasons

API27 adds controller-owned suspend_thread/resume_thread, returning the prior
suspend count or -1 for refusal. The first suspension marks a running member
for scheduler preemption; `thread_state` SUSPENDED reports the request and
PARKED acknowledges a completely saved context on the wait list. A ready
member can be parked immediately because its context is already saved.

Every suspension requires a corresponding resume; counter exhaustion fails
without wrap. Wake satisfies only the waiting reason, while resume removes
only the suspension reason. Either remaining reason prevents user dispatch.
Close cancels both restricted reasons so dispatch can restore the retained
native return. An external native Exec freeze retains ownership; only the
state restored by its eventual thaw changes after all restricted reasons clear.

[Component evidence](suspend-evidence.json) covers these extracted production
transitions and fifteen semantic controls under modeled locks/lists, plus target
compilation. It does not establish remote CPU preemption, stopped user execution
or suspend/resume correctness in a coherent guest. Those scenarios and timeout
support remain required for W-MEM completion.

The [suspension guest workload](suspend-guest-evidence.json) has a remote reader
loop without system calls over an explicitly shared flag. A peer writes its
exit condition while the controller retains counted suspension. The assertions
require parked state until the last resume, CPU migration and selected register
preservation; closing the suspended case must retain a PC in the no-SVC region.
The wait workload also covers both wait/suspend orderings. Compilation supplies
no runtime qualification; `--suspend-proof` requires both guest markers.

## Native entry admission coverage

The outer trap gate admits the native thread-control services through resume,
as well as the earlier memory/service controls. Unrelated native services and
privileged origins remain refused; restricted payloads reach the independent
inner policy. [Admission evidence](admission-evidence.json) reproduces the old
range defect and verifies the corrected gate with three semantic controls.
The prior inner-handler fixtures did not exercise this outer filter. Frozen
API26 at 641e38fb7a9 contains the defect and cannot qualify native wait/wake.
A corrected coherent SDK is required; the qualified API24 reference is unaffected.

## Timed waits and delivery

API28 adds WAIT_FOR(generation, relative microseconds) and CLOCK. A stale
generation or refused duration returns 0, wake returns 1 and expiry returns 2.
Zero duration expires immediately; overflow or an unavailable clock refuses
admission. Deadlines use monotonic microseconds. Timer/scheduler granularity
can delay return; a wake observed at or after the deadline cannot replace
expiry with success. Notifications still advance their own wake generation.

The timer hook runs after interrupt handlers release their locks, before
scheduler exit. It clears the waiting reason while preserving suspension.
A retained result is delivered exactly once during outgoing save or incoming
dispatch. Domain close overrides it through native-frame restoration. Finish,
close and context retirement clear retained deadlines. The atomic active-timer
count avoids coordinator work before the first deadline or when none remain.
Lifetime accounting exposes pending waits, active timed waits and suspended
threads so shutdown can assert all three are zero.

[Component evidence](timeout-evidence.json) covers 21 wait/timeout controls,
four dispatch controls, three admission controls and 41 lifecycle/accounting
controls, with six AArch64 objects compiled. Host timer/clock models do not
qualify real interrupt entry or wakeup while AROS idles. The guest deadline,
suspended-expiry, close/retirement and race workload still must run coherently.

The API28 guest workload checks finite waits against CLOCK, wake before expiry,
expiry while suspended, late notification and domain cancellation. Its
[compile evidence](timeout-guest-evidence.json) does not qualify execution;
`--timeout-proof` requires the marker from a matching coherent AROS image.

The [coherent API27 run](suspend-runtime-evidence.json) qualifies reserved-page
repair, native/peer wait and counted CPU-bound suspension with the earlier
regression phases. The [full wait context probe](full-wait-context-evidence.json)
extends GP/SIMD/FP/TLS checks but has only compilation evidence; it belongs to
the API28 test-only probe override, not that API27 runtime result.

[Independent API27 physical-table inspection](layout-evidence.json) verifies
the relocated CODE window, distinct roots and private backing, RX versus RW/NX
permissions, ordinary/alternate stack and TLS guards, and inaccessible native
entry pages. It deliberately stops the guest and is separate from runtime
qualification. An intervening UEFI timeout remains unexplained; its debugger
reproduction reached AROS and captured both CPUs.

The [combined guest scenario](combined-evidence.json) joins private/shared
memory, alternate-stack fault repair, native service exchanges, generation waits,
SMP migration and close under worker leases in the same two-domain/four-thread
execution. `--combined-proof` requires its dedicated marker. Its compile result
does not satisfy integrated acceptance until the matching guest run passes.

The [context-transition probe](context-transitions-evidence.json) snapshots
GP/SIMD/FP/NZCV/TLS/SP before YIELD, collection/callback and a faulting store,
then compares preserved state on return. Callback and fault FP settings differ
from their callers. This extends the full wait checks without treating selected
register checks on CPU-bound suspension as an exhaustive register audit.
Only compilation evidence exists until `--context-proof` passes in AROS.

The [code-revisit probe](code-revisit-evidence.json) returns private/shared
execution to the CPU that ran the old instructions, after republishing and
checking the new value on the other CPU. It compiles; its extra runtime marker
remains required for the acceptance probe.
