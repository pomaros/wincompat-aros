<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Battle.net on AROS: status and working method

This page is the single place for the current state of the Battle.net work.
It stays under two screens. History lives in the [journal](../NOTES.md) and in
Git; this page is rewritten, not appended to.

## Goal

Battle.net must remain stable and responsive in its authenticated main window.
John has completed sign-in; Diablo IV's Install button is available. Do not
start the game download until client stability, storage and failure evidence
are qualified. A visible Install button is not installation readiness.

## Acceptance check

`tools/bnet-lab.py accept` is only the earlier login smoke test. It checks:

- `requestAnimationFrame` runs at 10 callbacks per second or more;
- four characters typed on the QEMU USB keyboard arrive in the account field.

Current acceptance also needs 30 minutes of responsive authenticated use,
navigation and input, repeatable launches and a warm test loop under 3 minutes.
The requested 30 displayed frames/s needs presentation measurement;
requestAnimationFrame callback counts alone do not establish it.
`observe-bnet.py` retains screenshots, responses, thread failures and Wine
protocol errors, but its
completion is not an acceptance verdict. Missing targets or an empty page are
not a pass. Retain kernel/controller identities and logs before restarting a
failed session so an interrupted installation can be diagnosed.

## Working method

1. One hypothesis, one experiment, one line in the table below. The line says
   what was changed, what was measured and the result.
2. A/B before archaeology: when a build worked and the next does not, swap the
   changed components back one at a time before reading Chromium internals.
3. Reproduce in the standalone CEF probe (`tests/linux/cef-browser.c`) when the
   real client is too slow to iterate on. Do not write a new launcher for it.
4. A vendor binary is never patched to make a symptom go away without a plan to
   find the cause in our layer: the same binary runs unpatched on Windows and on
   Wine/Linux.
5. Commits carry code and the updated table. Evidence stays in the run
   directory `Build/w-bnet-lab/<session>/` (`journal.jsonl`, screenshots).

## Running the lab

For an isolated run, set `BNET_PROFILE` to its profile directory and `BNET_LAB`
to its log directory. The launcher holds `profile.lock` for the complete VM
lifetime and checks process ownership before stopping anything. A failed guest
volume flush retains the VM for diagnosis. Close the client and runner before
`down`; a volume flush alone does not stop application writes.

To replace a boot-resident module, use
`install-lab-kernel.py DIRECTORY --keep-kernel --component NAME=FILE` with the
profile stopped and unopened. The tool reproduces the active bundle, replaces
one existing non-kernel module, installs the other slot and checks its readback
and unchanged rollback slot. `--prepare-only` creates the candidate without
writing the image; use a fresh directory for each receipt. A module in the
boot bundle takes effect after reboot. A WORK/SYS file copy alone does not
replace the resident module. Verify the selected generation and absence of
fallback in the boot log before testing application behavior.

`tools/probe-bnet-auth.py --wait 180` discovers a content webview and measures
one `PHX:authToken` request through the installed Phoenix bridge. It records
bridge connection, send and matching response times, a 1500 ms deadline marker,
and only whether a token exists. It never retains the token or changes the
application's timeout. The diagnostic waits up to 30 seconds for a late response;
its result is not application acceptance. A transport failure is distinct from
a completed probe whose bridge request receives no matching reply. Run after
the content page settles: replies match source/target, and the shared channel
has no per-request identifier to exclude concurrent application traffic.

The November 11 authenticated diagnostic profile is
`Build/w-bnet-agent-diff/profile` with logs in `Build/w-bnet-agent-diff/lab`.
Its WORK volume is now 128 GiB, stored as a sparse image on AROSWORK. AROS
reports 123.7 GiB free. `System-32g-authenticated.img` retains the stopped,
authenticated 32 GiB image. `grow-lab-work.py` copies an offline FAT32 volume
to a new image and compares its path inventory and configuration hashes. After
switching images while stopped, update the boot ramdisk's mount geometry with
`install-lab-kernel.py DIRECTORY --work-gib 128 --keep-kernel`; enlarging only
the filesystem leaves the old mount bound and prevents startup.

John completed account verification. The baseline session reached the connected
client and Diablo IV's install dialog. Disabling High-Resolution Assets reduced
the requested space from 181.00 GB to 97.40 GB. This is not yet an installation
pass: the `storage128` relaunch encountered Chromium's `frame_impl.cc(666)`
connection-retry fatal error before downloading the game. The Agent's 2123
permission error also recurred for the Battle.net update. Do not conflate it
with Diablo's disk-space check.

The identical i386 `win-file-permissions.c` probe passes on D4Mac Wine and AROS:
explicit file/directory DACL, readonly attributes, write/flush, rename,
reopen/readback and deletion. Inherited Everyone rights are the same on both;
the probe records that value rather than requiring world-write inheritance.
These results narrow the permission investigation, not prove every Agent check.

