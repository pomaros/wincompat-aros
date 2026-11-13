<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# What a file call costs on AROS, and what was changed

A program on AROS reaches a file system by messages: each operation is a
DOS packet sent to the handler's task and answered by it, two task switches.
The launch of a large program is mostly such calls
([REFERENCE-MEASUREMENTS.md](REFERENCE-MEASUREMENTS.md)). This page records
what each layer cost on 2026-11-12, what was changed, and how to measure it
again. Every change is in the system (C library, DOS packets, scheduler, the
handlers), not in a program.

## Tools

| Tool | Says |
|---|---|
| `tests/linux/sysbench.c` (guest `/bench/sysbench CALLS DIR`) | ns per Linux system call under LinuxHost |
| `tests/native/dosbench.c FILE [COUNT [NAME]]` | ns per DOS and POSIX call from a native program, and per exec primitive |
| `tests/native/afsinfo.c PATH` | an AFS+ handler's calls, device reads, cache size, hits and misses |
| `tools/sched-trace.py KERNEL` | the scheduler's last 1024 decisions, read from the running VM |
| `tools/module-sample.py MODULE` | where vCPU samples fall inside a disk-loaded module |
| `tools/vcpu-sample.py KERNEL` | share of idle, kernel, native and guest time per CPU |
| `../afsplus/crates/afsplus-aros-ffi/tests/zz_hotpaths.rs` | ns and cached block reads per AFS+ library call, on the Mac |
| `tests/linux/iostress.c` (guest `/bench/iostress DIR SECONDS`) | whether transfers from several threads and processes read what was written, with truncations and kills; run 150 s or more |
| `tests/linux/holes.c` (guest `/bench/holes DIR`) | whether a shortened and regrown file reads as zeros where nothing was written |
| `../afsplus/crates/afsplus-aros-ffi/tests/random_io.rs` | the same transfers against the AFS+ library with a model of every block, on a new volume or a copy of an existing one (`RANDOM_IO_IMAGE`) |

Lab helpers (not versioned, `Build/w-gdb-lab`): `bench.sh TAG ROOT CALLS DIR`
runs sysbench under LinuxHost rooted at `ROOT`, with `SPIN=SECONDS` while two
compute-bound threads keep both CPUs busy; `dosbench.sh TAG VOLUME [COUNT]`.

Modules are rebuilt for the lab one at a time and proved against the SDK
first: `tools/build-module-delta.py posixc|fat`, `tools/build-exec-delta.py`,
`tools/build-restricted-domain-kernel.py`, installed with
`tools/install-lab-kernel.py DIR [--keep-kernel] [--component NAME=FILE]`.

The development Mac has four performance cores. A test suite running on it
doubles every figure of the VM: check `getpid` (1.4 us when the Mac is
quiet) before trusting a run.

## Packets per call

| Call (C library) | Before | Now | How |
|---|---|---|---|
| `stat` of an absolute name | about 30 | 1 | `ACTION_EXAMINE_NAME64`; `st_ino` from the handler's object key |
| `fstat` | about 30 | 1 | object key; block size remembered per handler |
| `pread`, `pwrite` | 5 | 1 | `ACTION_READ_AT64`, `ACTION_WRITE_AT64` |
| `open` for reading, existing file | 6, two walks of the path | 1 | open first, examine only when refused |

`stat` built `st_ino` by hashing the object's full name, which it obtained
with one `ParentDir` and one `Examine` per path component, and asked the
volume for its block size on every call. A handler now says which object an
examine describes: `fib_ObjectKey`, announced by `FIBEXTF_OBJECTKEY` in
`fib_ActExtFlags` (`dos/dos.h`). `fib_DiskKey` cannot carry it: handlers
keep the position of a directory scan there. `st_dev` is the handler's
message port, which a lock, a file handle and a name all lead to.

The new packets are in `dos/dos64.h`. A handler that does not know one
answers `ERROR_ACTION_NOT_KNOWN`; the C library remembers it and uses the
old sequence. FAT and AFS+ implement them.

## The wait under load

With both CPUs computing, one packet took 4 ms, on any handler. The
scheduler trace showed it: `Signal()` called `Reschedule()` when the task it
woke had a higher priority than the caller. `Reschedule()` is a task giving
up the CPU and marks its quantum as over, so the caller, preempted by the
handler it had just signalled, was queued behind every task of its own
priority, a quantum each, and got its answer when they had run.

A wake-up now only asks the scheduler to look again (`signal_Preempt`,
`rom/exec/signal.c`), and a task that loses the CPU to a higher priority
goes back to the head of its priority unless its quantum is over
(`core_Switch`, `arch/aarch64-native/kernel/kernel_scheduler.c`).

