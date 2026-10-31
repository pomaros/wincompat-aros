<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Native backend contract for W-CON

This is the consumer contract of the experimental restricted-domain interface,
not a claim that Wine runs. The declaration in aros-core
`arch/aarch64-apple/include/aros/apple/restricted.h` and implementation in
`arch/aarch64-apple/kernel/restricted.c` are authoritative. The legacy directory
name does not authorize importing Apple hardware code. Runtime qualification
and candidate versions are tracked in the [roadmap](../ROADMAP.md).

## Admission and ownership

A native adapter obtains `AROSRestrictedAPI` through
`KrnGetSystemAttr(AROS_RESTRICTED_KATTR_API)` and checks both `version` and `size`
before dereferencing any function beyond that version. This experimental table
has no stable cross-version ABI. Compile every consumer against its exact SDK.
The pointer and native libraries are inaccessible from the restricted root.
EL0 code uses only the declared scalar SVC interface.

Use a long-lived native controller context per group of owned domains and
shared objects. Memory control, close, native wake and suspension require that
controller, not merely possession of a numeric handle. Marshal requests from
other native threads to that context. Controller retirement initiates orphan
cancellation; it is not a way to transfer ownership.

`create_domain` copies an immutable executable image and returns an opaque
space handle. `run_domain` synchronously attaches its calling native task as
an execution context; a native pthread can supply create/join around that call.
Multiple callers may share one domain. Each owns its stack, alternate stack,
TLS, saved native continuation and generation-tagged service channel. A channel
is not a domain handle or a pointer. `run_domain_stacks` selects explicit,
page-aligned eager backing sizes; guards remain unmapped.

On entry, x0 is the invocation seed, x1 is the domain data address and x18 is
that context's private TLS address. This TLS page is not yet a Windows TEB.
The adapter must define and populate Windows structures; it must not assume
that AROS's native x18 convention implements the Windows ABI.

## Memory operations

| Operation | Contract for the native controller |
|---|---|
| `reserve_memory` | Reserve a page-aligned exact range without physical backing; refuse collision/invalid range. The public adapter does not expose the mapping engine's first-fit allocator. |
| `commit_memory` | Commit one 4096-byte private page with zeroed backing; read=1, write=2, no-access=0. Commit does not grant execution. |
| `decommit_memory` | Remove one page after invalidation acknowledgement while retaining the reservation. Private recommit supplies zeroed backing. |
| `protect_memory` | Change one committed page's permissions. Read+execute=5 uses coordinated publication/cache maintenance; writable executable combinations are refused. |
| `release_memory` | Release by reservation base. Failure may mean drain has begun; retain the record and retry rather than reassigning the range. |
| `create_shared` / `attach_shared` | Create retained shared backing and attach an empty reservation of exactly its size. Each view commits its pages separately. |
| `commit_shared` | Map an owned shared page with that view's permissions. Decommit/recommit preserves the shared object's contents. |
| `close_shared` | Stop new admission; retry after every view is released. A live controller still owns the object after a zero return: releasing the final view does not itself close that handle. Zero also covers invalid/foreign handles. |

The immutable image window is `[0x400000000,0x500000000)`. API28 dynamic
reservations use `[0x200000000,0x400000000)`. API29 additionally admits
`[0x10000,0x100000000)`, with each reservation wholly inside one window. It
excludes the loaded kernel image and retained allocation containing the boot
EL1 stack: vectors, CPU anchors and exception stacks must survive private-root
entry and return. Unknown transition bounds disable low reservations. Private
commits may remove an inherited privileged UXN leaf in the private clone only;
unsupported block descriptors are not split, and a commit can still refuse.
Fixed domain data and per-thread layouts occupy separate addresses declared in
the header. No general Windows VA compatibility follows from these windows.
Arbitrary preferred bases, file-backed sections, copy-on-write and large pages
are not provided by this table. The PE loader must use real mapping capabilities;
no successful reserve should be fabricated for unsupported ranges.

