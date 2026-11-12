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

| Pair | ns |
|---|---|
| Forbid, Permit | 100 |
| ObtainSemaphore, ReleaseSemaphore | 415 |
| AllocMem, FreeMem | 410 |
| Signal to self, Wait | 600 |
| malloc, free (stdc.library) | 1 600 |

A native task runs in user mode on this port, and masking interrupts,
restoring them and asking whether the caller is in supervisor mode are each
a system call (`arch/aarch64-apple/kernel/runtime.c`). `Disable()` and
`Enable()` are inside almost every primitive. A spin lock also executes
`dsb` and `sev` on every release. An empty packet round trip is 5.4 us where
a pipe round trip on Linux is 0.3 us; this is the next cost to remove.

## State and next steps

On an AFS+ volume, under LinuxHost, the Mac not quiet (figures to be taken
again):

| | Start | Now | Goal |
|---|---|---|---|
| stat of a file, first access | 505 us | 150 us | 20 us |
| pread 4 KiB | 47 us | 13 us | 10 us |
| pread 4 KiB, both CPUs busy | 7 200 us | 17 us | 100 us |
| list system32 | 3 503 us | 620 us | 300 us |

1. The number of cached block reads per AFS+ operation, and the handler
   loop's clock read after every packet.
2. System calls inside `Disable()` and `Enable()`.
3. LinuxHost's single lock and its own use of `malloc`.
