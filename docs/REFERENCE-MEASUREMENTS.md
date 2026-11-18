<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Reference measurements: AROS against Linux

Same binaries on both sides (Wine, FEX, prefix, benchmark), QEMU/HVF, two
CPUs, 2026-11-12. Linux is the reference VM `Build/w-linux-ref` (kernel
6.18, stock musl 1.2.5); AROS is the lab `Build/w-gdb-lab` with
`LinuxHost --no-audit --smp --served --native-io`, core `fc7302ae97` unless
a column says otherwise.

## Comparing a launch across hosts

Use [wine-host-profile.py](../tools/wine-host-profile.py) to render the console,
ARM64 and x86 loader probes for Linux or LinuxHost. Give Linux the prepared
chroot. On AROS give each run an explicit controller, filesystem root, a fresh
64-byte entropy file and an unused log prefix. Execute the generated script.
The sibling `.rc` file captures LinuxHost's return code. Require the guest's
expected output and, on AROS, its resource rundown in the host log. For the
AROS console, run `tools/wine-host-profile.py check-console PREFIX-host.log PREFIX.rc`.
This also fails when a service cannot start or a child enters the crash debugger after cmd succeeds.

Both AROS products use the small Wine process relay. Linux uses its normal
process creation path as in the reference VM. Record these settings, hashes
of the controller and shared payload, the initial prefix, guest CPU/RAM,
translator, rendering path and audio backend with each comparison.

[measure-bnet-login.py](../tools/measure-bnet-login.py) starts a monotonic
clock just before the host dispatches a fresh Wine launch. The VM is already
booted and the prefix prepared. Pass a short command that submits the launch
and a local DevTools port. A previous session answering before dispatch
invalidates the measurement. First target-list response, first page and ready
login all use the same clock. The command reports first contact, the first page
and a visible browser navigation error to stderr as they occur. A recovered
login can still pass, with the first error time retained in its result. The final check evaluates the matching login
document and requires a complete, visible page with an enabled editable field
or submit control at its actual screen position. It does not submit credentials.
An authenticated home page requires a separate readiness observation.

Keep all three individual times, any timeout and the prefix reuse policy.
A comparison against Linux on the Mac uses the Linux ARM64 guest under HVF.
The physical M1 additionally includes different CPU, storage and graphics
hardware. Historical AROS times measured from the client request have a separate
origin from total Wine launch time.

The `pool`, `window` and `audio` cases use the same ARM64 Windows
executables on either host. Build `tests/linux/win-driver-pool.c`,
`win-gdi-present.c` and `win-waveout.c` with Windows headers, entry point
`entry` and the console subsystem. Link kernel32 for all three, user32 and
gdi32 for the window, and winmm for audio. Install them under
`/home/aros/tools` as `drvpool.exe`, `gdi-present.exe` and `waveout.exe`.

The pool case checks 150 allocations, zeroing, alignment and both executable
request APIs against the platform's executable-heap capability. For the
window, capture the physical framebuffer when the guest prints
`WINE_GDI_PAINT_OK`. Check the three color bands and confirm disappearance
after exit. For audio, collect the waveOut status, system playback level
and device activity. The probe exits 2 on zero endpoints and 6 on mute.
An audible result needs an observation at the speakers.

## Tools

- `tests/linux/sysbench.c [CALLS [DIRECTORY]]`: nanoseconds per call for the
  calls a launch makes most; DIRECTORY chooses the volume for file calls.
- `Build/w-sysbench/spin.c SECONDS THREADS`: compute-bound threads, the load
  translated code puts on the CPUs.
- `Build/w-linux-ref/measure.py`, `Build/w-gdb-lab/aros-measure.py`: launch
  milestones through DevTools.

## One system call, nothing else running

| Call | Linux ns | AROS ns | Factor |
|---|---|---|---|
| getpid | 109 | 1 426 | 13 |
| clock_gettime, raw system call | 132 | 1 822 | 14 |
| clock_gettime, C library | 131 | 15 | 0.1 |
| sigprocmask, twice | 216 | 9 | 0.04 |
| pipe write + read, 1 byte | 269 | 3 883 | 14 |
| pipe write + read, 4 KiB | 384 | 8 054 | 21 |
| epoll_wait, nothing ready | 122 | 1 354 | 11 |
| fstat, cached | 150 | 2 024 | 13 |
| stat by path, cached | 295 | 3 483 | 12 |
| pread 4 KiB, disk volume | 225 | 38 629 | 170 |
| pwrite 4 KiB, disk volume | 269 | 32 238 | 120 |
| open + close, disk volume | 475 | 86 644 | 180 |
| mmap + munmap 64 KiB | 627 | 5 867 | 9 |
| mmap, touch 16 pages, munmap | 6 320 | 34 535 | 5 |
| mprotect 64 KiB, there and back | 841 | 30 306 | 36 |
| mprotect 4 KiB, there and back | 880 | 13 127 | 15 |
| round trip between two threads | 31 062 | 16 735 | 0.5 |

The clock and the signal mask are answered inside the guest C library on
AROS. An empty call costs 1.4 us: two kernel entries, two TLB flushes, two
full SIMD saves. A positional read is five DOS packets in the POSIX layer
(position, size, seek, read, seek back), about 7.6 us each.

## The same with both CPUs computing (two `spin` threads)

