<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-MEM: memory, faults and threads

W-MEM is active. Its prerequisite is the qualified W-ISO SDK/image, retained
unchanged. Completion requires the entire integrated scenario below; component
tests and partial VM demonstrations are intermediate evidence only.

## Source audit and ownership

`rom/kernel/mapping` already supplies ordered reservations, page generations,
fault/populate/writeback states, range retirement, domain membership and pins,
and the W-BUF copied-service boundary. Reuse these mechanisms; do not create a
second POSIX memory subsystem. The AArch64 mapping helpers supply descriptor
operations; the production coordinator owns locking, allocation, publication,
CPU acknowledgements and reclamation.

W-ISO's `Restricted` record combines one owner/context, a root, three pages,
callback/fault frames and a service. `AROSRestrictedService` embeds its own domain,
single creator and one-page arena. Those assumptions prevent multiple execution
threads from sharing a separately owned address space. Separating domain,
thread and mapping lifetimes is the central integration change.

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

The production adapter must replace its per-thread embedded domain/arena with
a reference to a domain-owned address-space record. Keep fault/callback frames,
TLS, stack, native continuation and request records per thread. Native worker
lookup needs a generation-tagged request/channel identity distinct from the
domain handle: two threads in one space cannot both occupy `active[domain_slot]`.
Channel generations must survive record reuse and delayed worker completion.
Thread retirement cancels only that thread's requests; it must not call the
domain-wide buffer close operation.

Shared backing needs explicit object/view retention and an alias ledger before
relaxing the buffer adapter's current refusal of shared mappings. An available
native alias is not ownership. Allocation and reclamation remain outside the
coordinator; exclusive publication/reaping claims cover those intervals.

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
