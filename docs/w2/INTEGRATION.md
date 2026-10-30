<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Restricted execution integration sequence

This is a proposed implementation sequence, not an approved ABI or a claim
that the diagnostic supplies a production isolation boundary. Generic OS work
belongs in canonical aros-core. Compatibility-specific policies stay here or
in the Wine patch queue. Existing product pins remain qualification boundaries.

## Entry and task identity

In `arch/aarch64-apple/kernel/runtime.c`,
`AROSAppleRuntimeHandleException` handles the legacy scheduler SVC range
before its service switch and offers unknown services to the platform hook.
A restricted-task gate placed only inside the Supervisor case would leave
other privileged paths open. Admission must precede both dispatch paths and
use kernel-owned current-task metadata, never a guest-supplied flag.

Audit IRQ/FIQ entry and task trap routing too: they precede the SVC dispatcher.
Verify every pointer they touch remains EL1-accessible with a restricted root.
Do not redirect a restricted fault into trusted task-crash code without proving
its context and memory assumptions. Start with a bounded domain-local fatal
exit; a validated user fault-upcall is a separate operation.

## Root switching and TLS

`cpu_Dispatch` in `arch/aarch64-apple/kernel/kernel_cpu.c` obtains the selected
context, restores integer/SIMD state, task masks and JIT state, then calls
`AROSAppleTaskTLSRestore`. It does not select a private MMU root.
The idle and self-exit paths must restore a trusted root too; changing only
the normal dispatch tail is insufficient.

`task_tls.h` stores the native TLS anchor at offset 280 in the saved task
context and writes its address to TPIDR_EL0. Do not expose that allocation to a
restricted task. Give restricted tasks owned TLS storage with separately
validated metadata; preserve native task semantics. Audit exception-entry
use of TPIDR registers before permitting a guest to control its user TLS value.
The diagnostic's x18/v8 sentinels do not test this.

First inventory the linker/boot mapping and all exception-entry dependencies.
Then define a root-switch helper with a documented no-fault critical interval,
full invalidation and a fixed trusted mapping set. Review root ownership and
lifetime before attaching it to the scheduler. Keep the initial execution
profile single CPU; full acceptance subsequently requires SMP coordination.

## Service bridge and lifetime

Use the internal `rom/kernel/mapping/service.c` coordinator before introducing
public library vectors. It owns generation-tagged request tokens and copied
buffers. Domain handles and trusted principal lookup require a separate checked
integration layer. Its state machine covers: admission, copied request, queued, executing, completed or
cancelled, reply collected, retired. A domain cannot be reclaimed while any
worker or fault continuation retains it.

Use `user_buffer.c` and `user_service.c` for the first byte service: copy validated input into kernel-owned storage
while mappings are serialized; the native worker never dereferences a guest
pointer. Return a token and copy the response only after revalidating owned
output storage. Closing the domain closes admission immediately; cancellation
and completion resolve once, and late replies never write retired pages.
Treat virtual-range validity, page permissions and mapping lifetime as separate
checks. Resident translation alone is insufficient.

The HOST suite enumerates close versus worker start and close versus reply
delivery. Add deterministic worker barriers when connecting the real scheduler. Test generation reuse, overflow, foreign ownership,
unaligned/crossing buffers, and teardown allocation counts. The HOST and AROS VM suites run against the actual coordinator implementation.
The VM proof supplies two trusted client tasks, a worker and a native heartbeat;
it does not supply a user-memory boundary or privileged dispatch integration.
Extend that integration only after the mapping and task-identity audit.

## Next integration gate

Before enabling restricted task creation, require a real AROS VM proof of
trusted heartbeat plus two restricted payloads, direct forbidden SVC rejection,
correct task/root/TLS identity, exact fault ownership and a drained native
worker request. A failed domain must not halt the heartbeat. Add callback
reentry, unmap/cancel races and two-CPU reuse checks before calling W-ISO complete.
No Wine import or broad POSIX rewrite is needed for this gate.

The [W-BUF mechanism report](../buffers/README.md) records the qualified generic
buffer leases, captured record generations and platform admission contract.
The production platform callback and restricted caller selection must satisfy
that contract; the freestanding callback is not an AROS kernel integration.

The [production entry audit](../isolation/ENTRY-AUDIT.md) records exact vector,
CPU anchor, TLS, idle and mapping dependencies. Privileged root snapshots are
qualified as a prerequisite; entry/return transitions and restricted admission
remain unimplemented and must be tested on an isolated production candidate.