Shared execution requires revoking writable peers before publication; an
executable peer prevents reopening any view for writing. Native aliases obey
the same exclusion. Retain ownership through a failed publication/release and
retry the operation; do not free backing based only on a failed return value.
Multi-page Win32 operations require adapter-side validation and explicit failure
handling: the page-at-a-time API does not promise whole-range atomicity.

## Native services and callbacks

`SUBMIT` takes input VA in x0, output VA in x1, byte length in x2 and optional
callback PC in x3. It returns a request token or zero. The owned-buffer boundary
validates mappings and copies bytes; it does not pass guest pointers to native
libraries. `AROSRestrictedWork` carries at most 256 bytes and identifies a
channel/token pair. One channel's pending request is not a general Wine server
message queue; longer requests need a deliberately specified transport.

A native worker uses `take`, processes trusted copied bytes, and calls `complete`
with the retained identity. `COLLECT(token)` returns one after successful
collection and otherwise yields with zero. Cancellation and stale identities
must be handled, not retried as if a late reply remained valid. Retain worker
leases through completion/cancellation acknowledgement.

An optional callback runs only through validated executable identity and returns
with `CALLBACK_RETURN(0)`; a nonzero return or changed saved code fails closed.
Nested installation of another callback is refused. Callback arguments are the
invocation seed and domain data address, not arbitrary native callback pointers.
Native GUI/DOS callback bridges therefore require explicit marshalling.

## Faults and context

Register a valid executable handler using `FAULT_HANDLER`; zero unregisters
while idle. A supported owned data translation/permission fault enters the
separate guarded alternate stack with FAR, ESR, interrupted PC and fault token
in x0–x3. Nested faults terminate the invocation. Handler removal/replacement
while a fault is active is refused.

Repair through the controller, drain any service request, then use
`FAULT_RESUME(interrupted_pc, token)`. The kernel restores its saved full frame,
not a caller-supplied context. Reservation incarnation, page identity and code
identity must still match. First commit into the original empty reservation is
accepted only with the expected generation transition; replacement cycles fail
closed. This saved-fault operation does not accept caller-supplied replacement
registers. Arbitrary NT SetContextThread and SEH handler edits remain outside
this operation's contract.

API30 additionally provides self `RESTORE_CONTEXT` (SVC0xa550): x0 points to an
800-byte generic ARM64 record, x1 is its exact size. The record contains31 GP
registers, SP, PC, NZCV,32 complete SIMD registers, FPCR and FPSR. The kernel
preflights readable owned mappings or the caller's normal stack, copies before
validation, checks executable owned PC and aligned normal-stack SP, and rejects
non-NZCV PSTATE bits or oversized FP values. Pending service, wait, callback or
fault state refuses restoration. Success resumes the requested PC through
exception return; refusal returns x0=0 with other registers unchanged. Kernel
TLS/root and exception metadata are preserved. Callers synchronize concurrent
writers to source memory. Windows structures and APC semantics belong in Wine.
[Coherent restoration and full memory regression](context-restore-evidence.json)
checks every restored register, wrong-size refusal and drained backing.

The implementation saves GP/SIMD and system context, including x18. Coherent
guest checks compare complete preserved state across yield, callback/fault
return and indefinite/finite waits. The asynchronous suspension probe compares
all thirty stable GP registers, both lanes of every SIMD register, FP/NZCV,
TLS and SP after acknowledged parking and CPU migration. Its loop-written x10
is checked for the expected exit value instead of an invariant intermediate
value. See [context evidence](suspend-context-runtime-evidence.json).
[Final native-return checks](final-runtime-evidence.json) separately verify
x19–x29, low d8–d15, FPCR, native x18/TPIDR and SP across three normal calls
and one cancellation. Caller-clobbered registers need not retain their values
across the native function call.

## Waiting, suspension and cancellation

`THREAD_INFO` returns the channel and observed wake generation. Read that
generation first, then check the application predicate with the required memory
ordering, and wait only if it remains unsatisfied. Issue `WAIT(generation)` or
`WAIT_FOR(generation, relative_microseconds)` with that earlier generation so a
wake between observation and parking cannot be lost. Publishers must update
the predicate before notifying. A zero return means changed
generation, exhaustion or refusal; reread the predicate and identity rather
than interpreting it as a successful wait. Signals are coalesced, not counted.