Core `e468e47af0` uses the existing mapping index for restricted page operations
and reserved-fault identity. The allocation host test and 64 space test cases
pass; `Build/w-linux-kernel-index1` reproduces the SDK baseline before linking
the candidate. Its diagnostic boot selected slot 0, sequence 23 and launched
Wine/Agent/Battle.net. The previous kernel remains in slot 1, sequence 22.
Launch-time and sustained-rendering acceptance still require measurement.

```sh
tools/bnet-lab.py up 14400        # boot, control server, watchdog (time bound and volume check)
tools/bnet-lab.py session lab1    # LinuxHost + Wine + job runner
tools/bnet-bringup.sh lab1 12     # runner ready, client, DevTools on 127.0.0.1:19224, wait for the login page
tools/bnet-lab.py accept          # verdict
tools/bnet-lab.py down            # flush and stop
```

The profile is `Build/w-linux-launch` (image `runtime/System.img`, 15 GiB RAM,
two CPUs, HVF). The image is written only while the VM is stopped. The Battle.net
updater restores the vendor `Qt5Core.dll`; check its hash before each cold
launch (vendor `bb171aea`, patched `397f4542`). Boot preserves the installed
file unless `LAB_PATCH_QT=1` explicitly selects the diagnostic.

## Cohorts

| Name | LinuxHost | Kernel | Wine/musl/FEX | Input |
|---|---|---|---|---|
| Root14 (2026-11-08) | `75bf9b93` (`LinuxHost-lazyretry1`) | API37 `f812b0d3` | same | typed text accepted once, rendering slow and intermittently white |
| Root15 (2026-11-09) | `a79d55f9` (`LinuxHost-heldstat3`) | `28717080` (reap gate) | same | no input, `requestAnimationFrame` never fires; never tested fresh |
| Lab6 (2026-11-10) | `LinuxHost-stack1` (da55233) | `28717080` | musl + patch 0007 (`750b0bf8`), NTSync `ntdll` `9874a5ef` and wineserver `8bb2c691`; previous files kept in the guest as `ntdll-chpe1.so`, `wineserver-ref442c`, `ld-musl-0006.so.1` | E6 |
| Lab11 (2026-11-10) | `LinuxHost-stack1 --no-audit --smp` | `91a2124b` (`Build/w-linux-kernel-spurious1`, aros-core `b43ce91e6c`; installed with `tools/install-lab-kernel.py`, run on its diagnostic twin `-sfdiag1`) | as Lab6 | E7 |

## Open questions, in order

1. A fresh session passes (E2). When does it stop passing, and what happened
   just before (self-update, idle time, a window event)?
2. Why does the page load take from 2 to more than 12 minutes from one launch
   to the next (E1)?
3. Two CPUs work (E7, E8, E10). What remains slow, by `tools/vcpu-sample.py`
   and the controller's interval report: CPU 0 is busy all the time
   (controller 40%, kernel on its behalf 60%), guest code gets under 10% of
   CPU 1. Known costs, largest first: every entry into the kernel from a
   restricted domain switches the table root and empties the local TLB, and
   again on the way back (the kernel uses no ASIDs); freeing a page and
   changing a protection each stop the other CPU (memory rendezvous), about
   80 us per decommitted page; the service take scans every channel of every
   space and the kernel walks linear lists of reservations; four service SVCs
   per call and three SVCs per native spin lock; the Agent's file calls run on
   the single service thread (`stat` 0.8 ms, disk `read` and `write` 1 to
   3 ms). Unexplained: `lab11` never loaded the page with the same binaries
   as `lab12`; the Wine server spin of E10 does not appear in its log.
4. Is the monotonic clock identical across processes?
5. What does the Qt timer patch hide in our message-queue or timer layer?
6. Does Chromium's native window occlusion tracking hide the compositor
   (`--disable-features=CalculateNativeWinOcclusion`)?

Settled: the real client already runs with `--in-process-gpu` (the monitor
passes it), so cross-process drawing is not involved.

## Known costs

- The controller is a polling loop: about 8 s of CPU per 10 s wall while the
  client idles (`[LX] time/` lines), on the single CPU it shares with Wine.
- Battle.net self-updates and can restore `Qt5Core.dll`. `bnet-lab.py up`
  records the installed hash and preserves it; `LAB_PATCH_QT=1` explicitly
  requests the diagnostic DLL while stopped. Verify loaded instructions when
  testing a Qt change.

## Experiments

