# Linux system call path: original measurements and implementation plan

Historical proposal, 2026-11-10. The measurements and forecasts below describe
the original queued transport, not the deployed served-mode transport.
API38 `run_served` and LinuxHost `serve_call` implement same-task handling
(commits `b332b4e`, `3f5d16d`, `0ecadf5`), with a global handler lock and
pending-call retries. Native file operations also run on the calling task.
Use [service transport timing](../tests/linux/SERVICE-WAKE.md#syscall-transport-timing)
and the current session's configuration/profile for measurements. The remaining
lock splitting, ASID and kernel fast-path ideas below are proposals; their
forecast speedups are not measured results.

Measurements are from the Battle.net lab VM (`docs/BATTLENET.md`, E10 and
E11), two virtual CPUs, controller `3c96d4a`, kernel `d7a45f4fe5`.

## What was measured

One whole session of 46 minutes (launch, login page, a login, the client's
first minutes), from the controller's interval reports of `lab26`:

| | Count | Share |
|---|---|---|
| Linux system calls served | 26.2 million | 100% |
| reads and writes on pipes | 17.2 million | 66% |
| `ioctl` (NT synchronization) | 4.2 million | 16% |
| `clock_gettime`, `epoll_wait`, `getrusage` | 2.5 million | 10% |
| reads and writes on disk files | 0.16 million | 0.6% |
| page faults forwarded to the controller | 1.2 million | |
| kernel calls the controller made to serve all this (take, complete, wake) | 108 million | |

By process: the Wine server makes 49% of the calls, the main client process
23%, one renderer 15%, the Blizzard Agent 11%.

The controller's CPU was busy for the whole session. 26.2 million calls in
2,750 seconds is 9,500 calls a second, about 105 us of controller time per
call. During the load, guest code ran 5 to 9% of the time on the second CPU
and waited the rest.

## What it means

The number of calls is Wine's normal behaviour. A request from a program to
the Wine server is a write, an `epoll_wait`, a read, a reply, a read: five or
six system calls. The client makes about 1,100 such requests a second because
Chromium runs its internal messages over named pipes, which Wine implements
through its server. On Linux this is some 7,000 calls a second at under a
microsecond each, and nobody sees it.

Here a call costs a hundred times more, for one structural reason: **a call
is not served by the thread that makes it.** The thread queues a request and
parks; one controller thread, usually on another CPU, polls every address
space, takes the request, handles it, completes it and wakes the caller with
an interrupt. That is four kernel entries on the controller side, two or
three on the guest side, a cross-CPU wake, and a single queue for every
process of the session.

Everything fixed on 2026-11-10 (wake interrupt to one CPU, idle polling,
per-page TLB invalidation, channel and slot indexes) made each of those
steps cheaper. None of it removes the steps. No amount of such work brings a
launch from ten minutes to seconds.

The ten minutes also contain a functional defect that is separate from the
cost per call: the Blizzard Agent finds its installation invalid at every
start (`[tact] File Agent.exe has invalid residency`, after `Failed to get
drive information ... Error(50)`) and installs itself and the client again.
See "Defects to fix regardless" below.

## Target: the calling thread serves its own call

Every Linux thread already has its own native AROS task: the worker that
called `run_domain_stacks` and sits inside the kernel while the guest code
runs. The target is the model every hypervisor uses for its virtual CPUs:

1. The guest thread traps with its request.
2. The kernel leaves the domain and **returns to that same task's native
   code**, on the same CPU, with the request.
3. The native code, the Linux personality, handles the call under the locks
   it needs and re-enters the domain with the reply.
4. A call that must wait (an empty pipe, a futex, a child) blocks that native
   task on a native wait. Whoever makes the condition true signals it.

What disappears: the service queue, the polling loop over every address
space, the take/complete/wake calls (108 million in the session above), the
cross-CPU interrupt for every call, the retry scan of every blocked call on
every loop, and the single-thread bottleneck. Page faults take the same
path.

What stays: the personality's code for files, memory, processes, pipes,
sockets, epoll, futexes and NT synchronization. It moves from "one loop owns
all state" to "many threads share state under locks".

### Steps

Each step is measurable on its own with the interval report (us per call,
calls per second), `tools/vcpu-sample.py` (guest share of each CPU) and the
two launch times (DevTools up, login page ready).

| Step | Change | Where | Expected effect |
|---|---|---|---|
| 1 | Exit to the owner task and re-enter with the reply: one new exit reason for `run_domain_stacks`, one re-entry call. The kernel already keeps the native continuation of each thread. | aros-core kernel, small | none alone |
| 2 | The personality handles calls on the calling task, **one global lock** around every handler, released while a call waits. Blocking calls wait on native conditions per object (pipe, socket, futex word, NT object, child list) instead of the retry scan. | LinuxHost, large | no queue, no poll, no wake interrupt: a call costs two kernel entries plus the handler. Still one process at a time inside the lock. |
| 3 | Split the lock: per address space for memory calls, per object for pipes, sockets and NT synchronization, one for the file table. Raise the VM to six CPUs. | LinuxHost | processes run in parallel |
| 4 | Make the kernel entry itself cheap: address-space identifiers so that entering and leaving a domain no longer empties the TLB twice, and no full SIMD save on a call that does not need it. | aros-core kernel, touches the native M1 kernel too | the remaining cost per call falls to a few microseconds |
| 5 | Calls that need no kernel at all: `clock_gettime` read from the counter in the guest C library; `getrusage` and `sched_yield` answered by the kernel. | guest musl, kernel | 10% of calls gone |

Order of value: step 2 is where the factor is. Step 4 decides whether the
result is ten times or fifty times better than today.

Rough expectation, to be replaced by measurements: about 105 us per call
today; 5 to 10 us after step 2; 1 to 3 us after step 4. I have not measured
a single one of these targets.

### What is not decided

- **AROS C library from many tasks.** Today only the service loop calls
  `open`, `read`, `stat` of the AROS POSIX library. After step 2 every worker
  task does. Whether that library's descriptor table and current directory
  are shared between the tasks of one program, or per task, has to be read
  in its source before step 2 is designed. If they are per task, file calls
  go through a small set of dedicated tasks.
- **Lock order with the kernel.** The personality's locks and the kernel's
  domain coordinator must never be taken in opposite orders. The memory
  calls (reserve, commit, protect) are made while holding personality state.
- **Whether pipes and NT synchronization later move into the kernel.** After
  step 4 a call costs two kernel entries. If the profile then says that is
  still too much for the two hottest objects, they can be served inside the
  trap without leaving the kernel. Not before measuring.
- **The Wine server itself** stays single-threaded, as on Linux. If it
  becomes the limit after step 3, that is Wine's design and the answer is
  upstream's shared-memory work, not ours.

### What is given up

The present loop is simple to reason about: one thread, no locks. Step 2
replaces that with concurrent code, and concurrency defects in it will look
like application crashes. The crash record (below) and a controller that can
be compiled and tested on the Mac are the counterweight.

## Hosted PomAROS as an instrument

Examined on 2026-11-10. Facts:

- Hosted AROS is one macOS process and **one host thread**. Tasks are
  switched from signal handlers. It is not SMP and has one address space;
  `KrnSetProtection` is `mprotect`, global and never per task.
- None of the restricted-domain code is built for it. The generic kernel
  answers the API query with "not available", and LinuxHost stops there.
- Its documentation lists SMP and per-task protection as walls, with two
  routes sketched and not started.
- lldb attaches to it; code loaded by the AROS loader has no symbols in
  lldb. `sample` works through `aros-ctl diag`.

Running the Wine stack there needs separate address spaces inside a macOS
process. The only mechanism macOS offers for that is Hypervisor.framework,
with one host thread per virtual CPU, on a hosted kernel that has exactly
one thread. That is the SMP wall of the hosted product plus a second
implementation of the domain API. And the defects found on 2026-11-10 (TLB
invalidation, fault tickets, kernel lists, wake interrupts) live in the
native kernel's code, which the hosted product would not run.

Assessment: not worth doing for this problem. Two cheaper things give most
of what was hoped for:

- **The personality is ordinary C.** Its file, pipe, epoll, memory and
  process logic can be compiled as a macOS program against a stand-in for
  the domain API, the way the kernel's `*_host` tests compile the real
  kernel sources. That puts the code that step 2 makes concurrent under
  lldb, the sanitizers and Instruments. This is part of step 2.
- **The native kernel in QEMU** already offers the debugger stub and the
  sampler.

The target model above is the one a hosted product could implement later:
"run the guest until it traps, return to the calling thread" is exactly the
shape of a Hypervisor.framework virtual CPU. So step 1 should define the
exit and re-entry so that nothing in it assumes EL1. That keeps one domain
API for both kernels when the hosted product gets host threads.

## Defects to fix regardless

| Defect | State |
|---|---|
| The Agent reinstalls itself and the client at every start. Its log reports `invalid residency` for each installed file. `utimensat` was a no-op in the controller, so a program could never set a file's time; that is one candidate cause, written and not yet tested. The `Error(50)` on drive information is another. | cause not established |
| A read fault became a crash when another thread unmapped part of the same region meanwhile. | kernel fix `f9da99ef24`, running in `lab28`, not yet seen to hold through a login |
| The same partial unmap held every thread and copied up to 34,000 pages per 10 s. | controller change written (holes in place), not committed |
| Second crash: breakpoint exception `0x80000003` in `libcef`, after deliberate stops in a renderer and the network service. | not explained |
| No report when a program crashes. | written, not committed: the controller records the last exceptions, mapped files and native stacks; `bnet-lab.py up` turns the Wine debugger's dialog off so its report goes to the session log; `bnet-lab.py crash` writes one file per crash |
| The « @ » key of a French keyboard gives « \ »: Wine applies its US layout. | open |
| Nothing on the screen while a program starts. | open |
| FAT volume: files are limited to 4 GB and names are case-insensitive. Enough for the client, not for an installed game. | open; move the prefix to AFS+ before installing a game |
