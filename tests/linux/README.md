<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# LinuxHost regression probes

On a kernel reporting JIT mode NONE, `no-jit-mapping.c` checks that
anonymous mmap, fixed replacement and mprotect on an untouched page return
EACCES for a write/execute request. It verifies that both the existing data
and the write permission of the original mapping survive the refusal.

`service-contention.c` checks eight simultaneous syscall workers and reports
per-worker and aggregate duration; see [service transport timing](SERVICE-WAKE.md#syscall-transport-timing)
for comparison and full-retirement requirements.

`yield-accounting.c` and `served-yield-host/run.py` check served yield completion,
unsupported accounting and the scheduler boundary; see
[controller admission](SERVICE-WAKE.md#controller-lock-admission) for their scopes.

`python3 tests/linux/keymap-host.py --out FRESH_DIRECTORY` extracts the production
keyboard translator. It checks semantic letter shortcuts, suppression of pending
dead keys, modifier/error fallbacks and Latin-1 packets under ASan/UBSan. Its
keymap is modeled; physical input and the selected native layout require a guest
test in a local, unsent text field. The probe must await input delivery before
comparing the text, clear only its own text and avoid sending chat messages.

`native-compose-wake.c` is a bounded diagnostic that writes neutral input events
and reports their count. Build with the native AROS SDK and run synchronously
for2–30 seconds while an independent framebuffer probe observes presentation.
Require `COMPOSE_WAKE result=0` and a nonzero count before attributing any effect
to the wake stream. The utility changes the workload; it is not a shipping
presentation mechanism or an acceptance run.

`win-cef-roles.c` maps CEF process roles and selected thread names without
retaining full command lines; see [thread capture](THREAD-CONTEXT.md).

`statfs-host.py --out FRESH_DIRECTORY` checks the production disk-capacity
conversion with a modeled AROS64 provider, including negative/inconsistent
counters and overflow; the fixed-count mutant must fail. `statfs-capacity.c`
runs under LinuxHost to check path/descriptor capacity agreement, missing paths,
empty names, bad descriptors and inaccessible output storage. Require the actual
volume total/free comparison, root exit0 and complete native cleanup. This does
not qualify Windows capacity, virtual-namespace quotas or large-file operations.

`win-storage-readiness.c` reports Windows volume capacity and tests seeking and
reading EOF at3GiB in a delete-on-close empty file. It never writes data or
extends the file. Require zero final size and verified removal even on failure;
this does not qualify large writes, allocation, available capacity or recovery.

`file-provider.c` exercises the controller's file provider with two concurrent
workers sharing a descriptor, independent positional I/O, shared dup cursors,
EOF at3GiB, zero-length writes, zero-filled gaps, flush and reopen/readback.
It writes2049bytes and removes its fixture on success. Require its full PASS
marker, process exit0 and native controller cleanup under an external deadline.
It does not qualify data writes beyond2GiB or actual Wine/application behavior.

`win-install-snapshot.c` builds as an i386 Windows executable with llvm-mingw.
Given an output basename, it writes `.txt` guest-space/source metadata and an
`.agent.log` snapshot of at most256KiB from the newest Agent log, using Windows
share modes. Run in the bounded auxiliary slot; require result0 and both
closed output files. `tools/observe-bnet.py --install` reserves that slot,
submits snapshots and copies them to the host on subsequent samples. Keep the
logs private: they are original application diagnostics, not sanitized output.
This observes the Agent; it does not establish game-file durability or recovery.

`win-large-file.c` writes a disposable3GiB+1MiB file sequentially, flushes it,
closes/reopens it and verifies size plus selected complete1MiB blocks around
the2GiB and3GiB boundaries. Require the final PASS marker, removed1 and runner
exit0. The auxiliary runner supplies a180second bound. On forced termination,
inspect the logged fixture path and remove only that owned file. This verifies
selected readback, not every byte or survival of a power failure.

`fat-file-position.c` includes the production core FAT position helper. Build
on the host with `-I../aros-core/rom/filesys/fat` and ASan/UBSan. Its128-bit
oracle checks signed64-bit offset extremes, the2GiB/4GiB boundaries, invalid
origins and unchanged output on failure. This is arithmetic evidence, separate
from the actual native packet and Wine file-I/O runs.

The [clock counter gate](CLOCK-COUNTER.md) checks Native syscall bounds,
clock aliases, signals, fork/exec and dynamic TLS before Wine timing integration.

`fd-limits.c` checks 1600 simultaneous eventfds, sparse descriptors through
12288, shared eventfd state, high-fd stat/readlink/directory/openat, soft-limit
reduction and restoration, parent/child exec inheritance and CLOEXEC cleanup.
Build statically with musl and run under LinuxHost. Require the complete
FD_LIMITS PASS marker, parent/child exit0 and drained controller resources.
The [sanitized HOST fixture](fdtable_host) exercises the production table's
allocation failures and reference ownership separately. The default soft limit
is4096 and the hard ceiling1048576; storage grows on demand. NTSync and actual
application execution require their separate integration checks.

`unix-roundtrip.c` verifies12824-byte request/reply exchanges through pipes and
Unix stream sockets between real parent/child processes, with complete byte
comparison, bounded receive polls and checked child completion. Run the identical
binary with LinuxHost's default affinity and explicit --smp; retain Native exit0
and both mode records. Its timings describe this small IPC workload, not Wine
API latency or general SMP qualification.

`unix-shared-buffer.c` exercises the descriptor lifetime used by Vulkan
clients. A Unix stream carries a memory file and an eventfd to a child
using individual SCM_RIGHTS messages. Both processes map the same 16 KiB
buffer, close their descriptors and verify each other's writes across all
4096 words. Build statically with musl, then run the same binary on Linux
and under LinuxHost. Require `UNIX_SHARED_BUFFER PASS words=4096` and exit 0.
This fixture exercises the shared-memory transport. The device-memory path
also requires a mapping of the DMA-BUF's original backing pages.

The [Linux NTSync bridge](NTSYNC.md) supplies Wine's NT synchronization ioctl
contract. Its Native parent/child workload and independent sanitized HOST checks
qualify mechanism behavior separately from Windows/Qt/application integration.

`win-visible-message-wait.c` creates a visible220×120 test window and polls
its emptied message queue with zero-duration waits, including alertable waits.
An independent15second worker terminates a stuck process. Keep external mouse
and keyboard input quiet during this gate. Require all15 recorded samples to be
WAIT_TIMEOUT258, the complete phase2/sample4 record, and runner exit0; an exit
code alone does not establish correct results. Output is
`C:\\cef-probe\\visible-zero-wait.txt`. The initial WaitForSingleObject phase
separates general waits from message-queue polling. This is a Windows driver
mechanism check; Qt and real client behavior have their own requirements.

`win-sync-objects.c` checks public Windows wait-all, semaphore consumption,
recursive and abandoned mutex ownership, APC delivery through an alertable wait,
and a waitable timer. Build as ARM64 and x86 with llvm-mingw and require the full
SYNC_OBJECTS PASS marker plus each runner exit0. Its warm100 timing uses GTC;
separate clock resolution and startup costs from behavior acceptance.

`win-periodic-timer.c` builds for ARM64 or x86 with the pinned llvm-mingw
compiler (`-std=gnu11 -O2 -static -lwinmm`). Its `mm`, `queue` and `waitable`
modes each require five16ms notifications within a4second wait bound, followed
by cleanup and exit0. Preserve the per-mode result file and independent runner
exit. Qualify each architecture and mode separately. It tests Windows delivery,
not Qt or CEF scheduling. See the [Qt diagnostic](QT-QUICK-INPUT.md) for QML
periodic delivery and the independent Qt elapsed-clock check.

`win-thread-sample.c` captures i386 thread contexts and module-relative stack
address candidates; see [thread inspection](THREAD-CONTEXT.md) for suspension,
completion and interpretation limits.

`served-lock-host/run.py` exercises controller admission, first-task priority and
delegated job progress with extracted production functions; see
[service waits](SERVICE-WAKE.md#controller-lock-admission) for host/native scope.

`win-client-modules.c` locates the running Battle.net process, enumerates the actual
Battle.net/CEF modules and uses ReadProcessMemory to verify the client’s MZ
header. Require successful module/read fields and runner exit0; this is an
inspection capability check, not client UI acceptance.

`process-vm.c` checks process_vm_readv/writev between real parent/child address
spaces, scatter vectors, byte patterns, page-boundary partial copies, read-only
and inaccessible pages, invalid flags/counts and absent peers. The child checks
the written data independently. Pipe readiness and child completion have15second
bounds. Require PROCESS_VM PASS, child and parent exit0 and controller status0.
This is a Linux mechanism gate; Windows ReadProcessMemory and actual application
behavior require their own runs. The [HOST helper checks](process_vm_host)
exercise the production syscall handler with modeled address spaces.

`random-provider` checks getrandom and both random devices, invalid flags,
read-only-buffer refusal and distinct parent/child results. Require PASS and
exit0; these checks do not establish entropy quality by statistical testing.
LinuxHost now uses AROS entropy.resource instead of its provisional xorshift.
For VM authentication runs, prepare a fresh seed with
`python3 tools/prepare-linux-entropy.py --control CONTROL_SOCKET` and pass the
printed native path as `LinuxHost --entropy-seed PATH ...`. The tool obtains64
bytes from the host OS CSPRNG and removes its temporary host file. LinuxHost
requires exactly64 bytes, deletes the guest file, then mixes it into the native
resource before starting any guest code. Never retain a seed in a VM reference
or reuse it after restoring a snapshot. Missing/invalid seeds abort startup.

`path-cache` checks disk namespace invalidation and deep lookups during unrelated
renames; see [the procedure](PATH-CACHE.md).

The [Native open-log reader](NATIVE-LOG-COPY.md) binds private FD headers to the
selected SDK and records a live file snapshot with restored cursor.

`sigalt-demand` and `populate` check alternate signal-stack admission and
nonmutating population/protection of anonymous and private/shared file pages;
see [the procedure](SIGALT-DEMAND.md).

`clone-demand` checks first-use demand faults before a fresh clone child's first
syscall, inherited TLS and posix_spawn; see [the procedure](CLONE-DEMAND.md).

`anon-demand` checks small anonymous demand-zero mappings, syscall buffer copies,
protection, fork isolation and partial unmap. Its `--populate` control and initial
hold support independent residency measurements; see [the procedure](ANON-DEMAND.md).

`fork-protection` checks inherited private bytes, independent child writes,
read-only pages across state-block boundaries and a writable hole, and execution
of an inherited RX page. Parent and child must both catch forbidden writes.
The original musl fork trampoline fails in the child because its copied TLS
registration flag suppresses callback installation in the new kernel thread.
Build after applying the musl transport patch; require the final PASS and exit0.
Its printed fork/wait time is a small probe, not a Battle.net startup benchmark.

`winhttp-https.c` is a Windows x86 diagnostic for the Wine side of this bridge.
Build it with the pinned LLVM-MinGW `i686-w64-mingw32-clang`, using
`-O2 -ffreestanding -fno-builtin -nostdlib -Wl,-e,_mainCRTStartup
-Wl,--subsystem,console -lwinhttp -lkernel32`. Run the resulting PE through
`LinuxHost -- /usr/bin/wine /home/aros/winhttp-https.exe`. It makes a bounded
WinHTTP GET to Blizzard's public maintenance endpoint with normal certificate
validation. `WINHTTPS HTTP 200` plus process exit0 is the expected diagnostic
result; failures identify the stage and Windows error. It is a live-network
probe, not an offline regression or Battle.net login acceptance.

Build using the project's musl compiler (which carries AROS mailbox syscalls):

```sh
mkdir -p ../Build/w-linux-regressions
for test in shared-file mmap-layout io-memory-bench unlink-open pending-io-bench tcp-readiness unaligned-acquire release-bench epoll-lifetime shared-fsync shared-alias waiting-domain rename-shared-write; do
    ../Build/w-unix-musl/bin/musl-clang -O2 -static -pthread \
        tests/linux/$test.c -o ../Build/w-linux-regressions/$test
done
```

Use an isolated, locked QEMU profile and transfer the executables through its
control agent. Run with LinuxHost; these are Linux programs, not native AROS
executables. `shared-file` and `io-memory-bench` require a disposable disk file
path as their sole argument, for example `/home/aros/regression.tmp`.
`mmap-layout` takes no arguments. Exit zero plus the final PASS line is success.

The shared-file probe checks nonzero file contents at first mapping, then
persistence after sync/unmap/reopen, for read-only and writable shared views.
The layout probe checks the allocator's top-down placement across holes.
The benchmark verifies file contents and measures clock calls before and after
2048 small mappings; it does not measure whole-application performance.

`unlink-open` takes a new disposable directory path. It removes an open,
mapped file and its parent directory, recreates both, then checks the old
handles and mapping remain valid without modifying the replacement file.

`pending-io-bench` leaves 48 threads blocked on distinct pipes while the main
thread exchanges 20,000 bytes through another pipe. It verifies every byte and
joins every reader. Compare the same controller with and without `--no-profile`
to measure diagnostic clock overhead; application throughput is a separate
measurement. `--host-log VMWORK0:unique-host.log` isolates controller diagnostics
when a probe runs alongside an application. Use a distinct `--log` as well.

With argument `futex`, the same benchmark blocks its workers on 48 futexes.
It checks timeout expiration, wakes half directly, requeues the other half to
one address and wakes them there, then joins all workers. This exercises the
retry filter that ignores unrelated I/O while a futex has not been woken and
its deadline has not expired.

The pipe mode wakes half its readers with data and the other half by closing
their last writer, verifying EOF propagation through the pending-read filter.

`waiting-domain` checks spawn/exec through a borrowed address space, fork/wait,
timer expiry, delivery of a signal to a blocked pipe reader and thread join.
It exercises polling suppression while every thread in a domain awaits a reply.

`rename-shared-write` maps a 128 KiB file, opens a read-only alias, renames it,
then checks mapped synchronization, descriptor writes and persisted bytes.
Reopening the read-only alias first must not remove the writer's native lock.

`tcp-readiness-server.py` serves a bounded local one-MiB stream in small bursts.
Start it on the host, then run `tcp-readiness 10.0.2.2 18862` in the QEMU guest.
The probe verifies every byte, EOF and completion within ten seconds. This
exercises poll registration between native readiness samples: a missed wake
otherwise leaves buffered input waiting for a poll deadline. Run a fresh server
for each controller comparison; the timing limit is a local regression gate,
not an Internet throughput requirement.

`unaligned-acquire` checks LDAR/STLR across 16-byte boundaries on LSE2 CPUs,
requiring no signal and correct loaded/stored bytes. It validates the kernel's
non-aligned acquire/release policy; CPUs without LSE2 report SKIP. The probe
uses the restricted domain's emulated ID register read.

`release-bench` verifies a 16 MiB anonymous allocation, times its release,
then checks zero-filled reuse and a read/write protection roundtrip. Compare
the same controller across kernels to measure SMP page-release overhead.

`epoll-lifetime` keeps a watched pipe alive through a duplicate descriptor,
then closes its last reference and reuses descriptor/object storage. It checks
that the duplicate retains notifications and closed files leave no stale events.

`shared-fsync PATH` changes two mapped bytes, calls fsync, then keeps its mapping
open for a 30-second observation window. Native AROS refuses a second open of
that live file; stop the isolated VM during the window and read the stopped
disk with mtools. Require 4096 bytes, byte 31 = 0xa7 and byte 4095 = 0x5a.
A read through the same LinuxHost only exercises the mapping overlay and cannot
prove persistence. The abrupt-stop test needs a disposable profile without an
installer running; it deliberately omits normal unmap/process cleanup.

`shared-alias` exercises overlapping non-executable disk mappings, a read-only
alias, inherited mappings across fork, descriptor writes, partial replacement
with anonymous memory, disk writeback and truncate/regrow through both ftruncate
and a second O_TRUNC open. It uses and removes /home/aros/shared-alias.bin.

`lazy-file-read PATH` reserves a low-address lazy region, takes a CPU demand
fault, reads an 80 MiB file in one pread and verifies its final marker and zero
bytes. It requires EFAULT for copies into inaccessible/read-only pages and a
SIGSEGV for a CPU write to a read-only page, then restores write access.

`mmap-live-split` keeps a worker writing both ends of an anonymous mapping while
another thread unmaps four interior pages. It checks worker join, retained
values and process exit. This detects transient removal of retained pages
while the controller rebuilds a partially released kernel reservation.

`counter-clock` measures2000 ordinary monotonic-clock calls and2000 direct
AArch64 virtual-counter reads, and samples32 brackets relating the two clocks.
Build it statically with the same musl compiler. SIGILL produces an explicit
unavailable result. Exit0 means measurement completed; it does not install or
qualify a clock fast path. Compare with the controller load recorded, since
scheduling and syscall transport are included in the ordinary-call measurement.

`win-log-tail.c` reads a live application's log through Windows sharing rules
and closes a bounded64KiB snapshot for Native transfer. Build and auxiliary-run
instructions: [persistent Windows runner](WIN-PROBE-RUNNER.md).

`directory-snapshot.c` checks complete disk getdents64 results with a file kept
open for writing, exact entry names/types, encoded names, a directory and a
symbolic link, then closes handles and removes its fixture. Its default mode
also enumerates the installed Battle.net library directory50 times; compare
unchanged inputs/controllers before claiming a speedup. `--fixture-only` omits
that installation-dependent scan for a small isolated Native filesystem gate.
The bridge uses DOS ExAll for grouped names/types and propagates enumeration
errors instead of accepting a truncated directory. A filesystem must enumerate
metadata without acquiring a conflicting data lock on an open child.

The [directory snapshot HOST check](directory_snapshot_host/README.md) exercises
the actual bulk helper's final batches, malformed inputs and cleanup, separately
from Native disk enumeration.

The directory probe starts with a small getdents64 buffer and grows it after the
defined EINVAL response when the next entry requires a larger record.

`win-message-pump.c` checks cross-thread PostMessage and SetTimer wakeups on a
message-only window. Build with the pinned ARM64 and i686 llvm-mingw compilers,
`-O2 -Wall -Wextra -Werror -static`, and require MESSAGE_PUMP posted=1 timer=1
result=0 plus runner exit0. Each expected wake has a five-second bound;
unrelated queued messages are dispatched while waiting. It does not drive CEF.
