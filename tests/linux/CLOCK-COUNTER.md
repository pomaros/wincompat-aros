<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Controller-backed libc clock counter

`clock-counter.c` checks normalized and nondecreasing reads between real syscall
bounds for realtime, monotonic, raw/coarse and boottime aliases. It checks raw
EFAULT, sleep across anchor refresh, fresh-thread malformed/future anchor refusal,
a signal delivered during a busy clock loop, nested handler time reads, joined
threads, fork and exec. Static builds require32 successful checks. Dynamic builds
use `-DCLOCK_PUBLIC_ONLY` because the admission helpers are hidden libc symbols;
they require30 successful public checks. Both require child0, main0 and controller
rundown. A clock read fast path is not application acceptance.

Build against the freshly patched musl sysroot with the target clang driver,
`-O2 -Wall -Wextra -Werror -pthread`, adding `-static` for the admission gate.
Run the identical ELF under the same LinuxHost binary with
`--no-clock-counter` for the reference and with counter replies enabled for the
candidate. Use fresh one-use entropy seeds and separate logs. The independent
ARM counter measures the1000-read interval, excluding executable startup.
Retain both CLOCK_BENCH and CLOCK_CHECKS output and actual exit records; a fast
interval alone cannot pass the checks.

A dynamic executable can name a private candidate loader with
`-Wl,--dynamic-linker,/home/aros/ld-musl-clock1.so`. Install that loader at the
matching guest path. This exercises the candidate without replacing the libc
mapped by a running Wine session. The [musl queue](../../third_party/musl/README.md)
contains the source and clock reply contract.

`clock-counter-tls.c` loads the installed libgnutls.so.30 dynamically, checks the
known SHA256 of abc, obtains distinct random nonces, reads boottime and repeats
those operations on four joined threads. Require TLS_CLOCK dynamic_workers=4
errors=0, process0 and controller rundown. It exercises dynamic TLS with the
transport's pthread fields; it does not qualify HTTPS trust or network behavior.

For Wine integration, retain a public Windows QueryPerformanceCounter workload
and verify its frequency, monotonicity and real elapsed time under the candidate.
Only the real Battle.net form and physical input can establish application login
acceptance. Replace the system loader/controller only after the old Wine cohort
has ended; never overwrite a live mapped runtime.

`win-wall-clock.c` verifies Windows UTC independently of the guest clock.
Build the i386 PE with the selected llvm-mingw compiler and run it with two
host Unix-millisecond bounds (host submission minus 2 seconds, plus 60 seconds).
Require `RESULT=PASS`, process exit 0, and completion inside that interval;
repeat after a warm Wine/controller restart in the same VM. A result outside
the submission interval is a failure or an overdue test, never a clock pass.
The initial warm-session regression exposed double subtraction of uptime in
the controller's realtime origin; relative-clock checks alone missed it.
