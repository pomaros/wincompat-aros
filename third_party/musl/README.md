<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# musl AROS transport queue

Apply `series` in order to musl1.2.5, source archive SHA256
`a9a118bbe84d8764da0ea0d28b3ab3fae8477fc7e4085d90102b8596fc7c75e4`.
The queue belongs to this private integration repository. It supplies the AROS
restricted-domain transport, signal/thread state and libc clock interpolation.
Patch0003 registers callbacks on every fresh clone context before entering its
C function, including a child sharing the parent's TLS. Patch0004 populates an
alternate signal stack through the matching controller before registering it;
signal-frame construction cannot repair nested faults.
Patch0005 retains ordinary asynchronous signals while masked, drains eligible
signals after mask changes and handler return, and clears private-fork pending
state. This uses the cooperative transport's syscall-return delivery points;
it does not provide arbitrary-instruction preemption or realtime signal queues.
Patch0006 parks ordinary syscall requests on the kernel's generation-checked
untimed wait. Completion and Linux syscall deadlines remain owned by LinuxHost;
its successful replies must wake the matching domain/channel. Capturing the
wake generation before submit closes completion/park races without20ms polling.
Demand-fault and bootstrap collection paths retain their separate contracts.
Patch0009 publishes the thread's signal mask in request words29–30. LinuxHost
uses it when deciding whether a pending signal may interrupt a blocked call;
masked signals can accompany normal replies for libc to retain. An eligible
signal takes precedence over masked signals in an interrupted reply. This
preserves blocking I/O and timeout deadlines without retrying the syscall.
It does not implement SA_RESTART or kernel-side signal dispositions.
The upstream license applies to musl; originated transport code is MIT.

Clock replies optionally carry the controller's Native microsecond value,
architectural counter, frequency, clock ID and sampling interval in words8–13.
Libc accepts only matching counter frequency and a sampling interval at most10us.
Realtime and the controller's monotonic/boottime aliases use separate per-thread
anchors. A counter read interpolates that anchor for less than20ms before another
real service request, retaining cooperative signal delivery and exception checks.
Explicit `syscall(SYS_clock_gettime)` always uses the controller; malformed
pointers retain that syscall's EFAULT contract. The Native clock value precedes
the counter sample, so interpolation is conservative rather than advancing time.

Build the patched source with the existing aarch64 Linux clang toolchain and
compiler-rt builtins, then configure/install into a fresh sysroot. Preserve the
pinned tarball, the complete patch series, config.mak, compiler and library hashes in the run
receipt. The executable probes and required distinctions are documented in
[the clock procedure](../../tests/linux/CLOCK-COUNTER.md).
The [clone bootstrap procedure](../../tests/linux/CLONE-DEMAND.md) covers the
first stack fault before a child's first syscall.
The [signal-stack procedure](../../tests/linux/SIGALT-DEMAND.md) covers the
matching controller's MADV_POPULATE_WRITE admission.
See [ownership and upstream defects](docs/BUGS.md).
The [pending-signal procedure](../../tests/linux/SIGNAL-PENDING.md) covers masks,
coalescing, ignored delivery and private-fork isolation.

The [service-wake procedure](../../tests/linux/SERVICE-WAKE.md) verifies held
untimed waits, roundtrip races and independent process/signal/deadline controls.

Diagnostic patches live in `diagnostic/` and are not part of `series`. Patch0007
there sends the caller frame and return address in request words14-15 so that
LinuxHost can print blocked-call stacks (`tools/lx-stacks.py`).
