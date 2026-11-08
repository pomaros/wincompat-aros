<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Generation-checked service waits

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