| # | Date | Change | Measure | Result |
|---|---|---|---|---|
| E12 | 11-11 | musl request signal mask and LinuxHost interruption decision | Identical dynamic I/O probe using deployed and corrected interpreters | Reference: masked read/write/poll return EINTR incorrectly. Candidate: all three preserve completion/deadline; an unmasked read still returns EINTR after its handler. Pending/fork and 1,024 joined-worker replies pass. Battle.net integration is separate; see [journal](../NOTES.md). |
| E0 | 11-10 | Read `cef-input-component3.log` from the stopped image | harness reaches CEF? | No: x86 child dies before CEF with a Wine stack overflow, same as Component2. Harness abandoned. |
| E1 | 11-10 | Fresh Root15 cohort, session `lab1` | acceptance check within minutes of launch | Not reached: navigation to the login URL never committed in 12 min (Root15 took 2 min). Browser process answers DevTools at once; renderer and network service fully asleep; client log silent after its self-update. Stalls are not deterministic. |
| E2 | 11-10 | Same cohort, session `lab2`, controller with per-process call histogram and socket table | acceptance check 4 min after launch, then frames every 45 s | **PASS** at 00:45 (48 frames in the sample, 4 typed characters arrive). Then frames fall to 1/s at 00:45:42 and the page stops answering at 00:52; the browser process still answers in 0.7 s. Renderer: 4 calls in 10 s, every thread blocked, main thread in a futex wait without deadline. The decline starts right after the typing sequence and during a client self-update. |
| E3 | 11-10 | Session `lab3`, audit controller (retries every blocked call 4 times a second, re-reads futex words) | lost wake-ups rescued; page loads | Page never loads in 8 min. No pipe, socket or NTSync call was rescued. 158 futex rescues are musl lock words whose waiter count changed, which needs no wake: the audit is too broad there, not evidence of a lost wake. Every Chromium child has 0 threads outside a call. A controller-level lost wake-up is unlikely; next is reading the renderer's thread stacks to see what each one waits for. |
| E4 | 11-10 | Session `lab4`: musl sends the caller frame with each request (diagnostic patch, `Build/w-unix-musl-fp`), `LinuxHost-stack1` walks it, `tools/lx-stacks.py` names it | what the frozen renderer waits for | Page not loaded after 15 min. The renderer is not deadlocked: about 45 calls/s, every wait in `server_select` (Wine server, not NTSync), `NtReadFile`/`NtWriteFile` server calls completing one after another. The system is starved: the controller serves about 1,850 calls/s, and the GDB stub shows vCPU 1 idle in all six samples while vCPU 0 runs controller, wineserver and every Chromium process. LinuxHost pins everything to CPU 0 unless `--smp` (since `413e3ca`, 11-06). |
| E5 | 11-10 | Session `lab5`, same as E4 plus `--smp` | page loads with two CPUs | No: Agent and Battle.net start, then the Agent's crash handler runs (dbghelp), a critical section times out and a process fails to load `ntdll.dll` (`c00000bb`); no DevTools in 5 min. Matches the kernel defect noted in `unpin()`. SMP needs a kernel fix first. |
| — | 11-10 | Finding while reading E4 | which Wine is deployed | The deployed `ntdll.so` (`b0fef0dc`, `w-wine-chpe1`) was linked from the pre-NTSync reference, and the deployed wineserver is that reference (`442c5d1c`): NTSync was lost on 11-08 evening without anyone noticing, so every wait is a wineserver round trip. `Build/w-wine-chpe-ntsync1` re-links CHPE `ntdll.so` with the NTSync `sync.o` (loaded sections otherwise identical to the deployed file). |
| E6 | 11-10 | Session `lab6`: E4 plus NTSync (`ntdll` `9874a5ef`, wineserver `8bb2c691`), one CPU | page loads | Throughput rises (3,250 calls/s against 1,850; kernel wake time 2.4 s against 6.3 s per 10 s), DevTools in 4 min and the "Battle.net Login" target exists, but the renderer dies: four "frame connection timeout" then `FATAL frame_impl.cc(666) connection retry failed` (the 10 s FrameAttachedAck handshake, already seen 11-08). The browser process does not answer within 10 s on one shared CPU. |
| E7 | 11-10 | Sessions `lab7` to `lab11`, E6 plus `--smp`, kernel deltas from aros-core `47dbe515a8` and `b43ce91e6c` (`Build/w-linux-kernel-resumecpu1`, `-xfdiag1`, `-sfdiag1`, `-spurious1`) | why two CPUs crash the client | Found and fixed. Wine exception tracing (`lab9`, session root with `WINEDEBUG=+seh`) shows execute access violations inside FEX code buffers; a kernel report of instruction aborts (`lab10`) shows permission faults on CPU 1 (`esr 8200000f`) on pages whose leaf already grants execution. The kernel had no retry for a fault the page tables no longer explain and delivered it to Wine. With the retry (`lab11`): no crash handler, no `c00000bb`, DevTools in 2 min 14 s (4 min on one CPU); 154 retries in the first minutes (141 write translation faults on pages another CPU was installing, 11 execute permission faults). The page still does not load in 15 min and DevTools stops answering: see open question 3. The first delta alone (a task preempted inside per-CPU Exec state resumes on the same CPU) did not change E5 (`lab7`). |
| E8 | 11-10 | Sessions `lab12` to `lab14`, `--smp`, kernels `-spurious1`, `-wakeipi1` (aros-core `a4d76c5d3f`), `-takehint1` (`56d2d8d5ff`); `tools/vcpu-sample.py` samples both vCPUs through QMP and names kernel functions | where the time goes on two CPUs | `lab12` (E7 kernel): page ready 4 min 16 s after the runner, acceptance **PASS**, manual use works but is slow. Sampling: the hottest kernel addresses are interrupt-controller accesses (`ICC_SGI1R`, `IAR`, `EOIR`): every wake of a restricted thread interrupted both CPUs and forced a task switch on each; a wake cost the controller 133 us. With the interrupt sent to one idle CPU only (`lab13`): 5 us per wake, 22,000 calls/s served instead of 4,400, page ready in 3 min 53 s. With empty polls answered without scanning every channel (`lab14`): page ready in 2 min 52 s, 65 frames/s, DevTools round trip 0.2 to 0.5 s (0.5 to 0.9 s before). |
| E9 | 11-10 | `lab15`: kernel `-waitspin1` (a restricted wait watches for its wake for 100 us before parking). `lab16`: back on `-takehint1`, then a click and 16 typed characters through QEMU | fewer wake interrupts; does typing still degrade the page | The spin is a regression and is reverted (aros-core `1b3614ad05`): CPU 1 spends 80% in the trap handler, 6,300 calls/s. `lab16` reproduces the decline of E2: page ready 7 min 40 s after the runner (2 min 52 s in `lab14`, same kernel: load times of single runs do not compare), then after the click and the typing no character arrives, frames fall from about 60/s to under 2/s and DevTools times out. In that state the controller spends its time in file calls of the Agent, one at a time on its single service thread: `write` 2.1 s per 10 s (280 us each), `read` 0.8 s, `openat` 0.6 s, `mmap` 0.6 s (2.6 ms each). While one of them runs no other process is served. |
| E10 | 11-10 | Sessions `lab17` to `lab22`, `--smp`. Controller with a finer interval report (reads and writes by file type, mmap by kind, slowest call), then `3c96d4a`. Kernels `-idlepoll1` (aros-core `810f8bf327`) and `-pageflush2` (`810a6cda44`). `tools/vcpu-sample.py` names controller functions | what blocks the controller, one cause at a time | **Wine server spin** (`lab17`, page never loads): a TCP peer that closed first reported POLLHUP, which cannot be masked; the server returned from `epoll_wait` forever, 125,000 `getsockopt` per 10 s. Also present in a third of the `lab12` intervals. Fixed (`lab18`: no spin). **Directory opens**: 2 ms each because the directory was read at open; read at the first `getdents` now, 0.4 ms. **Partial replacement of a mapping**: 8 to 40 ms per call with every thread of the process held; done in place now. **Idle CPU**: during the load CPU 1 was idle 55 to 60% and guest code ran 3 to 4% of the time, every wake paying a halted virtual CPU; with the idle loop watching for work 200 us before it halts, DevTools is up in 1 min 38 s (2 min 45 s) and the page ready in 8 min 28 s (16 min, `lab19`, same controller). **TLB**: every page committed, protected or removed emptied every TLB on both CPUs; with one page invalidated instead (`lab22`) DevTools is up in 31 s. Page-ready time stays between 8 and 12 min in these sessions because the Agent verifies and extracts the client at every launch. Typing works (`lab21`: the 16 characters arrive); after it the frame rate falls to 2/s while a process resets and touches its memory again in a loop (24,800 page faults per 10 s). The ISO key reaches Wine and gives `\`: Wine applies its own US layout. |
| E11 | 11-10 | Sessions `lab23` to `lab26`, controller `3c96d4a`, kernels `-chanindex1` (aros-core `52d78952f7`: each space chains its channels, lookups by handle use an index) and `-slotindex1` (`d7a45f4fe5`: restricted slots indexed by address) | the per-call kernel cost | The kernel walked the list of all restricted slots (one per Linux thread) at every trap from a domain: 26% of CPU 1 in the samples, gone with the index. Take falls from 12 to 7 us and complete from 12 to 4 us per call. DevTools up in 1 min 20 s to 2 min 20 s, page ready 9 to 12 min after the runner, 15 to 22 frames/s. The page-ready time is the Agent's own launch work, read in its logs: it updates itself (extraction, then a folder merge of about 6 min 30 s here), then the client. The patched `Qt5Core.dll` is not involved: it was still in place at the next boot. A controller that recycles its call records instead of allocating them changed nothing measurable and was not kept. |


## Captured thread loss, 2026-11-11 afternoon

`thread-exit1` captured a failed `run_served` for wineserver (Linux PID/TID
103) at guest monotonic 737.669184 s. Its last syscall was `write(0x936,
0x3ffeffe0e2d0, 0x40)`, `ran=0`, with a zero result record. LinuxHost reaped
it as a normal process exit; the client's threads began exiting about 0.36 s
later. This is distinct from a short DevTools timeout. The former logger
suppressed zero status, hiding this failure. The new `[LXEXIT]` record retains
run success, PID/TID, last syscall/arguments and the kernel result.

Earlier, `kernel-index1` had threads 486 and 597 of renderer PID 463 waiting
on `ntdll!virtual_mutex+4` at `0x3ffeffcdf9ac`, expecting `0x800001dc`
(owner TID 476). An independent QMP read found 15 remaining threads and no
476. This is evidence of a stranded owner, but its exit reason was not recorded.
Do not claim it explains every earlier timeout. The exact runtime ntdll ELF
base was `0x3ffeffc06000`; mmap stack offsets are file offsets, not ELF virtual
addresses. `lx-stacks.py` now caches binaries beside the session log, with an
explicit `LX_STACK_CACHE` override, rather than sharing one cache across builds.

On `thread-exit1`, a DevTools request that exceeded the short 3-second probe
answered in 20.04 seconds with a 25-second budget. The Agent also completed its
Battle.net patch (`download_complete` and `patch_application_complete` true);
2123 did not recur in that Agent log. No Diablo download was requested. The
observation stopped after 700.423 seconds when it captured wineserver's lost
execution; this is not a 30-minute stability pass. Screenshots, samples, full
controller logs and the exit transition are under
`Build/w-bnet-agent-diff/lab/thread-exit1/`.

The native `served-lock-owner` probe completed 8 x 10,000 locked iterations in
both pinned and SMP served modes. A version adding directory open/getdents/close
also passed with SMP. These mechanism checks have not reproduced the lost
Wine continuation. The diagnostic kernel built from aros-core `389b1178ac`
records refused served resumptions (identity, inactive call or masked context)
without changing admission behavior. Its isolated build passed baseline ELF
section/relocation equivalence. Runtime diagnosis is still in progress.

The relay also accepts `SECONDS PORT` (default port 9224). A replacement relay
can listen on another guest port while the old bounded instance finishes;
switch this VM's host forwarding only after the new listener reports ready.
Record the actual new port and lifetime, never extend only the observer's
stored deadline. `clockfix-nosync1` uses port 9225 with a 7,200-second lifetime.

For observation, build `tools/build-cef-debug-proxy.sh`, install its
`CefDebugProxy3` into guest `System/C`, and run `bnet-lab.py proxy` (one-hour
bound). `tools/observe-bnet.py --seconds 1800` checks VM, relay, runner and client
lifetimes first, probes each CEF target, captures QMP screenshots independently,
and retains host/Wine/serial evidence on a transition. It stops on a failed
thread run and leaves the VM available for inspection. Its completion state
is an observation result, not a displayed-FPS or game acceptance verdict.

Follow-up `thread-reject1` booted the diagnostic kernel (slot 1, sequence 24)
and recorded `served rejected masked ... id=-1 td=0 irq=0`: task switching
was forbidden at the served continuation boundary. This identifies the failed
admission check, not where the unmatched scheduling state originated. Do not
bypass that check. The longer standalone probe (`-DLOOPS=100000`, eight workers,
directory and memory operations) reported `FAIL stalled owner progress=28377
done=0`. It ran concurrently with Battle.net, so this is not yet an isolated
reproduction or proof that the rejection belonged to that probe.

Guest control then timed out reading `lock-long-host.log`; subsequent reads
also timed out. The serial log and QMP remain accessible. The observer was
stopped after 514.335 seconds, and its result is `OBSERVER_ERROR`, not a pass.
The current screenshot shows `Logging in...`. Evidence is retained in
`Build/w-bnet-agent-diff/lab/thread-reject1/serial-stalled.log` and
`stalled-current.png`. The observer now stops at its first capture failure:
the transport has no request IDs, so retrying after a timeout could mistake
a late reply for the next response. A failure fetching the secondary Wine log
also no longer erases an already captured failed thread run.

Next diagnostic: locate the transition of TDNestCnt around the native syscall
handler, then repeat the long probe alone. The current guest control agent
does not reconnect after a broken connection; restarting its host service
alone cannot restore collection. Preserve the live VM for independent
inspection before choosing a recovery procedure.

The follow-up `tdswitch-bnet1` captured a forbidden switch from filesystem
task `VMWORK0`, inside `Exec_53_Wait` (LR `0x17b14af18`, matching the installed
Exec image). The next probe thread returned from its `sched_yield` handler
with TDNestCnt changing from -1 to 0, and the kernel refused continuation.
The controller emitted `[LXFAIL]` directly to serial and exited the affected
process with status 6. This verifies the failure-reporting correction without
pretending it repairs the scheduler. Evidence is in
`Build/w-bnet-tdstate/lab/tdswitch-bnet1/`.

Root cause found in the compiled scheduler: its wrapper tested
`__AROSEXEC_SMP__` before including `aros/config.h`. Consequently,
`CORE_SCHEDULER_RESUME_CPU` was never defined, and the scheduler ignored the
CPU recorded for a native context interrupted during a per-CPU state access.
Both preprocessed source and disassembly of `w-linux-kernel-tdscope1` show
the omitted guard. A native task could resume on another CPU holding the old
CPU's state pointer and corrupt its scheduling counters.

aros-core `52f2439f63` includes configuration before selecting those hooks and
rejects SMP compilation without the resume-CPU hook. The isolated
`w-linux-kernel-smpconfig1` build passed baseline section/relocation equivalence;
its preprocessed dispatcher includes `resume_cpu(t)`. A negative compilation
test removing the include fails at the new guard. Slot 1 sequence 28 booted
without fallback. Four concurrency regressions pass: three 8 x 100,000
iterations without I/O, then 8 x 10,000 with directory and memory operations.
No forbidden switch, handler scheduling-counter change or rejected continuation
appeared in those runs. Evidence: `smpconfig-bnet1/regression.json`.

The authenticated client subsequently displayed Home and Diablo IV with images;
the Agent reported patch application complete. A warm restart without reapplying
the Qt modification reached the complete Home screen within 136.44 seconds
(reply 162 ms). This is one successful startup, not sustained acceptance:
the news renderer subsequently timed out even with 25 seconds, navigation took
minutes, and the Diablo IV content panel displayed its loading-error screen.
The native kernel failure signatures did not recur. Preserve that distinction
while comparing synchronization modes. Both the vendor-Qt run and the following
patched-Qt run reached `frame_impl.cc(666)` connection-retry FATALs. Qt alone is
not the fix. No Diablo download was started.

`measure-bnet-presentation.py` places a temporary sequence-coded square in the
page and reads its actual pixels through QMP. It removes the square on completion
and has a guest-side expiry. This gives a capture-limited lower bound for a small
animation; whole-page and game presentation need their own measurements.
`--input-motion` deliberately wakes native input before each capture and must
be identified as an intervention. The bounded native `native-compose-wake.c`
probe wakes input processing without application mouse events; require its
completed event-count record when comparing quiet and wake-assisted captures.
Retain raw captures, sequence samples and intervention bounds beside the run.

The earlier `tdstate-bnet1` run omitted served/SMP/native-I/O options for
Battle.net, although its standalone probes used them. Its comparison is
explicitly invalidated. `bnet-lab.py session` now supplies those options,
records the expected mode, and the observer verifies the controller's actual
configuration. Ten host-tool tests pass, including omission prevention.

## File-installation evidence

The earlier `trF1` trace followed the Agent process only. Its lack of rename
calls did **not** prove that the Agent abandoned installation: Wine delegates
`FileRenameInformation` to wineserver. `--trace-file-changes` captures bounded
mutation results across all processes, including both rename paths. In
`fsdiag-nosync1`, wineserver successfully replaced `product.db` through `.old`
and `.new` and deleted the backup. The controller explicitly reports NTSync
disabled; this synchronization comparison is diagnostic, not acceptance.

The extended identical i386 file probe passes on D4Mac and AROS: replacement
of a closed destination, `ReplaceFileW` backup, and byte verification. Both
refuse replacement of an open destination with error 5, even with delete
sharing; this is also explicit in Wine's `server/fd.c`. The probe records that
shared behavior before closing the handle and testing replacement. Evidence:
`Build/w-bnet-file-swap1/mac-v2.log` and
`Build/w-bnet-tdstate/lab/fsdiag-nosync1/file-swap-v2.log`.

## Warm-session UTC correction

The controller subtracted native uptime twice when constructing the realtime
origin. In a VM left running, restarting Wine therefore moved Windows UTC
backwards by the VM's uptime. The identical `win-wall-clock.c` i386 probe
measured 2,326 seconds behind the host in `fsdiag-nosync1`; after removing the
second subtraction, `clockfix-nosync1` passes the host-supplied UTC interval
without rebooting the VM. This corrects a measured clock defect; its effect on
Battle.net's CEF failures remains under observation. Keep NTSync disabled for
this comparison so the clock change is isolated.

The preceding no-NTSync session reached Home but navigation to Diablo again
produced the content loading-error panel. Its small visible-animation sample
was 8.67 updates/s. Disabling NTSync alone does not meet acceptance. The session
closed through the client's Exit menu, the runner QUIT and controller status 0.
Evidence lives in `Build/w-bnet-tdstate/lab/{fsdiag-nosync1,clockfix-nosync1}`.


### Access checks and a usable failure capture (2026-11-11)

The `accessdiag1` warm session uses the corrected UTC controller, disabled
NTSync, vendor Qt and wineserver diagnostic patch 0008 from wine-aros. The
intentional open-target replacement refusal produces
`set_fd_name_info() = ACCESS_DENIED`, validating the diagnostic path. Agent
PID 256 nevertheless records permissions error 2123 without any of the five
selected server refusal statuses. This does not exclude a wrong successful
reply, an untraced status, or application-side permission validation.

The same `file-permissions-security32.exe` passes on the isolated Mac prefix
and AROS. Owner, group, DACL and attributes match for Agent, Agent/data and
the client root. These are read-only observations of application directories;
the write/rename/replace tests use their own disposable fixture. Missing
client `.build.info` also occurs on the Mac reference. Neither observation
justifies changing application permissions indiscriminately.

CEF reports `frame_impl.cc(666)` at 17:02:14 UTC; the observer records
`CAPTURED_CEF_FATAL` after 335.696 seconds. The Home carousel still animates,
but a later click on the Diablo tab initially leaves Home displayed. It
eventually opens after minutes with an Oops content error; the close dialogue
also responds late. This is severe latency, not proof that the entire UI is
permanently hung. Animation is not an acceptance result for navigation or CEF
responsiveness. The loaded Qt instructions are independently read from PID 376
and match the vendor timer branches (`0f844affffff/0f8402ffffff`).

`win-minidump.c` captures the actual i386 client PID 376 using public dbghelp
APIs: 149396 bytes, 114 modules, 54 thread entries, 53 nonempty i386 contexts
and stacks. One thread has no context. The main thread's captured stack goes
through Qt, PeekMessage and the Qt message hook; the hook's MSG is 0x401
(WM_QT_SENDPOSTEDEVENTS). This single snapshot is a location, not proof of a
permanent loop or its cause. The dump API reports success, but its launching
cmd remains until the runner's 180-second AUX_STOP; do not treat that launcher
status as either a quick capture or a clean helper-process exit. Dumping the
ARM64 runner with the i386 helper fails with error 87. The helper self-capture
passes separately (2864 bytes).

Artifacts: `Build/w-bnet-tdstate/lab/accessdiag1/` contains the dump and its
log, permissions observations, observer failure, screenshots before and after
navigation, and Agent diagnostic log. `Build/w-bnet-file-swap1/mac-security.log`
is the matching Mac observation. No game installation has been started.


`qtverified1` reads the corrected Qt branches directly from client PID 344:
`0f846a010000/0f8422010000`. Nevertheless CEF reports another frame-connection
FATAL at 17:19:16 UTC (observer elapsed 455.770 s); the main window remains at
its loading animation. Login succeeds without another code at 17:16:32 UTC.
The Agent also replaces client files, including Qt, during this run and then
reports download_complete and patch_application_complete true. Thus this is
not a clean startup-performance comparison. Loaded instructions establish
which diagnostic initially ran; the on-disk DLL alone does not.

The client closes through its window button with helper exit 0; the runner
accepts QUIT job 2 and the controller ends with status 0. Afterward the
mapcursor candidate removes repeated full-list insertion searches from shared
memory mapping. Its host semantic checks pass. The unchanged memfd-private ELF then passes
all 35 checks on the SMP/served AROS guest, including fork and four concurrent
writers, with controller status 0. Application performance remains a separate
gate. No xattr implementation was added:
the pinned Wine server's file security code reconstructs descriptors from Unix
modes, so absent xattrs alone does not establish the cause of error 2123.

## Bounded resource latency capture

`tools/observe-bnet-network.py --seconds 90` discovers page and webview
targets through the lab DevTools relay throughout the capture. It requires the VM, relay,
runner and client lifetimes to cover the capture. Start navigation after the
`network_enabled` acknowledgments. Output includes request/finish timestamps,
status, cache flags, timing phases and byte counts. Headers, bodies, URL query
strings, fragments and credentials are excluded. Recreated targets are admitted
as they appear, with at most4 active connections,16 total attempts and2
attempts per target. Discovery polls once a second; events before attachment
can be missed. The report records discovery errors and admission limits.
The maintained relay has8 connection slots, leaving room for discovery and
responsiveness probes alongside the4 event streams. It reports byte totals
on connection closure instead of tracing every chunk to the serial console.
Completion means collection finished, not that requests or
the application succeeded. `resources://` timings include application and CEF
scheduling; they do not measure disk latency in isolation.