| With two compute-bound threads | Before | Now |
|---|---|---|
| packet round trip, FAT, native program | 4.0 ms | 28 us |
| packet round trip, AFS+, native program | 3.8 ms | 42 us |
| `pread` 4 KiB on AFS+ under LinuxHost | 7.2 ms (five packets) | 17 us |

The last line was measured while the Mac was itself overloaded.

## Inside the AFS+ handler

From a native program, nothing else running (`dosbench`):

| | FAT | AFS+ before | AFS+ with the small-block heap |
|---|---|---|---|
| empty packet round trip | 5.4 us | 8.5 us | |
| Examine | 5.4 us | 22 us | 17.7 us |
| Lock through eight directories + UnLock | 94 us | 185 us | 146 us |
| pread 4 KiB | 7.4 us | 15.4 us | 14.2 us |
| ExAll, 793 entries | 4.6 ms | 10.8 ms | 8.8 ms |

Two causes were measured in the handler:

- Every Rust allocation was an exec `AllocMem`, every drop a `FreeMem`:
  0.4 us a pair, about thirty pairs for one Examine. Blocks up to 2 KiB now
  come from lists the handler keeps (`native/aros/afsplus_smallheap.h`).
- An operation reads many blocks from the cache, 21 for that Examine (deep
  object map, a separate comment lookup), and each read copies 4 KiB and
  revalidates a node that was validated when it was decoded. On the Mac the
  same calls take 0.75 us and 12 us for the eight-directory path; in the VM
  a cached block read costs about three times as much. This is being
  reduced in the library; `zz_hotpaths` counts the reads per call.

FAT's own cost is the linear scan of a directory: 94 us for a name in the
middle of 793 entries.

## What exec's primitives cost