Wake returns 1, finite expiration 2. Zero duration expires immediately after
identity/generation admission. Overflow or unavailable monotonic clock refuses
the wait. `CLOCK` returns monotonic microseconds or UINT64_MAX. Expiry does not
occur early, but timer and scheduler granularity can delay delivery. Wake at or
after the deadline cannot replace expiration with success. This is not the full
NT alertable-wait, APC or wait-multiple contract.

Native controller wake and same-domain scalar wake identify the target by its
channel. Suspend/resume return the previous suspension count, or -1 on refusal.
A suspend request alone does not prove the target has stopped: require PARKED
from `thread_state` before treating its context as saved. Wake/expiry clears
only waiting; final resume clears only suspension. External Exec freeze retains
its independent ownership. State is a snapshot, not a retained Task pointer.

`close_domain` returns 0 while cancellation/drain is pending, 1 when reclaimed,
and -1 for stale/foreign ownership. Stop admission, cancel work, acknowledge
workers, join native participants and retry close. A held service request can
remain RUNNING immediately after close returns; wait for its CANCELLED
acknowledgement before testing cancellation or completing the cancelled lease.
Closing a domain terminates
restricted execution through its saved native return, including parked threads;
it does not simulate a successful user wait. Native context retirement also
clears deadline ownership before releasing context memory.

## Qualification boundary

The [final W-MEM receipt](final-runtime-evidence.json) qualifies the combined
memory, fault, synchronization, complete restricted context and native-return
checks under coherent two-CPU AROS/QEMU. Production SDK/image identity is
ab1924adc2e; the final test-only probe is b6cdf4c32eb. Earlier compile/HOST
receipts remain narrower evidence.

W-CON must bind its adapter to that cohort or a freshly qualified replacement,
then demonstrate an actual ARM64 PE performing file I/O and two-thread
create/join. This contract does not implement that adapter or waive acceptance.

## Wine image-view consumer

Wine protocol12 maps validated PE snapshots through private reservations and
explicit publication. The controller uses numeric guest addresses for kernel
operations; the guest copies marshalled bytes inside its own address space.
Only after full transfer does the controller apply final page permissions and
register MEM_IMAGE metadata. The view owns its storage independently of the
section handle. Wine performs relocations through the VM protection service.
These private snapshots do not add file-backed shared/COW semantics to the
kernel API. See the [Wine image-view contract](https://github.com/pomaros/wine-aros/blob/main/docs/AROS-VIEWS.md)
and the [console implementation](../console/README.md) for evidence boundaries.

## File-open outcome consumer

The Wine native provider requires DOS50.88 OpenWithInfo for exclusive
create-or-truncate. The filesystem returns CREATED or TRUNCATED from the actual
serialized operation; a pre-open existence probe cannot substitute for it.
Unsupported handlers refuse the packet. FAT must reject both a new exclusive
request against an existing lock and a shared request against an exclusive
holder. The provider maps native outcomes to FILE_CREATED/FILE_OVERWRITTEN and
uses real DOS read/write with checked offset bounds. This is a generic DOS
facility, separate from the restricted kernel API30.

[Actual file/event evidence](../console/file-runtime-evidence.json) covers the
coherent memory regression and exploratory Windows file roundtrip. It does not
qualify Windows thread creation, stdout or complete process shutdown.

## Qualified Wine consumer

[W-CON runtime](../console/runtime-evidence.json) and its
[requirement audit](../console/ACCEPTANCE-AUDIT.md) qualify the unchanged Windows
ARM64 console on the coherent API30/DOS50.88 cohort. Actual Wine uses files,
two native-backed Windows threads, waits, output and process detach. Native
EXIT places its argument in result.status; result.value is shared domain data.
Metadata retires only after native join. Process shutdown with live peers is
explicitly unsupported by this initial Wine profile; the generic cancellation
mechanisms retain their separately qualified W-MEM contract.
