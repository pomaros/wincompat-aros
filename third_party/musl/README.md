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