A native task runs in user mode on this port. Masking interrupts, restoring
them and asking whether the caller is in supervisor mode were each a system
call (`arch/aarch64-apple/kernel/runtime.c`), and `Disable()` and `Enable()`
are inside almost every primitive. A spin lock also executed `wfe` on every
acquisition and `dsb` and `sev` on every release. Now a native task masks
interrupts with the instruction itself (`SCTLR_EL1.UMA`, withdrawn whenever
the kernel returns under a restricted domain's translation root), the
supervisor test reads no kernel state, and a free spin lock is taken and
released without waiting or waking anybody.

| Pair, ns | Before | Now |
|---|---|---|
| Forbid, Permit | 100 | 13 |
| Disable, Enable | about 300 | 14 |
| ObtainSemaphore, ReleaseSemaphore | 415 | 48 |
| AllocMem, FreeMem | 410 | 67 |
| Signal to self, Wait | 600 | 54 |
| malloc, free (stdc.library) | 1 600 | 220 |
| empty packet round trip, FAT | 5 400 | 853 |

A Linux process must not reach the interrupt masks: `tests/linux/daif-denied.c`
tries on every way into a domain (at once, after a system call, after
another thread ran, in a signal handler, after a preemption, in a new
thread); 72 probes, none got through.

## The AFS+ library

Measured on the Mac by `zz_hotpaths` and `zz_dataio`
(`../afsplus/crates/afsplus-aros-ffi/tests`), then in the lab:

| | Before | Now |
|---|---|---|
| find a file through eight directories | 12.3 us, 93 block reads | 2.2 us, none |
| information of a file | 750 ns, 7 block reads | 91 ns, none |
| one entry of a directory listing | | 0.4 us |
| sequential read in 64 KiB calls | one device request per 4 KiB | one per call |
| device requests in a Battle.net launch | 1 100 000 | 43 000 |

Decoded index nodes, object records and directory lookups stay in memory
with the cached block they came from, file data no longer evicts them, a
contiguous run is read in one device request, small sequential reads are
read ahead, and the handler no longer reads the clock after a packet that
changed nothing.

## State

AFS+ volume, under LinuxHost, the Mac quiet, 2026-11-13:

| | Start | Now | Goal |
|---|---|---|---|
| stat of a file, first access | 505 us | 7.7 to 8.8 us | 20 us |
| pread 4 KiB | 47 us | 2.0 us | 10 us |
| pread 4 KiB, both CPUs busy | 7 200 us | 2.1 us | 100 us |
| list system32 | 3 503 us | 49 to 57 us | 300 us |
| open, read 4 KiB, close, first access | 1 160 us | 24 us | |
| Battle.net login page, same starting state as Linux | 182 s | 23.5 to 25.8 s, one of fourteen at 30.1 s | 30 s |

The same launch takes 14.0 to 16.2 s on Linux, measured the same day. The
listing figure is the bench's line of 25 listings once the directory has
been read since the boot; the very first listing of a boot, every object
record read from the disk, takes 124 ms (4.9 ms on that line). No other
line of the bench is slower than at the start (median of three runs, every
line at 0.82 of its first figure or less, the C library's clock equal).
After the launches, 300 s of `iostress` and as many stops of the VM, the
checker finds the volume clean.

The figures are those of LinuxHost `fbab675` with the AFS+ handler of
afsplus `e0d4eed`, kernel and Exec as in the sections below.

What a launch still spends in the controller (16 s of handler time, 27 us
of waiting for its lock per call): mprotect 46 us each (62 000 calls),
write 19 us, getdents64 54 us, close 38 us, pread64 82 us. The rest is the
translated program itself and the network.

Where the CPUs are during a launch (`tools/vcpu-sample.py`, 900 samples):
the first CPU is never idle, 47% in the kernel, 27% in the controller, 23%
in the program; the second is idle 46% of the time, 35% in the kernel, 10%
in the program. The kernel's time is exception entry, inter-processor
interrupts (`AROSAppleSMPHandleIPI`, `AROSGICSendIPI`), the memory
rendezvous (`memory_participate`), the invalidation of a native page's
alias in every domain (`r_alias_invalidate`, `r_clean`: one broadcast TLB
invalidation per domain and per page) and clock reads at every dispatch
(`AROSAppleSMPTimeUS`). A change of memory protection by the program
(56 000 `mprotect` calls, 56 us each) stops the other CPU each time. The
first step is done: the alias of a native page is invalidated once for all
domains instead of once per domain, and mprotect left the top of the
controller's profile. The launch did not get shorter (38.8 to 41.4 s): its
milestones are DevTools at 14 s, first page at 21 to 28 s, login page at
39 to 41 s, against 6, 10 and 13 to 17 s on Linux, a factor of 2.5 in
every phase. What remains is the share of the CPUs the program gets: stop
only a CPU that runs the address space concerned, give each domain an
ASID instead of emptying the TLB at every switch, and spread the
program's threads over both CPUs.

Second step: a CPU with nothing to run no longer takes part in the memory
rendezvous (it parks, the owner claims it instead of interrupting it). A
change of protection of one page went from 12.6 to 4.2 us, the rendezvous
left the profile, and eight launches gave 34.1, 34.5, 35.1, 37.2, 38.0,
38.4, 38.7 and 38.7 s. A ninth showed its first page and never completed
the login page; the same had happened once before this change, and is not
explained.

No regression on the other lines of the bench (median of three runs
against the first AFS+ run, same controller, `--no-profile`): every line is
equal or better except getrusage, 1 454 ns against 1 303, a call the
controller refuses at once and which costs what getpid costs (1 456); its
earlier runs ranged from 1 279 to 1 512.

Linux measured again the same day, three launches: 16.1, 14.4, 14.2 s.

What the profile shows now, first CPU: kernel 40% (exception entry and
return, task switches), controller 32% (among it `retry_pending`, the
rescan of every blocked call after each change, 5% of the CPU), program
26%. The largest known cost is not in a sample: the kernel empties the
whole TLB at every switch between the native root and a domain's root
(`runtime_vectors.S`, "ASID zero first implementation"), twice per system
call of the program, 2.9 million calls in a launch, and under a
hypervisor every refill is a two-stage walk. Giving each domain an ASID
needs the native mappings to be non-global, from the stage-two loader on,
or a native translation would be usable inside a domain.

Third step: each restricted domain has its own ASID and no translation
is global any more (set by the stage-two loader, so nothing changes while
translation is live); the two TLB flushes per system call are gone. An
empty call went from 1 450 to 430 ns, a pipe round trip from 3.6 to 1.2 us,
a positional read on AFS+ from 3.7 to 2.0 us, first-access stat to 7.4 us.
Isolation is tested by three guest programs (`tests/linux/isolation-*.c`,
run by `Build/w-isolation-tests/suite.sh`): 184 704 probes of native
memory, two processes with different pages at the same address for three
minutes with fork churn, accesses racing unmap and mprotect on the other
CPU; no failure, before and after, nor in `daif-denied`.

Launches after it, login page: 29.4, 29.7, 25.9 s, then series between 27
and 40 s (median about 32). They vary by ten seconds from one run to the
next with the same binaries, and about one in six stops for good: a Wine
thread that holds the loader lock waits for an ntsync object that never
comes, while the process it has just created waits too. The controller's
audit of blocked calls does not prevent it and makes launches slower.
Two things were tried and withdrawn: offering every ready task to an idle
CPU (a caller then migrates at each packet: a positional read went from 2
to 8.6 us), and offering only when the running task computes (no gain
within the spread). The goal of three launches under 30 s in a row is not
reached; what stands in the way is that spread and that stall.

### The same starting state for every launch

The spread and the stall had one cause, and it was in the measurement. The
AFS+ volume kept what the previous launches had left, while the Linux
reference starts each launch from the same tree. Depending on that state
the Battle.net agent either serves at once or updates itself first
(Agent.9852 starts Agent.9873, an installer and a console); Linux always
takes the second path, and the stall happens in it. `Build/w-gdb-lab/fresh.sh`
now restores the volume from a golden image (a copy-on-write clone,
`cp -c`, taken with the VM stopped) before each launch. From the same
state, six launches: 34.0, 36.3, 35.0, 33.4, 34.3, 35.0 s, DevTools at
13.3 s every time, no stall. Linux, same path: 14.2 to 16.1 s.

That is the figure to compare: about 34.5 s against the goal of 30. The
earlier launches under 30 s took the short path and do not count.

Tried from that state, each a general change, none shortens the launch
beyond the 3 s spread, and none is kept: the read-ahead window and the
shared directory listings (33.3 to 40.0 s), waiting longer before a lock
waiter yields, yielding less often, and putting lock waiters to sleep
(37.0 to 38.6 s: the lock stands free while the one woken waits for a
CPU).

Where the time is, from first page (17 s) to login page (34 s; 4 s on
Linux): both CPUs busy, half of each in the kernel, the program itself at
20%. The scheduler trace shows a CPU making 2.7 million task switches a
second there: threads waiting for the controller's one lock pass the CPU
around. The lock is held 17 s in all (directory listings 3.2 s, file
writes 2.9 s, closes 2.2 s) and calls wait 74 s for it in total; the Wine
server alone makes half of the 3.2 million calls. What would close the gap
is in the controller's structure: not holding the lock across file
transfers, and waking the calls that wait on an object instead of
retrying every blocked call after each change.

### Transfers outside the lock

A file transfer is a packet to the file system and its answer, and the
controller held its lock across it. A positional or sequential read or
write of a disk file now leaves the lock for the native call
(`disk_transfer` in `fs.c`, `host_io_leave` and `host_io_enter` in
`host.c`): the buffer is the calling thread's own, the file is held across
the call, and what the controller knows of the file is read before and
updated after, under the lock. Appends and writes beyond the end keep the
lock. Shared directory listings are on by default (`--no-dircache`): with
transfers out of the lock they were the first thing left under it. The
read-ahead window stays off (`--readahead`); it showed no gain.

Login page from the same starting state: 33.4 to 36.3 s before, 25.1 to
32.7 s with the transfers outside the lock, and with the listings too
fourteen launches in two series: 24.8, 25.1, 24.7, 23.8, 23.5, 24.4, 24.7,
30.1, 24.9, 24.4 s, then 23.9, 25.0, 25.2, 25.8 s with the last AFS+
handler. None stalled. The stall of one launch in six seen before is not
explained; it has not come back in these fourteen.

`tests/linux/iostress.c` is the test of this change: six threads in each of
two processes transfer on shared files while they are truncated, grown,
opened and closed, and one process is killed in every round.
`tests/linux/holes.c` checks what a shortened and regrown file holds. Both
pass on FAT and on AFS+, 300 s of `iostress` each.

### What the stress test found in AFS+

On AFS+ `iostress` read another file's block, in the 29th round of every
run. Three defects of the file system, fixed there (`../afsplus`, ADR-121,
amendments of 2026-11-13):

- A delayed mount returned superseded blocks in idle time only. Written
  without a pause, the volume filled its reclaim queue in two minutes; the
  commit of the next window was refused and the window was abandoned with
  every file created in it. A commit now returns blocks too when the queue
  grows.
- The files created after that loss were given the object identifiers of
  the lost ones, and the handles still open on those read and wrote the new
  files. A lost window now keeps its identifiers.
- A listing of a directory just written to committed the window first, a
  checkpoint and a device flush of 5 to 11 ms. That was the fixed cost of
  the bench's listing line (224 to 460 us on it). The directory is now
  listed through the window.

How it was found: a model test against the library on the Mac
(`afsplus-aros-ffi/tests/random_io.rs`) passed, so the handler was built
with a journal of its packets, printed at the first name found on two
objects; the journal showed `ACTION_SET_FILE_SIZE64` answering error 100
and every later read answering "object not found"; a handler that printed
the error the library swallowed named it, "reclaim backlog exceeds
prototype capacity"; the model test, asked for commits the way a handler
that is never idle asks, then reproduced it on a copy of the lab's volume.

One trap on the way: a reference controller built the evening before
(`w-linux-host-ref1`) corrupted the system's memory lists under this test.
The committed controller does not; an old build is not a reference.