## Native resources between warm sessions

Build `tools/build-lab-task-snapshot.sh` and deploy `LabTaskSnapshot` through
the guest control agent. Run it before a session and after controller shutdown.
It copies at most1024 task records under task.resource's list lock and prints
after releasing it. `truncated=1` is an incomplete observation. Task names use
the guest encoding; retained logs may need Latin-1 decoding. Graphics-library
open counts include one temporary reference held by the snapshot command.
Counts during a running application do not establish leakage. Pair them with
post-exit counts and the same bounded workload between sessions.

## Kernel review under the actual client, November 11

The initial [host capability audit](w1/README.md) is a bounded historical source
review, not proof of current application-scale behavior. Recheck mechanisms
against the installed kernel/controller, not just the canonical source.

| Mechanism | Verified current observation | Required next evidence |
|---|---|---|
| Exact-address memory admission | Corebbb1faa34b replaces repeated list scans; cold64MiB fixture map6.205s to0.334s | Actual client responsiveness, beyond fixture correctness |
| Reservation retirement | Core69420dc82a removes two full-list scans; cold fixture unmap5.886s to0.206s | Actual client and repeated warm lifecycle |
| Partial anonymous replacement | Controller `split_private` saves and restores neighbouring committed pages; actual client intervals still copy tens of thousands of pages | Kernel split of chunked reservations preserving physical backing; transactional failure and stale-fault checks |
| SMP page mutation | `AROSApplePageMutationBegin` waits for peer participation; QMP samples include substantial interrupt work | Classify/count mutation versus scheduler IPIs before changing synchronization; no removal of correctness barriers based on a sample |
| Wake scheduling | Existing wake-front change is installed | Tail latency and fairness under actual task load; no unmeasured priority boost |
| Per-task CPU accounting | SMP branches skip dispatch/switch accounting and return zero in task query;219 matched live tasks had zero delta in a10s diagnostic | Real SMP accounting and safe concurrent sampling; zeros are unavailable evidence, not idle time |
| Installation capacity | Linux `statfs/fstatfs` still return invented64GiB/32GiB values | Real backing-volume capacity and error/descriptor semantics before Diablo installation |

