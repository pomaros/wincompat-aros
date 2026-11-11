<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Generation-checked service waits

## Controller lock admission

The served controller serializes handlers with an atomic lock. Contenders spin
briefly, then yield through KrnSwitch. The first task has admission priority and
continues processing delegated native jobs while ownership is busy. It must
not sleep waiting solely for ownership: the owner may need that task to finish
an I/O job. Both acquisition paths recheck ownership before exchanging it.

In served mode, a `sched_yield` reply is followed by KrnSwitch on the caller's
native task after controller ownership is released. Ordinary syscalls, start
requests and demand faults do not request this explicit yield. Linux resource
accounting is unsupported: `getrusage` returns ENOSYS, allowing callers such as
Wine to use their fallback instead of interpreting fabricated switch counts.
The extracted [dispatch boundary test](served-yield-host/run.py) uses a scheduler
spy and rejects both a removed yield and a yield while ownership is held.
Run `python3 tests/linux/served-yield-host/run.py --out FRESH_DIRECTORY`.
`yield-accounting.c` checks the unsupported-accounting result and16,384 successful
yields across four joined workers plus an independent60second watchdog. Require
its full PASS, root exit0 and controller resource retirement on AROS. This native
probe establishes completion, while the HOST spy verifies the dispatch ordering;
neither demonstrates an application speedup or measures actual context switches.

`python3 tests/linux/served-lock-host/run.py --out FRESH_DIRECTORY` extracts the
production functions. Host pthread tests cover20 first-task job/priority rounds,
45,000 mutually exclusive acquisitions with eight workers, and reports ordinary
worker yields. A compiled negative control removes admission priority and must
fail the competitor assertion. These use modeled native jobs, not AROS pthread.
Repeat the service-wake, signal-pending and memfd-private workloads on AROS and
check full worker/socket/NTSync retirement before testing Wine. Compare transport
latency against the reference on the same VM; a sleeping gate on every acquisition
can impose excessive uncontended overhead. Application responsiveness is separate.

## Restricted service wake fixture

`service-wake.c` holds eight workers in pipe reads for eight seconds, then sends
128 tagged commands to each worker. The parent verifies every reply, rejects
duplicates and joins all workers plus its independent watchdog. Replies can
arrive before the parent starts collecting them, exercising completion/park
races. A60second watchdog bounds a failed exchange while the outer isolated VM
bound covers Native startup and controller failure.

Compile identical source statically against reference and candidate musl
sysroots with `-std=gnu11 -Wall -Wextra -Werror -O2 -pthread -static
-mno-outline-atomics`. The selected cross-toolchain lacks outlined atomic
helpers; both builds use baseline AArch64 exclusive instructions. Preserve each
source, compiler, library, executable and complete patch-queue identity.

Run each binary through the same controller and kernel, using fresh script,
log and entropy-seed names. During HOLD, independently inspect the owned
restricted domain: validate its process command, slot cookies and source-bound
field offsets. Require all ten contexts parked, reference deadlines nonzero,
and candidate deadlines zero. Zero deadlines alone do not prove parking; a
busy loop can pass the functional exchange and still have wait_pending zero.
Require the complete PASS, root exit0 and controller rundown. Do not infer an
application speedup from a changing concurrent workload.

Patch0006 uses AROS_RESTRICTED_WAIT (0xa54c), with the generation captured before
submit. A completion/wake race makes that wait return immediately; otherwise the
thread sleeps until LinuxHost completes the request and wakes its domain/channel.
LinuxHost retains ownership of Linux syscall deadlines. Demand-fault/bootstrap
collection and arbitrary-instruction signal delivery are separate contracts.

Repeat `waiting-domain.c` for spawn, private fork, waitpid, timers, signal
interruption of a blocked read and join. Repeat the pending-signal fixture.
Run the waiting-domain control dynamically with the candidate's private
interpreter before replacing the System loader. Keep the active Wine session
on its original loader until full controller rundown, then run the public
Windows ARM64/i386 context controls and actual client with the candidate.
Those Windows/application checks remain distinct from Native component success.

## Syscall transport timing

`service-latency.c` makes 65,536 explicit `syscall(SYS_getpid)` calls in sixteen
batches. It verifies that every result matches the initial positive process ID
and reports monotonic elapsed time for each batch and the whole workload. It
does not start Wine or load application libraries.

Build it statically with the selected patched musl toolchain:

```sh
musl-clang -O2 -Wall -Wextra -Werror -static service-latency.c -o service-latency
```

Run the identical binary with distinct script, log and one-use seed names.
Require all sixteen batch reports, the final 65,536-call PASS, root exit0 and
controller rundown. A pass establishes completed transport, not a latency
threshold. Retain the concurrent workload and controller/kernel identities;
changing background load prevents a controlled speed comparison.

`service-contention.c` releases eight workers through a barrier, each issuing
4,096 explicit `getpid` syscalls and verifying the returned process ID. It
reports each worker's monotonic duration and the total release-to-join time;
the independent watchdog bounds the run to60 seconds. Require eight worker
reports,32,768 completed calls, nine joins, root exit0 and controller rundown.
Build with the static pthread toolchain used for `service-wake.c`. Run an
alternating reference/candidate comparison after the application controller
has fully retired. This measures concurrent transport, not Wine RPC latency
or application responsiveness; retain both limits when interpreting it.

LinuxHost's `API wall ms(count)` report separates `take_domain`, `complete` and
`wake_thread` boundaries. These measurements are included in the enclosing
`take+handle` or `retry` phase, so they must not be added to those phase totals.
They include time spent scheduling other tasks and do not establish kernel CPU
shares. `--no-profile` disables profiling records and their clock reads for an
explicit overhead control; ordinary syscall deadlines retain their clocks.