| Call | Linux | AROS before | AROS, wake-up preemption (core `7cfb5dba8c`) |
|---|---|---|---|
| getpid | 0.11 us | 1.5 us | 3.1 us |
| pipe write + read, 1 byte | 0.48 us | 3.4 us | 13.6 us |
| pread 4 KiB, disk volume | 0.22 us | 52 906 us | 7 195 us |
| open + close, disk volume | 0.99 us | 36 340 us | 4 930 us |
| round trip between two threads | 25 us | 18 050 us | 22 us |

Before the change a woken task waited for the running task's quantum. The
change queues it first in its priority and lets it preempt a task of the
same priority that has run 500 us. The thread round trip is repaired. A
DOS packet under load still waited milliseconds; the cause was found later
and is in [FILE-CALLS.md](FILE-CALLS.md).
The benchmark is itself a third compute-bound thread on two CPUs, which
explains the doubled cost of the cheap calls.

## A Battle.net launch

| | Linux | AROS before | AROS, wake-up preemption |
|---|---|---|---|
| DevTools listening, after the client request | 5.6 to 6.6 s (from Wine start) | 18.8 s | 13.5 s |
| First page | 8.6 to 11.4 s | 39.4 s | 41.4 s |
| Login page complete | 12.6 to 17.2 s | 84.3 s | not comparable |

One AROS run each. The second run logged in by itself and went to the home
page instead of the login page, so only the first line compares.

Controller profile of the first AROS launch (70 s, 2.5 million calls):

- handlers hold the controller's one lock about 80% of the time; a call
  waits 97 us on average to enter it;
- file calls hold it: newfstatat 227 us each (14.0 s), getdents64 317 us
  (10.4 s), disk reads 124 us (10.7 s), openat 127 us (6.0 s), fstat
  104 us (5.6 s);
- the kernel entry itself, 1.4 us a call, is 3.5 s of the 70.

Linux makes 5.9 million calls for the same launch (clock_gettime 37%, read
15%, rt_sigprocmask 13%).

What was changed since, and the figures after it, are in
[FILE-CALLS.md](FILE-CALLS.md).

## What follows from it

1. The file path through DOS packets, under the controller's single lock,
   is the first cost of a launch, not the kernel entry.
2. Wake-up latency under load multiplies every packet; the first fix is in,
   the rest is open.
3. A positional read should not cost five packets.
4. ASIDs and lazy SIMD save would cut the 1.4 us entry; they are worth about
   5% of a launch today and more once the file path is fixed.

## Playback under LinuxHost

Build Wine's OSS4 module for the same musl and PE ABIs as the reference. Use
the reference cross toolchain in PATH, including GNU bison and make. Run
`tools/build-wine-oss.py --source WINE --reference REFERENCE_BUILD --include OSS4_INCLUDE --out NEW_BUILD`.
The OSS4 development header used on M1 was the BSD-licensed 4Front header
in GStreamer 1.24.13, `subprojects/gst-plugins-good/sys/oss4/oss4-soundcard.h`
as `sys/soundcard.h`, SHA-256
`fe02b7174bad370a3993b0db416c1aff66aa30b9aa85a012e11d9e63ec19aa21`.
Install wineoss.so in the aarch64-unix Wine directory and each wineoss.drv
in its matching PE directory. Also update the corresponding system32 and
syswow64 copies in already-created prefixes.

Run the `audio` host profile from a fresh process. Check the native mixer
before playback. Run `tools/wine-host-profile.py check-audio HOST_LOG RC_FILE`
afterwards. The check requires the Windows completion and the full test signal
at AHI, including the expected number of nonzero samples at full guest mixer
gain. LinuxHost provides 44.1/48 kHz mono/stereo S16 output. Recording is
unsupported. Use `tests/linux/oss-playback.c` to test the Linux API
independently of Wine. On Linux use the machine's normal backend and record
it with the measurement.

## i386 interpreter control

Use a separate Wine prefix for the WOW64 interpreter. Select wowbox64.dll
as the default value under HKLM\Software\Microsoft\Wow64\x86 and set
BOX64_DYNAREC=0. Run loadtest-i386.exe user32.dll on each host. Record the
DLL hash and source revision from the banner, the successful guest library
load and process exit. On LinuxHost also verify socket, worker and ntsync
cleanup. Keep the default prefix available for the FEX comparison.

## Windows Vulkan control

Use the same `tests/w-gfx/vktri.c` ARM64 PE on both hosts, installed as
`/home/aros/tools/reference-vktri.exe`. The `graphics` workload loads
the system Vulkan DLL, submits a draw and checks pixels and synchronization
across three device lifetimes. Qualify with `tools/wine-host-profile.py
check-graphics --device "EXPECTED DEVICE" HOST_LOG RC_FILE`. On Linux, add
`--linux` and supply raw Wine output and its numeric exit status.

For the Linux musl software reference, build Wine with `--with-vulkan`
against the target Vulkan loader and include the corresponding win32u Unix
module. Use a target LLVM/llvmpipe installation and record the ICD identity.
Link the Wine ELF launcher with `-Wl,-z,stack-size=2097152` for this musl
reference. The 2 MiB RW GNU_STACK reservation sets the default stack for
its native threads. LLVM 22.1.3 exhausted the smaller default during shader
compilation in both the direct Linux draw and Wine. AROS graphics qualification
requires the installed AGX device name and full LinuxHost rundown.