Linux separates VMA metadata from the pages it describes and provides address-space,
VMA and page-table locking: [kernel documentation](https://cdn.kernel.org/doc/html/latest/mm/process_addrs.html).
XNU has entry-splitting operations in [vm_map.c](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/vm/vm_map.c).
These are architectural references, not code to transplant or evidence that every
Linux/macOS facility is required by Battle.net. AROS should own its corresponding
mapping/ownership mechanisms; Wine retains Windows semantics.

`LabTaskSnapshot` additionally records reported CPU time/start time/CPU number.
`time_fields_valid` checks field format only; `kernel_support=unverified` is
intentional. The current SMP kernel returns well-formed zero CPU values, so
never interpret those as measured inactivity. Evidence: Build/w-lab-task-time1
and retirement-client1/retirement-tasks-{0,1}.log. Query tags under the list lock
only copy data on this SMP path; the UP implementation has different behavior.

### Next mapping boundary and interrupt evidence

The selected kernel exports reserve/commit/decommit/protect/release, but no
reservation split through the controller API. `KrnMappingCut` explicitly refuses
`m->chunks`; native reservations use chunked metadata. The controller therefore
backs up retained pages in `split_private`, suspends peers and rebuilds the
reservation. Existing hole punching covers some anonymous unmaps, but cannot
make a fixed file-backed overlay reuse an overlapping kernel reservation.

The intended kernel operation must partition the reservation metadata while
retaining surviving physical-page identity, contents and protections. Prepare
all required child metadata before publication; allocation refusal must retain
the original mapping. Coordinate in-flight leases and invalidate stale fault
identities, with ownership transferred exactly once to the surviving records.
Sparse chunks and cuts inside chunk boundaries must not force eager commitment
of untouched virtual memory. Restrict the first integration to private anonymous
reservations; shared views require separate reference/alias handling.

Verification must cover prefix/middle/suffix cuts, sparse and committed chunks,
PROT_NONE/read-only/read-write/executable retained neighbours, rejected stale
faults, injected metadata failures and exact final reclamation. The existing
anon-overlay data oracle is a consumer regression, not sufficient kernel proof.
Measure bytes copied, mapping calls, peer holds and IPI counts on the same
workload before attributing a client improvement to this change.

Core44c0b2f0ea adds read-only debugger IPI counters; its diagnostic kernel is
Build/w-linux-kernel-ipistats2. `tools/measure-kernel-ipi.py` requires the installed
receipt to match the selected boot generation and reads the emitted counter
address through QMP, independently of CEF and the guest control server. Eight
64-bit fields per CPU record requested notifications, memory/timer/other/zero
message classes, already-pending messages, received interrupts and empty
receives. Classes overlap; neither an empty receive nor an already-pending bit
proves a lost or safely removable interrupt. Existing memory-rendezvous retries
and zero-message wakes must retain their semantics. No interrupt delivery or
synchronization barrier is changed by these diagnostics.
