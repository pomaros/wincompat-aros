## 2026-11-18 — Wine Vulkan presentation in an AROS window on M1

The Linux Venus ICD forwards the completed BGRA image to the Linux Wine
display driver. Wine uses the existing LinuxHost display descriptor, with row
bands for frames larger than a controller write. The headless surface keeps
its ordinary behavior when the caller supplies no callback.

The Linux ARM64 reference passes synchronous and asynchronous presentation
with a 4096-pixel check. The same Linux client verifies 4096 pixels on M1 AGX
under m1n1. A Windows ARM64 PE then presents to an AROS window through the
Linux Wine driver and the same ICD. The PE identifies Apple M1 G13G B1 and
exits 0. The native screen capture contains the expected solid red frame.
The matching Windows PE also passes on the M5 Linux ARM64 VM with llvmpipe.
The reference, compiled identities and native console are indexed in
`venus-wsi/stage-result.json` in the native AGX export run directory.

## 2026-11-18 — Windows Vulkan pixel readback through Wine on M1 AGX

The same AArch64 Windows PE as the Linux ARM64 reference ran from an isolated
Wine root on the M1's internal AFS+ volume with LinuxHost b8eeb9a. Its three
rendering cycles each verified 4096 pixels and exercised timeline and fence
synchronization. The selected device was Apple M1 G13G B1 and the PE exited
with status 0. AROS was running under m1n1 for this diagnostic. The console
and exact inputs are indexed by `venus-wsi/stage-result.json` in the native
AGX export run directory.

The new Wine prefix spent most of the run in WoW64 installation. LLDB
snapshots identify the waiting application, the installer and wineserver,
and record changes in their syscall counts. Wine services were still alive
after the PE exited. Windows window presentation and Battle.net launch
measurement have their own remaining checks.

## 2026-11-18 — Linux Vulkan compute through LinuxHost and M1 AGX

LinuxHost's optional `--venus /tmp/aros-venus.sock` listener speaks Mesa
vtest v3 and passes shared command memory, device buffers and timeline wait
descriptors through the guest Unix socket namespace. The listener uses
restricted API 41 and venusrenderer.library 1.1.

The same AArch64 Vulkan compute binary and Mesa ICD were exercised on the
M5's Linux ARM64 VM and the M1 under m1n1. Each M1 run identified Apple M1
G13G B1 and checked all 4096 returned words, with zero mismatches and exit
status 0. The Linux VM used llvmpipe. The M1 receipt is
`linux-venus-agx-m1-result.json` in the native AGX export run directory.
Qualification of Windows Vulkan presentation and the installed Battle.net
workload is pending.

## 2026-11-18 — Windows Vulkan compared on the Linux ARM64 reference

The reference PE passes three device lifetimes, 4096 pixels per draw and
the fence/timeline checks through Wine 11 and Linux llvmpipe. Relinking the
original win32u reproduced its installed hash before the Vulkan object was
replaced with one built by Wine's normal Vulkan-enabled configuration. That
change alone exposed a segmentation fault in the LLVM backend. The same
Linux draw failed outside Wine at a stack probe in LLVM AsmPrinter. Both
the native Linux draw and Wine pass with a 2 MiB musl thread stack.
The test ran on the M5's isolated Linux VM. On the M1, Windows graphics
transport and shared GPU allocation require independent qualification.

## 2026-11-18 — Lock-owner diagnostics and direct client comparison

During a direct launch on installed AROS the main controller stopped making
progress. Its watchdog had recorded wineserver fstat as the last system call.
The main return address resolves to the yield in big_lock_first. That stack
does not locate the worker holding the controller lock. The watchdog now
also samples the native worker serving under the lock. Pooled workers stay
alive until the watchdog has been joined. On AROS/QEMU a finite eight-second
wait in a diagnostic build produced distinct main and worker stacks. The
ordinary build and the control both passed 53 ntsync checks and released
their resources. The real M1 stall still needs its worker stack.

The normal client command on Linux ARM64 under HVF with Box64 interpretation
reached a visible submit button in 144.309 seconds on one of three fresh
launches. One launch reached a Chromium error document. The other timed out
before DevTools and reported a Wine loader critical-section wait. The earlier
three-run FEX benchmark used a different profile.

## 2026-11-18 — i386 Wine thread state verified on Linux ARM64 and installed AROS

Both hosts reproduced the Box64 WOW64 interpreter losing FS during user32
loading. Queue a6eb5d8 preserves the 32-bit thread environment and corrects
the module build identity. Three M1 launches passed with the interpreter
enabled and the dynarec disabled. A final source-stamped build passed again.
The direct client on the Linux ARM64 reference also exposed a visible submit
control on its login page. That observation has no launch timing.

## 2026-11-18 — Windows PCM reaches the installed AROS audio device

Three fresh ARM64 waveOut processes on generation 12 opened the OSS endpoint
on internal AFS+. Each completed 192000 bytes of stereo S16 at 48 kHz through
AHI unit zero, including 94080 nonzero samples. The program checked volume,
received its completion, closed and exited zero. Native volume was 50%.
The physical listening check for the Windows program is pending. PCM writes
larger than the queue initially stalled until asynchronous AHI completions
woke the LinuxHost syscall scheduler. The independent Linux OSS regression
drained 96000 bytes. The same Wine root previously had zero endpoints.

## 2026-11-18 — Windows component probes on installed AROS

With Wine Linux queue 8c2c2f2, the strict ARM64 console passes on the M1.
A Windows GDI program read back its three painted bands and the physical
screen capture showed them while its window was open. The window closed,
the guest exited zero and LinuxHost released its workers, sockets and ntsync
state. A separate waveOut run on the same machine enumerated zero devices and
returned 2. The deployed Wine configure command disabled OSS, ALSA and Pulse.
The portable fixtures and host-profile cases are described in
[Reference measurements](docs/REFERENCE-MEASUREMENTS.md).

## 2026-11-17 — Reject unsupported lazy mapping permissions at the system call

On installed generation 12, the restricted kernel reports JIT mode NONE.
The previous controller returned success for a write/execute mmap, MAP_FIXED
and mprotect of a page outside the fault-ahead window. The module could only
discover the refusal on access. LinuxHost now returns EACCES before changing
any mapping. The same dynamically linked Linux regression on the same kernel
returned errno 13 for all three calls, preserved existing data and RW access,
and exited zero. The original controller failed the regression.

Wine cmd then returned zero, its output was correct, and the controller joined
workers and closed its libraries. The session fails full qualification because
winedevice.exe launched the crash debugger after a heap allocation failure.
Wine 11.0 ntoskrnl creates its pool heap with HEAP_CREATE_ENABLE_EXECUTE at
process attach and continues even when creation returns NULL. No Windows
service success or Battle.net readiness is inferred from cmd's exit code.

## 2026-11-17 — Bound demand-fault diagnostics per thread

An installed console run printed its expected output, then service threads
generated over 1 GiB of repeated fault diagnostics in RAM. LinuxHost records
the first sixteen refusals per thread and then each doubling of its count.
The log names the guest command and mapped instruction when known. In the
same native workload the 213635-byte log identified three winedevice.exe
processes repeatedly reaching ntdll.dll at file offset 0x39b24. The pinned
PE symbols place the instruction in RtlCreateHeap. The installed kernel
reported JIT mode NONE. The earlier supervised boot used SPRR.

## 2026-11-17 — Full native sysbench comparison with retained QEMU runs

All 26 rows are compared across three native generation9 runs and the three
QEMU/HVF f8 runs. The benchmark binary is identical; the controllers have the
same src/linux code but different SDK builds. Native uses 8 CPUs and internal
NVMe AFS+ (20000 iterations), QEMU uses 2 CPUs and virtio AFS+ (8000 iterations).
Both directory workloads cover seven regular files. Ratios describe these
recorded workloads, not an isolated platform A/B experiment. Native pwrite4k
median2.092 ms versus48.830 us in QEMU needs attribution; no parity is claimed.
See [complete table](docs/desktop/M1-SYSBENCH.md) and its linked raw row/count
artifact. QEMU logs, transfer/run receipts and binary hashes were copied and
verified from AROSWORK to the private native evidence root before ejecting it.

## 2026-11-17 — Full native M1 syscall bench from installed AFS+

The installed M1 generation9 passes all 26 sysbench lines on DATA: (AFS+,
internal NVMe) in three 20000-iteration runs. Genuine LinuxHost executes the
unchanged Linux benchmark with SMP, served/native IO, audit/profile disabled;
each run exits zero and joins both workers with no retained NTSync resources.
Kernel `d5f0035f5d` has separately passed native arena growth/readback/trim;
controller is rebuilt against that selected SDK. Exact identities, all rows
and medians: [native evidence](docs/desktop/m1-sysbench-evidence.json).

This is not the complete QEMU comparison: AROSWORK holding the lab is absent.
The available historical page records selected metrics against a different
system32 directory workload. Native median pread4k is 8.76 us, pwrite4k 2.092 ms,
open/close 112 us and thread roundtrip 13.43 us. Investigate these costs before
attributing them to a layer; no performance parity or Battle.net result is claimed.

## 2026-11-12 — Remote Signal candidate passes the Native SMP control; close for handover

At John's request, finish this control and hand over rather than launching
another Battle.net trial. qt-cef-loader1 retires MAIN336, wrapper220 exit24,
QUIT2,179 Native workers joined, libraries closed and sockets/NTSync zero.

Run the unchanged core smpsigrace program on baseline VM74393:137 PASS,
0 FAIL,0 INVALID. Status subsequently shows its CLI absent. The background
Execute wrapper does not produce its post-command Echo return-code marker;
retain that limitation rather than claiming an independently captured exit0.
The two-CPU workload exercises cross-CPU wake, Signal versus foreign RemTask,
and signal storms versus suicide exit. Its three-CPU-only pool-exhaustion
phase is not exercised.

After flush/down, install only candidate exec7dc0109efd7e with keep-kernel.
The installer reproduces the selected bundle and preserves sequence42 slot1
as rollback. Sequence43 slot0 bundle d9f279a0d9bb selects without fallback.
QEMU63790 boots the same data-noop kernel, passes boot SMP/x18/FPSIMD/wake and
page W^X/reclamation controls, then runs the identical smpsigrace binary in
the foreground.137 PASS,0 FAIL,0 INVALID and Native command_rc0;29.798seconds
for that command. This is component execution, not an application speedup
comparison. No Battle.net run on this Exec candidate.

Retain candidate-verdict.json, actual boot/serial, return-code receipt and
closed.json in ~/Library/Logs/AROS/BattleNet/signal-running-ipi1. Flush/down
the owned VM and control server; verify neither63790 nor63789 remains live.
No background observer, Wine session or game download is left running.
The shared external image retains candidate43 and unchanged WORK contents.
Source/commands/limitations and the next application trial are in
the handover of 12 November (in Git history). The full Battle.net goal is unachieved.

## 2026-11-12 — Confirm both loaded selectors; prepare a remote Signal improvement

The previous goal turn made concrete progress: a source-owned Wine selector,
actual CEF process markers and a failed startup capture. Revalidate VM74393,
retire cef-loader1 MAIN340, wrapper220 exits24, QUIT2, then confirm173 workers
joined, libraries closed and sockets/NTSync zero. Replace i386 ntdll through
the Native agent only after this retirement. AROS stays running.

Wine Linux0014/source37b511e1 adds independent WINE_AROS_QT_TIMER_YIELD=1.
It recognizes the original Qt5Core image and both branches, changes eight
relative-displacement bytes before TLS/entry initialization, restores protection
and flushes the instruction cache. The source fix stays owned by qt-aros;
vendor files stay original. Unknown versions are refused; NT protection/cache
failures abort initialization. HOST controls execute the actual selector with
real write-permission protection and injected NT failures, verify branch targets
and all changed bytes. They do not qualify executable cache behavior on AROS.
An initial HOST fixture RX/RWX request was refused by macOS; adjust the HOST
model to exercise write permissions without executing vendor code. The CEF
selector regression passes. All14 Linux patches replay to tree00174ca8bb7f.

Candidate ntdll c947dc1220c5 is read back byte-identical. Session qt-cef-loader1
uses the same QEMU/kernel/controller/NTSync with both opt-ins, main Win336/TID340,
relay9237. Actual markers show Qt at77da0000 with restored protection20 and CEF
at6c8c0000. This verifies selected loaded code, not a useful startup speed.
The180second display capture completes14 pixel changes and18 Native records.
Its136.881second unchanged interval includes blank display before the real
window; do not label that entire interval a spinner stall. Initial network
observation cannot discover any target (80 failures). A later capture attaches
and records a cached auth/token1500ms timeout plus a successful cached image200.
functional-verdict.json FAILs startup responsiveness and the auth deadline.
No game download or prolonged stability PASS.

Qt main-message counters eventually include empty and application messages:
485 calls/187 empty/124 timers/174 user1 in10.013s, spending7.475s in PeekMessage;
another911 calls/469 empty/127 timers/315 user1 spends6.798s in10.064s.
The near-total timer drain changes, but message/hook/server latency remains.
The independent CPU sample is dominated by GIC/kernel work. Early actual EBP
chains include NtReadFile through Battle.net; a bounded file-read sampler then
resumes all16 samples before metadata queries and captures no NtReadFile call.
Do not turn one earlier read into a claim that file IO is the dominant cause.
Follow-up stacks place the thread in win32u. No negative file cache was added.

Inspecting remote Signal finds an unnecessary IPI for an already-RUN task
without a pending exception. Generic core ff1c712c14 publishes the signal under
the same lock as Wait's pending-bit/state check, then aborts the unused IPI entry
for that case; waiting tasks and exceptions keep their callback. Actual Signal
and signal_hook pass ASan/UBSan HOST controls, with all three compiling mutants
failing. This is not a real inter-CPU scheduling proof. An isolated signal.o
delta rebuild matches the SDK baseline object and full exec.library semantics;
candidate exec7dc0109efd7e is compiled, NOT installed or runtime qualified.
The recipe query regenerated SDK dependency files; deployed/reference SDK
binaries remain unchanged, and the complete resource equivalence check passes.
Prepare the existing smpsigrace Native control with source/compile receipt;
six existing RawDoFmt-style format warnings are retained. Runtime is pending.

Build receipts: Build/w-wine-qt-cef1 and Build/w-signal-running-ipi1.
Internal evidence: ~/Library/Logs/AROS/BattleNet/qt-cef-loader1. Native cleanup
of qt-cef-loader1 is requested after MAIN336/wrapper220 exit24 and QUIT2.
Do not deploy exec or restart until cleanup is independently confirmed.

## 2026-11-12 — Apply the CEF allocator fallback in the actual loaded image

John's10minute diagnostic limit replaces the premature35minute endurance
wait. The preceding question-only turn made no runtime progress; revalidate the
live VM74393 and resume the identified allocator/loader dependency.

The bounded auth-route-reload2 experiment records a cached product auth/token
timeout at18:28:29.009 local and a later root PHX:authToken receipt at18:28:37.411.
There is no request ID or clock calibration, so this is a local-delay lead,
not proof of an exact8.402second transport latency. Root instrumentation is
confirmed stopped after its cleanup response timed out; do not replay cleanup
mutations just because the acknowledgement arrived late. The revised observer
enables Page on its persistent connection and pairs a controlled console clock
with Date.now/performance.now. Its wrappers preserve callback/argument/return
identity and expire after120seconds. HOST argument, secret-exclusion, rollback
and cleanup controls pass. Earlier facade-wrapping and separate-session
new-document attempts did not qualify capture.

Retire frame-discard1 MAIN308, observe wrapper exit24, send QUIT2 and retain
host-final.log:207 Native workers join, libraries close and sockets/NTSync are
zero. Flush/down only the owned VM77927. Restore the previously qualified
data-protection no-op kernel d999b350fd as boot sequence42 slot1, retain sequence41
reference rollback, and boot VM74393. Serial confirms selected slot without
fallback and SMP/compute/x18/FPSIMD/wake/W^X/reclamation controls. No application
speedup is inferred from those controls.

Native readback discovers ORIGINAL Qt bb171aea and CEF40a9dbe4 after restart.
The cause of replacement is not established. Prior on-disk deployment receipts
do not establish the loaded DLLs in frame-discard1, so that run cannot qualify
the CEF fallback or an otherwise-identical Qt cohort.

Wine Linux patch0013 applies the source-correlated fallback in private mapped
CEF data before TLS and DLL initializers. WINE_AROS_CEF_MEM_RESET=1 explicitly
enables a strict mapped-image fingerprint; the vendor file stays untouched.
The i386 ntdll reference rebuild matches all loaded deployed sections except
the debug timestamp. Candidate790b5120 replaces only loader.o and is installed
and read back byte-identical through the Native agent before starting Wine.
The actual selector executes on HOST with the original165MB vendor image at
two addresses, validates the exact four-byte mutation and refusal controls.
These controls do not qualify AROS copy-on-write or application speed.

Fresh session cef-loader1 uses LinuxHost-frame2, NTSync, original Qt/CEF and
the optimized kernel. The actual process prints AROS_CEF MEM_RESET selected
at base6c8c0000 in multiple CEF processes. This establishes loaded selection,
not Battle.net acceptance. Startup is observed passively; no game download.
Build/deployment/replay/HOST receipts are in Build/w-wine-cef-reset1; display
evidence is internal at ~/Library/Logs/AROS/BattleNet/cef-loader1-startup.

The180second capture completes53 pixel changes and61 Native frames, but a
56.316second unchanged spinner FAILs startup responsiveness. Win340/TID344 is
confirmed CrBrowserMain by the sampler; three samples resume successfully and
complete auxiliary1 with exit0. Its stack is in NtQueryAttributesFile through
battle.net.dll, not the old CEF loader lookup. Message counters then reach
390 timers/391 calls in10seconds and9984ms in PeekMessage; another interval
586 timers/591 calls spends10010 of10086ms there. Original Qt's timer-drain
defect persists. Combining its source-bound correction with the confirmed
CEF selection is the next targeted candidate; do not qualify this launch.

The independent vCPU sample remains busy in kernel/GIC/spin-unlock work.
Kernel BSS has a separate runtime address because kernel.resource is ET_REL:
the initial text-base-plus-BSS-offset counter attempt is explicitly invalid.
Decode the relocated MOVZ/MOVK reference in AROSApplePageProtect to bind the
real BSS. Over45.103seconds,98868 no-op checks avoid98863 rendezvous; memory
notification deltas are330/74, while CPU1 requests97289 other notifications.
Thus the no-op mechanism executes, but it does not eliminate scheduler/other
IPI traffic or the application's timer flood. This is not an A/B speedup claim.
Counters and invalid-address classification are retained alongside the build.
functional-verdict.json records FAIL_STARTUP_RESPONSIVENESS; VM74393 and
cef-loader1 remain live and bounded, primary1, auxiliary1 complete, relay9236.

## 2026-11-12 — User-visible Oops fails endurance; Diablo auth deadline captured

frame-discard1's240second passive startup capture completes555 Native frames,
but it does not qualify usable startup speed. A later direct probe and fresh
QMP screenshot show connected Home with74 loaded images. One initial DOM error
indicator was wrong: the unbounded /oups/i expression matched Groups. Preserve
page-state.json as invalid error classification; page-state-corrected.json uses
word boundaries and reports no error phrase. Do not use this false positive
to dismiss John's real observations at startup or opening Diablo.

Physical click111,115 selects Diablo without clicking Install. Start the
2100second --install observer with internal evidence in
/Users/jkn/Library/Logs/AROS/BattleNet/discard-stability-20261112-1813. Early
transition samples time out; later product/news/root reply in22–115ms while
the retained old homepage target continues to time out. Screenshots reach the
Diablo install page. These replies are not a visible-error/stability PASS.

John reports actual Oops both at startup and opening Diablo, and challenges
the35minute wait. Endurance was premature: stop the owned observer40656 via
SIGINT only after checking it has no control subprocess in flight. The guest,
client and relay remain live. functional-verdict.json explicitly FAILs visible
stability; result.json's KeyboardInterrupt is intentional observer termination,
not a VM crash. Use at most10minutes for this diagnostic and stop judging a run
as healthy as soon as Oops occurs; long game-session criteria are separate.

Attach Runtime/Network directly to the known product and root target IDs,
avoiding repeated discovery of the stuck old homepage. Product's first attach
resets; its bounded second attach succeeds. Runtime console history records
auth/token timeout1500ms at2026-11-12 17:15:32.280869UTC (18:15:32 local) on
product target73F8D64DF9ED3CE3E0186E70E7AF9EBF. Attachment is later; this is
cached history, not a newly generated request. Metadata is in
/Users/jkn/Library/Logs/AROS/BattleNet/frame-discard1-product-errors-1817/
73F8D64DF9ED3CE3E0186E70E7AF9EBF-2.jsonl. No token/header/body retained.
Earlier Home history has a fetch TypeError at18:11:11 local; startup Oops is
not yet completely correlated. Source MEM_RESET change resolves a separate
observed loader dependency; it does not fix these authentication deadlines.

Live cohort remains frame-discard1, QEMU77927, kernel sequence41, frame2
controller/NTSync, Qt397f diagnostic and CEF36772f diagnostic. Primary1,
auxiliary8 belongs to the last Agent snapshot; do not steal its slot until
runner completion is verified. Proxy9235. Client/proxy deadline1794505857
(18:50:57 local); runner bound is longer. New short product/root CDP captures
are bounded30seconds, unified exec handles73542/27218. No game download.

## 2026-11-12 — Select Chromium's existing discard fallback in the lab

The matching vendor disassembly confirms that main316 is making the lazy
DiscardVirtualMemory lookup while discarding PartitionAlloc pages. The retained
source/initializer select the same fallback when the optional function pointer
is NULL. Our Wine DiscardVirtualMemory already implements MEM_RESET, so choosing
that existing path avoids both module/procedure lookup without bypassing DLL
notifications, changing locks or misreporting Windows version.

Create private local ../cef-aros, separate from the existing native Chromium124
port. It pins Chromium108.0.5359.125 commit5b477e094962242f87536cc5089044bd37c0f052
and that exact source file, carries its BSD notice/source patch and an MIT
hash-bound vendor diagnostic. Source-file replay passes; this is not a full
Chromium build or a source-built CEF release. Diagnostic candidate changes only
four bytes at initializer RVA9814618 fromFFFFFFFF to00000000; relocation scan
proves ASLR cannot turn the NULL initializer into a different pointer.
Original vendor SHA40a9dbe47f3a2b76d1065db8ac11a0f92bc0d5c0f938050ec252f8f28eeec91f;
candidate36772f9ae4041f2d70395843a1cfc7624ad869aae58c6495550fcec5125e718e.

Actual installed libcef.dll is copied through Native transport and matches the
original hash exactly. Main312 termination gives wrapper exit24; QUIT2 retires89
Native workers, libraries, sockets and NTSync. Only after this verified retirement
is the candidate installed, with the agent's flushed-file CRC readback receipt.
Build/w-cef-discard1/{candidate3/result.json,deployment-put.json,source-replay.json}
are authoritative. candidate/candidate2 receipts predate patch-context cleanup;
their bytes are identical but candidate3 binds the final source patch.

frame-discard1 starts in the same live VM/kernel41/controllerframe2/NTSync with
the same Qt diagnostic and message tracing. Its240second passive display and
network captures run under /Users/jkn/Library/Logs/AROS/BattleNet/frame-discard1-display
and lab/frame-discard1. Primary1/client2700s, proxy9235/2700s, auxiliary0.
At73seconds it has three Native frames; no usable-homepage or stability pass yet.
QEMU77927 remains supervised. No Diablo download; no source or branch pushed.

## 2026-11-12 — Identify a distinct Chromium allocator/loader lock inversion

frame-qt1 fails the210second display observation: zero Native frames. Active
Win312 Qt branch bytes match397f4542; the correction was actually loaded, but
this attempt never reaches its GUI message loop. Do not call this a Qt speed
regression or use the missing timer counters as evidence of corrected delivery.
Agent HTTP readiness6234ms and Battle.net creation7538ms precede the stall.

Eight main-thread captures and an all-thread capture resume every suspension.
Win312/TID316 waits in NtWaitForAlertByThreadId/RtlpWaitForCriticalSection.
The independently read i386 loader_section, exact RVA851d8 from the deployed
ntdll's symbol table, has lock_count2/recursion1/owner444. Two earlier reads
at851e8 are invalid: that stack address is the semaphore member, not the start
of the critical section. Discard their nonsensical owner values.

Larger stack snapshots bounded by VirtualQueryEx and EBP chains distinguish
real callers from stale stack candidates. Main316's chain is RtlEnterCriticalSection,
LdrGetDllHandleEx, GetModuleHandleW, libcef19e589b/37481de/3747de8. The module
argument resolves to Kernel32.dll in the retained client image. Owner444's chain
is RtlAcquireSRWLockExclusive, libcef37482f0/3731a86/3730591/3a7363f/3a4bc97/
3a4bd6c, MODULE_InitDLL, loader_init, LdrInitializeThunk. Repeated captures stay
there. This is a concrete allocator/loader lock-dependency stall, not proof
that every Oops is the same failure. Earlier GetVersionExW/heap guesses from
untyped stack words are discarded; they are not in the EBP chain.

Chromium108's page_allocator_internals_win.h matches the lazy
DiscardVirtualMemory lookup and MEM_RESET fallback in that disassembly:
https://github.com/chromium/chromium/blob/108.0.5359.125/base/allocator/partition_allocator/page_allocator_internals_win.h
Our Wine DiscardVirtualMemory itself calls NtAllocateVirtualMemory(MEM_RESET).
Investigate selecting the allocator's existing MEM_RESET fallback in a
source-bound lab variant, avoiding lazy module lookup under its lock, rather
than bypassing DLL notifications or weakening the loader lock. No such variant
has been built or deployed yet. CrossOver26.1's inspected loader/SRW source
does not supply a simple different GetModuleHandle locking path.

The CPU sampler previously grouped AROSAppleKernelIdlePoll as useful kernel
work. Disassembly proves it is busy idle polling. It now reports idle_poll
separately: live80-sample observation shows CPU0/1 at83/80percent polling,
13/10percent other kernel, rather than interpreting the old97/93percent total
as productive kernel work. Polling is not WFI and can still consume host CPU.
Raw previous summaries remain retained with this correction.

Evidence and matching DLL readbacks are internal:
/Users/jkn/Library/Logs/AROS/BattleNet/frame-qt1-display/{host-args.log,
host-main-chain.log,host-chain.log,cpu-idle-classified.txt,ntdll-active32.dll,
kernelbase-active32.dll,ws2_32-active32.dll}. ntdll matches the earlier copied
d96d32336b8a DLL exactly. Build/w-lock-owner1 holds diagnostic binaries. Main
Win312 remains live for inspection; auxiliary11 is the last submitted command,
primary1, QEMU77927, sequence41, frame2 controller/NTSync, Qt diagnostic.
No game download. Scoped retirement and a recorded Qt selection are required
before changing its loaded DLLs; no kernel change is justified by this capture.

## 2026-11-12 — Measure main-thread timer saturation and trial the existing Qt correction

frame-msg1 uses reference kernel sequence41, shared POSIX controller
LinuxHost-frame2, NTSync enabled and the installed bounded message/hook counters.
Actual Win340/TID344 is independently identified as CrBrowserMain by the
role helper. One10009ms interval removes227 timers, zero other messages, zero
empty peeks, spending9881ms in PeekMessage. Another11262ms interval spends
7335ms there. Hook start/next/finish RPCs dominate callback-only time; inclusive
callback timing must subtract nested next-hook RPCs before interpretation.
This is a measured saturated native-message drain, consistent with the Qt
posted-event starvation defect already reproduced by the public-API fixture.
It does not establish that every spinner/Oops shares this cause.

Passive210second capture finishes with27 Native frames and a93second unchanged
center region. The viewed framebuffer is blank/dark, not a usable homepage;
unchanged pixels alone are not a frame-rate metric. Network observation has
80 discovery failures, only one late target enabled and6 events: not evidence
of healthy HTTP. The last role helper overlaps the end of this capture and
finishes normally without thread suspension. Preserve the80-sample independent
CPU inspection, host-before-stop.log and final logs in
/Users/jkn/Library/Logs/AROS/BattleNet/frame-msg1-display.

Verified main-process termination340 yields wrapper exit24. QUIT2 retires156
Native workers, closes libraries and leaves zero sockets/NTSync resources.
Only after this retirement, Native readback verifies vendor Qt bb171aea9b12;
the existing qt-aros source-correlated eight-byte diagnostic397f45420b92 is
installed and fully read back. qt-deployment.json records both hashes and
the pre-write retirement. This is not a source-built Qt or a new patch.

frame-qt1 keeps this VM/kernel/controller/NTSync and bounded message tracing;
only the selected Qt differs. Its passive210second display/network capture is
running. Warm session ordering is a timing confound; do not call a faster
launch an isolated speedup. The earlier Qt trial failed to stabilize CEF, so
acceptance requires actual progress and the disappearance of timer saturation,
not merely successful deployment. No game installation is requested.

## 2026-11-12 — Locate slow loading before Native frame drawing

The completed fat-wide1 internal300second observation fails root-page
responsiveness. Restoring the old controller alone (fat-oldio1) does not restore
startup: no CEF targets within180seconds and the adjacent local CEF fixture
also fails to load. These are failed application attempts, not stability passes.

Install the preserved reference kernel as boot sequence41, slot0, keeping the
wide FAT handler. Bundle0799ac769b22a48f335066d43906795ee33c380111224a920ebfff418de28670
uses Build/w-bnet-reference-kernel1; sequence40 is the rollback. The no-op page
optimization remains in source. refkernel-posix1 passes the local CEF fixture
and its real BMP, then actual Battle.net root/content targets answer by120seconds.
Cold reboot and fixture ordering differ: this does not isolate a kernel cause.
A small visible RAF marker achieves43.6 changes/s, not whole-page/game FPS.

Runtime console history identifies two auth/token1500ms deadline failures at
client117/203seconds and one fetch exception. A later token-presence probe
answers in40.9ms. This is consistent with John's successful Reload, without
proving that every Oops has the same cause. Original browser timestamps are
retained to distinguish console history replay from new failures. Evidence:
lab/refkernel-posix1/network-1794499784638686000. No raw console arguments,
credentials, headers or bodies are retained by this metadata observer.

Add an opt-in-independent Native display ring and a passive QMP observer.
frame-start1 records actual loading-spinner interflush gaps of5.09/4.67/9.94s
and later48.79s. Native draw time is mostly13–321us, so those stalls occur
before drawing. The bounded ring changes no rendering behavior and logs no
per-frame text. Runtime.enable shares each Network WebSocket rather than
doubling relay admission. Python lab controls pass11 tests.

The targeted NTSync-off comparison frame-server1 is worse: first frames at92s
and only11 frames in210s. Its display handler admission is0–155us; this limited
sample does not exclude delay on other RPCs. Reject disabling NTSync as a fix.
Main Windows process296 terminates and runner QUIT is acknowledged, but Native
controller retirement fails to finish. Preserve host-after-stop.log and the
independent80-sample vCPU inspection before scoped guest flush/shutdown.
Do not describe this as clean controller retirement. Internal evidence roots:
/Users/jkn/Library/Logs/AROS/BattleNet/{frame-start1-display,frame-server1-display}.

The next diagnostic restores NTSync, uses LinuxHost-frame2 and activates the
existing bounded WINE_AROS_TRACE_MESSAGES counters for PeekMessage and hooks.
Active win32u.so is source-bound to Build/w-wine-message6; logged module file
offsets require adding PT_LOAD's0x10000 delta before addr2line. Earlier direct
offset symbol guesses are not reliable. No game download has started; the
initial-load Oops, spinner latency and long-session install bounds remain gates.

## 2026-11-12 — Retain diagnostic evidence independently of the external disk

John confirms Diablo belongs on the external disk. The live QEMU WORK image is
/Volumes/AROSWORK/aros-project/Build/w-bnet-tdstate/profile/runtime/System.img;
Wine's C: is inside that image. No game download is started. Internal Mac logs
are independent of the external game/VM storage.

fat-wide1's180second startup observation completes but fails the application
responsiveness requirement: the homepage target replies, resources://home
times out. No stability PASS follows from observer completion. Renderer776/
TID780/client5 has eight identical NtWaitForAlertByThreadId captures, with
RtlWaitOnAddress/RtlSleepConditionVariableSRW stack candidates. Browser360/
TID364 varies through win32u/message APIs. Every suspension resumes and both
helpers finish. This resembles the previously recorded startup symptom; a
condition-variable wait alone does not establish a lost wake or deadlock.

The actual installed i386 ntdll/kernelbase are copied and symbolized, avoiding
guessed addresses. Identity,35-minute reference verdict, FAT construction/
installation receipts, actual large-file PASS and thread records are also
copied to /Users/jkn/Library/Logs/AROS/BattleNet/fat-wide1-20261112-1627.
A300second --install observer writes fresh host/Agent samples there, pending
completion. Its PID/session is recoverable from the command line and runtime
state; the application remains live for inspection. VM PID57702, boot sequence40,
controller LinuxHost-shared-posix2, no game installation. The one-hour runner/
45-minute client limits remain explicit gates for a longer attempt.

The observer accepts --out for a fresh independent host evidence directory.
Subsequent observers retain screenshots there too, with unique staging names
so another observation cannot overwrite their earlier images. The running
300second observer predates that screenshot change; its screenshots remain on
the external run directory. Host/Agent log copies already use the internal
directory. This distinction is recorded rather than claiming full independent
screenshot coverage for that running observer.

## 2026-11-12 — Complete35-minute observation and repair actual2GiB write failure

data-noop1/observe-1794493800 completes2100.005s. All70 samples have four complete
CEF targets,280 replies, median26ms/max102ms, no captured thread-run failure,
CEF fatal, Wine protocol error or capture failure. Its verdict.json is PASS
for that responsiveness/error scope only, not memory growth, download or game
FPS. Controlled main-process termination followed by runner QUIT drains211
native workers, sockets and NTSync; controller exits0. No download starts.

win-install-snapshot32 actually runs under Wine, exits0 and copies the newest
Agent log's75805bytes plus guest-space metadata to the Mac. The observer's
--install mode also captures successive closed Agent snapshots during startup.
Evidence is Build/w-install-snapshot1/ready.* and
lab/shared-posix1/observe-1794495985. These raw application logs stay private.

The shared-POSIX controller passes the actual Windows3GiB empty-file seek/EOF
probe, unlike the old DOS shim. But real sequential writes expose a second
problem exactly at2147483648: native errno1207 (DOS ERROR_OBJECT_TOO_LARGE
encoded with1000), returned Linux EIO5 and Windows21. LXFSIO preserves the
operation/count/offset/path. The3GiB+1MiB fixture stops at block2048 and is
removed. Thus past-EOF success alone was insufficient. Source file-provider
alarm removal does not change that distinction.

Core a043a79215 adds MorphOS-style wide seek/resize packets to FAT, wide
examination metadata, AROS64 size/position queries and checked signed64-bit
offset arithmetic over FAT's unsigned32-bit storage range. It preserves the
physical4GiB-minus-one per-file limit. Resize uses the same allocation/rollback
path, including read-only refusal. The HOST128-bit oracle passes101800 ASan/
UBSan boundary/random cases. Three changed objects compile and link in isolated
Build/w-fat-large1; the rebuilt prechange handler is byte-identical to the
actual installed878269c2e7cb, although it differs from the older SDK module.
The build receipt records both references rather than claiming SDK equality.

The stopped lab receives both bundle and SYS:L/fat-handler copies, readback
verified. Slot1/sequence40 boots without fallback, keeping sequence39 rollback
and the unchanged data-noop kernel. Native SMP/W^X/reclamation controls pass.
Actual i386 Wine large-file diagnostic writes3222274048bytes, FlushFileBuffers,
closes/reopens, verifies size and selected full blocks around2GiB/3GiB, removes
the fixture and exits0. Evidence: lab/fat-wide1/host-large-file.log and
w-fat-large1/{build.json,install/result.json}. This is selected readback, not
power-failure recovery or a complete game installation.

shared-posix1 eventually paints authenticated Home but startup exceeds the
reference. Its wrapper is terminated directly before QUIT, unlike data-noop1's
main-process stop. Native cleanup does not finish and logs refused memory
faults; independent CPU capture is cpu-retirement.txt and crash collection finds
no completed crash report. Preserve that failure; do not attribute it solely
to the provider or call it clean rundown. Guest flush and scoped QEMU shutdown
complete before changing FAT. fat-wide1 subsequently launches actual Battle.net
with the new provider/FAT; its startup observation is pending. VM bound21600s,
runner3600s/client2700s; extend runner/client before a longer download.

## 2026-11-12 — Prepare large-download diagnostics and shared file provider

The actual Windows storage-readiness32 probe in data-noop1 reports about123GiB
available but fails a read at the empty file's3GiB position with error21.
The file remains size0 and is removed. No Diablo download is started.
The direct DOS shim has32-bit offset checks and duplicated file semantics;
the selected shared POSIX provider already owns64-bit positions, shared
descriptor admission/locking, logical past-EOF reads and flush semantics.

LinuxHost-shared-posix2 uses that provider on admitted native workers. Queued
I/O uses genuine pread/pwrite rather than moving a shared descriptor cursor.
Gap extension keeps ftruncate, which the selected POSIX pwrite requires;
failed extension no longer falls through to an unbounded manual zero loop.
Read/write/truncate failures retain native errno and map the actual Linux error,
with LXFSIO operation/offset/count/path records rather than reporting every
write failure as full disk. The old application session stays unchanged during
its35-minute observation; Wine integration of the candidate is pending.

The isolated native candidate runs file-provider under served/SMP/native-I/O
beside the application: two workers, shared descriptor, dup cursor, positional
I/O,3GiB EOF, zero-length writes, small zero gap, flush and reopen pass. It writes
2049bytes, removes the fixture, exits0 and drains workers/sockets/NTSync.
Evidence: Build/w-file-provider1/{guest.log,host.log}; candidate binary in
Build/w-linux-host-shared-posix2. The unsupported alarm call is subsequently
removed from the probe source; the outer controller/VM bounds apply. This
does not qualify actual multi-GB writes or Wine.

observe-bnet records host free bytes as well as controller failures, preserving
event logs when new LXFSIO records appear. Optional --install reserves the aux
slot for win-install-snapshot: Windows shared opens read the newest Agent log's
last256KiB and record guest space; subsequent observer samples copy the closed
files to the host. Raw application tails remain private. Snapshot compilation
passes Wall/Wextra/Werror as i386; binary81520af13dda is delivered. Runtime
snapshot qualification is pending. Existing runner/client one-hour limits must
be extended and independently recorded before a long download.

## 2026-11-12 — Isolate CEF under load and reject unqualified spinlock change

Actual data-noop1 subsequently passes the complete local CEF paint/closure
control and starts Battle.net. The first all-complete two-target sample is
about87.7s after client request versus200.4s in cef-clean1; these are two single
runs with30s observation intervals, not a controlled startup distribution.
Home and Diablo IV render with images and content; Install is visible and not
clicked. No CEF fatal is captured. The public auth bridge reply takes44.5ms,
with only token presence retained. Actual framebuffer samples without input
motion observe46.78 and50.55 updates/s on the small root/Diablo markers;
JavaScript counters440/482. These are small-overlay observations, not game FPS.
Physical USB input through the French keymap/Wine/CEF yields exactly
"azerty éèçàù", "ê" and "@" in a temporary diagnostic field, then removes it.
This does not qualify every application's editing/shortcut behavior.

QMP counter window2 records310247 attempted unchanged-data batches, all avoided,
over15.006s of the actual client. The total stats also contain real mutations.
Readback binds LinuxHost to SHA f414fb52d6e3. The first counter window's no-op
address is invalid: kernel text and BSS relocations differ. Window2 derives the
address from the logged IPI counters and both symbols' shared ELF section5.
Its JSON retains the correction. The250-sample application CPU snapshot has
48/36percent kernel and23/22percent guest; phase differences prevent attributing
the whole change from cef-clean1's67/78percent kernel solely to this patch.

The old four-slot DevTools relay saturates when four persistent Network.enable
connections are open; concurrent discovery errors are observation failures,
not client failures. Deployed the already-qualified slots8 relay782ce8831ffd
at guest9226 and migrated host19224 without restarting the application. All
four targets then answer in roughly20–64ms. The long observer restarts from
that migration (observe-1794493800,2100s); its final stability verdict is pending.
The interrupted earlier observer explicitly records KeyboardInterrupt. Lab proxy
selection persists the chosen binary/port across boots; QMP retries connection
admission only, never a submitted action. No30-minute acceptance is claimed.

After the external volume returned, cef-clean1 boots the reference kernel and
runs CEF19 without Battle.net/Agent. Win220 loads the local fixture, executes
JavaScript, saves the correct800x600 OSR image and closes normally: RESULT
loaded1/error0/closed1/painted1/saved1; runner job1 exits0. DLL load tick28911,
JavaScript tick38617. The saved bitmap is inspected. This qualifies this local
paint/closure run only. The earlier ipv6-restart2 run reached WEBKIT_READY but
never recorded page load or fixture paint before unplug; it was not a pass.

cef-clean1 then launches actual Battle.net (Agent HTTP2262ms, creation2354ms).
Its early target probes time out, then resources://home replies at120s and both
targets reply at150/180s. Observation is deliberately stopped at184.695s for
the kernel comparison; no permanent stall, fatal or stability pass follows.
The browser's full thread sample resumes every captured thread. Renderer1116
has already exited when its later helper runs (exit3); that is not a valid
renderer stack. An incorrectly named earlier sample helper exits2. Preserve
those failures rather than counting them as captures.

Independent250-sample QMP observation during application startup puts CPU0/1
at67/78percent kernel and3/1percent guest; frequent sites include spin unlock,
GIC and exception dispatch. These are sampled occupancies, not causal shares.
A QMP snapshot of existing IPI counters also shows heavy memory notifications.
Core905b1865a2 removes DSB/SEV after spinlock release, using the architectural
exclusive-monitor event. Isolated build w-linux-kernel-monitor-event1 reproduces
the SDK baseline, and slot0/sequence37 boots and passes its native SMP controls.
However monitor-event1's CEF local run is slower and has load/JavaScript without
the fixture-paint/closure result within the60s observation. Reject the candidate;
this does not prove an architectural or hypervisor defect. Core1589c2122d reverts
it. w-linux-kernel-monitor-rollback1 reinstalls the exact reference bundle
5a36b977db2c at slot1/sequence38 before further work.

Core d999b350fd instead preflights unchanged NX data permissions in the native
root and every retained restricted alias under PageMapLock/coordinator. Exact
backing, AF and access bits must agree before omitting a remote rendezvous;
executable requests and actual changes keep the mutation path. HOST production
walkers pass both granules and17 existing negative controls; the alias/bridge
fixture passes9 controls, including omitted native/alias checks. Its first two
runs expose fixture expectation/unused-variable failures, corrected in host3.
Build w-linux-kernel-data-noop1 reproduces baseline ELF sections/relocations;
slot0/sequence39 boots without fallback and passes concurrent W^X/reclamation.
Actual CEF/Battle.net testing is in progress in lab/data-noop1. Debugger counters
AROSAppleProtectionNoopStats count attempted/avoided batches; no speedup claimed.

WineDev reconnects after an unexpected transport break and exits on explicit
close. The built reconnect2 agent is deployed and has reconnected after two
failed path transfers in ipv6-restart2. This is development-transport recovery,
not filesystem recovery after disk loss. The exact public content chunk fetch
with winhttp-content.exe returned HTTP200/32919bytes/3400ms in that session;
it establishes a working WinHTTP route, not CEF networking.

The kernel builder includes changed generic AArch64 wrapper objects. Lab boot
and session reset client/proxy deadlines so an observer cannot inherit a prior
session's lifetime. Eleven existing lab-tool controls pass. The syscall proposal
is explicitly historical: served-mode same-task handling is already deployed.
No Diablo installation or download is started. All work remains local.

## 2026-11-11 — Presentation candidate stalls during real client startup

wake-french-client1 does not qualify presentation or French input: the first
framebuffer animation probe times out at target discovery; the second reaches
the root renderer before document.body exists. No display-rate number follows.
The shell reaches a full-window spinner, with only one root target and mostly
failed responsiveness samples. Observation2100s is retained, not restarted.
The native CPU snapshot is in slow-startup-cpus.txt; guest execution resumes.
Current renderer Win968/TID972/client6 has12 identical NtWaitForAlertByThreadId
captures, with RtlWaitOnAddress/RtlSleepConditionVariableSRW stack candidates.
Browser Win356/TID360 varies through message APIs. Both12-round captures have
DONE/AUX_EXIT0 and every suspension resumes; no permanent deadlock is proven.

Actual Agent logs record2123 again, a bna copy/extract/update and folder merge at
22:48:31; the retrieved log lengths later remain unchanged. No HTTP408 is
established for this launch. Keep diagnostic-status.json and the raw Agent/CEF
logs before attributing this slower startup to Intuition. The Intuition source
diff against the baseSDK is exactly the four-file composition wake change,
not unrelated UI changes. Active client still uses french2; capacity2's Native
Linux probe is separate. No Windows capacity, display, French or installation
acceptance is claimed.

## 2026-11-11 — Real disk-capacity provider passes Native Linux checks

LinuxHost statfs/fstatfs no longer return the fixed64GiB/32GiB pair for disk
objects. fs_statfs validates pathname/descriptor ownership and queries ROOT
through the shared POSIX statvfs on the controller's first task; it never uses
the stub fstatvfs or locks an already writable-open leaf. Signed negative,
inconsistent and byte-overflow counters fail with EIO. Native statvfs lacks
filesystem magic/inode/flag information, so disk fields remain unknown rather
than claiming tmpfs. Virtual namespaces keep their preexisting capacity model;
this change does not qualify their quotas or available memory reporting.

Build/w-statfs-host3 passes ASan/UBSan conversion/error/namespace controls and
rejects the fixed-count mutant. Initial HOST compilations exposed the macOS
statvfs ABI mismatch and then a signed comparison warning; the fixture explicitly
models the selected AROS64 signed counters. LinuxHost-capacity2 builds with only
the four existing net.c brace warnings; source-receipt.json binds all inputs.

In the running AROS VM, an independent short-lived controller executes the
read-only statfs-capacity1 Linux probe. Actual total137438953472bytes(128GiB),
unit512,268435456blocks,258983104free/available. Path/fd agree; nonexistent/empty
paths, invalid fd and invalid output pointer give the expected errors. Root exits0,
one worker joins, sockets0 and NTSync contexts/objects/waits0. Artifacts:
Build/w-statfs-capacity1/result.json and both native logs. This roughly1second
probe runs alongside wake-french-client1 and is an observation intervention.
The running Wine controller remains french2, so Windows still needs a subsequent
consumer test with capacity2. Large-offset read/write/truncate and recovery are
unfixed; no installation readiness follows from corrected capacity alone.

## 2026-11-11 — Partial CEF stall, unplug recovery and presentation candidate boot

The follow-on yield-client1 observation fails root resources://home responsiveness
about1759seconds after the first four-target ready sample; the other three pages
continue answering. This is FAIL_RESPONSIVENESS_BEFORE_30_MINUTES, not a stability
pass. Role enumeration identifies root renderer Win784/TID788/native310 and
browser Win340/TID344/native196. Twelve root captures show NtWaitForSingleObject;
all14 root threads and twelve browser captures resume successfully. The browser
continues varying through message handling/waits. Root native event waits have
finite deadlines and timeout history, so these captures do not establish a
permanent deadlock or a lost NTSync wake. Keep module-relative stack words as
candidates, not unwound frames. Raw logs and stability-result.json are under
Build/w-bnet-tdstate/lab/yield-client1; role helper Build/w-cef-roles1 compiles
with Wall/Wextra/Werror and actual aux2 exits0 with seven process roles.

The first independent exit watch times out normally after120seconds. Aux7 reaches
READY before a physical main-window close request, but no main exit/retirement
record is observed before the external volume is unplugged. John confirms the
accidental unplug and reconnection. QEMU70093/control70092/watchdog70094 are
terminal; the watchdog's volume guard accounts for stopping on disappearance.
Read-only fsck_msdos of ESP and the WORK section exits0 without a reported repair.
This checks filesystem structure, not Agent-store application consistency.
Terminal log copies and terminal-state.json preserve that distinction.

The boot ramdisk contains only poseidon.library in Libs, not intuition.library;
Intuition must be replaced in its type2 boot component. Removed the unnecessary
ramdisk-file replacement path. install-lab-kernel supports existing non-kernel
components, prepare-only and refusal of reused receipt directories. On an
isolated64MiB FAT fixture, prepare leaves the image byte-identical; installing
produces the identical candidate and preserves the rollback slot/readbacks.
Build/w-intuition-installer-check3/result.json records PASS. Initial checks1/2
correctly fail before image writes because the assumed SYS library is absent.

Actual stopped-profile installation uses candidate25fba2d2350f, keeps kernel
ab5defea30 unchanged and preserves slot0/sequence35. Readback bundle5a36b977db2c
in slot1/sequence36 matches the tested fixture. QEMU76010 boots it with no fallback
and WDEV ready. wake-french-client1 runs LinuxHost-french2, vendor Qt and exit3
helper; observation2100seconds is active. No presentation, French or stability
acceptance is claimed from boot. No game installation/download started.

## 2026-11-11 — Presentation and keyboard candidates staged without active replacement

The1800second yield-client1 observer completes; all four CEF targets respond
on every sampled round from180s through1770s. This is not yet30minutes counted
from first responsive use. A300second follow-on observes the same running client
to cover that window; no application or VM is restarted for the observer handoff.
Presentation intervention results and French dead-key/storage failures remain
separate limitations, so no full stability/performance/install acceptance follows.

The exact Intuition5cd7 candidate, LinuxHost-french2 and independent exit3 watcher
are delivered to inactive names through the native agent. Current Sys:Libs file
is copied to VMWORK0:intuition-rollback-bc31.library. No default library/controller
is replaced. lab/yield-client1/staged-next-candidate.json records binaries,
delivery receipts and current/default identity. Keep the running session until
its follow-on completes; inspect/record real main exit before controller cleanup.
After that, the presentation candidate requires reboot qualification and quiet
framebuffer measurement, and French fixes require actual input tests. Storage
still needs real volume counters and large-offset support before installation.

## 2026-11-11 — Real client storage probe rejects installation readiness

Native Info reports VMWORK0 as128.0GiB,4.5GiB used/123.5GiB free. The Windows
probe in actual yield-client1 reports64GiB total/32GiB available/free, FS NTFS,
confirming the fixed LinuxHost statfs values reach the client. In a new
DELETE_ON_CLOSE empty file, SetFilePointerEx to3GiB succeeds, but ReadFile at
that empty-file offset fails with Windows error21 instead of returning EOF.
Final size remains0 and removal is verified. Aux1/Win1892 exits3 as expected
for an unmet storage requirement. No data is written or file length extended.
Native dio_lseek/pread/pwrite/ftruncate explicitly narrow offsets/sizes to LONG;
dio_fstat also reads only the legacy FIB size. Shared posixc has DOS64 helpers,
but this native path bypasses them. Both capacity reporting and large-offset
semantics require correction/qualification before game installation. No fix is
claimed from inspection alone. Artifacts: Build/w-storage-readiness1/build.json,
lab/yield-client1/storage-readiness-result.json and raw Wine/runner/native records.

The follow-up physicalù sample arrives correctly after delivery is awaited
(french-u-settle.json). The earlier missing trailing character was a premature
read, not a reproducedù translation defect. Dead circumflex prefix remains a
verified defect; its compiled correction still awaits native deployment.

The independent read-only main-exit watch is added to the IPC helper as
--watch-battle-exit PID SECONDS. It verifies Battle.net's image basename, waits
at most120seconds and records the actual status before any wrapper reduction.
Build/w-agent-ipc-exit3 binds the compiled PE32 helper. Current launch keeps its
original helper; use the auxiliary watch at controlled shutdown, and the exit3
helper on a future launch. No watcher runtime result is claimed yet.

## 2026-11-11 — Native presentation wake candidate and French dead-key defect

Actual yield-client1 reaches Home with images and a fully rendered Diablo IV
page/Install button. The later30minute observer is still active, with four
responding CEF targets; its final verdict remains pending. No download is started.
Quiet8second presentation samples observe9.77 updates/s on root and9.86 on the
Diablo webview despite438/481 JavaScript sequence steps. A later quiet Diablo
sample observes18.34 updates/s; a synchronous neutral-input intervention observes
30.40 updates/s on the same small overlay, with394 neutral events over8.008s.
These are capture-limited small-animation observations, not whole-page/game FPS
or a controlled startup ratio. Pointer-motion/root-window interventions slow
animation and are inconclusive; the initial background helper log is empty and
provides no verified wake count. The synchronous native helper exits0 and closes
its device/request/port. Artifacts: lab/yield-client1/presentation-*, corresponding
compose-wake logs; Build/w-compose-wake1 build source/binary and library readback.

The installed Intuition file SHA bc31be1404f4 matches the reference SDK. Its
source presents logical windows at the end of native input processing, normally
about10Hz when quiet. Core5cd7c1b61f adds a resident, preallocated neutral request
that coalesces damage and wakes that existing serialized presentation pass.
No queued window pointer or allocation in the damage callback. HOST admission
passes three allocation-failure unwinds,64 coalesced requests and8,000 concurrent
producer calls; pending-reuse and locked-submit mutants are rejected. Existing
pixel/lock tests pass after repairing their stale struct-extraction boundary.
All203 Intuition objects build in an isolated output, linked library SHA
25fba2d2350f. Initial linking misses collect-aros; adding the matching SDK host
tool path succeeds. Source receipt: Build/w-intuition-wake1/result.json.
The library is NOT deployed; current VM keeps its reference library so the
ongoing stability observation is not interrupted.

Physical French input on pc105_f verifies AltGr+0 -> @ and reproduces dead
circumflex+e -> [ê: a zero-character native dead key incorrectly falls back to
its US positional key. The initial accent string read lacks its finalù; do not
accept that sample as complete delivery. The source correction suppresses native
KCF_DEAD zero output. Control/Amiga letter shortcuts now map the selected layout
with Control removed for lookup, avoiding positional Ctrl-Q on the French A key.
Nonletter shortcuts and modifiers retain positional fallbacks. Extracted HOST
translation checks and two broken controls pass ASan/UBSan. LinuxHost-french2
builds with only the same four preexisting net.c brace warnings; it is NOT
installed. Artifacts: Build/w-keymap-host1, w-linux-host-french2/source-receipt.json,
lab/yield-client1/french-input.json. Native delivery of the correction remains
required. All probe text is cleared from the local friends filter; nothing sent.

## 2026-11-11 — Preserve actual Battle.net wait and exit status

The diagnostic reduced every nonzero client exit to wrapper24, losing the
status needed to distinguish a crash from an ordinary error. win-agent-ipc now
logs the main wait result/error or its exact hexadecimal exit code before
that reduction. The PE32 helper compiles with Wall/Wextra/Werror; no runtime
claim follows. Build/w-agent-ipc-exit2/build.json binds source and executable.
It is not installed into the active session; yield-client1 retains the original
job32 helper so its controller comparison is unchanged. Use the distinct
agent-ipc-exit32.exe on a later launch. The lifetime procedure also documents
the existing forced job teardown and its installation-recovery limitation.

## 2026-11-11 — Served sched_yield reschedules after releasing controller ownership

Linux syscall124 previously acknowledged success without rescheduling its
served caller. It now calls KrnSwitch on that caller after big_unlock and before
returning the reply. Start/demand-fault requests whose word1 happens to be124
are excluded. getrusage previously fabricated a zero144-byte structure, making
Wine NtYieldExecution always report STATUS_NO_YIELD_PERFORMED from equal zero
switch counters. Accounting is not implemented: syscall165 now returns ENOSYS,
so the pinned Wine sync.c takes its supported failure fallback. This is not an
implementation of CPU accounting and does not prove the CEF delay's cause.

The extracted production serve_call HOST spy passes ASan/UBSan; missing-yield
and yield-while-locked mutants each fail their behavioral assertion. Actual
AROS/API39 passes16,384 yields across four joined workers/one watchdog, the
unsupported-accounting result, service-wake1024 replies, and pending-signal
cases. Every root exits0 with native worker/socket/NTSync retirement. Build
has the same four preexisting net.c brace warnings. Artifacts:
Build/w-served-yield-host2, w-linux-host-yield1/source-receipt.json,
w-yield-accounting1/{build.json,run.py,result.json,raw logs}.

The preceding actual hook-cut1 reference eventually displays connected Home
and news images. All targets respond on ten rounds from240s through510s of
the observer;540s and570s become unresponsive again. No CEF fatal is recorded,
but frame6,9 later hits its10s connection timeout.36 bounded main-thread hook
intervals separate RPCs from callback execution: the first spends2761ms in
start/next/finish exchanges and275ms in callback excluding nested next. The
last spends987ms in those exchanges and258ms in callback excluding next,
with1248 hooks. Warm-state throughput differs greatly from startup; no Qt-only
CPU cause or whole-application speedup follows from these inclusive wall times.

Actual webview network capture of Home Reload records two api.blizzard.com
fetches canceled after~6.2s; their preflights return200, CDN/content resources
also succeed, and viewed reload-result.png later shows news/images. No request
payloads, headers or URL queries are retained by the sanitized collector.
Main-window X is requested after the600s observation: the window disappears,
but helper exit24 rejects clean-exit acceptance. QUIT2 then joins200 native
workers and drains sockets/NTSync. Artifacts: lab/hook-cut1/trial-result.json,
hook-stages.json, network-reload.jsonl, viewed screenshots and raw logs.

Actual yield-client1 retains API39/vendorQt and bounded hook/frame traces,
changing the controller to LinuxHost-yield1. Its refreshed slots8 proxy uses
9226, host19224 forwarding follows it, and client lifetime3400s permits a
longer stability observation if startup becomes usable. No installation is
attempted; application benefit and stability remain unqualified.

## 2026-11-11 — Reject sleeping admission after concurrent transport regression

The eight-worker service-contention probe releases32,768 verified explicit
getpid calls through a barrier, reports worker and aggregate monotonic duration,
and joins eight workers plus a60second watchdog. Same VM/API39, no Wine active,
alternating cut1/sleepgate2/cut1/sleepgate2 totals are207763/289094/209099/329016us.
All four runs pass and retire10 native workers with zero sockets/NTSync objects.
Sleeping admission is39–57% slower on this contended workload despite comparable
single-thread timings. Restore the preceding atomic spin/yield lock, preserving
first-task priority and host-job pumping. All Linux source hashes match the
existing cut1 receipt exactly; no rebuild is needed for that restored binary.
The extracted production HOST priority/job/45,000-acquisition check passes
ASan/UBSan and rejects its missing-priority mutant. Yield counts are diagnostic,
not a zero-yield requirement. Artifacts: Build/w-service-contention1 (source/
ELF/controller receipts, alternating runner and raw logs), w-served-lock-host-rollback1.

Actual sleepgate-client1 does not produce a usable UI in600seconds. Only one
of20 probes responds, at510.148s (1.218s, interactive resources home); later
probes fail again. Viewed screenshot shows loading logo. CEF frame5,1 requests
21:43:50.066UTC and times out21:44:00.582; its retry recovers sufficiently for
that one reply. Frames5,6/5,7 later time out too. No fatal is observed before
intentional closure. Twelve intrusive main-thread samples all resume: eight
NtUserPeekMessage, four NtUserCallNextHookEx, with Qt stack candidates. These
are consistent with earlier message-pump findings, not new proof of Qt fault.
A Network.enable capture times out without events; it establishes no network
cause. Verified main312 termination gives helper220 exit24; QUIT2 retires154
native workers and all sockets/NTSync objects. No installation is attempted.
Artifacts: lab/sleepgate-client1/trial-result.json and referenced raw captures.

Next diagnostic hook-cut1 keeps API39 and vendor Qt, restores LinuxHost-cut1,
and enables the existing bounded message/hook-stage traces to separate server
RPC delay from callback execution after the page-copy removal. It is not a
startup timing comparison because tracing changes the workload.

## 2026-11-11 — Park contending served handlers, retain atomic fast acquisition

LinuxHost admission parks ordinary contending handlers instead of spinning and
repeatedly KrnSwitch'ing. First-task priority remains; it continues host_jobs
while waiting because the owner can be waiting for delegated native I/O.
An admission mutex protects condition publication, separate from logical
ownership. SC waiter count registration/recheck and unlock/count load prevent
missed wakes. The initial all-mutex prototype passes semantic tests but costs
1.085–1.150s per65,536 explicit getpid calls versus reference0.635–0.790s;
it is superseded before any Battle.net launch by an atomic uncontended path.

Extracted production HOST tests:20 delegated-job/priority rounds and45,000
exclusive acquisitions with eight workers pass under ASan/UBSan. A compiled
missing-priority mutant is rejected by the competing-handler assertion.
Actual AROS sleepgate2 passes service-wake1024 replies, pending-signal cases,
memfd-private35 checks, every root exit0 and worker/socket/NTSync cleanup.
Same-VM old/new/old/new transport totals:745144/787468/701893/670695us.
This removes the prototype's large uncontended regression; it does not establish
application speedup. Only the controller changes; kernelAPI39 and vendorQt stay.

Artifacts: Build/w-served-lock-host3, w-linux-host-sleepgate2/source-receipt.json,
w-sleepgate-aros2/{run.py,result.json,raw logs}. Preexisting host trace hunks and
net tracing remain separate dirty work. Four preexisting net.c brace warnings.
Actual Battle.net trial is next; no stability or30-minute acceptance yet.

## 2026-11-11 — Qt diagnostic does not prevent the actual CEF frame failure

Warm trial cef-qt-handshake1 retains API39/LinuxHost-cut1/NTSync and the frame
vmodule switches. Native readback verifies the vendor referencebb171aea, then
candidate397f4542; live Win312 confirms both corrected timer branch bytes.
Agent HTTP ready6350ms, client creation7051ms. CEF starts but the first page
fails3s Runtime.evaluate probes from180s onward. Viewed180s screenshot is blank.
First frame request21:25:22.559UTC; later requests21:27:53.469 and21:29:14–19.
Frames5,6 and5,7 time out;5,6 fails fatally21:30:09.036. Observer600s ends
CAPTURED_CEF_FATAL at487.741s. This rejects Qt patch alone as a sufficient fix;
it does not isolate a performance regression because warm state and capture
schedules differ from the vendor trial.

After >300s unresponsive startup, twelve intrusive main samples (Win312/TID316,
CrBrowserMain) all capture/resume successfully, aux2/Win1012 exit0. Besides
PeekMessage/hook waits, candidates include Qt event/timer dispatch, WINMM and
Battle.net callback paths. The corrected loop does not make the client usable.
No installation is attempted. Final exact main termination aux3 succeeds;
helper220 exit24 and QUIT2 submitted. Verify final-host cleanup and vendor DLL
restoration record before the next trial.

Artifacts: Build/w-qt-handshake1/{deployment.json,vendor.dll,installed.dll},
lab/cef-qt-handshake1/{qt-comparison-result.json,main-sample.log,closing-runner.log,
final-wine.log,final-host.log,observe-*}. Both observation tools are terminal.
One transient runner-log read returns guest-file-unavailable during closure;
re-reading the same live session confirms termination rather than restarting it.

Next evidence-led change: replace ordinary served-controller lock waiters'
spin/KrnSwitch loop with sleeping admission, while preserving first-task priority
and host_jobs servicing (an owner may depend on the first task). Blindly blocking
that first task on the ownership mutex would deadlock native I/O. Current AROS
pthread mutex uses Exec sleeping semaphores; cond signal can coalesce on an
already notified waiter, so any gate must recheck predicates under its mutex.
Test ownership, prioritized admission, native-job progress and repeated contention
before actual service-wake/memfd/Wine checks. No lock implementation changed yet.

## 2026-11-11 — CEF connection traces correlate failure with the Qt browser pump

cut-client1 is retired: verified Win340 termination, helper exit24, QUIT2,
174 native workers joined, zero tracked sockets/NTSync resources. VM70093 stays
up on API39/LinuxHost-cut1. cef-handshake1 never executes Wine: Execute treated
unquoted semicolons in BATTLE_EXTRA_ARGS as a comment and LinuxHost printed
usage. bnet-lab.py quotes/escapes the native argument and rejects newlines.
Corrected cef-handshake2 reaches BATTLE_EXTRA_ARGS_APPLIED, Agent ready6094ms,
client creation6781ms; frame_impl verbose connection traces execute. This is
an instrumented warm diagnostic, not a speed comparison.

Sampler thread descriptions identify Win340/TID344 as CrBrowserMain and
Win804/TID808 as CrRendererMain. First51-thread capture has one unreadable
stack (TID608) but every context is captured/resumed, aux2/Win588 exit0.
The next32 main samples include filesystem queries, Battle.net and libcef
execution (aux3/Win744 exit0). After the first frame request21:17:27.038UTC,
12 renderer samples share NtWaitForMultipleObjects and identical stack address
candidates, aux4/Win948 exit0. This temporary wait is not a permanent deadlock:
new frame requests later appear and frame5,5 eventually logs CONNECTION_ACKED
on detach. The exchange works for at least that frame.

Frame5,7 requests connection21:19:30.118, times out21:19:43.361,21:19:54.461,
21:20:05.653,21:20:17.137, then fails fatally21:20:17.190. The first timeout
triggers32 main-thread captures (aux6/Win988 exit0):24 NtUserPeekMessage,
6 NtUserCallNextHookEx,2 ntdll+4c22c, all with Qt-dispatch stack candidates.
No libcef PC occurs in this retry-period sample. This supports investigating
Qt pump starvation, but sampling perturbs scheduling and is not causal proof.
139 total contexts were resumed; one stack read failed. Artifact handshake-result
records both facts rather than claiming every stack succeeded. DevTools returns
one webview and one page once, then another query times out. Screenshot shows
loading logo; no stable client or install acceptance.

Artifacts: Build/w-bnet-tdstate/lab/cef-handshake2, especially handshake-result.json,
handshake-final-wine.log, final-host.log, inspect-runner.log, pending-frame.png.
Observer88687 and trigger22707 both terminal. Targeted main termination aux7
succeeds, helper220 exit24, QUIT2 submitted; verify final cleanup before any DLL
write. Next focused A/B uses the existing hash-bound Qt timer diagnostic with
this same kernel/controller and frame traces. Its earlier failed whole-client
trial does not answer whether it removes this observed pump starvation.

## 2026-11-11 — API39 actual client startup and observer-port correction

cut-client1 confirms private partial-unmap intervals with0 copied pages and0
peers held. Agent HTTP ready6172ms/client creation6963ms; UI not yet usable.
Independent200-sample startup CPU0 remains kernel66/native26/guest8 percent,
so removing copying has not established that all scheduling delays are solved.

After reboot the slots8 proxy was started without its optional port argument,
therefore bound9224 while host19224 forwarded9226. Serial revealed the mismatch;
QMP forwarding and state were corrected to9224 without restarting the app or
observers. First roughly60s probe failures are harness errors, not evidence of
app nonresponse. A later direct HTTP query still timed out; screenshot was
viewed and shows gray Workbench/tiny client window. Observer1800s and auth
probe300s remain active; see current handover for live handles and bounds.


## 2026-11-11 — Capture actual Windows threads after the CEF timeout

cut-client1 observer ends CAPTURED_CEF_FATAL at245.665s: frame21474836481
connection timeouts21:06:59.976,21:07:11.116,21:07:22.192,21:07:33.259UTC,
then FATAL21:07:33.296. Auth probe ends NO_CONTENT_TARGET, so no actual auth
bridge duration is measured. API39/cut removes the mapping-copy cost but does
not fix this application failure. The first discovery interval had the separately
recorded proxy-port error; it is not application latency evidence.

Pinned CEF a98cd4c source confirms renderer FrameAttached waits for browser
FrameAttachedAck,10s timeout, three retries delayed1s. Browser FrameAttached
runs on CEF_UIT and sends ACK before queued renderer actions and client frame
notifications; detached browser_info returns without ACK. This narrows the
exchange, not the reason it fails in the vendor binary. The launch argument
ipc-connection-timeout=600 is not this fixed frame timer. Both main and child
processes use Battle.net-before-alias, the explicitly selected diagnostic install;
the directory name alone is not evidence of mismatched binaries.

A new i386 thread sampler compiles with warnings-as-errors. Actual mainWin340/
TID344 has12 successful suspend/context/read/resume samples,4–24ms each,
aux2/Win1196 exit0. PCs include NtUserPeekMessage, NtUserMsgWaitForMultipleObjectsEx
and NtUserSetTimer, resolved against the actual fetched win32u DLL exports;
stack candidates point to Qt's dispatcher. The all-thread variant captures55
threads,6–57ms per capture, every suspension0→1→0, aux3/Win1264 exit0.
These are intrusive POST-fatal captures, not a deadlock proof or throughput
measurement. Stack words are candidates, not unwound frames. No suspended
thread is left by either completed inspection.

Artifacts: Build/w-thread-sample1 and lab/cut-client1/{thread-sample-result.json,
thread-sample-wine.log,sample-pending-wine.log,sample-pending-host.log,
thread-sample-final-runner.log,sample-win32u.dll,crash-1.txt}. Current VM70093,
controller70092 and client remain live under their existing deadlines; no game
installation. Next: correlate CEF browser/UI dispatch before ACK expiry rather
than assuming the Qt main thread is the CEF UI thread. The previously tested Qt
binary diagnostic failed whole-client acceptance, so it is not blindly reapplied.

## 2026-11-11 — API39 slicing executes in AROS and removes overlay copy cost

Coreab5defea30 adds versioned cut_memory, root-owned chunk storage with separate
linked-view accounting and atomic native-free references. HOST allocation tests
exercise36 detach/free permutations, including root-first and nested sharing,
and temporary-descriptor allocation/refusal rollback. LinuxHost prepares kept
region state before removal, decommits only the cut interval, then invokes the
kernel cut. Retained private pages need no peer suspension or copying. Partial
shared-view rebuilds still hold peers. On decommit/cut refusal retained neighbours
stay intact; the already removed portion is not transactionally restored.

Kernel w-linux-kernel-cut1 links from clean coreab5defea30 and boots actual
slot0seq35; API39 confirmed in guest logs. Rollback slot1seq34 is the previous
FIFO diagnostic kernel, not44c0b2. Build output label still saysAPI32; actual
header and guest logs identify39. LinuxHost-cut1 source/hash receipt retained.
The new controller requires39. Four preexisting net.c brace warnings remain.

Actual AROS: protected anon-overlay4 cases, memfd-private35 checks, admission9
cases pass with process exit0, workers joined, zero sockets/NTSync. The initial
admission64MiB timings~0.84–0.96s map/~0.78–0.90s unmap are slower than the earlier
reference; not yet attributed by a same-kernel general-allocation comparison.
HOST controller44 preparation/decommit/cut cases also preserve retained bytes
and permissions; preparation failures leave the complete old mapping intact.

Same-kernel/VM overlay comparison old1/new1/old2/new2 uses unchanged ELF with
three4KiB shared overlays per16MiB touched mapping, three rounds each. All36
operations pass markers/shared coherence and clean retirement. Combined medians:
old copy controller26,542.5us, new slicing148.5us (18 samples each). Rangeold
15,591–54,862us, new45–221us. This establishes overlay acceleration, not client
acceptance. Evidence and full bounds: Build/w-cut-aros1/result.json.

Wine session cut-client1 is starting on LinuxHost-cut1, vendor Qt/NTSyncON,
proxy slots8 guest9226. Use agent-ipc-job32.exe, not the old default helper.
No Diablo download. Full application result is still pending.

## 2026-11-11 — Chunked slicing mechanism passes portable and adapter checks

Common core now implements KrnMappingCutChunked and AROSRestrictedRegionCut.
A chunk_offset lets each retained view reference the original page records and
backing ledger. Cuts preserve physical backing, protections, page generations
and native reservation identity; no retained PTE is reinstalled. Caller-owned
metadata must outlive every view. Empty cut interval and drained request leases
are required; shared/publication transactions are refused. Existing runtime
APIs do not invoke this new mechanism yet.

HOST ASan/UBSan: w-chunked-cut-host3 passes existing suites plus20 semantic
negative controls, including new live-page/offset defects. w-region-cut-host3
passes66 cases, including actual service-request pin refusal, hole reuse,
unchanged synthetic PTE invalidation count, retained identities and peer detach.
w-cut-allocation-regression1 passes existing allocation rollback/ownership.
A first new fixture compile used uintptr_t* for a uint64_t* callback output;
corrected. One mutant failed an earlier retained-identity assertion than the
expected submit assertion; its designated detection was corrected and rerun.
No sanitizer failure, compilation failure or timeout counted as a semantic pass.

Not yet: native allocation shared-metadata lifetime/accounting, restricted API
entry, LinuxHost split_private replacement, kernel/guest runtime or application
speed qualification. VM remains unchanged and idle after prior clean retirement.
No Diablo download. Exact source-bound receipts are in those Build directories.

## 2026-11-11 — Job-tree helper retires the actual client session

slowmap-job1 main Win328/vendor Qt verified before exact termination. Helper
reports job_stop=1/error0 and EXIT24 (expected forced main-process exit), then
runner QUIT2 and native153 workers joined, libraries closed, sockets0 and all
NTSync ownership counters0. Session/helper-result.json retains identities and
raw log links. A temporary guest-file-unavailable response was re-polled;
it was not treated as a process exit or reason to restart. No VM reboot.
The observer's120s completion had zero CEF targets and probe errors: no UI,
responsiveness or speed acceptance. This validates the cleanup path, not the
full application or graceful Agent shutdown. No Diablo download.

Source helper and nested-job fixture are integrated. Experimental guest name
agent-ipc-job32.exe stays separate from the unchanged default agent-ipc-lab.exe.
Owned VM17285 remains up and idle between Wine sessions, bounded by22:32UTC;
proxy9226 remains bounded by21:22UTC. No observer/capture tool process remains.

## 2026-11-11 — Slow mappings attributed to actual Battle.net calls

LinuxHost-slowmap1 adds at most32 records for mmap/munmap calls taking100ms
or more. It identifies Linux pid/tid, arguments, elapsed wall time and copied
page/held-thread deltas under the controller service lock. No page contents.
Build with the explicit API38 include from w-linux-kernel-wake-fifo1; the
build script's old default API37 header does not contain run_served. Four
preexisting net.c initializer-brace warnings remain. Build/source receipt in
Build/w-linux-host-slowmap1/build-receipt.json.

Before the warm launch, wake-fifo1 main Win336 was verified then terminated;
helper EXIT24, tasklist shows no client/debugger, runner QUIT2, and native
cleanup joins175 workers with zero sockets/NTSync. An attempted taskkill of
winedbg.exe returned128 (not found), not success. No VM reboot was needed.

Actual new session slowmap-job1 uses the same FIFO kernel, new controller,
vendor Qt and the job-tree helper under a600s bound. Agent HTTP ready6008ms,
Battle CreateProcess returned6502ms. A different helper/controller plus warm
state means this is not a controlled scheduler speed comparison.
Observed Linux client193 mappings include:
- MAP_SHARED|MAP_FIXED128KiB:385808us,8906 retained pages copied,41 peers held.
- MAP_SHARED|MAP_FIXED4KiB:396581us,9728 retained pages copied,51 peers held.
- MAP_SHARED|MAP_FIXED64KiB:191603us,4559 retained pages copied,56 peers held.
This directly attributes the copy amplification to client shared overlays;
it does not establish that a particular overlay caused the CEF timeout.
The correct optimization must retain shared-file coherence and neighbour
protections: substituting private eager copies would change semantics.
Kernel chunked-reservation slicing remains unimplemented. Existing dense
KrnMappingCut rejects chunks; kernel/API/controller integration and retained
fault identity, metadata ownership, rollback and alias tests are required.

## 2026-11-11 — FIFO comparison still reaches renderer handshake fatal

Session wake-fifo1, core249857c2 FIFO comparison, kernel SHA d9f6bb096f5d11187445b39dd36673ccbe60ae2bbdc7f09837cca4613e70cb6b,
slot1 seq34, unchanged vendor Qt/LinuxHost-savepages1/NTSyncON.
Observer ends CAPTURED_CEF_FATAL after305.803s (600s requested): frame
21474836481 connection timeouts20:37:11.450,20:37:22.580,20:37:33.838,
20:38:15.966 then connection retry failed20:38:16.039, renderer breakpoint.
Auth probe ends NO_CONTENT_TARGET, so no bridge response timing was obtained.
Independent QMP fatal-current.png shows the full-window loading logo; crash-1
through crash-3 preserve controller/Wine reports. This does not support adopting
FIFO as a fix. Earlier heap critical-section60s wait also appears; causality
with the handshake is not established. Socket0x273f errors are not themselves
proof of failed local frame IPC. Evidence: Build/w-bnet-tdstate/lab/wake-fifo1.

After the startup observation ended, job-rundown32.exe ran through auxiliary
slot1: JOB_RUNDOWN PASS descendants=2 unrelated_alive=1; runner PID1204 exit0.
This qualifies the nested job kill-on-close fixture on this Wine/AROS runtime,
not the modified Battle.net helper: that helper is built but remains undeployed
and unqualified. Source changes remain in the working tree. No Diablo download.

<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Journal

## 2026-11-17 — comparable Wine and login probes

The same Wine loader, ntdll.so, wineserver, process relay and FEX WoW64 module
match by SHA-256 in the Linux reference VM and the staged AFS+ tree. The AROS
QEMU clone passes the six common LinuxHost probes. Linux passes the Windows
console and both user32 loader probes. The installed M1 passes the 53 NTSync
checks. Linux uses native fork and the AROS controller enables the Wine relay.

With the [shared clock and login check](docs/REFERENCE-MEASUREMENTS.md),
Linux on the M5 returned ready in 16.245, 13.897 and 13.495 seconds (editable
input). AROS/QEMU returned ready in 29.333 and 29.777 seconds (passkey form
submit). The intervening run timed out at 200 seconds before DevTools answered.
Multiple Wine threads reported waiting for loader_section. Each VM run used
a fresh prefix overlay or a fresh clone of the golden volume. This workload
selects Qt software rendering. Native hardware graphics and audio have their
own acceptance. Earlier measurements used different clocks or input predicates.


## 2026-11-11 — Remove scanned client backups and prepare scheduler comparison

The Agent actually traverses .battle.net-before-fsync under the client root;
startup-host.log records that path among directory/slow-call samples. Both
that directory and .battle.net-before-renamewrite were preserved diagnostic
copies (see earlier journal), not the active .battle.net cache. After verified
authbridge1 retirement (160workers, zero sockets/NTSync), moved them to
VMWORK0:bnet-client-backups-20261111-2020. All366 files/22768531 bytes and
directory/name/size inventories match before and after. No deletion or game
download. Evidence: authbridge1/backup-move-result.json and inventories.

Native Rename's pattern parsing rejects the unescaped parentheses in the full
Program Files (x86) source path; using CD to the literal parent and relative
source names succeeds. The first script returned20 without moving either
source. bnet-lab.control previously treated that as success because transport
succeeded. It now requires COMMAND_RESULT and command_rc=0 for run operations;
other operations keep their existing contract. Actual AROS negative control
Rename of a missing source returns20 and is caught; Echo returns0 and passes
(wake-fifo1/control-command-result.json). An initial unknown-command control
returned0 from the guest shell and therefore was not a valid negative control.
The FIFO candidate boot selects slot1sequence34 with no fallback; application
comparison is running, not qualified.

Cold client-cacheclean1 still has no usable main content beyond six minutes,
so this cleanup alone does not solve startup. The Agent again records2123 for
Agent and Battle.net. Agent cache inventory is111 files/5946667 bytes versus
93/5533297 in the old Mac reference, mostly different index generations and
extra version summaries; this comparison does NOT prove corruption.
The independent CPU snapshot and full logs are retained before termination.
WinPID348 verified vendor Qt; main EXIT24 and runner QUIT2 confirmed. A renderer
raises0xe0000008 during termination and leaves winedbg LinuxPID364 blocked;
controller retirement does not complete. With client/Agent stopped and this
state captured, guest disk flushed and QMP quit. This is not clean Wine teardown.

Prepared an isolated comparison source worktree w-wake-fifo-core, commit
249857c2e88eb41e32a70827e3647cefd741a8e7, against core20193d830a. It reverses
only022ec3e163's ready-head insertion, restoring exec_TaskEnqueueReady for
restricted wakeups. Hypothesis: repeated wakes can indefinitely overtake an
already-ready peer at equal priority. This is not yet established as the
application cause. Memory fixes and IPI counters are unchanged. Source-bound
w-linux-kernel-wake-fifo1 passes SDK baseline ELF equivalence and links SHA
d9f6bb096f5d11187445b39dd36673ccbe60ae2bbdc7f09837cca4613e70cb6b.
Installed slot1sequence34, with diagnostic baseline slot0sequence33 rollback.
No production main policy change or upstream publication.

## 2026-11-11 — Authentication bridge isolated from transport timeouts

Read the exact publicly served layout/chunk filenames reported by the failed
webview's Resource Timing, retaining them only in the private run artifacts.
The content request is PHX:authToken from ContentHomepage (Home) or browser
(product) to PhoenixHome; the reply is PHX:authTokenResult. Its1500ms timer
starts while phoenix.connect can still be pending. The source catches the
failure and marks readyToFetch without a token. This identifies the protocol
and an inclusive deadline, not the native reason for its missed response.
The console's later Unknown error is a generic error-page log; that log alone
does not establish the failed content HTTP status.

Added probe-bnet-auth.py: a separate bounded diagnostic request, connection/
send/reply timing,1500ms marker,30s late-response bound. No token retention;
only token presence and source/target match. The protocol lacks a per-request
ID, so concurrent traffic can affect correlation. Five mocked HOST controls
pass: fast reply, slow bridge connection, absent bridge, wrong destination,
and throwing send; all enforce handler cleanup and no sentinel-token retention.
These are tool checks, not AROS/application acceptance.

ipi-client1 job1 expired with helper exit23. Job2 launched in the same Wine
session; Agent HTTP ready6.225s, client created6.838s. It subsequently crashed
its CEF renderer at20:10:02.439 with frame connection retry failed, before a
content probe could run. Independent QMP samples during this launch put55%/
65% of CPU0/CPU1 samples in the kernel, often GIC operations; this is not proof
of the token timeout's cause. Exact vendor Qt was verified in WinPID1380.
Targeted stop1380, job2 EXIT24, runner QUIT3; controller retirement verified
174workers joined, zero tracked sockets and zero NTSync contexts/objects/waits.

A fresh Wine session authbridge1 runs in the same VM/kernel. The first bounded
probe finds NO_CONTENT_TARGET; the available target is the account login
challenge, and the framebuffer shows a loading window, not an authenticated
content page. No token latency measurement or stable-client pass is claimed.
Evidence: Build/w-bnet-tdstate/lab/ipi-client1/timeout-inspection,
token-cpu-startup.txt, crash-*.txt, token-host-final.log; authbridge1/
auth-probe-1794427944387366000 and auth-probe-host-test.txt.

## 2026-11-11 — Oops exposes a 1500 ms authentication-token timeout

Read the retained Runtime console from the actual ipi-client1 Home webview
51B9EB936BF23CA5F6AA2EA988ED6F9B, rather than inferring the application error
from DevTools transport timeouts. At19:30:33.497 UTC it reports
`[usePhoenixGetAuthToken] Auth token retrieval failed:` and
`[getAuthToken] timed out: 1500ms`. At19:30:51.558 it reports
`CUI Error: Unknown error`; the independently captured framebuffer shows Oops.
The parent page had logged `Homepage Loaded: 200` at19:30:24.667.
CEF also logged a frame connection timeout at19:29:12.082; whether that
caused the subsequent token timeout is unresolved. The failed token operation
is established; its underlying wait (native bridge, authentication service or
startup scheduling) is not. Do not treat increasing the deadline as a fix.
Resource Timing reports several script loads taking65–75 seconds, without
establishing which portion is network, cache or local scheduling.

Evidence: Build/w-bnet-tdstate/lab/ipi-client1/timeout-inspection/*-runtime.json,
*-performance.json, timeout-current.png and observe-1794425178 logs.
The 1800-second observer stopped at1471s with CAPTURE_TRANSPORT_FAILED:
guest file unavailable; the last CEF probes still answered in0.137/0.222s.
This is not a30-minute application pass or proof of a process crash.
Reload reproduced the same1500ms getAuthToken timeout at19:55:52.545 UTC,
followed by CUI Error and the same independently captured Oops screen
(timeout-reload-result.png; *-reload-follow.json). Thus waiting until after
startup does not by itself avoid the failure. The bounded120s network capture
network-1794426883848905000 has partial requests and discovery timeouts; it
cannot certify HTTP health. No installation or download was requested.

## 2026-11-11 — Real IPI classes measured independently

Diagnostic kernel44c0b2f0ea boots slot0 sequence33 without fallback, SHA
45631e24b6c2417cfe17a30295bf1926abd1f1424134cce4f8b3ffa85c05d4bb.
Matching install receipt and serial marker locate counters at0x17e000640.
QMP reads take under1ms in the initial sample and do not use the guest agent.
Idle10.015s:10 timer notifications, no memory notifications.
The bounded memory fixture plus its two regressions inside15.018s:
147067 notifications,147043 memory; all nine marker/four overlay/35 memfd
checks pass, mmap/unmap timings remain comparable to the uninstrumented kernel.
Actual ipi-client1 startup15.013s:254431 notifications,149696 memory,
104727 other,8 timer,1463 already-pending. A later15.021s window has44929
notifications,40710 memory,4217 other,2 timer,1276 already-pending.
These count requests, not latency; field snapshots are not globally atomic.
Other is not yet split into Signal/CallIPI/scheduler causes. Empty receives or
already-pending bits do not prove lost or removable interrupts.
Evidence: Build/w-ipi-idle1, w-ipi-memory1, w-ipi-client-start1,
w-ipi-client-load1 and w-mapping-admission-aros1/ipistats-*.

The memory share is59% then91% in those two application windows. This supports
prioritizing page-preserving reservation splitting and reducing the protection/
release transactions generated by rebuilding, before speculative IPI coalescing.
freepages.c always requests restored RW protection through PageProtect before
FreeRaw; the number of already-correct leaves is not yet measured. Do not skip
alias synchronization without proving all snapshots and ownership invariants.


## 2026-11-11 — Application result and next kernel diagnosis

retirement-client1 was observed through720.119s (25 samples), with no captured
CEF fatal or Wine protocol error. Diablo page shell/Install appears by5.043s
after a navigation click, but content later shows Oops and stays there after
Reload. Result APPLICATION_NOT_READY, not a30-minute acceptance. Observer was
interrupted deliberately for kernel diagnosis; raw OBSERVER_ERROR/KeyboardInterrupt
records that interruption, not an application crash. Independent snapshots and
application-result.json preserve the distinction. The close click removed the
window/CEF connections, but the process did not retire within the bounded wait;
this alone does not distinguish tray behavior from blocked shutdown.

At John's request, reviewed page replacement and CPU communication. The initial
W-AUD source audit exists but is not an application-scale kernel qualification.
Chunked reservations cannot use KrnMappingCut and the exported controller API
has no split. Requirements for a page-preserving, failure-safe operation are in
docs/BATTLENET.md. No new split API is implemented yet.

The SMP task query explicitly returns unavailable zero CPU samples; matching219
tasks show zero deltas, not inactivity. LabTaskSnapshot now marks field-format
validity separately from unverified kernel support, and skips timing queries on
UP, where the query opens timer.device under different locking assumptions.
Build/w-lab-task-time3 executed successfully on AROS.

Core44c0b2f0ea (plus HOST tests20193d830a) exposes per-CPU IPI class counters.
Repeated/zero notifications and pending-bit semantics are unchanged by the
actual-send HOST test. Build/w-linux-kernel-ipistats2 links, not yet booted.
The independent QMP reader rejects kernels without the marker and verifies the
selected boot generation against the installed receipt before reading counters.
No lost-wakeup or coalescing claim is made from these counters alone.


## 2026-11-11 — Retirement improvement reproduced on AROS

Cold69420dc82a boots selected slot1 sequence32 without fallback. Same admission
ELF/controller as the coldbbb1faa34b comparison:16384-page unmap median falls
5885.945ms to206.081ms, while mmap remains336.016ms versus333.648ms.
The1024/4096-page unmap medians are11.915/47.751ms. Nine marker checks and
four overlay/35 memfd checks pass. Build/w-mapping-admission-aros1/result.json
records all three cold kernel measurements and their exact inputs.
Kernel SHA3cd45dfca51fab9f12311a4c523a0bafeba69674b675c62852742dfd6936e8a1.

retirement-client1 now trials the actual client with vendor Qt and no message
tracing. This mechanism result does not yet demonstrate application stability.


## 2026-11-11 — Candidate client fails; retirement scans corrected separately

admission-client1 on kernelbbb1faa34b fails at250.298s: captured CEF
frame_impl.cc666 frame25769803783 connection retry failed. It never passed
navigation/readiness; the intended1800s observer stopped on this fatal.
The actual loaded Qt in client WinPID324 has vendor branches
0f844affffff/0f8402ffffff. This failure does not depend on the Qt patch.
Independent CPU snapshots and crash reports remain in the session directory.
The sparse network capture saw local resources200 before DevTools discovery
became unresponsive; it cannot exclude uncaptured HTTP failures.

Core69420dc82a separately replaces full retirement scans of native allocation
and space-region lists with maintained incoming links. HOST actual-adapter and
actual extracted allocation tests pass, including arbitrary-order retirement,
duplicate rejection, survivor/index checks and record reuse. The new kernel
links with baseline equivalence in Build/w-linux-kernel-retirement1; not yet
booted or measured. Shared-view peer lists and mapping-engine retirement still
have their existing traversal; this change does not claim all teardown is O(1).
Evidence: Build/w-release-links-space1 and w-release-links-allocation1.


## 2026-11-11 — Admission index measured on AROS, application pending

Cold boots of reference52f2439f63 and candidatebbb1faa34b execute the same
ELF and LinuxHost-savepages1. Median map time at1024/4096/16384 pages is
45.589/482.421/6205.485ms before and38.035/134.760/333.648ms after.
At16384 pages, unmap remains5826–5861ms before and5866–5938ms after;
retirement is a separate unresolved cost. Nine marker checks pass on both.
Candidate also passes the four protected overlay and35 memfd-private checks.
Evidence: Build/w-mapping-admission-aros1; kernel build/install receipt in
w-linux-kernel-admission1, slot0 sequence31, unchanged rollback slot1 sequence30.
The runtime comparison includes prior alias-VA change d910065f0c; the HOST
engine benchmark isolates the admission change. No Battle.net speedup claimed.

qt-savepages1 never produced a usable client in this trial. After independent
CPU/log captures, targeted termination of verified Battle.net WinPID340 led
to client exit24 and runner quit;157 native workers joined, zero tracked sockets
and NTSync resources. Vendor Qt SHA bb171aea... restored and read back after
shutdown. Candidate application trial admission-client1 uses vendor Qt,
LinuxHost-savepages1, message6 tracing disabled and the eight-slot relay9226.


## 2026-11-11 — Fixed-address admission avoids full-list scans

Independent sampling while savepages1 responds poorly includes reserve_at in
about8% of CPU1 samples. Its actual portable engine scans all live records for
reuse/overlap, then scans again for insertion. Core bbb1faa34b uses the existing
AVL address index for neighbours and a separate256-bucket pointer-membership
index for record reuse, without reading unpublished destination fields.
Split and retirement maintain both indices. Mapping HOST checks including17
negative controls and the restricted-space adapter suite pass. The candidate
kernel links with SDK baseline equivalence in Build/w-linux-kernel-admission1;
it has NOT booted. It also includes prior alias-VA change d910065f0c.

The HOST benchmark of1000/4000/16000 exact one-page reservations takes
1.460/25.593/354.795ms before and0.108/0.720/7.664ms after. These are HOST engine
timings, not application or AROS speedups. The first manual candidate compile
accidentally used the old colocated header with the changed object layout and
crashed; rebuilding both matching inputs fixes that harness error. Evidence:
Build/w-kernel-reserve-bench1, w-mapping-admission-host3,
w-mapping-admission-space1. First-fit and release list scans remain separate.

## 2026-11-11 — Protected-page fix does not qualify Battle.net responsiveness

savepages1 completes its600-second observer without a captured CEF fatal or
Wine protocol error, but reports five target-probe timeouts. It displays home
and Diablo imagery and Install after transient Oops panes. Native navigation
screenshots retain Diablo five seconds after Home was clicked, and show Home
only after the next click. Closing also takes minutes; helper eventually exits0
at1863774, runner quits at1905834, controller joins206 native workers with zero
tracked sockets/NTSync resources. A loader_section60-second wait is logged.
The initial module inspector starts after client retirement, so it cannot
establish that prior process's loaded Qt identity. The vendor DLL hash on disk
is independently verified and retained before replacement.

qt-savepages1 repeats with LinuxHost-savepages1 and the existing Qt timer-loop
binary diagnostic. The live clientWin340 verifies corrected branches
0f846a010000/0f8422010000. This is a vendor binary diagnostic, not a source-built
Qt. Its observer is ongoing; no client acceptance or performance conclusion.

## 2026-11-11 — Resource capture follows recreated browser views

The network observer discovers targets throughout its bounded run, with4
active streams,16 total attempts and2 attempts per target. Actual navigation
in savepages1 admits two new webviews after the initial targets. The former
four-slot relay then refuses discovery connections while four streams are
held; these are diagnostic admission failures, not HTTP failures in the client.
The relay has8 slots and retains aggregate connection byte counts instead of
per-chunk serial logs. Its actual AROS execution accepts6 persistent WebSocket
connections while10 additional discovery queries succeed. Evidence:
Build/w-cef-proxy-slots8 and savepages1/network-1794422618139204000.

The active observer spans the diagnostic relay change from9225 to9226;
its errors are not an unchanged-environment performance comparison. An older
relay remains bounded until its existing deadline, so native task snapshots
must account for that additional observer task.

## 2026-11-11 — Protected anonymous data survive a file overlay

The actual anon-overlay ELF fails with LinuxHost-cleanexit2 on the reference
kernel52f2439f63: PROT_NONE and write-only each lose32640 retained bytes;
read-only and read/write preserve them. LinuxHost-savepages1 passes all four
cases with the identical ELF, then passes the35-case memfd-private regression.
The HOST production-function fixture also passes16 injected backup allocation
and read failures under ASan/UBSan. Evidence: Build/w-anon-overlay1 and
Build/w-anon-overlay-host2. This fixes a demonstrated memory-loss bug; no
Battle.net crash or Agent2123 has yet been attributed to it.

The hook-stages1 run shows most hook latency in start/next/finish Wine RPCs.
Its controller reports290070 copied pages in one10-second interval during
partial mapping replacement, with2848ms in that path and34371ms cumulative
wait for the controller lock across callers. These are overlapping timings,
not a causal decomposition. Avoiding retained-page copies requires kernel
reservation splitting; the protection correction does not provide that
performance optimization. Failures after destructive rebuilding also need
stronger transactional handling.

## 2026-11-11 — Actual Battle.net shutdown releases native resources

In queue-hook1, LinuxHost-cleanexit2 runs the actual connected client through
its displayed home page. Normal window closure yields helper exit0 at
VM tick856152, then runner QUIT2 at869478. The controller joins177 native
workers, reports tracked_sockets=0 and NTSync contexts/objects/active_waits=0,
and exits status0. Native tasks return from217 to38; graphics-library open
counts return from33/22/10 to32/21/9 (including the observer reference).
This verifies the cleanup correction after a real client session, not a speed
or stability qualification. Evidence: Build/w-bnet-tdstate/lab/queue-hook1.

The message5 diagnostic finds several seconds of inclusive WH_GETMESSAGE
hook time per10-second startup interval, but Wine wraps the callback in
start/finish hook-chain RPCs, and Qt calls the next-hook RPC. The hook total
therefore does not identify Qt execution as the bottleneck. The message6
candidate separates those stages and retains callback time as inclusive of
nested next-hook RPCs. No scheduling priorities or hook semantics are changed.

## 2026-11-11 — Explicit native shutdown passes Wine bootstrap

LinuxHost-cleanexit2 passes memfd-private35 checks, service-wake1024 exchanges
(10 native workers joined), and masked-signals6 cases. Each ends with zero
tracked sockets and explicit native worker joins. The actual Wine bootstrap
then reaches runner READY and QUIT, joins38 native workers, and returns to
38 task records. Graphics-library open counts go32/21/9 before,33/22/10
during,32/21/9 after (intuition/graphics/cybergraphics, including the snapshot
reference). In the preceding uncorrected cold-loop1 session, its loaded
references remained32/21/9 after shutdown. The correction closes real leaked
references; it does not yet establish a Battle.net latency improvement.

Evidence: Build/w-linux-host-cleanexit2 and
Build/w-bnet-tdstate/lab/cleanexit-bootstrap. The running kernel is the cold
reference52f2439f63, not the alias-invalidation candidate.

## 2026-11-11 — Cold reference rejects the apparent alias-invalidation speedup

Core d910065f0c boots in slot0 sequence29 and passes the boot concurrent W^X
check, memfd-private35 checks, service-wake1024 replies/9 joins and masked
signals6 cases. The candidate's first memory benchmark is about4x faster
than the old long-running VM, but rebooting the unchanged52f2439f63 reference
(slot1 sequence30) recovers essentially the same timings. Median RX transition
for1024 pages with8 parked address spaces: old VM36.999ms, cold candidate
9.061ms, cold reference8.228ms. This does NOT establish a speedup from the
patch or identify the cause of the old VM's slowdown. The currently booted
reference remains52f2439f63; the candidate is retained as a tested, unproven
performance change. An isolated idle CEF proxy also leaves the reference near
its cold timings. Evidence: Build/w-alias-tlbi-bench1.

The first candidate mechanism launcher accidentally reused a consumed entropy
seed. LinuxHost refused before launching the ELF; this was a harness error,
not a guest hang. The corrected launcher uses a fresh seed per test and all
three mechanisms pass.

`LabTaskSnapshot` records task state, priority, signals and names under the
public task-list lock; output occurs after unlocking. Shared graphics-library
open counts include its transient observation reference. A cold snapshot has39
tasks (including one proxy and the observer itself), and cold-loop1 has226
while Battle.net runs. No task leak is inferred from the running count.
Source review finds manual library opens without corresponding closes and
workers left to CRT cancellation. LinuxHost-cleanexit2 adds explicit worker
joins, waits for all guest threads before shutdown, closes socket/display/debug
libraries and frees the CPU mask. It is compiled, not yet runtime-qualified.

## 2026-11-11 — Message queue delays and kernel alias invalidations

`msgphase1` executes Wine queue0010 (message4 SHA4995c6ef…), preserving the
deployed driver object. Main thread Win344 in clientWin340 reports up to
1674ms in queue processing versus31ms in initial driver processing in the
first intervals. Inclusive call time reaches9.4s per10s interval. This locates
a delay but does not separate server roundtrips from synchronous callbacks.
Independent QMP samples during startup and message processing put roughly
63–69% of each CPU in kernel code, with memory invalidation/rendezvous and
interrupt handling prominent. This is sampled occupancy, not a complete profile.

The native alias propagation path used a full TLB invalidation for each
remapped leaf in each domain. Core d910065f0c supplies the exact native VA to
a broadcast all-ASID page invalidation instead. The helper accepts only existing
leaves; no block splitting is reachable. The memory rendezvous and cache/code
publication ordering are preserved. HOST alias propagation and generic mapping
checks pass (7 and17 semantic negative controls respectively). The existing
fixtures needed their range field/mutation and negative-control execution order
updated. Kernel build w-linux-kernel-aliasva1 reproduces the SDK baseline and
compiles the candidate; it is not yet deployed or performance-qualified.

## 2026-11-11 — Local CEF resources delayed despite successful responses

`msgdiag1` uses LinuxHost-sigmask1, the corrected musl signal mask, NTSync,
vendor Qt and the message3 win32u counters. Its900-second observer completes
without a captured CEF FATAL or Wine client protocol error, but includes
DevTools timeouts and an Oops content pane. No stability or speed acceptance.
The client main thread regularly empties its message queue; a permanent timer
loop is not established. Inclusive PeekMessage maxima reach2179ms.

The90-second Network.enable capture acknowledges both initial targets and
retains61 metadata events. Small local resources take roughly3–14seconds
from request to loadingFinished; the108043-byte Diablo background takes10.5s.
Observed responses are200 without loadingFailed. This local delay cannot be
explained solely by Internet latency, but does not isolate disk time from
application/CEF scheduling. Target recreation is not covered automatically.

The client closes through its window button with helper exit0 at tick7777483,
after a visible shutdown delay. No dump helper suspends this session. No game
installation starts. Artifacts: Build/w-bnet-tdstate/lab/msgdiag1, especially
network-1794420153625552000 and observe-1794419493. The next diagnostic splits
PeekMessage into driver, queue and return phases without changing its result.

## 2026-11-11 — Bound diagnostic interference and preserve vendor Qt

`sigmask1` loads the vendor Qt branches in clientWin336. No Wine protocol
error is seen before CEF's frame connection FATAL at17:48:23 UTC. However,
MiniDumpWriteDump was active then: helperWin1028 runs for180seconds, is stopped
by the runner and leaves a zero-byte file. This run cannot establish whether
that CEF failure occurs without the capture. No useful dump or stable-use pass
is claimed. The earlier `mapcursor1` dump remains usable. Further message-loop
diagnostics use Wine's bounded PeekMessage counters instead of suspending the
client during startup.

The CPU sampler accepts the session's host log to bind the controller load
address: a separate mechanism probe can be the latest serial launch without
being the observed client. `cpu-loading-bound.txt` is the bound sample;
`cpu-loading.txt` is not valid controller symbolization. Both overlap the
intrusive dump and do not establish normal startup cost.

Boot tooling preserves the installed Qt DLL by default; `LAB_PATCH_QT=1`
explicitly selects the diagnostic. Automatically replacing a vendor file was
an uncontrolled variable in repeated launches. NTSync's default enabled state
is explicitly required by the observer's session metadata. The live VM's actual
supervisor is renewed for3600seconds with its QEMU ownership and inherited
profile lock checked; merely extending metadata would not extend supervision.

## 2026-11-11 — Masked signals interrupted Wine server writes

The SMP/NTSync `mapcursor1` session stays blank and records
`wine client error:1e8: write: Interrupted system call`. A QMP CPU sample and
149,434-byte client minidump are retained before closing it. The main Windows
thread364 waits inside ntdll/libcef; thread488 (0x1e8) is absent. This supports
investigating the lost thread, without claiming the dump proves the signal
identity or the cause of earlier CEF handshake timeouts. Alt-F4 has no effect;
the runner terminates only verified clientPID360, then closes the session.
The helper exits24, runner accepts QUIT2 and controller ends0.

A separate pipe probe reproduces an integration defect: LinuxHost interrupts
blocked calls without knowing libc's local signal mask. The deployed musl
`695b4760` retains the signal but returns EINTR before its handler runs. Wine
blocks signals around server requests and treats this write error as fatal.
Request words29–30 carry the mask in musl patch0009; the controller uses it for
both already-pending signals and signals arriving during a blocked call, and
prioritizes eligible signals in replies. No Wine or vendor DLL is patched.

The four-case dynamic reference fails masked read, write and timed poll;
candidate`32a641c3` passes them and preserves unmasked EINTR. Pending/coalesced
signals, handler masks, private fork, and eight workers with1,024 replies also
pass with normal process/controller closure. Two further cases pass: masked
signal pending before call admission, and eligible signal delivery ahead of a
masked signal. Those two cases run alongside startup and cannot support an
isolated application timing comparison. The source replay matches the
production queue plus existing diagnostic0007. Evidence:
`Build/w-signal-masked-io1/`; actual application evidence:
`Build/w-bnet-tdstate/lab/{mapcursor1,sigmask1}/`. The corrected interpreter is
read back byte-exact before the `sigmask1` launch. No Diablo installation.


## 2026-11-09 — Actual corrected client window is visible

AUX2 executes a read-only ARM64 window-presence helper in Root15's Wine server.
It enumerates only clientWin352 windows and records IDs, visibility, minimization
and rectangles, never titles, text or input values. One of nine windows is a
visible non-minimized362x631 frame at331,37; the helper exits0. No focus, show,
move or other window state is changed. This complements the value-free ready
login document/field metadata; it does not supply fresh pixel or typed-input
acceptance. Evidence: Build/w-bnet-root15/window-presence1.log, runner7.log and
result.json. Agent172 independently identifies as Agent.exe/Win244 through
module metadata. Latest numeric liveness retains client201, Agent172 and browser
children268/273/329 after isolated SCM cleanup. All host observers are terminal;
there is no active CDP subscription, trace or keyboard automation. John is asked
to test his own account in the corrected session. Authentication is unverified.

## 2026-11-09 — Cold corrected client reaches enabled login fields

QEMU96367 ends at its existing supervisor bound; no clean Wine shutdown is
claimed. The stopped-image installer acquires the profile lock, confirms no
image consumer, inspects the boot directory and accepted slot0, then installs
slot1/sequence2 with readback. Slot0 remains byte-identical. Qt's vendor file
is again bb171aea; the exact guarded397f4542 diagnostic is reapplied offline
and reread. Neither operation reads account configuration or credentials.

QEMU16062 starts with a43200second bound. The loader selects sequence2/slot1,
fallback0/degraded0. Kernel_Init anchors text independently; the compiled Native
admission words match09ae9412/1f450031 and the cleanup hint is0. This boot needs
no runtime kernel patch. Native control reconnects after one transient broken
pipe. Evidence: w-linux-kernel-reapgate1/offline-install/result.json and
w-bnet-root15/kernel-cold-boot.json.

Root15 uses controllera79d55f9 with the same installed Wine/musl/FEX cohort.
RunnerWin32 reaches READY; ARM64 job1/Win220 and translated x86 job2/Win228
each report SECTION_COPY16/16 with exit0. Runner, monitor and service-control
imports resolve14,18 and19 modules respectively; services.exe resolves22.
Qt readback immediately before primary3 remains397f4542. Actual clientLinux201/
Win352/main356 loads battle.net.dll, Qt5Gui/Quick and libcef. A narrowly scoped
module reader confirms both corrected Qt branches without reading process
parameters, full paths, registers, stacks or account fields. AUX1 terminates
only monitorWin236 with verified agent-ipc-debug.exe identity; client201 and
Agent172 remain live, retaining the session beyond the monitor's45minute bound.

The first15second structural observer times out without a page verdict. The
second returns in4.84seconds: account login hostname/path booleans are true,
document ready is complete, an enabled visible text input is317x40, and visible
buttons are enabled in a348x323 viewport. Only type/visibility/enable/geometry
metadata is requested. No values, labels, URLs, cookies, input injection,
screenshots or network-event subscriptions are captured. Generic DevTools
events are discarded. This refines the earlier blanket DOM restriction into
a value-free structural check, explained to John before execution. These are
fresh login-readiness observations, not fresh pixel/input or account-authentication
acceptance. Root14's physical typing/clear/error-response proof remains distinct.
John is asked to try the corrected session directly. The goal is not complete.

Independent library controls further narrow the first-prefix startup problem.
The generated Wine11.0 WIDL ARM64 ncalrpc consumer passes a288-byte array and
checksum35184 between two processes, then closes the client/server normally;
21 imports resolve, parent/child/server exit0 and NTSync drains. The selected
MinGW RPC headers misclassify ARM64 as Win32; a compile-only shim selects the
actual Win64 ABI. No production Wine DLL is changed. Source/IDL/shim and the
procedure are maintained under tests/linux/rpc-probe; generated stubs remain
in Build/w-rpc-loopback1 with hashes and its limited component receipt.

The first SCM-only bootstrap attempt omits the service manager and returns1722;
it is an incomplete fixture, not a backend failure. The corrected standalone
control explicitly starts genuine services.exe, opens SCM, creates/queries/
deletes a demand-start Win32 service without starting it, and closes handles.
Its guarded cleanup terminates only the known private service-manager process;
parent/manager/server exit0 and NTSync drains. Both that scope marker and the
Wine controller/prefix are separate from the account session. Evidence:
w-scm-create2/result.json. Basic named pipes, NDR and SCM calls therefore pass;
the earlier normal wineboot/INF initialization stall remains more specific
than a general RPC failure. Kernel-driver startup and COM registration are
not established by these controls.

## 2026-11-09 — Isolate prefix initialization from real named-pipe completion

The scheduling observer checks only numeric kernel/controller metadata. One
snapshot finds148 parked contexts, but repeated controller-bound snapshots
find141 blocked threads and two runnable ones: Agent162/main162 and Wine
server103/main103. A blanket idle delay is not applied from the first snapshot.
Twenty Native timer requests of1000us complete in1059–1734us under live load,
but that does not establish a useful application idle policy. SDK offset
assertions and observations live in Build/w-scheduler-meta1. QMP independently
confirms the debugger's queried stop is paused. A failed exploratory process
pointer read is incomplete, not a corruption diagnosis.

A local scheduled-pump/windowless CEF control uses controllera79d55f9 and a
fresh .wine-cef-isolated1 prefix, separate from the account session. Its probe
imports resolve22/0 missing and source/input hashes are retained. It never
reaches its first CEF event: Wine's five-minute wineboot event wait times out,
then the partially initialized prefix cannot load wow64.dll. This is
FAIL_PREFIX_INITIALIZATION_NO_BROWSER_VERDICT, not a browser regression.
Independent owned-domain stacks place rundll32 setupapi add_service/CreateServiceW
inside rpcrt4 named-pipe receive; services has an RPC reader waiting for another
header. These can be different connections. Old IOSB values in a pending read
do not prove lost data or a lost wake. Evidence: Build/w-cef-isolated-gate1.

The maintained Windows named-pipe fixture separates this lower layer. An
ARM64 control passes pending16-byte message reads, remaining fragments272/8,
exact288/24-byte request/reply contents and manual-event completion. The final
cross-process version additionally launches and joins a separate Windows client,
uses shared named-event barriers and checks both exits0. ParentWin32 and
childWin48/Linux109 logs, all six transfers, both pending reads and zero NTSync
rundown are bound in Build/w-npipe-bootstrap2/result.json. Its13 module imports
resolve without missing dependencies. This narrows the investigation above basic
named-pipe transfer; it does not qualify RPC marshaling or service installation.

These small pipe controls explicitly use a separate prefix, standard Wine
bootstrap DLL search and a disabled wineboot module. That removes service
initialization from the component test only; actual applications retain normal
startup. The full fresh-prefix CEF attempt uses normal initialization and fails
before CEF. Its own Wine server receives a debugger-queued SIGTERM for cleanup
after failure; no success is inferred from that action. An initial transient
E14 is re-polled, and the same controller is confirmed live before any write.
stop-server.json binds the exact owned process/thread and signal word. Three
owned service/boot processes remain blocked afterward; do not claim controller
rundown for that failed attempt. The existing QEMU bound covers these tasks.

The source-bound slot1/sequence2 boot package has an offline installer prepared
in Build/w-linux-kernel-reapgate1/install-offline.py. Its live-profile guard
refuses before disk access. It requires QEMU closure, an unlocked/unopened
image, absent inactive slot, verified package hashes, readback and an unchanged
accepted rollback slot. No boot files have been changed while QEMU is running.
Real Root14 remains on its original controller with the validated live kernel
gate; no actual screen, DOM, field, command line or account payload is inspected.
Account verification remains pending and the goal is not complete.

## 2026-11-09 — Preserve replaced open-file data and mapped writeback

The small open-stat workload exposes a remaining filesystem defect before any
actual-client restart: replacing an open target marks its handle native-2 and
destroys the original data. The identical maintained fixture fails fstat on
that retained descriptor with EIO under reference controller7620cf0e, after
successful rename and path metadata checks. This is a component reproduction;
no new actual Battle.net failure is attributed to it.

fs_renameat uses the existing owned unlink backing for an open replacement
target before moving the source. Retired descriptors keep their inode, data
and zero link count; shared writeback reaches that backing instead of the new
name. Source/target kind checks precede release, same-name rename returns0,
directory/file type conflicts are refused, and the symbolic-link suffix is
applied to the destination after removing its prior entry. Path stat also
queries an attached descriptor directly rather than first trying the lock
that a writable open can itself prevent.

Candidatea79d55f9 passes the identical open-stat2 ELF: truncation, rename,
replacement with both files open, retained4096-byte mapped writeback and
independent new5-byte contents, original inode/link-count checks, metadata
after close and owned-directory removal. Maintained path-cache and mapped
source rename regressions also pass, each root0 and controller rundown.
Evidence and all input hashes: Build/w-open-stat1/result.json. The reference
exit100 is an expected negative control, not a successful run. Atomic recovery
from native rename/storage failure is outside these checks. The timed512-query
samples vary with live load (reference1184267us, candidate2325940us); no speedup
is established by them. Real Root14 remains on75bf9b93 to retain John's session.

The post-gate instrumented65536-call transport run completes in38617340us,
root0. Three complete intervals spend about85–86% of elapsed time in KrnSwitch;
take/complete/wake wall boundaries are retained separately. This directs further
work toward scheduling/round trips rather than assuming dispatch CPU cost.
The kernel cleanup hint remains0. Numeric-only actual-client counter snapshots
are retained without payload, arguments, screens or credential values. No
account transition or full login has been observed; the goal stays active.

## 2026-11-09 — Native cleanup refresh admitted; repeated scans removed

The real Native SVC admission range ended at R_COPY although the cleanup
wrapper uses the following R_REAP_REFRESH operation. Refresh was rejected
before its handler: orphan_reap_pending stayed set with no orphan resources,
and every take/complete rescanned the live records. Core commit5ba7617161
extends only that Native upper bound. Guest restricted admission is unchanged.
The sanitized HOST gate covers actual outer admission and refresh dispatch,
including old-range and too-wide negative controls; the domain-work gate also
passes after updating its stale admission fixture. Evidence lives in
Build/w-reap-admission-host1 and Build/w-reap-domain-host1.

Build/w-linux-kernel-reapgate1 binds the rebuilt kernel to source and reproduces
the baseline ELF. Only two text words differ; all other allocated sections and
relocations match. A stopped debugger checks the old contiguous12 bytes,
writes the compiled replacement, reads it back and resumes. Ordinary executable
mapping supplies instruction-cache maintenance, and subsequent Native API
execution clears the hint itself. No hint, application state or network response
is manually changed. Disk boot kernel remains f812b0d3; live text is equivalent
to candidate28717080. The prepared slot1/sequence2 boot bundle is NOT installed
or cold-boot qualified. Preserve the current login session; offline installation
requires authoritative QEMU termination and inspection of existing boot slots.

Identical Native no-work take_domain calls fall from919173–1058601us per16384
calls to3104–4648us. The65536-call Linux transport workload completes in20004378us,
root0 and zero NTSync resources, versus47194830us reference and54788947us with
profiling disabled. Concurrent client load varies: these totals do not establish
a controlled Battle.net speed ratio. The profile-only controller7620cf0e adds
elapsed take/complete/wake boundaries; the real client retains75bf9b93.
API wall time includes scheduling and is already inside the enclosing phases.

The first hint observer incorrectly applied the text relocation to BSS and is
marked INVALID_OBSERVER. The corrected reader derives the actual BSS address
from relocated MOVZ/MOVK instructions; it observes hint1 before and0 after the
fix. Native ReapOwner1 creates an owned4096-byte shared object and deliberately
exits without close_shared. Independent metadata snapshots show the live owned
object before exit and its absence afterward, with hint0. Its source, binary,
snapshots and limited NATIVE_COMPONENT_PASS receipt are retained in
Build/w-reap-owner-native1. This is component cleanup evidence, not full login.

At00:16UTC the numeric-only process reader confirms client187 and Agent162
remain live after runner100 disappears. No screen, field, command-line or fresh
application payload is read while John may enter credentials. Full account
sign-in and acceptable interaction latency remain unverified; goal active.




## 2026-11-08 — Required-field response returns; account verification handed to John

The empty Continue test returns to the real branded form with the expected
account-required error. QMP root14-username-error.png is captured before asking
John to enter his account; main10.log records USERNAME_REQUIRED and a subsequent
HTTP200 load completion at23:36:26UTC. The safe DOM empty-field check and actual
physical typed/cleared screenshots are bound in
Build/w-lazyretry-qt1/login-evidence.json. Its verdict is deliberately limited
to form rendering, physical input and required-field response. Account-name to
password/MFA flow and acceptable latency are not proved. John is asked to try
his own credentials directly in the VM. No screen, field value, command line
or fresh network payload is inspected while he may enter them.

The monitor-only termination is independently confirmed: client187 and Agent162
remain live, monitor159 is absent, and QEMU96367 remains live. A scoped GDB
liveness reader reads only next pointers, numeric PIDs, zombie flags and call
counts, then resumes. Evidence: runtime-liveness.json. Runner next primary2/
aux2; the QEMU outer deadline remains00:58:37UTC Nov9. The last serial LinuxHost
main anchor is now the CLOSED benchmark at4000003a235c; live Root14 main stays
40000032835c and procs400000344328. Select the live instance explicitly.

Corrected static transport reference2 completes16 batches of4096 real getpid
calls:65536 calls in47194830us, root exit0 and zero NTSync resources. Per-call
average is720.14us under the concurrent actual-client load. Dispatch itself
accounts for about11ms per~14000 calls; take+handle and scheduling boundaries
account for most elapsed time. This establishes round-trip cost, not exclusive
kernel CPU consumption or a standalone speed comparison. Evidence:
Build/w-service-latency1/result.json and reference2-host.log. Native task.resource
CPUTime samples identify the live controller CLI3 but return zero throughout
ten seconds, so they cannot establish CPU shares. The initial stdout-based
reader returns0 without retained output; the explicit DOS-file reader produces
11 records in samples3.log. No kernel or scheduler change is made from these
incomplete attribution measurements.

The second bounded trace reaches successful Tracing.start, Tracing.end and
tracingComplete, then its overall observation deadline expires while reading
the stream. The earlier chunks are not retained by that observer, so there is
no valid trace file and no network-event verdict. Attempts to retrieve old
stream handles1/2 return Invalid stream handle; they capture no new traffic.
All these host readers are terminal; tracing is stopped, watches removed and
trace flags restored. Proxy2 is renewed only after its prior bound ended;
it remains a bounded byte-count-only relay on the existing local19224 forward.
No account credentials or MFA are entered, and the goal remains active.

## 2026-11-08 — Actual login form renders and accepts physical input

Root14 keeps controller75bf9b93, System muslbabf19df, ntdll9e7a, WoW64ea37,
FEX35016bbe and API37 kernel f812b0d3. The real client187/Win308/main312 loads
both corrected Qt branches; the installed DLL is independently read back as
397f45420b92 before launch. Later Native readback returns vendorbb171aea again,
while a fresh live-module observation retains the corrected branches. An
automatic Battle.net update is logged during this interval; the writer of the
replacement has not been independently captured. Reapply/verify the selected
Qt diagnostic before another cold launch rather than assuming its disk identity.

Actual Agent162 reaches HTTP readiness at4879ms; monitor159/Win220 creates the
client at5816ms. Network249/Win548/main552 records its first Chromium response
at233746ms. Unlike Root12, no lost-alert mutex signature is present in the two
network snapshots. IPv6 socket creation returns EAFNOSUPPORT, but IPv4 socket
creation succeeds and nonblocking connects return EINPROGRESS. These errors
alone do not prove a failed navigation. Host HTTPS to the actual login URL
returns200 in162ms. Browser histogram evidence is browser-stats1.json.

The real login URL finishes with HTTP200 in the client log at23:15:51UTC.
QMP subsequently captures the complete branded account-name form. Safe DOM
inspection reports readyState complete, origin https://account.battle.net,
title Battle.net Login and an enabled314x40 accountName field. It reads no
hidden-field values or credentials. Physical QMP mouse/keyboard events enter
arosa, which appears with a caret. Ctrl+A/Backspace removes the test text;
independent DOM inspection confirms the field is empty. A physical Continue
click with the empty field produces the real USERNAME_REQUIRED error in the
client log at23:27:37UTC. The following navigation/repaint is pending. This
proves initial rendering/input and the error path, not a complete account-login
flow or acceptable responsiveness. Credentials/MFA remain with John; the goal
is NOT COMPLETE. Evidence: Build/w-lazyretry-qt1/{document3.json,input-state1.json,
main9.log}; QMP screenshots w-linux-launch/{root14-region-menu.png,
root14-key-after.png,root14-empty-current.png}.

The owned bounded launcher is removed without terminating its children:
AUX1 identity-checks Win220 as C:\cef-probe\agent-ipc-debug.exe, terminates only
that diagnostic process and records primary1 exit125. Actual Agent/client and
helpers remain live. The controller serves until all processes exit, independent
of its initial process. QEMU96367 retains its original10800second outer bound,
until00:58:37UTC Nov9. Runner32 remains available; next primary2/aux2.

The first Native debug relay serializes connections. A separate bounded relay
CefDebugProxy2 (SHA1f6fdcbb21d2) supports four nonblocking connections, port9224,
forwarded only at127.0.0.1:19224. Its logs contain byte counts, not payloads.
It confirms accepted requests are forwarded while CEF replies arrive late.
Persistent browser CDP attaches to the real page, then its safe evaluation
expires; a later direct-page evaluation succeeds in33530ms. Tracing.start
expires while creating utility352; explicit cleanup returns Tracing is not
started. All GDB watches and temporary trace-pid/trace-net settings are removed.
The30-stop repeated-read-watch sample is not a valid call-frequency measurement;
retrap of the same instruction cannot be excluded. A later fresh one-shot does
observe a genuine work-import read after2541ms. No manual wake, fabricated
network reply, TLS bypass or forced page URL is used.

Controller profiling reports wall time7021ms in take+handle and1709ms in retry
per10000ms sample. These intervals include API calls and scheduling; they do
not establish kernel CPU-time shares. A small static syscall-latency workload
is prepared to quantify transport cost under the live cohort. Its first build
omits the GNU syscall declaration, fails compilation, and the shell sequence
mistakenly submits the absent payload. Serial exec -2 and independent Native
Status prove that controller is terminal; Root14 is unaffected. Corrected
compilation succeeds and the payload is uploaded; the old observer must end
before running the corrected distinct tag. This configuration failure is not
a latency result. Artifacts: Build/w-service-latency1.

## 2026-11-08 — Restore the Qt event-loop candidate before Root14

Root13's real client is Win500/main504, Linux238. Its network utility312/
Win784/main788 has ten live threads and ordinary waits in the independent
snapshot; the preceding lost-alert mutex signature is absent in that sample.
The client loads its catalogue and selects the genuine account login URL, but
QMP captures only the tray window. A bounded45second CDP request receives no
bytes. No login or browser-network acceptance is established.

The loaded Qt branches unexpectedly match the original vendor DLL, unlike
Root11/12's candidate branches. Full Native file readback independently confirms
bb171aea9b12 on disk. The cause of that replacement is not established.
This reintroduces the already reproduced Qt posted-event starvation defect.
Evidence: Build/w-lazyretry-wine1/{client-module-paths1.json,
client-all-stacks1.json,network-all-stacks2.json,qtcore-readback.dll,
main1.log}; QMP screenshot w-linux-launch/root13-status.png.

AUX3 runs wineboot --kill --shutdown --force. The controller reports root100,
server103 and all application helpers exited; NTSync resources reach zero.
Independent Native Status confirms LinuxHost is absent before any DLL write.
The exact qualified vendor diagnostic397f45420b92 is restored with full Native
readback. Fresh Root14 runner/session requests are prepared in
Build/w-lazyretry-qt1, retaining controller75bf9b93, System muslbabf19df,
ntdll9e7a, WoW64ea37 and kernel API37. Loaded identity, rendering and physical
input need verification on this fresh run; credentials/MFA stay with John.

## 2026-11-08 — Corrected controller passes the Windows mutex reproduction

Root13 runs LinuxHost75bf9b93bc85 with System muslbabf19df, unchanged ntdll9e7a,
WoW64ea37, FEX35016bbe and API37 alignment kernel. Its actual ARM64 mutex fixture
completes all16 rounds of1024 writer handoffs, joining both workers each time;
primary1/Win220 exits0 after22471ms. Concurrent ARM64 aux1/Win352 and subsequent
i386 aux2/Win372 each pass32 JIT suspend/context/resume rounds and exit0 in
2356/2724ms. The initial observer required16 uninterrupted full PASS strings;
round14's suffix interleaves with concurrent thread-context output. Verification
instead retains16 full successful state/counter reports,16 PASS prefixes and
runner exit0. No test is rerun to hide the observer mismatch. This is a Windows
component pass, not full-client or controlled performance acceptance.
Evidence: Build/w-lazyretry-wine1/component-result.json, runner3.log/stdout4.log.

Actual primary2/Win384/Native207 starts the real Agent210 and client238.
Agent HTTP readiness is observed at3605ms, its port rechecked at3624ms and client
creation returns at5065ms. Prefix/cache/service state differs from the preceding
run; these timings do not establish a speed ratio. The bounded Native relay is
renewed for1200s over the existing local-only host forward. Real page rendering,
physical input and login remain pending; credentials/MFA stay with John.

## 2026-11-08 — Retry peer-committed anonymous faults

The16-round ARM64 mutex capture passes once (aux7/Win952), then reproduces the
failure as aux8/Win1092: reader11, writer1024, owner-free mutex0, readerWin1100
still in NtWaitForAlertByThreadId. Independent snapshots retain a cleared Windows
wait entry, a zero Unix alert word and its registered Linux futex wait. The
refused read in the same failed process394 is at3ffeffcd6c70/PC3ffeffc73570,
with committed/readable page state83. Using the actual Unix ntdll load bias
3ffeffc06000, this is NtAlertThreadByThreadId+78 reading tid_alert_blocks.
Actual network247 has the identical refused read/PC in worker261; the earlier
Native failure340 refuses the alert-word read at NtAlertThreadByThreadId+f8.
The code lookup initially omitted the6000 ELF load bias; source-bound mapping
corrects it. Evidence: w-service-debug1/{mutex-watch2,host-trace1.log,
network-alerts1.json}. Full trace slows the fixture and its owned launcher ends
124 at160s; this is not a component failure. The32-write syscall-traced fixture
passes16 rounds. The live --trace-from flag is restored to0 afterward.

The controller previously rejected every fault on an already-committed lazy
anonymous page. A peer can have committed that page after the CPU queued the
fault, so that rejection turns a valid NtAlert operation into an access fault
and loses the wake. mm_fault accepts the delayed access only when its current
protection allows it, retaining the existing bytes/backing. Kernel FAULT_RESUME
continues to check the original reservation, generation and code/stack identity;
resident alignment faults are excluded from repair admission by that kernel.
No kernel, musl, Wine or FEX change is required for this controller correction.

The [HOST handler controls](tests/linux/lazy_fault_host/README.md) pass ASan/UBSan:
actual delayed read/write retries retain the data marker and one commit, while
read-only/inaccessible/unmapped/eager controls retain refusals. The original
refusal and deliberately weakened/destructive implementations fail. Candidate
LinuxHost75bf9b93bc85 is built against the API37 alignment headers and staged
under a separate filename. Native anonymous demand, fork/protection,35 private
memory-file checks, alternate-stack fault recovery,30 clock/process/signal checks
and four dynamic TLS workers all pass with root/child exit0. One initial memfd
command used a nonexistent payload and exits at exec -2; it is corrected after
terminal Native Status, without treating its observer deadline as a live hang.
Evidence: Build/w-lazy-fault-host{1,2} and w-lazyretry-native1/result.json.

Root12 shutdown/force returns0 but leaves processes running; the subsequent
explicit wineboot --kill/--shutdown/--force ends root100 and server103 with exit0
and zero NTSync state. This is forced process teardown, not graceful client
closure. The same locked QEMU96367 stays running. A fresh qt-control13 cohort
is prepared for the corrected controller; Windows mutex/thread controls and the
actual login have separate pending gates. No credentials or MFA are entered.

## 2026-11-08 — Native mutex reproduction isolates the stalled network service

Actual page Runtime.evaluate responds in9.298s: about:blank, readyState complete,
body present, zero inputs. Page.getFrameTree and Browser.getHistograms respond
in0.601/0.354/0.127s, with no recorded main-frame network error or first network
service response. Target URL and committed document are distinct; no login form
or input is accepted. No manual navigation or fake frame acknowledgment occurs.

Independent current snapshots bind network helper247/Win540/main544 and worker
Win600 to two untimed NtWaitForAlertByThreadId waits. Host logs retain20127 calls
for that process across repeated reports. Main's saved Native stack returns
through FEX AddBlockExecutableRange/CompileBlock and WaitOnAddress; worker's
through WritePriorityMutex::lock_shared/FindBlock/ExitFunctionLink. The mutex
at3fffe0100080 is40010000: one writer waiter and reader-waiter bit, zero owners.
Both CHPE InSimulation fields areff, doorbells0. Main RtlWaitOnAddress's stack
entry address has been cleared while it remains parked; this suggests a wake
problem but does not establish the failing layer. Saved Native stacks/registers
are captured in one pause, including the frameless RtlWaitOnAddress return slot
verified against its actual prologue. Writable ntdll, FEX mutex, alert and TEB
pages have distinct physical backing across the four application processes;
that snapshot rejects accidental cross-process sharing of those pages.

Full Native xtajit readback equals the host file:35016bbe0f747c88; source
FEXd321f49fb555, mutex-header05dea83d495e. The selected source header supplies a
small ARM64 diagnostic using native Windows threads, one reader and1024 writer
handoffs. A separate512-round full/upper-half WaitOnAddress control joins both
consumers and exits0 (aux3/Win848,585ms workload). The header control using normal
Windows synchronization imports exits0 (aux4/Win868,1039reads,1024writes,
state0,3087ms). Its API-set import was reported missing by static preflight but
accepted by the actual Wine loader; no prefix DLL is added. Early build failures
were a Windows ERROR macro clash and unavailable kernelbase import library.

A variant forwards the same operations directly to ntdll RtlWaitOnAddress and
RtlWakeAddressSingle/All, matching the FEX wrapper's infinite-wait semantics.
It resolves13 static imports with zero missing. Aux5/Win888 reaches its60s
watchdog: reads9, writes1024, mutex state0, wait258, exit5. The identical binary
passes on repeat aux6/Win908:1038reads/1024writes, state0,4190ms, both joined,
exit0. This is an intermittent Native failure, not an accepted control or a
proved FEX defect. No application/kernel/Wine/FEX fix is applied from this yet.
Evidence and exploratory sources are retained in Build/w-service-debug1:
mutex-result.json, wait-address.c, fex-mutex.cpp, network-all-stacks2.json,
private-page-identities1.json, browser-inspect1.json, runner9.log/stdout11.log.
The native-only observer missed the short successful repeat; it supplies no
failed-fixture stack. Reproduce with a longer diagnostic watchdog and capture
that actual failed instance before choosing a patch. The actual primary1 stays
alive; the1200s diagnostic relay requires renewal for further CDP access.

## 2026-11-08 — Actual login target discovered; asynchronous socket controls pass

Root12 client187/Win308/main312 remains the actual primary1. A one-shot read
watch over its verified CEF imports observes cef_do_message_loop_work from
Win308/TID312 at0.444s. No browser/view import read appears in that45s window;
they may have occurred earlier. Watches are removed and execution resumes.
This is one observed import access, not a call-rate measurement.

The native direct HTTP probe connects to actual CEF loopback9222 and sends all
71 request bytes but receives no data within its10s bound (errno35, result23).
Short target-list attempts, a30s target-list request and a15s version request
also expire. A subsequent15s target-list request succeeds: targets2.json exposes
one real page targeting https://account.battle.net/login/en/login.app?app=app.
The earlier observations therefore do not establish a permanent HTTP failure.
A safe Runtime.evaluate returns an about:blank document with no input elements,
without reading field values; the requested account document has not committed. Native network state1 contains15
tracked IPv4 sockets, so the256-entry tracker is not exhausted in that snapshot.
No network, scheduler or CEF timeout patch is inferred from these observations.
Evidence: Build/w-service-debug1/{cef-work-watch1.json,native-http-probe.txt,
network-state1.json,targets2.json,document1.json}.

The [asynchronous socket fixture](tests/linux/WIN-SOCKET-IOCP.md) starts AcceptEx
before connect, checks its IOCP key/OVERLAPPED, then checks pending WSARecv payload
and peer-close completions. Both PE architectures compile with Wall/Wextra/Werror;
preflight resolves17 modules per architecture, zero missing/delayed modules.
On the same AROS/Wine cohort, ARM64 aux1/Win772 completes in7900ms, i386 aux2/
Win780 in11560ms, both runner exit0 with the three checked completions and PASS.
This qualifies that public asynchronous socket path, not the actual Chromium
frame protocol or login. The payload is17 checked bytes including its terminator.
Evidence: Build/w-socket-iocp1/result.json and w-service-debug1/stdout5.log,
runner4.log. The actual client is retained and no credentials/MFA are entered.

## 2026-11-08 — Root11 reproduces the frame failure; Root12 enables inspection

Actual renderer333/Win860 reaches libcef after its certificate-chain startup.
CEF reports frame21474836481 [5,1] timeouts at21:53:46,21:53:58,21:54:09 and
21:54:20, then frame_impl.cc666 FATAL. Wine reports breakpoint80000003 in
WinTID864 at6DE706D9 and starts winedbg. The window shows only a spinner.
Independent memory4 records renderer333, replacement renderer363, debugger367
and conhost373. Main-process Native/kernel stacks are captured in one pause;
the51 saved Windows thread contexts are observations, not live instruction PCs.
Evidence: Build/w-service-wine1/{result.json,cef-log3.txt,stdout9.log,
client-all-stacks3.json,memory4.json,serial-final.log}. No login/input acceptance.

The shutdown request was not delivered: my upload used VMwork0: instead of the
agent's exact VMWORK0: prefix. The guest rejected the frame and closed its
transport. Independent QEMU/serial inspection confirms the VM continues; physical
close dismisses the renderer error dialogue. After preserving failure evidence,
QMP deliberately stops QEMU78859. No clean Wine rundown is claimed. The same
locked profile reboots as QEMU96367/exec40209 and the native agent reconnects;
no kernel, controller, Wine DLL or musl replacement occurs. The host control tool
validates owned path syntax before opening the client socket and in the broker,
so this input error is refused locally. Positive/negative HOST path controls
and the pre-socket CLI check pass; valid Native ping and subsequent uploads pass.

Root12's fresh qt-control12 runner/session and one-use seed are submitted with
primary1 agent-ipc-debug.exe --battle-debug2700. Agent HTTP_READY occurs at12314ms and the client is created at15352ms.
Independent PEB32 inspection binds actual Linux187/Win308/main312 to the full
command line ending remote-debugging-port9222. The actual CEF stderr announces
DevTools listening on loopback9222. Initial HTTP target-list attempts time out
after short2s observations; a longer request is pending. This does not prove
that any browser target or DOM is responsive.
The existing bounded Native relay660a1f000c93 is staged and started, forwarding
guest9223 to loopback9222 for1200s. QMP adds only127.0.0.1:19223 host forwarding.
No browser targets or listening CEF endpoint are claimed from relay submission.
Evidence: Build/w-service-debug1/{start.json,inputs.json,hostfwd.json,
path-validation.json}. Credentials and MFA remain with John.

A5s macOS sample of the preceding QEMU shows CPU0 predominantly in HVF guest
execution, rather than the host GIC emulator. GDB stops may favor VM-exit sites;
the four-of-ten GIC observations do not establish a40% IPI cost. No speculative
scheduler patch is applied. Sample: w-service-wine1/qemu-host-sample.txt.

## 2026-11-08 — Observe Root11 login startup and prepare browser inspection

The same QEMU78859/Root11 actual client200 loads catalog053433e65726,
initializes its Agent and reaches UnifiedAuth at21:48:56, selecting the
account.battle.net login URL. QMP service-client5.png shows the dark login
frame and settings button, with no form. Native memory3 identifies renderer333;
its main thread Win864 is still in launcher WinTrust/crypt32 certificate-store
work, before loading libcef. This is startup evidence, not a frame-handshake
failure or login acceptance. The live CEF log snapshot contains only two
network-change-notifier warnings. Main-log FD239 copies49012 bytes with its
cursor restored. Evidence is in Build/w-service-wine1.

Ten Native CPU samples show CPU1 idle and four CPU0 samples in GIC wake IPI
submission from restricted_park_control. This is a possible scheduling cost,
not a quantified throughput result or a justified kernel change. The previous
20ms service-wait deadline pattern is absent from these samples.

The [Agent wrapper](tests/linux/WIN-AGENT-IPC.md) gains an opt-in --battle-debug
mode for a subsequent actual-client run. It appends remote-debugging-port9222
without changing the normal sandbox or rendering selection. The PE32 build
passes Wall/Wextra/Werror and import preflight resolves18 modules with zero
missing/delayed imports. Native staging succeeds; no debug endpoint or argument
propagation is claimed, and the current primary1 has no new flag. Build receipt:
Build/w-bnet-debug-launch1/result.json. Login and physical input remain unproved;
no credentials or MFA are entered.

## 2026-11-08 — Deploy untimed service waits and resume the real client

The root10 local CEF control closes with RESULT loaded0/input0/painted0/saved0,
closed1, two pump notifications and237 work calls; controller process406 exits
status600. A requested graceful QUIT and the300s page bound were both pending,
so no unique closure cause is inferred. A renderer only reaches its command-line
callback after that parent result. This is no content/paint acceptance; it does
not establish the actual client's frame-handshake fix.

Root10 wineboot shutdown ends root100 and server103 with exit0 and zero NTSync
objects/contexts/waits (w-chpe-wine1/host13.log). Only afterward is System musl
replaced by qualifiedbabf19df79c8. Full Native readback matches; rollback366f1638566e
is retained as w-service-wake1/system-before.so. QEMU78859, API37 alignment kernel,
controller0606327f, ntdll9e7a32c8 and WoW64ea37c1c1 stay selected. Root11 uses
fresh entropy and distinct qt-control11 request/log files. No QEMU reboot occurs.

Under the deployed loader, ARM64 aux1/Win220 passes32 JIT suspend/context/resume
rounds and joins worker228 in2441ms. i386 aux2/Win232 passes with worker240 in
2759ms. Both AUX_EXIT0; evidence: w-service-wine1/context-result.json. The
actual monitor primary1/Win244/Linux171 then starts Agent174 and client200/
Win348/main352. Agent HTTP readiness is observed at12180ms and client creation
at15269ms; these are observations, not a controlled comparison with root10's
24440/28858ms. Prefix/catalog state differs, and Explorer177 is also present.

The actual client log begins21:43:11 and loads cached catalog053433e65726 rather
than the preceding built-in catalog. Native FD239 snapshot copies8164 bytes
with its position restored. The loaded Qt diagnostic branches match the selected
397f4542 vendor delta. A startup module snapshot initially tried a second TEB
before it had a syscall frame; this observer error is corrected by inspecting
only the validated main TEB, and supplies no application-failure verdict.
Current evidence is in Build/w-service-wine1; login content/input remains
unproved. No credentials or MFA are entered.

## 2026-11-08 — Generation-safe transport parking passes Native controls

The [service-wake fixture](tests/linux/SERVICE-WAKE.md) holds eight pipe readers,
then checks1024 tagged replies and joins eight workers plus its watchdog.
Independent snapshots bind the actual controller command, domain and slot
cookies. Reference musl366f1638566e has ten parked contexts with nonzero
20ms deadlines. Corrected candidatebabf19df79c8 has ten parked contexts with
zero deadlines; both complete128 rounds per worker and exit0. Candidate tests
also pass blocked-read signal interruption, private fork, posix_spawn/exec,
waitpid, timer deadlines and joins, then the pending-signal fixture. The
waiting-domain control passes dynamically with a private interpreter whose
full Native readback equals the candidate. Every selected controller ends
with root exit0 and zero NTSync objects/contexts/waits.

Musl0006 uses generation-checked WAIT0xa54c instead of WAIT_FOR0xa54e in ordinary
syscall roundtrips. The generation is captured before submit; LinuxHost owns
Linux deadlines and completion wakes. Bootstrap/fault collectors are unchanged.
The first candidate mistakenly used0xa54d (WAKE). It passed the exchange while
busy looping: all ten wait_pending fields were0, and the10s profile spent9.655s
in switch. It is explicitly rejected in rejected-result.json and never replaces
the System loader. Corrected parking is independently observed, not inferred
from the PASS marker. The test requires -mno-outline-atomics for the selected
baseline AArch64 toolchain, which lacks the outlined ldadd helper.

All15 patched files match a clean replay of the pinned musl archive and full
queue. Evidence: Build/w-service-wake1/{result,replay}.json, commands2.json,
private-interpreter-readback.so and reference/candidate2 wait snapshots. No
whole-application speedup follows from these controls. Wine/System deployment
is separate; root10 remains on loader366f1638566e pending full rundown.

The live local CEF control1116/Linux406 eventually logs LOAD_LIBRARY5407488,
START5632205 and INITIALIZED5784135, then browser creation. Its scheduled pump
has one notification and continuing fallback calls, with no page paint or
JavaScript callback yet. Children1288/1332/1348/1364 start loading the library.
The300s post-init observation remains distinct from its long startup and from
the actual Battle.net renderer's earlier frame-connection fatal. No login
acceptance or credentials are claimed. Current events are retained under
Build/w-chpe-cef2; the existing QEMU/controller is preserved for observation.

## 2026-11-08 — Actual login shell paints; renderer frame handshake fails

Root10 reaches UnifiedAuth's account.battle.net login URL and creates HWND2009a.
Independent display inspection first finds every window hidden, then a visible
362x693 surface at331,37. QMP images chpe-client5/6/8 show the gray surface,
painted dark login frame and loading emblem. A physical click671,77 opens the
region menu (chpe-client9), with rendered text and region/status/settings items.
Esc is sent to dismiss it. This establishes mouse-driven application painting,
not a credential field or a usable login. QtCore397f45420b92, Gui6015629e05b5 and
Widgets9369e5dfcd41 are independently retrieved from actual version17986; the
Qt posted-timer diagnostic remains installed.

RendererLinux321/Win816/main820 hits four CEF frame connection timeouts at
21:10:02/14/25/36, then FATAL frame_impl.cc666 and breakpoint80000003. Its saved
context is inside UnhandledExceptionFilter; exact Native/kernel snapshots and
stderr are retained. The pinned CEF branch5359 source a98cd4c has10s frame
connection timeout, three retries and1s retry delay; vendor line numbers differ.
No timeout or fatal check is patched. WineDebugger349/conhost352 appears; a
physical Close request dismisses the error dialog and the console displays its
trace. Another actual renderer358 is live. The Agent/catalog IPv4/IPv6 warnings
are distinct from the proven internal frame-handshake failure. Login is unproven.

Ten independent Native CPU samples show controller memory/filesystem work and
kernel timer-expiry/scheduler coordination. The older orphan-reap hotspot is
absent. Musl's20ms service-wait polling is a possible optimization, not an
implemented or qualified fix. Profile records are in
Build/w-chpe-wine1/cpu-native-symbols.json; small samples do not establish a
whole-application speedup.

The [local CEF control](tests/linux/CEF-BROWSER.md) is launched alongside the
actual client through cmd/start (aux3/Win964 exit0 after105907ms). Its child
Linux372/Win996 remains before libcef loading in the first report's console
write; a live kernel snapshot and controller pending readfd4 corroborate the
saved x86 report frame. Empty events.log supplies no CEF result. Aux4's owned
TERMINATE996 reports result1 and the controller independently records372 exit0;
this does not assert its Windows exit code. The earlier self-termination refusal
and this actual target retirement scope the runner control.

A fresh CEF buildb516176cb1e7 adds inherited validated log labels. The ARM64
win-cef-launcher creates it without another console, retaining the runner's
standard handles. Module preflight resolves22 CEF-probe and13 launcher modules,
with zero missing imports after correcting the supplied Wine directory; the
first scan accidentally supplied the Linux root and is not a dependency failure.
Aux5/Win1084 launches this control with labelchpe2 and a300s post-init bound.
Aux5 exits0 after94941ms and reports childWin1116/Linux406, confirming
CreateProcess and inherited label selection. An independent child snapshot is
in Wine loader/kernelbase initialization, before libcef appears in the module
list; no labelled event file is visible yet. This is pending initialization,
not CEF failure or a browser pass. Evidence: Build/w-chpe-cef{1,2},
plus actual client snapshots/logs/images in w-chpe-wine1 and w-linux-launch.
No credentials or MFA are entered; the full login goal remains active.

## 2026-11-08 — Safe-point Wine suspension passes JIT controls; actual client advances

Wine Linux0007 (wine-aros7c77b76, sourcee983d53f) implements the
[CHPE suspension contract](https://github.com/pomaros/wine-aros/blob/main/docs/LINUX-SUSPENSION.md).
The full Linux queue replays to treea86b6a939514. ELF reference re-link matches
the deployed3bb02622160b; reference WoW64 loaded sections match691165af519d
except its debug timestamp. Candidate ntdll9e7a32c8c7ff and WoW64ea37c1c19aec
are installed after root9 server exit0 and independently read back. The final
source rebuild reproduces the installed PE exactly after freezing only COFF
and debug timestamps. FEX is unchanged.

Root10 starts with fresh entropy, the same QEMU/kernel/controller and final
musl366f1638566e. i386 aux1/Win224 passes32 JIT suspend/query/resume rounds
and joined worker in3575ms; ARM64 aux2/Win236 passes in2220ms. Both AUX_EXIT0.
These controls directly cover the preceding root9 deadlock and do not establish
arbitrary translated interruption or application login. Evidence:
Build/w-chpe-wine1/result.json and w-wine-chpe1/{result,replay}.json.

Primary1 runs the actual Agent/Battle.net monitor (Win248/Linux172). Agent175
answers its HTTP control in24440ms and verifies the dynamic port file. The
client Linux204/Win364/main368 starts, loads its catalog by20:59:16, launches
CEF storage267/network274 and reaches Frontend initialization and DPI handling.
Independent WineServer inspection finds97 threads with none suspended;
main368 has count0 and no retained context. Kernel/Native contexts are retained
separately, because a saved x86 syscall frame is not necessarily current.
Native FD229 snapshots verify restored positions and advancing main-log bytes
7503 ->28255 ->33318 ->33950. Last observation reaches directory permission
checks. Screenshots show Workbench/shell, without a verified login form.
Root10 remains live and bounded; credentials and MFA are untouched. Evidence:
Build/w-chpe-wine1/{client-*-contexts.json,client-native-stacks.json,
client-log*.txt,client-copy*.txt}; QMP images in w-linux-launch/chpe-client*.

## 2026-11-08 — Retain masked cooperative signals; reproduce x86 invalidation deadlock

The JIT mode of the [thread-context fixture](tests/linux/THREAD-CONTEXT.md)
repeatedly allocates, protects, executes and frees generated code during32
suspend/context/resume rounds. Root8 with loaderacee4b2319f3 stalls both the
ARM64 and i386 variants at their first context query. WineServer's worker
context is pending, not ready: the context pointer alone did not prove delivery.

The transport discarded masked signals. The independent
[pending-signal fixture](tests/linux/SIGNAL-PENDING.md) fails with that loader
and passes with musl patch0005: ordinary coalescing, delivery on unmask,
handler masks, ignored arrivals and private-fork pending isolation. Static and
private-interpreter runs exit0 with full controller rundown; dynamic clock
(30 checks), fork/exec and four joined GnuTLS workers also pass. Patch replay
matches all15 affected source files. Final loader366f1638566e is independently
read back from the live System after root8 wineboot shutdown and WineServer
exit0. Evidence: Build/w-signal-pending1/result.json, replay.json and the
pending-{static2,dynamic2,clock2,tls2} Native receipts in w-anon-demand1.
An earlier candidate1 submission referenced an absent executable; its exec -2
and observer timeout are an orchestration failure, not a passing test.

With the final loader, root9 ARM64 JIT aux1/Win220 exits0 in3.1s after32
rounds and worker join. i386 aux2/Win236 stalls at round4; aux3/Win248 stalls
at round9. Both reach the180s auxiliary stop. The independent snapshot of
aux3 finds worker256 suspended in usr1_handler -> wait_suspend during
BTCpuNotifyMemoryFree -> InvalidateThreadCachedCodeRange -> NtFreeVirtualMemory.
Its CHPE InSimulation is0 and doorbell0. Parent252 waits on a futex through
FEX CompileBlock/WritePriorityMutex::lock_shared. WineServer is servicing its
normal poll, worker suspend count1, and the parent suspend request is complete.
The parent cannot return to translated code while the worker retains the code
invalidation lock. Native syscall-frame stack words, kernel contexts, CHPE
areas and exact Linux modules are retained in Build/w-pending-wine1/*3.json.
This requires emulator-aware suspension plus protection of memory callbacks;
deferring only InSimulation would miss this observed case.

Root9 ends through wineboot aux4: root100 and server103 exit0, NTSync has zero
contexts/objects/waits. A Wine candidate is being tested separately in root10;
these musl/component results do not establish Battle.net login or arbitrary
instruction-level signal delivery. No credentials are entered.

## 2026-11-08 — Actual suspension and FEX locking, with thread-context controls

The alignment-corrected actual client196/Win340/main344 loads its catalog,
starts CEF and utility processes259/266. No login is displayed. Saved WOW64
contexts suggest Qt file queries, but they are not live CPU samples: an
independent kernel-context and Linux stack inspection shows SIGUSR1's
usr1_handler -> wait_suspend -> server_select. The exact running ntdll.so is
retrieved (3bb02622160b); its Linux base is3ffeffc06000. The older local
w-linux-rootfs ntdll.so hash761dc669 is unsuitable for this symbolization.
The Native PE64 NtQueryAttributesFile entry observer sees no hits; that does
not establish absence of the direct WoW64 Unix path. Eight independent stat
entry/return observations show Agent/root paths taking2–7ms including debugger
overhead. No new filesystem optimization follows that sample.

WineServer's actual ELF0455351fc27c retains DWARF. Its initial auxv proves base
3ffeffeed000; actual DWARF binds thread field offsets. Read-only inspection of
104 threads confirms main344 suspend count1, context present, no partial
request or queued reply. WorkerWin496/Native235 is alive and blocked. Its x18
is zero during a Unix syscall, so an x18-filtered stack scan missed it; its real
TEB7fe20000 still validates process340/thread496 and its CPU area. Native PE
stack inspection identifies WaitOnAddress -> WritePriorityMutex::lock_shared
-> Arm64JITCore::ExitFunctionLink -> BTCpuSimulateImpl. The main thread's
native stack includes OvercommitTracker::HandleAccessViolation and
BTCpuResetToConsistentStateImpl under CompileBlock. This narrows the next
investigation to suspension during FEX compilation/invalidation; ownership of
the contested mutex and the original suspension requester are not yet proved.
No manual resume, code injection or speculative signal/FEX change is performed.
Evidence: w-align-wine1/{kernel-contexts.json,linux-all-stacks.json,
server-thread-layout.json,server-threads.json,native-stacks.json,
worker235-teb.json,linux-modules.json,stat-watch.json}.

The maintained [thread-context control](tests/linux/THREAD-CONTEXT.md) runs
through the same root8 session without restarting services. ARM64 aux2/Win772
and i386 aux3/Win784 each complete three suspend/context/resume rounds,
nonzero PC/SP checks, stopped/resumed counter checks and a joined worker,
then AUX_EXIT code0. New context-control imports are checked in the corresponding
Wine kernel32 exports. This does not exercise suspension while a target owns
FEX's JIT/invalidation locks, arbitrary running translated code or register edits.
Evidence: w-thread-context1/result.json and w-align-wine1/{runner5.log,host13.log}.
Root8 auxiliary1 safely refuses TERMINATE32; valid termination remains unqualified.
QEMU78859/session35509 remains active, with no debugger watches. Login remains
unproven; no goal completion is claimed.

## 2026-11-08 — QML startup exposes an inherited Device first-touch fault

The path1 actual cohort starts19:37:43UTC under QEMU44518 with controller
0606327f1eef, libcacee4b2319f3 and API37a kernel2a9acb457dc3. Root7 reaches
READY60522 and starts monitorWin220/Native159; clientWin316/main320/Native190,
Agent165, storage244 and network252 follow. Main catalog loading completes
19:38:57. Its screenshot still shows the tray, with no login or renderer.
NativeFDLogCopy2 returns rc0 for the main/CEF snapshots and restores both file
positions. The runtime starts earlier milestones sooner than demand3, but prefix
and cache state differ: no controlled whole-application speedup is claimed.

Independent inspection finds main320 inside QWaitCondition from the
QQmlTypeLoader constructor. A fixed high-address TEB scan misses Wine's second
32-thread block. Walking the actual ntdll TEB list instead identifies QML worker
Win624 and worker628 in their native initialization. Their original exception
records contain80000002 at ntdll memcpy+134, an unaligned STP Q pair. Musl's
per-thread transport records ESR92000061, FAR082dfd24/083dfd24. The page-table
walk shows an inherited privileged Device identity block. The saved local
unwind context eventually has PC=LR=0 with unchanged valid SP, explaining the
repeated exception-unwind activity; this is not an absent QML worker or a proven
network wait. Evidence: w-path-wine1/{client-threads.json,native-stacks.json,
kernel-contexts.json,misalignment.json,host-final.log,main-native3.log}.

Core05db8d09c0 admits an alignment abort to page repair only for an owned
nonresident reservation. FaultIdentity already excludes unrelated mappings and
binds reservation/page generations. Resident alignment aborts remain exceptions.
The same static ELF under the same LinuxHost-path1/libc first reproduces the
reference SIGBUS, then passes with no first-touch SIGBUS on the candidate kernel.
Both runs verify stored bytes, a resident misaligned exclusive-pair SIGBUS,
read-only SIGSEGV, inaccessible unowned address, process exit0, zero NTSync state
and serial done0. The first fixture's single exclusive load was allowed by this
CPU; it was replaced with an exclusive pair. Its second iteration expected one
particular unowned abort type; the final control correctly requires denial
regardless of whether permission or alignment is reported first. Evidence:
[component contract](tests/linux/RESERVED-DEVICE-ALIGNMENT.md),
w-reserved-alignment1/result.json and w-anon-demand1/alignment-{reference3,candidate1}*.

Kernel buildw-linux-kernel-align1 proves selected SDK baseline semantic
equivalence before linking candidatef812b0d380fe. QEMU44518 is deliberately
stopped after preserving diagnostics and a Native ACTION_FLUSH command rc0;
no clean Wine teardown or complete dirty-mapping durability is claimed. Root7's
TERMINATE316 auxiliary request has no receipt before that stop and is unqualified.
The kernel is installed offline into the same isolated profile. QEMU78859,
exec35509, starts with the10800second bound and profile lock. Actual root8 starts
19:56:22UTC through BnetAlign1.script, same controller/libc/Wine/Qt, with fresh
one-use entropy and distinct request/log paths. Its runner import set equals the
previous checked root7 imports. Actual login remains unproven.

## 2026-11-08 — Namespace-cache iteration and direct Native log evidence

The actual demand3 cohort remains live with client198/Win344/TID348, Agent179,
storage256 and network264. Its main thread is independently sampled inside
NtClose with a battle.net.dll727acf caller, rather than the earlier libcef init
wait. The tray is visible; no login form or renderer is qualified. KUSER_SHARED_DATA
is the same physical page in root100 and client198 and TickCount advances; no
clock-freeze claim is supported. Main-log collection through the GUI helper
aux1/Win692 reaches AUX_START, then AUX_STOP wait258. A no-CRT kernel32-only
reader aux2/Win716 also times out without a progress-file or completed snapshot.
That absence does not identify the precise loader/FileAPI stage. Native295 is
independently observed zombie after the stop. The first minimal-reader compile
failed a signed comparison; its request was inadvertently submitted before the
failed build was noticed, then the executable was corrected and delivered before
any observed START. No missing-file error is attributed to Battle.net.
Evidence: w-demand-wine1/runner8..21.log, memory5.json and minimal-stack-rsp.txt.

The controller profiler identifies another concrete bottleneck: in one14.767s
interval,33 readlinkat calls account for10.022s. Readlinkat is AArch64 syscall78;
getdents64 is61. A bounded hardware observer, with explicit instruction stepping
between unrelated entry hits, sees Wine server103 walk dosdevices, c:, .. and
drive_c/ProgramData/Battle.net/Agent prefixes. These brief samples do not measure
the full worst-case interval. All watches are removed and the VM resumed.
The namespace cache is emptied globally by every unlink/rename/link mutation.
Agent activity therefore discards unrelated drive and library prefixes.

Path1 retains unrelated positive entries and invalidates affected names and
subtrees with native case aliases. An attached open disk handle establishes its
regular-file kind before a stat lock attempt; orphan/detached handles are excluded.
The identical Native fixture passes reference and candidate, including moved
parents, replaced links, open-handle reads, case aliases and cleanup. Its48 deep
lookups with8 unrelated renames take11990679us on demand4 and793582us on path1.
Other Wine activity is concurrent: these are component timings, not application
startup measurements. Candidate collection initially fails transiently; polling
the same completed stage retrieves its own host log with root exit0 and NTSync0,
plus its real PASS and benchmark. The matching serial has controller done0.
Evidence: w-path-cache1/result.json and w-anon-demand1/path-{reference,candidate}*.

A Native diagnostic avoids another Windows process to inspect open logs. The
first DupLockFromFH approach returns202 on exclusive handles; it is not a pass.
Reader2 instead guards descriptor retirement, takes the provider's I/O semaphore,
checks the actual basename, saves the cursor, reads and restores it. Its raw
Native selftest passes. Actual main-log copy returns rc0 with36675 bytes and
before/after36675; the CEF copy yields97bytes. The tool's maintained build uses
private headers from the selected SDK's recorded be6ff43dc667 source. Allocated
ELF sections and their relocations equal the runtime-tested reader; whole
semantic() initially differs because that helper also includes debug relocations
whose source paths changed. No executable-equivalence claim uses those debug
relocations. Runtime posixc reports0.41,11/04/26. Evidence:
w-native-log-copy1/{selftest2.log,main2.log,maintained/build.json,
maintained/equivalence.json,posixc-version.txt} and
w-demand-wine1/{main-native2.log,cef-native2.log,log-native-fds.json}.

The actual main log starts LocalCAS catalog loading at18:48:43 and later reports
AgentClient CURL28/connect timeouts through19:20. Its CEF log only has the18:46
network-change notifier error, with no frame fatal. Thus the older renderer's
frame-timeout crash is not the demonstrated state of this cohort. The pending
work is to integrate the measured namespace improvement into an actual launch
and inspect subsequent client/Agent/browser state. Login remains unproven.
Quota54percent checked19:20UTC; no handover flag. Other agents' dirty files and
validated references remain untouched; no pushes.

## 2026-11-08 — Alternate signal-stack population lets the actual Wine cohort start

Clone registration fixes Wineboot's first stack fault, but its replacement
process106 and the parent then stop in libc memset while constructing a signal
frame at7ffcea90. Their registered alternate stacks are not backed. A synchronous
exception cannot take another repair while its kernel record is active.
The small sigalt-demand reproduces exit8b with the reference transport. Patch0004
prepares the alternate stack through MADV_POPULATE_WRITE before publishing it.
The fixture explicitly backs its read-only trigger page so its expected
SEGV_ACCERR tests a permission fault. An earlier candidate run reached the
handler but reported5 because the untouched trigger caused a translation fault;
it is not counted as a pass.

Static and private-interpreter dynamic alternate-stack checks pass, together
with30 dynamic clock/signal/fork/exec checks and four joined GnuTLS workers.
The reference built from the identical corrected C source still exits8b.
The controller's population fixture verifies preserved bytes, zero fill,
read-only write refusal, holes/alignment and private-file COW detachment.
Final demand4 validates tracked permissions without modifying any byte, avoiding
a read/rewrite race with another thread. It tracks per-page shared protections
and preserves them across fork; the extended population fixture checks that
fork boundary. Demand4 also passes the dynamic alternate-stack and35 private
memory-file checks while the actual demand3 application remains live.
Evidence: w-signal-populate1/{result.json,replay.json} and the bound
w-anon-demand1/{sigalt-reference2,sigalt-candidate2,sigalt-dynamic,signal-clock,
signal-tls,populate-api2,sigalt-host4,memfd-host4}-serial.log and host receipts.

After consumers retire, the loader is replaced by acee4b2319f3 and independently
read back; d314f79f451c is saved. BnetDemand3 runs controller c195f1e610ad
(demand3), this loader, unchanged API37a/clock interpolation/classic Wine and the
previously unstarted control6. READY Win32/Native100 and primary1 Win228/Native161
are real receipts. The monitor starts Agent179 and actual client198. Independent
owned-domain inspection identifies the client Win344/mainTID348, verifies both
installed Qt branch bytes, and finds the main thread inside libcef waiting.
There are no renderer processes in that snapshot and no login form is accepted.
Its captured memory pages include metadata; this earlier application phase
must not be compared as a controlled saving against the old terminal cohort.
See w-demand-wine1/{start3.json,runner3.log,memory3.json,client-stack.json,
client-stack-rsp.txt,host3.log,live3.log} and the QMP screenshot under
w-linux-launch/bnet-demand3-agent-start.png.

The latest source/controller demand4 is7309aecef2b6, separately qualified as a
component and not swapped into the running demand3 process. No application
restart is justified solely by an observation deadline. The full login goal
remains active. Quota check18:42UTC reports54percent remaining, no handover flag.

## 2026-11-08 — Clone children register fault callbacks before entering C

The first demand2 Wine session exits8b during Wineboot rather than reaching
control6. Its vfork child105 first faults on an untouched stack at libc fcntl,
ESR92000047/FAR3ffeff8dff80/PC3ffefff55c6c. Native clock and ordinary-thread tests
had passed, but did not cover a shared-TLS child faulting before its first
syscall. The musl __aros_clone_child trampoline had no callback installation;
the parent's TLS flag cannot establish registration in a fresh kernel context.
This is our transport issue, not an upstream musl bug. Evidence:
w-demand-wine1/{host1.log,live1.log}; full Native rundown ends8b with NTSync0.

The new clone-demand fixture reproduces the missing first-stack-fault repair
with old musl: child8b, shared result0, root100. Patch0003 registers both handlers
in assembly before the first C function, without using the new stack or changing
the parent's shared TLS flag. Same source with the candidate passes static and
private-interpreter dynamic runs, including joined clone/vfork and posix_spawn
children. The dynamic clock fixture passes30checks, fork/exec and signal checks;
GnuTLS passes with four joined dynamic-TLS workers. Each controller ends0.
All15 patched source files match a replay of the full queue on the pinned
musl1.2.5 tarball. Evidence: w-clone-bootstrap1/{result.json,replay.json} and
w-anon-demand1/clone-{reference,candidate,dynamic,clock,tls}-serial.log.

After the failed Wine cohort and diagnostic consumers retire, the system loader
is read back as14d31727ab67, saved, replaced by d314f79f451c, and independently
read back byte-for-byte. The actual Wine/client relaunch uses a fresh script
BnetDemand2 and the same previously unstarted control6 runner/request1. No
receipt is attributed to the earlier failed launch. Application startup and
login remain unproven; see w-demand-wine1/start2.json.

## 2026-11-08 — Actual client exhausts the page arena; small anonymous mappings become lazy

The clock1 actual renderer repeats four frame connection timeouts and aborts at
6de706d9. Its full offline CEF log independently confirms frame_impl.cc666 at
18:02:32; the login form never appears. The actual renderer command already
contains --no-sandbox, so the probe's sandbox setting does not distinguish it
from this run. No security setting is changed. Under actual application load,
1000 public Windows QPC calls take0.861667ms with zero failures; this is separate
from application progress. The one-shot CEF IAT read establishes one access,
not a pumping cadence. Artifacts: w-clock-wine1/{cef-offline.log,main-offline.log,
renderer-command.json,clock-under-load.json,cef-work-watch.json}.

Auxiliary jobs4 and5 both fail CreateProcess with error31; the renderer-stop
helper never starts and produces no receipt. Native Avail reports4.6GB general
heap free, but the kernel serial independently reports all1304404 page-arena
pages occupied and no free run. The read-only debugger domain snapshot binds
all17 live domains to actual controller processes. Its memory_pages includes
metadata: it must not be added to memory_metadata again. QEMU72985 is stopped
through QMP after preserving the failed process state and logs, not because an
observer expired. Offline retrieval preserves both current application logs and
the final runner receipt. Artifacts: w-clock-wine1/{domain-memory.json,
serial-final.log,host-final.log,runner-offline.log,avail1.txt}.

The controller made anonymous mappings smaller than64MiB eager, including
untouched stacks/heaps. Demand2 makes those reservations lazy and honors explicit
MAP_POPULATE. Pathname reads use the demand-aware copy path. The first diagnostic
candidate fails before main: the independent debugger captures ESR92000047,
FAR23a448, PC211824, the __init_libc store into BSS before fault registration.
Initial ELF segments and the initial stack therefore retain explicit population;
that failed candidate is not deployed for the application. Its exact capture
and candidate hash are preserved under w-anon-demand1.

Same-ELF Native before/after snapshots during an untouched32MiB reservation give
memory_pages/metadata8833/115 and545/19. Explicit --populate gives8833/115.
The data-backing difference is exactly8192pages,32MiB. All three functional
runs exit0. Candidate2 also passes copied-byte/RX fork protection,35 private
memory-file checks,32 clock/signal/fork/exec checks, and dynamic GnuTLS with four
joined workers. Each controller has an independent done status0 before the next
starts. Verdict NATIVE_COMPONENT_PASS; actual client savings and login remain
unproven. Evidence: w-anon-demand1/{result.json,reference-memory.json,
candidate2-memory.json,populate2-memory.json,*-host.log,*-serial.log}.

QEMU38263 starts at18:27UTC using the same API37a and15360MiB profile. The actual
application session is relaunching through LinuxHost-demand2 (3393dfaade55),
unchanged clock-enabled system libc, a fresh control6 GUI runner and one-use
entropy. Sources and binaries are bound by w-demand-wine1/inputs.json. No product
pins, validated references, other agents' files or upstreams are changed.

## 2026-11-08 — Faster clock cohort reaches actual Windows execution

The old renderer Win124/mainTID128 repeats four frame connection timeouts and
aborts at6de706d9. Its fresh CEF log and owned-domain stack are captured before
teardown. The same log also contains network-service restarts, socket errors
10047 and failed TLS handshakes; they are unresolved observations, not a claim
that clock interpolation fixes networking. The socket-entry watch has no hits
in its10second window and is removed normally.

Wineboot --kill --shutdown retires client540, Agent522, renderer698, debugger,
services, both old control runners and server103 with independent Native exit
records. NTSync reports zero contexts/objects/waits, and the old controller ends
7c00, its original root's deadline status. A minimal auxiliary shutdown fallback
was queued but never produces a receipt; no success is attributed to it. The old
Native text/data are unmapped. Evidence: w-bnet-memfdcow1/host-teardown-final.log,
renderer-fatal-current-rsp.txt and final-pre-clock-snapshot2.log, plus serial.

Only after that rundown, the system musl loader is replaced by14d31727ab67 and
read back. The source controller is ff1b09cf4d58; API37a, classic Wine pair and
display driver stay unchanged. The actual Qt DLL readback remains397f45420b92.
New control5 starts with fresh request files and a one-use entropy seed. The
identical public ARM64 Windows PE completes1000 QPC calls in0.280417ms with no
frequency/monotonicity errors and exits0. The older loaded-session value was
5460.5045ms; these numbers exclude startup and are not whole-application timings.
Evidence: w-clock-wine1/clock-result.json and runner1.log.

The restarted actual client is Native211/Win388/mainTID392, Agent182, monitor168
(Win236), runner100 (Win32). Its loaded Qt branch bytes are independently
confirmed. Its Native362x719 window appears, initially gray, at17:52UTC. A heap
wait diagnostic is transient in the observed snapshots: the identified heap
critical section has LockCount-1, no owner and no recursion. No heap fix is
inferred from its earlier timeout message. Its new main log and live thread
remain under observation; no login form or successful login input is qualified.

## 2026-11-08 — Counter-backed libc clocks pass Native component checks

The public ARM64 Windows cost probe records1000 QueryPerformanceCounter calls
in5460.5045ms, excluding startup;1000 direct architectural counter reads take
0.029875ms. Reported Windows elapsed time agrees with the independent counter.
This is evidence for clock transport cost, not an x86/application speedup.
Evidence: w-win-clock-cost1/result.json and control4 primary2 exit0.

LinuxHost optionally annotates successful clock replies with the actual Native
microsecond timestamp and a following architectural counter sample. The musl
queue accepts matching frequency and sampling windows at most10us, interpolates
the existing clock aliases, and revisits the controller after20ms for pending
signals and clock refresh. Explicit raw syscalls retain the transported path
and EFAULT. Wine's first QPC clock is CLOCK_BOOTTIME, included in the Native
monotonic aliases. The pthread dtv tail assertion is retained.

The canonical unchanged static ELF passes32 checks in both modes of the same
controller: syscall bounds, monotonic reads, malformed/future anchor refusal,
sleep, busy-loop signal delivery and nested handler time, joined threads, fork
and exec.1000 reads take524651us with replies disabled and46us with them enabled.
A dynamic executable with its privately named candidate loader passes30 public
checks, including fork/exec/signals, and reports25us. Dynamic GnuTLS SHA256,
nonce generation and clock use pass on the main thread and four joined workers.
Each main/child exits0; controller rundown is captured independently in serial.
Evidence: w-clock-fast1/result.json, queue replay check and paired run logs.

Controller ff1b09cf4d58 and libc14d31727ab67 are component candidates. The active
Battle.net session retains controller63d3477462f2 and original libc356f825c96e6;
the latter is copied from the actual guest as a rollback input. The real client
continues to display its loading logo. Its latest captured log shows successful
catalog requests after earlier failures and some TLS/timeouts; no usable login
form is verified. Wine timing and actual-client qualification of the faster
runtime require complete old-session teardown before installing it.

## 2026-11-08 — Actual renderer starts; detach observation from console output

Actual client540/Win1548 paints its loading logo and starts renderer Native698,
Win124/mainTID128. Its loader progresses from an uninitialized PEB loader list
to loaded modules and increasing syscall counts. A one-shot read watch on the
verified actual IAT observes cef_do_message_loop_work from Win1548/TID1552;
the watch is removed on the first access, so repeated debugger traps are not
counted as calls. All watches are removed and the guest resumes. Evidence:
w-bnet-memfdcow1/current-cef-imports.json, current-cef-work-watch.json,
new-renderer-stack.json and w-linux-launch/bnet-renderer-check-1708.png.
No login fields have painted yet.

A minimal GUI helper verifies monitor1464's basename and terminates only that
monitor; the auxiliary helper exits0 and its six-word receipt confirms identity,
termination and wait success. Native client540 and Agent522 remain live. This
frees the primary lane: its exact current-log collector exits0 after234.839seconds
and produces49176bytes. The log selects the official account login URL after
its missing alternate URL fallback; catalog/channel HTTP failures are also
present. A separate host GET to that public login URL returns200 in0.148seconds;
this does not establish guest network or login success.

The collector can be built as a quiet GUI program to avoid its final console
write in detached sessions. Both console and quiet-GUI ARM64 variants compile
with Wall/Wextra/Werror. The60second auxiliary run of the GUI collector also
expires, so no speedup or successful GUI-helper exit is claimed. A fresh GUI
control runner with180second auxiliary bound is launched on the primary lane;
CreateProcess succeeds for Win280/Native714, but readiness is pending. The older
control3 process680 is stuck before readiness after its launcher timeout and
must not be mistaken for this new command lane.

## 2026-11-08 — Corrected client paints its frame and handles settings input

The same client540/Win1548 creates a Native362x719 window at331,37 after
initialization. The owned-domain observer confirms the previously verified
Qt branch correction. Successive main-thread captures move through file and
registry operations, Qt, and libcef; these stops are progress observations,
not CPU-time samples. The first frame is gray, then the dark client frame and
settings button paint. Physical QEMU input at671,78 opens the fully painted
login-region/status/settings menu. No account field or login submission has
been verified. Evidence: w-linux-launch/bnet-qt-first-window.png,
bnet-qt-paint-1657.png, bnet-qt-settings-render.png and
w-bnet-memfdcow1/new-client-painted-samples.json.

The60second auxiliary bound repeatedly interrupts log collectors and the
monitor-stop helper; their existing output files must not be counted as fresh
completion. The maintained runner allows180seconds for auxiliary work while
retaining its overall bound. ARM64 compilation with Wall/Wextra/Werror passes;
the longer bound is not yet exercised in the live session. Attempts to bootstrap
a separate control runner also expire before readiness. The existing runner
and actual client stay alive; there has been no application restart for an
observer timeout. A minimal GUI helper without CRT is being tried to detach
only the identity-checked monitor, freeing its primary observation lane.

## 2026-11-08 — Actual client loads the Qt timer correction

After identity-checked termination, old Native client204 exits125 and Agent175
exits0; the unbounded primary-lane stop helper completes0. The version-directory
Qt5Core.dll readback matches397f45420b92. The same monitor restarts Agent and
client without changing Wine synchronization, the controller or the kernel.
New actual client Native540/Win1548/mainTID1552 is independently identified
through its live TEB and owned domain. Its mapped Qt branches are exactly
0f846a010000 and0f8422010000, proving it loaded the candidate rather than a
cached original. Its main stack is in CRT/C++ startup parsing, before the
event loop; no login form is visible at16:43UTC.

The detached control runner uses its own request/auxiliary files. Its children
write diagnostic artifacts, but the new monitor's stdout phases are absent
from the old session log; old PID248 phase lines must not be reused as evidence
for monitor1464. Evidence: w-qt-control2/runner13.log,
w-bnet-memfdcow1/new-client-stack.json and the profile's
bnet-qt-fix-current.png. The real-client result remains pending.

## 2026-11-08 — Reproduce and repair Qt posted-event starvation

Independent physical page-table observation of the actual client's owned live
domain confirms WinPID360/mainTID364 and a stack through NtUserPeekMessage,
QWindowsGuiEventDispatcher and QCoreApplication::exec. The removed native
message is WM_TIMER0x113, ID0xfffffffe, matching Qt's foreign-loop timer.
No guest memory is changed by this observation; the debugger resumes and
restores virtual-memory mode in finally. Zombie processes are refused before
following their mm pointer; two exploratory child lookups are discarded.

The public-API delayed precise-timer fixture uses the identical PE under both
DLLs. Original Qt removes237 messages but reaches its120second guard without
delivering quit (exit124); the candidate delivers it and exits0. Loaded branch
displacements identify each DLL independently. The candidate's52second elapsed
value includes first-window initialization; it is not timer latency. The
shorter20second prototype can expire before any message dispatch and is not a
valid negative control. Evidence: w-qt-event-loop1/result.json and both runner
receipts. A simple public single-shot also exits0 with the candidate.

The private local qt-aros queue pins Qt Base e4961b35deb2 and carries the source
change plus an exact-hash vendor binary diagnostic. Two timer-skip branches
exit the inner drain through the saved-retVal reload, allowing the next outer
iteration to deliver posted events. This changes eight bytes in vendor
Qt5Core.dll bb171aea9b12 to397f45420b92; it is not a source-built Qt release.
The first unexecuted binary candidate is discarded after control-flow review
finds it skipped the retVal reload. The final diagnostic rejects a wrong input
hash and the source patch replays on the pinned upstream file.

The old actual client is terminated with identity checking; Native process204
exits125. Its installed version-directory Qt5Core.dll is replaced only after
that termination, with verified readback. Agent termination is requested on
the primary control lane after the60second auxiliary attempt times out; it is
pending verification. Actual-client restart and login acceptance are pending.
A detached bounded control runner WinPID1164 provides a separate command lane
until about17:18UTC; the original runner's deadline is16:38UTC. The original
VM/controller/Wine cohort stays in place.

Kernel debugger stop samples are biased toward HVF exit boundaries and do not
measure CPU-time shares. Neither the apparent rendezvous share nor the fault
mailbox's busy collect loop justifies a performance patch from these samples.

## 2026-11-08 — Separate WinMM callbacks from the Qt pump

The maintained WinMM probe passes both architectures in the memory-copy
candidate session: x86 seven callbacks/1042ms and ARM64 five callbacks/93ms,
both exit0. Those elapsed values include teardown and differing startup load;
they are observations, not a controlled speed comparison. Evidence:
w-win-mm-timer1/result.json. This rejects a missing basic WinMM callback service
as the explanation for the small Qt probe's zero delivered events.

The experimental Qt probe's5second guard expires; a20second version reaches
exec but the runner kills it at the60second auxiliary bound before a terminal
result. These runs do not establish a Qt livelock or justify a Qt patch.
The real client continues initialization through fonts, configuration and
voice state, with no fatal signal in the captured host log. No login form is
visible in the15:46 capture. An independent read-only sample records324
untouched private memory-file pages in each sampled application, with no
detached page; this does not demonstrate that the repaired COW path explains
the current client delay. Evidence: w-bnet-memfdcow1/client-log-snapshot.txt,
memory-regions.json, host3.log and the profile's bnet-memfdcow-latest.png.

## 2026-11-08 — Repair private memory-file isolation

The Native memfd proof confirms that a private write changed the shared view
and original file. The expanded unchanged ELF fails five isolation assertions
under the baseline controller, then faults when a no-access file view becomes
writable. The candidate passes35 checks, child0, four joined writers, parent0
and controller rundown. Evidence: w-memfd-private2/result.json and logs.

Untouched MAP_PRIVATE memory-file pages retain read-only shared backing; the
first write asks restricted API37 to copy one page without releasing its
reservation. The earlier release/remap experiment demonstrated why retaining
the reservation matters: the kernel correctly refuses the old fault ticket.
Core df96a416a2 supplies the explicit copy transaction and narrowly renews
matching pending write faults. HOST space checks cover copy/isolation and
failure rollback; context checks cover stale/foreign ticket refusal. Kernel
2a9acb457dc3 and controller63d3477462f2 run in the isolated development VM.

The classic-sync Wine comparison loads the actual client and login URL but
does not produce a usable form. Its real client and Agent exit after checked
termination; the runner exits0. Remaining Wine services are retired by the
QEMU shutdown needed to replace the kernel; clean whole-session rundown is
not claimed. The matching VM bundle tool preserves the10GiB stage-two
reservation; the Native product's2GiB bundle checker cannot inspect this
development profile. Windows anonymous section-copy checks pass16 assertions with exit0 in each
of ARM64 and x86 (w-win-section-copy1/result.json). The real-client retest is
running. No causal fix for the login frame is claimed from these component passes.

## 2026-11-08 — Skip unrelated NTSync retries

Live controller profiling on the embedded CEF workload records309358–352256
ioctl retries per10seconds, with2.3–2.6seconds in the whole retry phase.
Registered NTSync waits already receive awarded results synchronously on object
transitions. The service loop therefore skips them until an award or their
deadline, preserving signal cancellation and already awarded wakes. The HOST
suite rejects ten semantic controls, including suppressed notification/deadline
eligibility. Native NTSync passes53 checks, child0/killed9, timeout20.325ms and
zero retained resources with candidateaed4ba7705b9. Evidence:
w-ntsync-host-retry1 and w-linux-host-ntretry1/result.json. Windows/CEF latency
comparison is pending; no end-to-end speedup is claimed.

The baseline embedded CEF19 fixture reaches JavaScript context creation and
MAIN_LOAD_END200 with valid font/control geometry, then closes at its bounded
page run before physical input is verified. It is not a paint/input pass.
The real client and Agent are stopped through a quiet identity-checked helper;
Native exit lines confirm the main client, Agent and crashed renderer have
ended. The old debugger dialogue is closed separately. The owned VM remains
running with the baseline Wine controller until session cleanup is verified.

## 2026-11-08 — Actual renderer aborts during the frame IPC handshake

The actual renderer reports four frame connection timeouts, then
frame_impl.cc(666) connection retry failed and an unhandled breakpoint at
6de906d9. Wine starts its debugger for renderer PID812. Fresh stderr and an
independent RSP capture are retained in w-linux-host-fds1/battle-live16.log and
renderer-fatal-rsp.txt. This explains the persistent loading logo; a working
login form is not achieved.

Pinned CEF5359 source shows the renderer sends FrameAttached over Mojo and
requires FrameAttachedAck from the browser. This handshake has its own10second
timeout and three retries; the existing600second child-process IPC option does
not alter it. A stop of the owned broken client is requested while the verified embedded
CEF19 diagnostic runs with a600second page bound in the same session. This
separates the browser bridge and child painting from the client's Qt pump.
The diagnostic has entered initialization; no outcome is claimed yet.

## 2026-11-08 — Real client loads with dynamic descriptors and paints its login frame

With controller7b331bc19cc7 and driverf656630f1ece the actual client loads
battle.net.dll78650000 and libcef.dll6ca70000; the public module/MZ observer exits0.
The server uses descriptors above1024 without the former c000011f DLL failures.
Agent HTTP readiness takes20.2seconds after monitor start. The client selects
the official account login URL, creates its visible362×719 Qt window and paints
the frame. An independent Native debugger read confirms its actual Intuition
window. The embedded area later paints the loading logo and a real renderer
process appears. A usable login form is not yet verified.

Exploratory main-thread context is saved and resumed normally; its helper's
verbose console output exceeds the60second guard. A following resume check
returns previous0/error0. The separate remote queue reader times out and its
old PID304 output is rejected as stale. Direct debugger sampling instead reads
PID332's queue: QS_DRIVER clear, QS_TIMER pending, CEF initialized and a live
16ms timer. A45second CEF IAT read-watch sees no events before input; another
watch observes one site after physical settings input. Consecutive identical
read-watch traps are not independent function calls. These observations do not
prove the cause of the remaining browser delay. Evidence is retained in
w-linux-host-fds1; source-retirement-check.json in w-wine-driver-drain3 verifies
all changed files against the maintained six-patch replay before removing the
owned clean source worktree/branch.

## 2026-11-08 — Display wake acknowledgment fixed; real client exhausts descriptors

Wine Linux0005 acknowledges activation-only display batches; Linux0006 also
acknowledges EAGAIN after another GUI thread drains the shared descriptor. A
read-only Qt queue capture showed QS_DRIVER latched across twelve samples.
The visible zero-wait reproduction changes from guard exit124 to all15 timeout
samples and exit0. With both patches the same visible Qt Quick periodic fixture
completes five ticks in1595ms, wrapper/runner exit0. Full six-patch replay agrees
with the tested driver. Wine queue commit e44824c; diagnostic win32u f656630f1ece.
Receipts: w-wine-driver-drain2/visible-result.json and
w-wine-driver-drain3/qt-runtime-result.json. This fixes our backend, not an
upstream Wine defect, and does not establish a working Battle.net login.

The real client then reports c000011f (too many open files) while loading DLLs
that the static preflight resolves successfully. The fixed1024-entry Linux
process table is exhausted with NTSync enabled. After preserving host logs and
an independent RSP capture, the owned VM is deliberately stopped and rebooted;
normal Wine cleanup is not claimed for that session.

LinuxHost replaces the fixed table with lazy growth, a lowest-free hint and
per-process RLIMIT_NOFILE soft/hard limits, preserving existing descriptors
when limits shrink. HOST ASan/UBSan checks growth, aliases, allocation failures
and cleanup. The identical Native fd-limits fixture fails against the old
controller, then opens1600 descriptors and passes high-fd/proc/openat/fork/exec
checks with candidate7b331bc19cc7, parent/child0. NTSync regression passes53
checks, child0/killed9 and zero retained resources. Evidence is retained in
w-linux-host-fds1; the actual client is relaunched with this controller and the
fixed Wine driver. Login acceptance is pending.

## 2026-11-08 — Zero-wait experiment rejected; raw IPC comparison

The zero-timeout Wine variant leaves both standalone Qt-pattern modes undrained
at3seconds. The existing message-only window/post/timer gate still passes with
runner exit0. The reference win32u0a9a76469ce3 is restored after Native status0
and zero NTSync resources. The experimental patch/build recipe survive only in
ignored w-wine-zero-wait1 evidence; the maintained queue is unchanged, and the
owned temporary worktree/branch is removed. No speedup or UI fix is claimed.

The corrected small Native IPC fixture completes128 verified24-byte round trips
per mode. Default affinity: pipe29579us/socket29194us total (231/228us average).
Explicit --smp:34926/44431us total (272/347us average). Both child processes and
Native controllers exit0 (w-unix-roundtrip1). This provides no gain supporting
an SMP Wine switch. Fixture1 incorrectly closed the socket child's endpoint;
its pipe sample passes but its overall run fails. Only corrected fixture2 is
comparison evidence. A root-PID Wine syscall trace now observes three bounded
zero-duration MsgWait calls to identify the higher-level cost; it is exploratory.

## 2026-11-08 — Wine uses the NTSync device

The feature build re-links the deployed ntdll3bb02622160b and wineserver0455351fc27c
byte-for-byte before substituting only the two NTSync-bearing translation units.
Candidate ntdll161779240acd and wineserver989fb8c8d774 use the pinned v6.14 UAPI;
no PE DLL changes. The real LinuxHost log records blocked WAIT_ANY ioctls.
Public Windows synchronization passes on ARM64 and x86: atomic wait-all,
semaphore consumption, recursion, owner death/abandonment, APC delivery through
an alertable wait, and waitable timers; both runner exits0. Warm100 timings are
17ms/1ms using GTC, not a precision speedup benchmark. Native controller exits0
with contexts0/objects0/active_waits0, blocked1399/cancelled159 after controlled
Qt-child termination and root QUIT5. Receipt:
w-wine-ntsync2/windows-component-result.json.

The standalone Qt-pattern loop still fails to drain at3seconds with NTSync, and
the visible QML fixture again reaches READY without completion before controlled
stop. This mechanism improves the available synchronization path but does not
resolve the UI blocker. A separate one-line Wine candidate keeps zero-duration
MsgWait timeouts as zero instead of converting them to a system-clock deadline.
Its original win32u re-link is byte-identical; the candidate is staged and its
runtime test is pending (w-wine-zero-wait1). It is not a validated fix.

## 2026-11-08 — Foreign-loop timer reproduction and NTSync mechanism

Thread-local GetMessage observers see the visible Qt fixture receive almost
only its internal timerfffffffe:1968 timer messages over24.2seconds, normal
unhook and auxiliary exit0. The second observer measures2215 messages and
4521ms in the next-hook chain over24.2seconds, normal unhook/exit0. A standalone
Win32 loop following Qt's PeekMessage / zero-time MsgWait pattern fails to drain
for its3second bound, even after the Qt child is stopped. Without the hook,
278 empty peeks are each followed by a ready wait; aggregate wait time2348388us
(w-qt-pump-pattern1/result2-alone.txt). Zero waits without a repeating timer do
return WAIT_TIMEOUT. These are latency/starvation observations, not proof of
incorrect readiness semantics. The Qt child228 is terminated directly, its
wrapper exits1, the reference session QUIT4 and all Wine/controller processes
then exit0. No login form is qualified.

Wine's fast Linux synchronization code is excluded because
HAVE_LINUX_NTSYNC_H is undefined. LinuxHost adds the documented v6.14 ioctl
contract, retaining files during waits and handling grouped acquisition,
alerts, pulses, recursion/abandonment, deadlines and signal/exit cleanup.
The production-helper sanitized HOST suite passes323-plus checks with eight
rejected controls (w-ntsync-host3/result.json). The unchanged Native fixture
fails ENOENT/exit1 with process-vm2, then passes parent/child0, killed child9,
20.15ms monotonic timeout and Native status0 with controller944a685923b8.
Final counts are contexts0/objects0/active_waits0, blocked5/cancelled1
(w-ntsync-guest1/result.json). Wine has not been rebuilt or run with this
mechanism yet; no speed improvement or application fix is claimed.

## 2026-11-08 — Real CEF creation and Qt timing isolation

The process-vm controller allows Windows module enumeration and ReadProcessMemory
of the real client: module bases78630000/6ca50000, MZ read1 and auxiliary exit0
(w-bnet-process-vm1/windows-memory-result.json). Independent read watches observe
cef_initialize, cef_do_message_loop_work and cef_browser_host_create_browser on
the actual main thread. Captured window information specifies a visible child
window; the real dark client frame appears, but no login form is qualified.
All debugger watches are removed. The warm monitor reaches its deliberate
1800second bound and terminates its client tree with helper exit23.

Independent multimedia timers deliver five callbacks in176ms ARM64 and156ms x86,
with both runner exits0 (w-periodic-timer1). Queue/waitable modes are unexecuted.
The real Qt5.15.1 QElapsedTimer measures1063ms and1066105000ns while GTC measures
1074ms and QPC10664710 ticks at10MHz, exit0 (w-qt-clock1). These results do not
support changing clock scale or approximating time. A first QML periodic fixture
with text and per-tick logging delivers five callbacks in234538ms, then exits0
(w-qt-periodic1). The revised fixture removes per-tick logging and can omit Text
construction; its no-text run reaches the launcher’s12minute bound, exit124,
after QT_PERIODIC_READY, without a PASS marker (w-qt-render1). A read-only saved
FEX-state sample passes through NtUserCallNextHookEx inside NtUserPeekMessage;
this alone does not establish a hook defect.

A minimal direct QtCore singleShot16ms diagnostic returns code0 after8391ms,
registration121ms, failing its5second diagnostic threshold with exit8. This
includes cold translated event-loop execution and does not establish steady-state
timer latency. The QtGui comparison returns code0 in695ms (registration472ms) and runner
exit0; the hidden Qt Quick comparison delivers five callbacks in1037ms, with
arrivals709,785,843,907,967ms, binding costs10,0,0,0,0ms and runner exit0.
The same fixture is relaunched visible for a direct comparison; it reaches
READY and remains pending. Two read-only samples retain a WM_TIMER113 message
for the Qt internal timerfffffffe, with different message timestamps; this is
a starvation lead, not proof of its cause. An independent100-PeekMessage probe
with a visible window, GetMessage hook and skipped10ms timer takes276ms, with
23 timer messages; without a timer/hook its cold phase takes308ms. All four
phases finish and the auxiliary exits0 (w-queue-latency1). Generic message
retrieval does not reproduce the Qt stall in this run. The matched visible fixture
is controlled stopped after several minutes at READY, with no five-tick marker.
A target-validated SendMessageTimeout of the internal foreign-loop timer returns
in149ms, helper exit0, without observed QML completion. taskkill targets only
diagnostic launcher472 and its tree; primary exit1 and runner QUIT6 are deliberate
termination, not an application crash. Fresh logs are w-qt-render1/final.log and
runner-final.log. The inconclusive musl-gate observer removes its breakpoint. The Qt child remains
live after taskkill removes the wrapper and runner QUIT; no controller cleanup
pass is claimed. Final independent RSP registers and serial are saved, then the
owned bounded VM is stopped through QMP. Tree termination needs separate repair.
 The embedded
CEF probe creates the child and renderer JS context, but context creation occurs
307186ms after initialization, beyond its300second limit; it closes normally
with loaded0/input0 and exit6. This is incomplete content evidence, not an
embedding pass. Probe19 adds an explicit30–1200second CLI bound and is staged
but unexecuted. No speculative Qt/Wine fix or application-memory patch is made.

## 2026-11-08 — Cross-process memory and actual client inspection

The fresh FAT32/exall client run reaches Agent HTTP readiness in9073ms and
creates the client at9776ms. CEF launches real NetworkService and StorageService
children, the catalogue completes, and UnifiedAuth resets to the account login
URL. No renderer/login UI is observed before a controlled stop. Screens/registers
and live application/CEF logs are retained in w-bnet-fat2. Windows module
inspection fails with access denied; the controller records unsupported
process_vm_readv270 and fallback ptrace117 from wineserver. This identifies an
inspection dependency, not yet the client's UI blocker.

LinuxHost provides process_vm_readv/writev inside its uid1000 session, using
the existing domain copy/protection APIs and controller-local process/thread
lookup. Vectors, zero lengths, overflow, partial copies and dead peers are checked.
Sanitized HOST production-helper checks pass with seven rejected controls
(w-process-vm-host1). The frozen controller reproduces ENOSYS in the Native
parent/child probe; candidate8a07e78681b4 passes scatter read, remote write,
page-boundary partial return, inaccessible/read-only refusals, invalid requests,
absent peer and child verification, parent/child exit0 and Native status0
(w-process-vm-guest2/result.json). The first fixture used unsupported alarm and
is retained separately; its replacement uses bounded pipe polling and waitpid.
Windows module/MZ access and actual Battle.net behavior still require integration.

The stopped client is terminated through taskkill targeting its exact Windows
PID324 and descendants after independent registers and logs are preserved.
The warm helper exits24, the auxiliary taskkill exits0, runner QUIT2 completes,
and wineserver/controller finish with status0. This is deliberate diagnostic
termination, not a client crash or a login pass. No VM reboot is needed for
the controller replacement.

## 2026-11-07 — Workspace recovery and text-control isolation

The final disk logs qualify no further CEF content gate: scheduled probe17 with
in-process GPU creates its browser and renderer JS context, dispatches26 CEF
notifications,931 work calls and906 timer events without a pump error, then
closes normally at its300second bound with no fixture paint/save and exit6.
Receipt: w-bnet-fat1/offline-final/scheduled-result.json. This configuration
differs from the earlier passing manual/separate-GPU probe; no single cause is
attributed. The bounded runner and VM have ended. On resumption, a fresh locked
VM and seeded fat-session2 start the actual client with the corrected FAT
handler and LinuxHost-exall1. Read-watch installation/removal is accepted by
the GDB stub; actual CEF call observation is pending, not established by that
capability check alone.

The corrected FAT32 image runs LinuxHost-exall1 with --no-profile. Memory COW
and DirectWrite auxiliaries pass. A maintained message-only-window diagnostic
passes on both ARM64 and x86: a worker's PostMessage wakes MsgWait, dispatches
exactly once, then a Windows timer wakes and dispatches exactly once; both
runner jobs exit0. Receipt: w-message-pump1/result.json. This does not establish
Qt/CEF integration. An initial external-pump CEF diagnostic stalls after one
notification and one work call; comparison with the pinned branch5359 example
shows that the diagnostic omitted its33ms fallback timer. This is a probe error,
not evidence of a Wine failure. Corrected probe17's limited result is above.

FAT metadata fix94d8c4a259 and the bulk snapshot bridge13e9b07 are integrated into
the stopped primary image after an APFS rollback clone. New bundlec746f17710d0
preserves the existing api36w kernel and all Wine DLLs; FAT bytes are replaced in
bundle/RAM/disk locations with readback. The live FAT32 fixture now enumerates
all127 entries and cleans up with both controllers. Installed-directory50-scan
samples are180379us reference versus178852us bulk, both99 entries: no meaningful
speedup is established. The first timing attempt used a64byte getdents buffer
that legitimately rejected a longer installed name; probe4 grows to512 after
EINVAL and both Native runs pass. Receipts: w-bnet-fat1/fat32-directory-result.json.
The primary VM is rebooted with WineDev ready, but Wine is not restarted yet.
A fresh session and event-pump integration diagnostic follow.

The bridge's bulk snapshot helper also passes sanitized HOST final-batch,
malformed-pointer/name/count, I/O, allocation and cleanup cases; seven semantic
controls fail as required (w-exall-snapshot-host1). The maintained harness lives
in tests/linux/directory_snapshot_host. Its mounted Native counterpart passes
with the corrected FAT handler and exact127-entry fixture; this does not yet
establish the full client's behavior or an end-to-end performance percentage.

The directory fixture exposes an actual baseline failure: with f007 retained
open for writing, only10 of127 entries are visible; f008–f119 and later special
entries disappear. The bridge silently accepts ExNext termination on the FAT
handler's exclusive-child lock conflict. Native traces are retained in
w-dir-enumeration-live1/baseline{,2}.log. The FAT EXAMINE_NEXT packet case borrows
existing metadata under serialized handler execution without granting/freeing a
child lock or weakening exclusive access. The clean sanitized HOST gate passes
actual plus seven rejected semantic controls (w-fat-examine-next-host-clean).

An independent locked/no-network two-CPU QEMU passes both the frozen reference
LinuxHost and the bulk-ExAll candidate: each sees all127 entries, including the
held writer, exact names/types and symlink, cleans its fixture, exits0; parent
returns0 and QEMU exits0. Evidence: w-fat-examine-next-guest1/result.json. The first
Native attempt with only the bundle copy replaced still reproduces truncation;
a retry with incomplete seed staging gives no code verdict. Their logs/registers
are archived as attempt1 and attempt2-input-failure. The passing attempt verifies
candidate bytes in bundle, RAM L/fat-handler and disk System/L/fat-handler before
boot. Baseline object/module loadable sections match the SDK; the live primary's
installed old handler matches that SDK exactly. No M1/hardware claim follows.

The actual indexed-kernel client run reaches its explicit1800second bound with
helper result23, then the runner accepts QUIT. Catalogue is complete and the
real account URL resets correctly, but no login UI is accepted. Exact installed
client/launcher/helper imports are scanned:43/18 resolved; with the same-version
vendor directory the main DLL resolves138 modules, no eager missing module,
one optional delay-load ndfapi.dll. Native listing confirms the vendor modules
installed; dependency scanning does not establish export completeness. Actual
client logs can be read live with the maintained Wine log-tail auxiliary.

Warm HTTPS navigation2 receives HTTP200 and commits visibly: MAIN_LOAD_END200,
protocol https:, real screenshot cef-https1-loaded.png inspected. Receipt is
w-bnet-index1/https-observation.json (content observed, session continues), not
full-client qualification. Cold example.com SSL connect times out; warm request
has certificate verification cert_status0 in about4seconds and completes TLS and
HTTP/2. Exact cause of the cold timing remains unproven. Packet capture is removed
before submitting navigation3 to the real Blizzard account login URL.

After this visible HTTPS observation, live detailed controller profiling is
disabled without replacing executable code or restarting Wine. Exact frozen ELF
hash plus two independent relocated MOV groups identify the private profiling
flag; its compiled one-byte representation is inverted (0 enables clock calls,
1 disables them). A first read-only assertion rejects the expected source-level
representation and makes no write; disassembly verifies encoding before the one
byte changes00→01. This is the existing --no-profile configuration, not a clock
approximation. Receipt/script: w-bnet-index1/profile-config-result.json and
profile-config.py. No application speed percentage is inferred.

HTTPS job5 starts at1054818 (WinPID904). Chromium's private DevTools is reached
through Native CefDebugProxy and a dynamic QMP hostfwd127.0.0.1:19223 to9223;
the proxy is bounded1200seconds. Browser's NetworkService.TimeToFirstResponse
is122002ms, not a total page-load measurement. A real DevTools evaluation returns
about:blank despite the pending target URL https://example.com/. Net-log snapshots
through aux9/10/11 show system DNS resolution, failed IPv6 attempts followed by
successful IPv4 TCP, and example.com certificate verification ending cert_status0.
The first fragment contains only constants; later snapshots contain events.
Another renderer begins loading at1389631. Visible HTTPS commit is pending.
Artifacts: w-bnet-index1/https-network-service-histograms.json,
https-document1.json, https-netlog-tail{1,2,3}.json. A WinHTTP auxiliary (job8)
hits its60second limit before producing its result, so it supplies no TLS verdict.
HOST curl alone returns200 with TLS verification0 in0.072s; this is not guest proof.
The observed relay forks in this run take2–7ms, so the original full-copy-fork
estimate does not describe these actual child launches. Mapping/protection and
pending-retry phases are significant in the live controller's profile.

The queued OSR in-process-gpu comparison job4 is deliberately closed through
navigation QUIT after the primary OSR gate passes. It closes normally, returns6
with loaded0/painted0, and is not counted as a failed render or a qualified
comparison. Its exec observer detaches cleanly; independent GDB registers are
saved in w-bnet-index1/session2-close-registers.txt. Clear navigation control,
then submit primary job5 for visible https://example.com/ with normal TLS,
in-process-gpu, private DevTools9222 and Chromium net logging. QEMU has no port
forwards; any DevTools access needs the existing bounded native reverse relay.
Quota check08:31 UTC is59% remaining, no handover threshold triggered.

OSR probe13 job3 passes local content painting and normal shutdown: real800×600
BGRA buffer contains362044 fixture-background pixels, saved BMP is retrieved and
visually inspected, final RESULT loaded=1 input=0 error=0 closed=1 osr=1 painted=1
saved=1, runner EXIT0. Receipt: w-bnet-index1/osr-result.json. This uses a separate
GPU process; fonts/HTML/OSR work without in-process-gpu in this component case.
A queued in-process-gpu comparison has already started as job4; it is diagnostic,
not evidence of full-client success. The Wine log reader retrieves the active
CEF log as auxjob7, exit0,2587 bytes after completion. It reveals unsupported-family
socket errors and DNS-config warnings; they are not established as the cause of
any actual login failure. Real HTTPS and the full Battle.net login are pending.

The active index-session2 runner executes OSR job3 and auxiliary Sleep90 job3
concurrently. The auxiliary is stopped after60209ms; auxiliary DirectWrite job4
then exits0 while primary CEF remains active. The maintained log-tail diagnostic
reads a3207-byte local fixture exactly (first build), then its size-bounded build2
returns the exact final65536 bytes of a102400-byte source and exits0 as auxjob6.
Evidence: w-bnet-index1/session2-runner.log and w-win-log-tail2/result.json.
Live-log sharing and wildcard selection are not qualified by these exact-file
checks. CEF has reported real OSR blank paint, renderer initialization and a main
JavaScript context; content paint and normal closure are pending.

The shared-index api36w kernel is deployed with installed readback verified;
index-session1 validates auxiliary execution during an active primary Windows
process (memory-cow passes while Sleep45 is running). A transfer interruption
occurs before OSR submission: the original request remains intact, complete
replacement is in `.wdev-part`, guest CPU remains active. This is a Native
WineDev install failure, not a confirmed kernel hang or an OSR result.

WineDev preserves the destination by renaming it to an old-file backup before
installing the CRC-verified temporary file. It retries Native object-in-use,
restores the previous name on install failure, and reports post-payload errors
without disconnecting. Only backups created by this process enter deferred
cleanup; a foreign backup is preserved and causes a refusal. Sanitized HOST
extraction tests pass with retry/rollback/cleanup negative controls rejected
(w-wine-dev-retry-host3). Native retry2 is compiled with warnings as errors,
hot-deployed, and passes held-reader replacement, deferred backup cleanup,
foreign-backup refusal, preserved contents and continued ping
(w-wine-dev-retry2/native-validation.json). The old reader reads its original
`old` bytes after replacement. The active host broker predates the improved
native-error formatting and therefore reports status alone until restarted.
Index-session2 launches with fresh one-use entropy and unique logs; its OSR
probe13 has no execution verdict yet. No Battle.net login acceptance is claimed.

Shared/private physical backing now shares one ownership index (core31fd62d124).
Shared registration rolls back provisional entries on malformed/duplicate/foreign
pages; a refused close retains entries through view drain, final close releases
them. The clean sanitized component suite passes61 cases (actual plus60 semantic
controls) in w-shared-index-host-clean. An independent locked two-CPU QEMU with
no network/control-agent connection passes Native orphan cleanup and parent exit0;
its normal QMP exit is0, registers are captured before boot, and its runtime image
is removed after exit/hash. Evidence: w-shared-index-guest1/result.json. That
branch is fast-forwarded into core main, then its local branch is removed. Main
5d2db10755 additionally provides ReapBench --stats. Active Battle.net still uses
api36v, not the shared-index kernel. Candidate api36w is linked and a10GiB bundle
is prepared, NOT deployed (bundleeb39403f506726d2dc15ad033d08535b1dd7a2e60c156
c5cfcff5d9e0f6d7a69). The old test-only worktree is removed after proving its
restricted_vm tree identical to canonical main; probe-retirement.json retains
that identity. Frozen kernel input worktrees are kept for active receipts.

A HOST warm-cache scale probe runs the unmodified physical lookup on0,256,4096,
16384 shared pages. Three baseline16384-page samples take37.1–38.1ms per10000
absent queries; the indexed version takes11–14us. This is a synthetic HOST
operation, not Native or application speed. Raw records: w-shared-lookup-scale1.
Native statistics during actual startup show12 domains,112 threads,43 shared
objects and1002604 retained pages, with retired/reaped both16. No leak is inferred
from the live workload's memory. ReapStats Native command returns0.

reap-battle1's DirectWrite job1 (families14, all required faces/metrics) exits0;
memory-cow job2 passes/exit0; IPC job3 serves/verifies HTTP and passes/exit0.
Actual job4 starts at382107 with --battle1800. Agent becomes responsive after
39089ms, client CreateProcess returns at42073ms, and Unix exec is07:26:08 UTC.
Actual StorageService/NetworkService exec at07:33:14/29. Full argv proves the
client propagates --ipc-connection-timeout=600 and already selects --no-sandbox
for those utilities. This removes the missing-flag/sandbox hypotheses for them.
The initial observer is stopped cleanly for an independent read-only display
census; exec-argv-late.json is the rearmed observer's output. A brief observation
gap is explicit. Both use the validated frozen controller ELF/entry bytes.

The census finds the actual client window centered at189,115 size646x512,
visible0/nativeNULL; all recorded windows are hidden, so no offscreen placement
is diagnosed. No renderer exec or visible login is accepted as of07:55. Actual
logs contain nonfatal-looking audio/GL/Kerberos and network-change diagnostics;
the cause of incomplete initialization is not established. Pending request5 runs
installed ARM64 sc.exe query RpcSs after job4 ends: static preflight resolves11
modules with no missing imports. The current debugger observer must detach before
any other GDB connection or VM stop.

A separate Linux counter-clock probe completes exit0 on the active kernel and its
controller disappears from Native Status. Under concurrent client load,2000
clock syscalls take1.098s versus26.375us for2000 direct counter reads;32 brackets
relate native monotonic time to the24MHz counter. No clock fast path is installed.
The maintained probe documents measurement scope; raw/source records are in
w-bnet-reaper1. A correct fast path must preserve native uptime pause/resume and
common absolute-time semantics; no per-process approximate clock cache is added.

The runner gains one independently numbered auxiliary request, a60second child
bound and cleanup on QUIT/overall deadline, polling the request at most once per
second. It compiles with Wall/Wextra/Werror and14 resolved imports. Runtime
validation is pending in w-win-probe-runner3: primary Sleep30 plus concurrent
DirectWrite, then auxiliary Sleep90 must hit its60second bound while the actual
client runs. Do not replace the currently running runner image; deliver only after
controller/VM shutdown. New runner/counter sources/docs remain uncommitted until
that gate is exercised; unrelated dirty files stay untouched.

Core main fast-forwards to16548b067e after the targeted two-CPU Native orphan
workload passes. Its parent independently records observed-command-rc=0 and
Status shows both commands gone. Shared object/view orphans, eight removed
owners, removed worker, managed orphan, retained acknowledgements and final
zero resources all pass. Receipt: w-reaper-hint-native-focused/qualification.json.
This is an explicit component diagnostic, not coherent SDK/full W-ISO or
Battle.net acceptance. The active api36v kernel is SHA9b70c199d3b18e34239c3f445
c5ef59c530579585374ba398354955bd45cecfb; bundlef6f528b0b86f751a92eb853e8e60cd
ceaee69c47920ba362058a476b71a0f3de, read back before boot with slot0/no fallback.
Kernel production source isf7d24150b0; later commits update the Native fixtures.
Frozen input worktrees remain attached to the diagnostic build receipts.

The first api36v shared test correctly refuses the8GiB reservation before
commit: that address lies in the large protected loader allocation. The guard
must stay. Focused shared cases instead use the unmapped64GiB window and pass
their actual VA to the payload; the full historical workload retains its cohort
placement assumptions and has no full-pass claim. Both the failed attempt and
successful high-address run are preserved. root_clone_host passes; the final
sanitized orphan predicate gate passes actual plus13 negative controls.

The architectural counter benchmark measures10000 idle lifetime calls in5738us
on api36t and1683us on api36v (one sample each,3.41x for that operation only).
No application startup percentage is claimed. Comparison receipt and raw serial
records live in w-reaper-hint-native-focused. A valid focused binary transfer
was interrupted by a premature VM stop; it was resent after boot with complete
readback/hash before any execution of that binary.

New owned Wine session reap-battle1 uses the same frozen file-faults controller
and prefix, with DirectWrite then memory/IPC gates before a1800second actual
client retry. The first launch refuses a256byte entropy file before Linux exec;
replaced it with a fresh64byte one-use seed and verified successful consumption.
The current session's host/wine/runner logs are collected in w-bnet-reaper1.
Fresh Wine service startup still reports RpcSs timeout; no launch/readiness pass
is inferred from that warning. The VM remains windowed, locked and bounded.

The actual client reaches helper result23 at the explicit900second deadline;
runner job5 exits23 and job6 QUIT follows. The controller retains service and
utility processes, so it is not a normal controller exit. Preserved independent
CPU state, stopped QEMU through QMP, and acquired the profile lock before any
mtools read. APFS snapshot System-after-fonts-before-reaper.img preserves the
prefix; client/Agent logs are in w-bnet-fonts-fixed1/offline. The client log
records slow continuing initialization through07:06:42, without a diagnosed
fatal error; its CEF log contains the network-change-notifier diagnostic only.

The full Native baseline fixture fails its historical below4GiB kernel-address
assumption, then aborts with resources retained by that still-present process.
The attempted focused retry in that same boot correctly refuses a zero-resource
assertion; it is not a kernel regression verdict. After a clean reference boot,
the focused workload passes owner/worker retirement and shared domains, then
fails commit_shared at8GiB (line337). The reference idle lifetime benchmark
records10000 calls in5738us. The failed full binary is preserved by readback
and matches dae49bd25d84f56dc123752a232e49981fc2b32a84678f7535c1ce5029ed8534.
An initial focused build command misidentified an output alias and overwrote
its host output; no such missing binary was delivered. Correct outputs/transfer
hashes and the original guest binary readback are retained separately.

A separate Native reproducer reserves/attaches both8GiB and64GiB: commit fails
at8GiB and succeeds at64GiB; both domains/objects close successfully. Independent
hardware-breakpoint observation validates the frozen api36t instructions and
reads each domain's real page tables. At8GiB the L3 descriptor is
0x60000200000707 (inherited identity RAM); at64GiB the L1 entry is absent. The
observer removes its breakpoint and resumes. Receipt:
w-reaper-hint-native-focused/shared-page-observation.json. Production preparation
only evicts inherited leaves below LOW_END=8GiB, leaving the admitted dynamic
window8..16GiB untreated on this15GiB VM. The isolated candidate extends both
preparation and transition-range admission to DYNAMIC_END; Native validation
must follow before integration. No protected mapping or permission is bypassed.

The actual post-font client retry uses a900second window after Agent readiness.
Agent responds and its port file is verified; the client starts06:53:27 UTC.
At07:07 it has no login frame. The exec observer expires cleanly with15 actual
exec transitions and no captured CEF child during its initial600seconds. Later
host records show new utility processes, so absence from that bounded observer
is not proof of no later launch. Independent CPU snapshots are retained in
w-bnet-fonts-fixed1. No fatal error has been diagnosed from the audio/Kerberos
warnings or the network-change-notifier warning.

An isolated core candidate b0e34a6435 skips four orphan-cleanup SVC scans when no
retired resource exists, while coordinated refresh keeps pending work visible
through held leases and active reapers. The sanitized HOST gate passes actual
production predicates and13 negative controls (w-reaper-hint-host-clean). Its
kernel links with baseline equivalence in w-linux-kernel-api36u; no runtime
acceptance or speed improvement is claimed. The attempted coherent Native
cohort refuses three stale package dependencies (virtio.device, the profile
packager and bundle schema). These were not bypassed or overwritten. A direct
mixed-SDK workload is compiled separately in w-reaper-hint-native-direct,
including the API36 header and exact archive hashes, for an explicit diagnostic
run. The old fixture expectsAPI35; a test-only baseline revision1ca7776635
matches36 without any production change. A prepared api36u bundle is not deployed.

The Native harness resolves recorded input paths before identity comparison,
rejecting conflicting aliases. This handles /Users paths resolving through the
external volume while preserving every content-hash check; the next refusal
correctly identifies the genuinely changed packaged virtio.device.

Normal multiprocess CEF input now passes after font installation. The exact
original empty input receives trusted beforeinput/input for a/r/o/s, reaches
length4, and a physical mouse click on Check emits INPUT_OK. The screenshot
cef-fonts1-result.png shows the typed text and Keyboard and mouse: OK. Canvas
sans-serif metrics are width36.01171875/ascent22/descent5, and the input height
is56 instead of28. The callback reports main file load200. Evidence/hash receipt
is w-cef-fonts-fixed1/input-evidence.json. This establishes local CEF paint and
actual input, not external HTTPS or actual Battle.net login.

Requested normal probe closure and queued actual client job5 with an explicit
900second client wait, after Agent readiness (max600seconds). This fits the
remaining owned runner bound; ordinary --battle still defaults to45minutes.
The helper prints its selected duration and mode before launching. It compiles
cleanly, resolves18 imports, and is delivered as agent-ipc-bounded2.exe. A bounded
read-only exec observer captures actual argv without environment values; its
first prototype repeated one breakpoint40times (0.31seconds total), not40execs.
The corrected observer steps past the watched instruction and removes its
breakpoint on exit; actual-client output is exec-argv-actual.json.

Independent CPU samples while the font test loads show memory ownership
checks, mapping reservation, coordination and the orphan reaper. Source review
finds that each Native complete/take wrapper invokes four cleanup SVC scans even
when there is no abandoned owner. No kernel change has been made; this is a
candidate for systematic performance work, not a measured speed improvement.

The prefix setup is maintained as tests/linux/win-font-setup.c with no uninstall
mode; it preserves different registry values. Its separate canonical build
resolves22 dependencies and runs successfully in the new owned session: all12
resources load, FONTSETUP PASS, job2 exits0 at3779790. The official Liberation
archive/hash and OFL license are pinned in sources.lock.json and documented
in DWRITE-FONT.md/SOURCES.md. No font binaries enter the repository.

The new session uses LinuxHost-file-faults1 (ad7aa2d) with --file-faults and
profiling. Memory-cow passes; job1 exits0 at3730220. Full fault records remain
in cef-fonts1-host.log; serial is quieter and aggregate fault service counters
appear. Performance percentages are not inferred because fonts/session inputs
also changed. IPC job3 records HTTP_SERVED, HTTP_VERIFIED and PASS, and exits0 at3824960.
The normal multiprocess CEF input gate is submitted as job4; actual client
launch remains after that result.

The single-process comparison executes WebKit/JS in browser PID228, proving
the requested process mode. Its canvas measurements return all zeros for
sans-serif, serif, Arial and Liberation Sans, but Tahoma gives width36.38671875
and ascent24/descent5 for Hgj, and space width7.48828125. The five-minute page
bound closes the window before paint/input acceptance; shutdown remains busy.
After an independent CPU snapshot, queued SIGTERM on one normal reply of the
owned Linux PID168. Runtime entry bytes match frozen controller01311abc; pid,
command and non-ignored signal are checked. The breakpoint is removed and the
guest resumed. Runner observes exit0 after this deliberate stop; absence of
RESULT means this is not a CEF pass. Receipt: w-cef-single-process1/stop-cef-signal.json.

The independent PE32 DirectWrite fixture exits0 on job4 at3418955. It sees only
five families; Arial/Times New Roman/Courier New/Segoe UI/Liberation Sans are
absent, with GDI interop returning88985002. Bundled Tahoma has valid2048-unit
metrics and positive H/space advances. The fixture's limited required-Tahoma
gate passes; it does not qualify the missing defaults. Sources/docs are under
tests/linux/win-dwrite-font.c and DWRITE-FONT.md;18 imports resolve.

Acquired unchanged Liberation Fonts2.1.5 from the official release attachment,
retaining its OFL license and per-file/archive SHA256 in w-liberation-fonts-2.1.5.
After the pre-install diagnostic exits, delivered12 TTFs plus license through
WineDev (4,363,578bytes, CRC/readback receipts). A prototype PE installer uses
AddFontResourceEx and registry APIs to register them and map six default family
names through Wine Fonts/Replacements. Different existing values are preserved.
All12 load; FONTSETUP PASS and job5 exits0 at3472556. Post-install DirectWrite
job6 exits0 at3545423:14 families, all six named families present, all measured
metrics/advances positive and all GDI interop queries succeed. Before/after logs
and runtime.json are retained under w-dwrite-font1. Chromium input and actual
Battle.net login are not yet retested.
Installer source/binary and receipts remain in w-wine-font-setup1.

Controller profiling exposes substantial cold-start mmap/open/munmap work and
unattributed demand-fault handling. Added opt-in --file-faults: complete fault
and exception lines remain in the host log; their serial copies are omitted.
Added elapsed fault-service totals and corrected the first profile interval to
match its accumulated counters. Built and staged LinuxHost-file-faults1 against
api36t; not executed yet. The running single-process comparison still uses the
previous controller, so no timing improvement is inferred from this change.

Recovery runner job3 exits6 at2609167 after deliberate closure while local
HTTP is still uncommitted; its last result is loaded0/input0/error0 because
the later navigation reset the counters. The earlier HTTPS -7 remains in the
event log. Runner job4 QUIT follows; controller prints done status0 and
Native Status confirms it has exited. The next session uses cef-session3
--quick (five-minute page bound), a fresh one-use seed, unique cef-single1 logs
and enabled syscall phase profiling. Memory-cow passes and job1 exits0 at2744715. The rebuilt IPC fixture
reports HTTP_SERVED, HTTP_VERIFIED, PASS and exits0 at2773872; the sandbox
client mode remains unexecuted. Job3 then submits the single-process font/input
comparison.

The first live login navigation ends with MAIN_LOAD_ERROR -7 (ERR_TIMED_OUT),
followed by a chrome-error document. Browser.getHistograms independently records
Net.ErrorCodesForMainFrame4=7. DevTools Browser.getVersion/Target.getTargets
respond through a bounded native TCP relay; renderer commands and Tracing.start
time out. Tracing.end confirms no trace active. The relay is a diagnostic
prototype in Build/w-cef-native-proxy1, not application networking acceptance.
The browser records NetworkService.TimeToFirstResponse=199021ms; commit-timeout
histograms include error0 and7. OnCommitTimeout in pinned Chromium only reports
renderer unresponsiveness: these histograms do not establish that it caused
the original network error.

A second navigation to host HTTP at10.0.2.2:18862 receives a real server GET
and HTTP200 at06:03:58 UTC; it has not committed its document at the observation
point. This separates a working local HTTP request from slow renderer startup
and the failed external HTTPS request. No TLS validation was disabled. A second
host fixture server on18863 has a1800second bound; the first has600seconds.
The private DevTools listener9222 is reached through guest proxy9223 and host
loopback19224. The relay has1200seconds and was explicitly stopped/rebuilt
with a131072byte stack and static transfer buffer before the successful probe.
Ten independent CPU samples show mapping/protection work, scheduling/IPIs and
two samples in serial output. This is diagnostic sampling, not a speed claim.

Prepared an explicit --battle-no-sandbox ordering mode for the next actual
client comparison. It adds only that client argument and an experiment marker;
the existing --battle/default IPC modes are retained. Build/w-bnet-sandbox-compare1
compiles cleanly and import preflight resolves18 modules, zero missing/delay
imports. Delivered but not executed; child propagation and login are unverified.
Requested normal CEF closure and runner job4 QUIT after recording the HTTP
observation. A single-process CEF comparison is planned to isolate font/input
behaviour while avoiding repeated new renderer initialization; that mode cannot
qualify the actual multiprocess Battle.net client.

AROSWORK is mounted again after John reconnects it. Old QEMU descriptors are
revoked and its control endpoint refuses connections. Reacquired the profile
lock, terminated the owned stopped process normally, then retained an APFS clone
of its closed image before recovery. No mtools access to a live disk. Recovery
receipts are in /tmp/aros-volume-interruption-20261107/recovery.json and
Build/w-shared-view-peers-guest/volume-recovery. The replacement locked VM
uses api36t and the relay ntdll; its Wine memory gate exits0. The development
control server uses w-linux-profile/control-recovery-20261107/control.sock.

The installed CEF probe paints the local page and executes JavaScript. Actual
QMP mouse/keyboard input reaches focused controls with correct character codes,
clear modifiers, trusted events and no cancelled defaults. Empty input/textarea
controls remain empty, while the independent contenteditable control receives
beforeinput/input and visibly inserts text. An alternate page with initial
seed text and explicit line height accepts actual typing in both input and
textarea. Navigation7 retains explicit
line height but empty input still receives no insertion; pre-existing text is
the discriminating factor in that comparison. This is no browser fix or
Battle.net login acceptance. Diagnostic controls/listeners only observe; the original Check
button remains the sole acceptance gate. Snapshots use the independent GDB stub
and resume the guest. Repeated protected-memory faults and delayed event handling
are observed; their performance cost and cause have not been established.

Re-read installed libcef.dll and resources.pak through the development agent;
SHA256 matches the acquisition reference respectively40a9dbe47f3a2b76d1065db8
ac11a0f92bc0d5c0f938050ec252f8f28eeec91f and c198669b6255c2f2f5f081ff050da8e
95d53b0cc3fe3931b9db2fefdd956bfb9. Recovery logs, fixture variants, snapshots and
screenshots are retained under Build/w-shared-view-peers-guest/recovery1 and
w-linux-launch. Job2 closes normally and exits0 at1405447, with input acceptance still false.
Job3 starts at1406509 with the actual Blizzard login HTTPS URL and remote
debugging port9222, forwarded on host loopback19222. Its navigation file is
cleared before it creates a browser. Full client login and live HTTPS remain
unverified.

## 2026-11-07 — Shared-view peer index and CEF renderer initialization; disk interruption

Ended the previous actual-client batch deliberately to retrieve held logs, not
because an observation timeout proved a crash. The app records the expected
account.battle.net login URL at03:37:23, the dark Qt frame appears, but no renderer
launch is observed. Both utilities later exit0; Agent process counts decrease
at03:48:23/53. Their logs contain the network-change diagnostics only. The
timing resembles a connection/idle deadline, but the exact reason is unproven.
Offline app/CEF logs are retained in Build/w-wine-spawn-build1/offline, after
QEMU termination. No active-disk mtools operation was used.

Independent CPU samples show kernel coordination, shared publication admission
and shared copies among the active paths; CPU1 is mostly idle. Core commit
691ae14dde indexes guest views by shared backing. Publication/copy/native-view
admission visit that object's peers instead of all spaces' reservations. An
unsuccessful detach retains membership; successful drain removes it. Added
semantic coverage for overlapping/disjoint offsets, a held middle writer,
per-page copy policy, detach and metadata reuse. ASan/UBSan component gates
pass in w-shared-view-peers-host{1,2}; no speed percentage is inferred. The
clean candidate kernel links in w-linux-kernel-api36t with SDK baseline
equivalence checked. Core main fast-forwards to691ae14dde; product pins unchanged.

The api36t boot bundle is
baf131e2243ecfa4ce3b08f0cadbbf43065792241094c0ed4379a46ebee18a54.
The existing Native bundle tool rejects its10GiB reservation; preparation uses
the VM product's validated16GiB-limit tool, as in prepare-api36s.py. A first
boot before that correction still used the old kernel and ran no Linux gate.
After correct preparation, actual AROS shared-alias passes overlap/readonly/
fork/descriptor I/O/replacement/persistence/truncate and serial done status0.
Wine's memory-cow fixture passes and runner exits0 at406370 (READY399955).
Some normal service startup errors remain (PlugPlay/RpcSs); full service
qualification is not claimed.

Native long-command submissions were acknowledged but no live controller was
found by Status. cef-session.c encapsulates the environment in a small Linux
launcher; a bare Wine argv[0] trial fails ntdll discovery, corrected to the
absolute installed path. The resulting session runs correctly, using the
previous relay ntdll. CEF probe12 dependencies resolve37 modules; its actual
libcef resolves108, with only delay-loaded ndfapi.dll absent. That delay import
is not exercised by the observed initialization and is not claimed present.

Current CEF request2 uses the installed DLLs, local.html, software-only mode and
--in-process-gpu. Browser PID220: LOAD_LIBRARY442645, START449474, INITIALIZED
460614; utility348 loads480936. Distinct renderers368/376 load536405/548793,
START618599/620021 and WEBKIT_READY647206/651914. No JS context, local-page load,
paint/input or live HTTPS acceptance has yet been verified. Native debugger
captures actual utility/renderer argv including --no-sandbox, mojo handles and
IPC600; its observer is detached. The full client's corresponding sandbox/
channel flags remain to be captured in the next full-client test.

At the next observation, AROSWORK disappears entirely from macOS; diskutil lists
no external device. Build points to that absent volume; QEMU PID91822 remains
live. Independent TCP GDB observation times out. Sent SIGSTOP to that owned
QEMU process; ps confirms stateTs. Do not relaunch, kill or SIGCONT it until the
external disk is restored and the backing image/control state is revalidated.
Goal remains active; this is a VM hold for a real storage interruption. Asked
John to reconnect the disk. Minimal interruption receipt is in
/tmp/aros-volume-interruption-20261107/state.json on the internal disk. Core
and compatibility source commits remain local; frozen Build worktree/receipts
must not be pruned while their volume is absent.

The clean integrated core main is rechecked independently on the internal disk:
/tmp/aros-shared-view-peers-main-20261107/result.json reports PASS at691ae14dde
with dirty_inputs=false. Source changes therefore remain reviewable even while
the Build volume is unavailable. Runtime/image receipts still require that volume.

## 2026-11-07 — Wine process relay passes targeted Linux and Windows gates

The actual Qt-software client reached its login URL reset but failed a new fork
because the5GiB arena was full. Offline saved app log confirms the expected
account.battle.net login.app URL after a transient missing-tassadar diagnostic.
Stopped QEMU after saving the failure; no active-disk mtools access.

Wine's two pre-exec full-address-space copies are avoided by a new explicit
WINE_AROS_SPAWN_RELAY opt-in in wine-aros Linux patch0004. Prepared argv/env/fds
are passed through a borrowed-VM callback doing only fcntl/execve/_exit; the
small freshly exec'd relay does the detach fork and ordinary loader fallbacks.
This changes Wine process launch, not generic Linux fork semantics.

Initial posix_spawn prototype failed actual Wine service startup: the emulated
signal-action array is shared and child resets clobber parent handlers. Kept
the rejected installed ntdll offline before replacing it. The corrected callback
does not reset those actions. No general musl signal-state fix is claimed.

Actual Linux fixture from a96MiB parent passes stdio/session/cwd/env/quoted-args
and unchanged parent data,261/170ms; relay forks2ms. Current ntdll SHA256
3bb02622160b1119a8ba4f954a47e2774fe4c386b1ad72d75f33decc08647f24, source
f5054ede. Same controller77fec32 and unchanged api36s kernel; previous ntdll
de82411d remains retained. Build/w-wine-spawn-build1 inputs.json and commands
bind sources/binaries. Complete Wine Linux queue replay6b93ed4385481436d43d45ec87c67a939756eae2
has five matching affected ntdll sources.

Revised actual Wine run: runner READY39144 bound3600s; job1 memory gate exits0
at40928, job2 HTTP IPC exits0 at110321 with parent/child roundtrip PASS. No
prototype-style fatal service exits observed. Actual Battle.net job3 starts248
at122787; Agent HTTPready13447ms, client CreateProcess returns14132ms. Dynamic
Agent port50690 and actual game API replies200 are observed. QEMU exec session
90531 remains locked/bounded. Client bound45min; login is still unqualified.
Live host/app logs, independent write observations and screenshots are retained.
See tests/linux/SPAWN-RELAY.md and wine-aros docs/LINUX-SPAWN.md.

Actual CEF utility starts now use relay forks263->2656ms (storage) and
266->2688ms (network), followed by successful Wine execs. Previous actual-client
copy pairs were roughly21–24seconds per fork. These fork-stage timings do not
measure total child initialization: loading/initialization remains slow. No new
arena exhaustion is observed at this stage; renderer startup is still pending.
Early screenshot shows the tray window over a gray desktop; frame activation
for hwnd200d2 at331,37 is logged. The later battle-spawn-relay-after-activate.png
and battle-spawn-relay-visible-frame.png show the full tall dark client frame
and settings button. The login form is still absent. A
double click on the tray icon sends real button events without a new fatal error.
Next-exec observers timed out, detached and resumed the guest; absence of a hit
does not establish a hang. Keep VM/session90531 and current root Wine runner.


## 2026-11-07 — Installed Qt scene accepts real input; Windows Qt environment corrected

Candidate fork-copy controller now also passes the actual Windows memory-cow3
regression (MEMORY-COW PASS failures0, exit0). This qualifies that targeted
mechanism under Wine, not overall Battle.net or performance.

The official Qt5.15.1 qml.exe tool resolves90modules and219 Qt imports against
the actual installed/hash-bound application DLLs. qmlscene.exe was rejected in
preflight for an unavailable QQuickWindow tabletEvent export. No SDK DLL replaces
the application's libraries. The local fixture supplies standalone qmldir metadata
and copies the installed QtQuick/Window plugins into its own import directory.

Wine11 ignores raw Unix QT_* variables. Earlier client runs described as Qt
software runs did not establish that selection. The new Windows launcher calls
SetEnvironmentVariableA before spawning qml.exe; WINEQT_* is also a supported
Unix import spelling. Current Qt2 run logs Loading backend software, renders the
scene, accepts four actual typed characters and shows Input verified after a
real click, QT_PROBE_INPUT_OK and exit0. A button-center click did not activate
where a higher click did: broad pointer coordinate accuracy remains unqualified.
Evidence: Build/w-qt-quick-probe2/current.log, staging.json and guest Qt identity
receipt from probe1; screenshots Build/w-linux-launch/qt-quick2-{created,typed,
check-upper}.png. See tests/linux/QT-QUICK-INPUT.md for sources/tool identities.

A native control transfer failed because its nested destination directory was
missing; this did not establish a VM hang. Independently sampled guest state,
closed the old bounded batch, created missing directories offline after stopping
QEMU, then booted the isolated locked profile again. WineDev reconnected.
No mtools operation was performed while the VM was active.

Current Qt2 runner is bounded3600seconds, READY159297, job1 Qt exit492110.
Job2 starts448 at526822 and runs agent-ipc-qt-software45.exe --battle. The wrapper
explicitly sets Windows Qt software variables before Agent/client creation,
reads dynamic Agent port50690, observes HTTP readiness in22156ms and returns
from Battle.net CreateProcess at24297ms. Current helper SHA256
1ad41e1af4f4a5f971e170b83d6fb54317ad8e18995ec3be5e5e2eb0e67cabce;
18module preflight resolves with zero missing imports. Its client wait is45min,
IPC timeout600; source documents bounded override. The Agent's real
/game/battle.net, /update/battle.net and /gamesession requests receive200.
At03:18UTC the screenshot shows the tall dark client frame and settings button,
but no sign-in form. Login remains unqualified.

Current host log then establishes a concrete child-start failure: fork237->308
completes in9843ms, but the next fork reports read=1 commit=0 write=0 for
3fffe0241000,15pages, state83; process308 exits100 without a subsequent exec.
Serial reports code-page arena requested1 used1304405 capacity1304405,
largest_free_run0. This is actual arena exhaustion, not just slow networking.
It can prevent a browser child from starting; the intended child role has not
been captured, so calling it definitively the renderer would overstate evidence.
The64KiB batching retains eager copies and cannot solve this capacity failure.
Observer saved only temporary mapping writes before cancellation; detach/resume
completed. Preserve the current run for memory/process diagnosis rather than
repeating an unchanged launch.

## 2026-11-07 — Full client reaches its bound; contiguous fork copies pass

Ready21 job3 reaches its20minute client bound and reports BATTLE-WARM result23.
Runner EXIT1699283 code23; QUIT1737155 after request4. This is the diagnostic
bound, not a demonstrated application crash. No login window appeared.
After saving logs, QEMU was stopped and held logs were copied offline to
Build/w-linux-launch/battle-ready21/offline. App log reaches frontend creation,
Qt EnableNonClientDpiScaling warning02:30:02, frontend state02:30:44, high DPI
02:31:45 and catalog LOAD COMPLETE02:34:41. It has no previous Agent error5.
CEF log contains only the network-change diagnostic; no EnsureConnected error
was observed. Storage/network utility processes exist, but no renderer starts.
A30second next-exec observation timed out; that does not prove which IPC flags
were inherited. Chromium108's browser child host forwards kIPCConnectionTimeout
when present in its browser command line; this client's actual argv is unverified.

Watchdog observation during fork resolves to mm_fork's protect_range call.
That fork completes:218->28921580ms,289->29023088ms; a second pair takes
21627/24263ms. The watchdog did not establish a permanent hang. An independent
24sample CPU capture after the first pair is saved as fork-cpu-samples.json;
it must not be described as a snapshot of the earlier wait.

src/linux/mem.c batches reads/writes of contiguous committed readable pages
through API36's64KiB copy admission, preserving page metadata/protection runs.
The Native controller compiles in Build/w-linux-host-fork-batch1. Its source
receipt/CRC inputs are retained; it has not run Wine/Battle.net. Kernel unchanged.
The strengthened fork fixture checks every byte and allows N override.
Actual AROS/QEMU gate passes and controllers finish status0:
1030pages: original fork20ms / fork-wait120ms, candidate29ms /123ms;
16390pages: original306ms /564ms, candidate292ms /558ms.
These single small comparisons do not establish a significant speedup. Evidence:
Build/w-linux-fork-copy-gate1/{guest,baseline,baseline64,batched64}[-host].log.
Test procedure: tests/linux/FORK-PROTECTION.md. Shared-copy/on-demand copying
are not qualified by this change.

The restarted locked api36s VM exec session33577 is running; WineDev reconnects
automatically after boot. Do not type a launch command into the native shell:
its keyboard layout differs and earlier QMP typing produced garbage. Both fork
controllers have fully exited. No Wine session is active. Next diagnosis is a
small Qt Quick scene using the installed Battle.net Qt5.15.1 libraries, separating
Qt rendering/input from Agent/catalog/CEF. Official Qt5.15.1 MSVC2019x86
qtdeclarative SDK archive is downloaded to Build/w-qt5151-sdk; SHA
8f8174296cb10517f201e191c85d95c2902cb2e5c9ddd536ed291506d88338ec.
Its qmlscene.exe can be extracted with BSD tar (7zz is absent). No SDK DLL is
staged over Battle.net. Download receipt/official Updates.xml retained there.

## 2026-11-07 — Actual Battle.net receives successful Agent API responses

Ready21 job3 advances past the previous refused Agent connection. The actual
client sends GET /agent (100bytes), GET /hardware (140bytes), GET /gamesession
(143bytes); the real Agent answers HTTP/1.1 200 OK to all three. Later POST
/agent and GET /game/battle.net also receive200. These are not
fixture requests: the readiness fixture only sends GET / with HTTP/1.0.
Evidence: Build/w-linux-launch/battle-ready21/current-host.log, LXHTTP records
on50690 with client ports65264/49807/62237. Agent-dynamic.log retains the
corresponding actual session discovery. No credentials were entered.

Client WinPID476 (main thread480), parent372; current app log observed through
one-shot fs_write breakpoints is battle.net-20261107T021752.603618.log. At
02:18:54–56 it adds BlizzardReg.ttf and BlizzardLig.ttf. Native get of that held
log still fails, so do not assume an empty file or pause/write the disk.
The client starts its internal web server on22885 at02:21:52 and creates
libcef-20261107T022142.651802.log. A normal CEF network-change diagnostic is
observed at02:22:17; no renderer crash is reported. The16-observation write
snapshot ui-writes.json includes repeated stops at one write: do not count
those as independent events. It also records a telemetry Schannel SSL35 error;
that is not evidence that the CEF login connection has failed.
Live write observations: battle-ready21/live-writes.json. Debugger detached
with D;1 and guest resumed. The latest screenshot, battle-ready21-front-progress,
shows the Workbench shell, not a login window. Actual CEF/UI and input/HTTPS
acceptance are still pending; keep the full goal open.

## 2026-11-07 — Dynamic Agent readiness succeeds and actual Battle.net starts

Runner21 job3 starts at457209 (WinPID372). The corrected dynamic-port launcher
reports AGENT_CREATE_RETURN1797ms, AGENT_HTTP_READY25557ms,
AGENT_PORT_FILE_VERIFIED25595ms on50690, BATTLE_CREATE_RETURN28169ms.
Native trace confirms the real Agent's HTTP/1.0 401 reply to the readiness GET.
Agent-20261107T021558.log records startup02:16:00, product.db read02:16:03,
and discovery02:16:24 of actual Battle.net WinPID476, parent372. No login UI
acceptance yet. Logs remain VMWORK0:battle-ready21.log / battle-ready21-host.log.

To avoid waiting out the obsolete job2 fixed-port prototype, the debugger
redirected exactly one of its requests from51119 to the independently verified
real Agent50690. Its hardcoded port-file identity check then failed25 as
expected and its own cleanup closed its Agent. This is diagnostic cancellation,
not a readiness qualification: job2 EXIT455814 code25, job3 START457209.
Receipt: battle-ready21/obsolete-job2-cancellation.json. The corrected job3
runs unmodified. Debugger detached with D;1 and QMP resumed; no breakpoint stays
armed. Do not repeat the earlier claim that job2 naturally timed out21.

The standalone IPC pass and Agent readiness establish useful prerequisites;
actual client registration, rendered login, keyboard input and HTTPS account
interaction remain separate requirements. Keep the goal active.

## 2026-11-07 — Actual Agent HTTP response; dynamic-port warm launcher queued

The native independent HTTP probe connects to50690 and receives HTTP/1.0 401
for an unauthenticated GET / (35bytes sent,12status bytes verified), exit0.
Evidence: Build/w-linux-launch/battle-ready21/agent-http.log. This is service
readiness, not account authentication or client registration. Probe source and
build command: Build/w-native-agent-http1, binary SHA
4ac8d51d38da1faeebf8cf3a64d8fc924cc12e83fc46591941d6a7775c8224b2.
Agent-20261107T020946.log records startup02:09:48 and product.db read02:09:50,
without the previous concurrent Agent launch storm.

The first warm diagnostic (runner21 job2, WinPID244) passes --port=51119,
but the actual Agent logs that argument and still listens on published50690.
Therefore that diagnostic cannot advance: its600second readiness bound will
return21 and close its directly owned Agent. Do not mistake it for an Agent
network failure or restart the live VM merely because an observation expires.
The corrected source reads Agent.dat during every attempt; no fixed-port
assumption. Compiled with Wall/Wextra/Werror, staged as agent-ipc-dynamic.exe,
SHA7a50f4f1b861da39e073a64ec33e6815f269de7c11bcc40b6a87a3f590d09af9.
Runner request3 queues this corrected --battle experiment after job2 exits;
request3.txt is delivered and must not be overwritten before that start.
Actual corrected warm/client execution remains pending. No new DLL/kernel
replacement, no debugger attached. Goal remains the real login UI and input.

## 2026-11-07 — Cross-process Windows HTTP passes; prestarted Agent experiment

The new Agent-style PE32 IPC gate passes in the maintained AROS/Wine session:
parent228, child236, dynamic port58742, CREATE_RETURN1705ms,
PORT_DISCOVERED6492ms, CONNECTED6712ms, HTTP_VERIFIED6770ms, PASS7039ms.
The child reports HTTP_SERVED and exits0; runner21 job1 exits0 at70391.
Actual native trace records GET /probe and HTTP/1.0 200 OK with complete lengths.
This proves the focused loopback/discovery/nonblocking-connect/HTTP path,
not the actual Agent API or login. Source and procedure:
tests/linux/win-agent-ipc.c and WIN-AGENT-IPC.md. Binary SHA
7c98e686ea436d555e80beffcc59d8a5a37a890545205ff571159aad8930aef2;
18 PE module dependencies resolve against the actual schema. Build receipt:
Build/w-win-agent-ipc1/receipt.json. Runtime evidence:
Build/w-linux-launch/battle-ready21/current.log and runner.log.

Ready20 was stopped deliberately after recovering observations; it did not hit
its40minute deadline. Complete application logs were copied only after QEMU
stopped to battle-ready20/offline. They show repeated CURL7 attempts while the
Agent is loading. Agent-20261107T020237.log starts02:03:32, reads product.db at
02:04:57, begins its no-client shutdown timer02:05:39 and logs shutdown02:06:01.
Native trace later shows listen50690; no client HTTP registration is observed.
A native connect to50690 earlier and later is refused. QT_QUICK_BACKEND=software
does not establish a Qt renderer pass: the run ends during frontend startup,
and Wine still reports a failed D3D context in an Agent process.

A24sample CPU0 diagnostic is retained as battle-ready20/cpu-samples.json and
cpu-decoded.json. Many samples are kernel mapping/protection/coordinator work;
this is a direction for profiling, not a quantified whole-run speedup or a
specific proven optimization. No core source was changed. During diagnostic
trace activation, a text-based relocation delta was incorrectly applied to a
BSS symbol; its original zero bytes were restored. The flag's real address was
then decoded from the relocated net_connect instruction. Text and data sections
have separate AROS relocation bases. QEMU was subsequently restarted. No debug
breakpoints remain. Future launches use --trace-http directly.

Ready21 uses the same locked15GiB/api36s VM, memory-fixed Wine and a fresh seeded
controller with --trace-http, QT_QUICK_BACKEND=software and a2400second runner.
Runner READY57564; after the IPC pass, job2 requests agent-ipc-warm.exe --battle.
It starts the actual versioned Agent with --port=51119 --autoclosedelay=1800,
waits for a real HTTP response and matching Agent.dat, then launches Battle.net.
This is a startup ordering diagnostic, not a replacement client or final fix.
Active logs: VMWORK0:battle-ready21.log and battle-ready21-host.log.
Requests are in Build/w-linux-launch/battle-ready21; current QEMU exec session
12263. Keep the goal open: no real login window/input acceptance yet.

## 2026-11-07 — Visible CEF page, unresolved input and actual client Agent timeout

Runner2 job1/probe10 with --in-process-gpu and the Wine private-page fixes
renders the local HTML page visibly. A real mouse click updates its result to
“Please type aros.” Evidence: Build/w-linux-launch/cef-probe10-loaded.png and
cef-probe10-click-response.png. Navigation to the local focus diagnostic also
loads200. Keyboard events reach the fixture DOM (keydown/keypress/keyup, correct
characters and modifiers), but the input stays empty: no input or login pass.
A native event queue breakpoint repeatedly observed one stopped key event;
it did not establish multiple delivered events. All observers detached.

Probe11 experimentally called public CEF host focus/window methods against the
Blizzard fork and crashed executing0040718C. The host C API layout has not been
verified; those calls and the extra user32 dependency were removed. Do not
attribute this consumer crash to Wine or patch the vendor DLL around it.
Probe12 compiles only safe DOM focus/type/readonly/disabled inspection,
SHA09ab7c8835df84c15aea6b0c9139d5fa94a397893baa80df23b64786596f734c;
it has not been staged or run. It never reads form contents.

Runner2 job3 starts actual Battle.net at5876061 and reaches the global bound
at6534173, DEADLINE_EXIT6537694. No login window acceptance. Descendant Agents
continue after the runner exits; QEMU was stopped before offline log retrieval.
Full logs are retained in Build/w-linux-launch/battle-ready19-offline.
The client reports CURL7 on each Agent connection attempt, five launches, then
“Agent restart limit exceeded” at01:49:18 and BLZBNTBNA00000005 at01:53:56.
The fifth Agent starts at01:49:28 and reports no connected clients. Agent.dat
contains dynamic port50278, and the native nonblocking connect gate succeeds on
that port; probing fixed1120 was not a valid test. The timing supports a startup
race, but does not yet establish the mechanism or rule out a socket defect.

The locked api36s/15GiB VM was restarted, with its native WineDev transport
reconnected. A fresh seeded controller runs the persistent runner with only
Battle.net as job1, QT_QUICK_BACKEND=software and QSG_INFO=1, and a2400second
runner bound. CEF arguments retain --in-process-gpu/software-only and120second
IPC timeout. Logs: VMWORK0:battle-ready20.log and battle-ready20-host.log;
request/config receipts: Build/w-linux-launch/battle-ready20. No runtime DLL
replacement. The Qt backend experiment is diagnostic, not a proven fix. The
installed Qt5Quick includes the software adaptation; Qt5.15 source documents
QT_QUICK_BACKEND selection. Actual backend selection must be observed.

## 2026-11-07 — Longer persistent CEF session and schema-aware preflight

Runner1 job5 (--in-process-gpu) gets both WEBKIT_READY, a main JS context and
MAIN_LOAD_END200, without a separate GPU process. The global20minute runner
bound terminates it at tick3679210; no visual/input acceptance. DEADLINE_EXIT
3683156, full controller done7c00. The parent20minute cap was too short for two
heavy CEF runs; do not confuse this termination with a renderer crash.

Runner2 keeps the default20min but accepts WIN_PROBE_RUN_SECONDS60..3600;
actual current session uses2700 and reports READY at3833684 limit_ms2700000.
Its job1 is probe10, WinPID228, started3835677, LOAD_LIBRARY3840161,
DLL START3862011, INITIALIZED3880243. CEF is configured software-only,
--in-process-gpu,120s real child IPC deadline,1200s page deadline, stay-open1.
New UTF-8 framed navigate.txt accepts URL/INSPECT/QUIT with increasing IDs.
It polls at1Hz after browser creation and never reads form values. The local
HTML and input handler remain unchanged; success no longer closes a stay-open
browser. Probe10 auto-inspects protocol/background/control rectangles on load.
Actual DOM inspection/navigation has not yet been observed. Current callbacks:
WEBKIT_READY388/396 at4148405/4154908, main JS_CONTEXT_READY396 at4222861.
No visual/keyboard/mouse/HTTPS/Battle.net pass. Runner2 deadline6533684;
current root browser deadline5080243. No GDB observers/breakpoints remain.

Staged runner2 PE SHAddaa407e3778264ea48f6297a54e853eb7b16489ac92c8bcce7827f3559f0522;
probe10 SHA0829baaf99cf26af7abe1fdd7d6eb57c59a91fc466271a6bcd8defd3751573a2.
Same Wine build4 DLL/api36s kernel/controller entropy inputs as before.
Do not run another controller or replace live runtime DLLs. Use higher runner
requests only after its current child exits; navigation file has an independent
ID counter. It was cleared before this run. No mtools live or paused.

pe-deps.py now optionally reads the actual native Wine API-set v6 schema,
resolving defaults/importer aliases to concrete modules. It rejects missing or
invalid PE inputs rather than falsely returning an empty successful scan.
Actual runner2/GDI/CEF10 imports resolve14/22/14 modules, none missing. Missing
file rejection is exercised. No individual-export/runtime-path qualification.

Guest apisetschema equals staged schema. Actual guest launcher and client DLL
are byte-identical to cached17986 inputs (guest-identity.json): launcher SHA
7e7c2501ebe31cfa872e4b97f511ae03fc783b79494c5c840cab8896b07f4a4d;
client DLL SHA001b382b47a26954bec4b29a47da063c01e6ee0fe2a8abc63c6df3bd09f8fbe5.
Schema-aware preflight resolves68 launcher imports and138 client imports,
0 required missing; libcef delay-load ndfapi.dll remains absent. The bundled
bdk/BlizzardBrowser/CefWrapper/BlizzardBrowser.exe is AMD64, outside this staged
Wine arch set (missing x64 system modules). Ready18 logs establish that the
login uses Battle.net.exe itself as x86 GPU/utility/renderer subprocess, not that
BDK helper, so do not install arbitrary x64 DLLs as a supposed login fix.
Artifacts: Build/w-bnet-deps-preflight1. No client runtime success claimed.

## 2026-11-07 — CEF web engine loads the page; foreign GDI failure isolated

Runner1 job3 (probe9, Wine Linux0002/0003) gets WEBKIT_READY for both renderers
WinPIDs404/416 at ticks2877039/2881443, JS_CONTEXT_READY main1 at2947003,
and MAIN_LOAD_END200. The former V8 breakpoint does not recur. The local HTML
is byte-identical (843bytes, SHAb237b93f54add3c37a371c8fca3aa6299c3f1ab5bfa05972543c8feb449ba646).
The window remains white, including after a real title-bar focus click.
Closing occurs around the600s limit/QMP close click; RESULT loaded1 input0
error0 closed1, job3 exits0 at3226289. This is engine/navigation progress,
not visual or keyboard/mouse acceptance. No HTTPS/Battle.net login pass.

A24-sample CPU0 observation is saved in cef-probe9-cpu-samples.json/decoded.json.
Kernel text base17b0f7000 is independently derived from resident Kernel_Init
and corroborated against Kernel_resident. Most samples are restricted-service,
vector/scheduler/rendezvous work, not the former linear KrnMappingLookup loop.
One brief sample contains physical_in_use; do not promote it to a dominant-cost
claim. Sampling uses no breakpoint and always resumes through QMP finally.

New independent GDI fixture tests local and foreign-process GetDC drawing to a
child of one top-level window. Local blue is visible and pixel-read correct;
foreign FillRect succeeds but its GetPixel returnsffffffff, and independent
parent read remainsf5f5f5 rather than green46be14. Worker exits2; parent FAIL.
This isolates a backend gap without Chromium. See WIN-GDI-FOREIGN-DC.md for
sources, binary and source-level path. Chromium108 WinDirect software output
uses GetDC; the driver lacks a foreign-window GDI backend. The installed fork's
exact draw path remains to be demonstrated by the configuration comparison.

Current controller still probe-runner1. Job4 GDI fixture is ending; queued job5
runs unchanged probe9 with --in-process-gpu, software-only and600s. This should
put software output beside the browser-owned window; no native GPU acceleration
is enabled. Inspect real pixels/input before acceptance. Runner expires20min
from tick2478963, deadline3678963 (about7minutes left when job4 starts).
Do not claim the backend gap fixed by this switch. No GDB observers left armed.

## 2026-11-07 — Warm diagnostic runner and private-page history pass

CEF probe8 creates browser/GPU/network/two renderer processes without the former
V8 breakpoint, but hits its300s deadline with loaded0/input0/error0/closed1, exit6.
All processes retire and controller reports done600. No local paint, input or
HTTPS pass. Final event/chromium/root logs retain this failed attempt. Absence
of the former trap alone does not prove completed V8 initialization.

Wine source415cbdd9 adds VPROT_COPIED history, preserves it through set_vprot,
and excludes it from queried protection grouping. Existing allocation-access
checks remain unchanged. Canonical wine-aros Linux0003 follows0002, replay
5597fd05c1a2c3c70933bbdab02c1e8c8a0398a7. Build4 DLL SHA
de82411da59e952f77ec406bacdcf686c2cd95820ac46ef54fb9bcef4a28eb87 is staged.
The expanded fixture (PE SHA828f624214ef16172f569151828a9f5de162705855e387b70839dc4123979e43)
passes twice, including immediate private protection after READONLY->COPY.

New tests/linux/win-probe-runner.c holds one Windows process open and polls framed
ID/command/END requests. Actual runner1 job1 and job2 memory tests exit0 in
3538/3585ms after CreateProcess returns, without repeated Wine bootstrap.
An incomplete job2 is ignored; keeping a completed ID does not relaunch it.
Source/binary Build/w-win-probe-runner1, SHA
e2c33bad9715c21e41f06a740cfbed91c7ef014493f53306fb0347c25dd77ec1.
CRT contracts resolve through actual staged apisetschema to ucrtbase.dll,
whose recursive imports resolve. Runner expires after20min; direct child only
is terminated at deadline, descendants still rely on normal teardown/VM bound.
QUIT/deadline runtime checks remain pending. Live requests/logs use WineDev only.

Current controller is probe-runner1; job3 is CEF probe9 (WinPID244), same maintained
Wine session, software-only,120s child IPC deadline,600s page deadline. New CEF
callbacks log WEBKIT_READY and JS_CONTEXT_READY, with timing markers. Probe9 PE
SHA8cec8efe9d61573ff71b9a13d9d50851e80faa589f073b201dc0d4e971409c3f.
Browser has begun initialization. No CEF acceptance yet. Do not replace live
ntdll/controller files; finish job3 then use a higher request ID for another
probe or QUIT, preserving complete controller rundown before replacing runtime.
Current VM api36s,15GiB, no hardware target or GDB breakpoint.

## 2026-11-07 — First-write tracking passes focused AROS memory gate

The actual guest ntdll.so matches Build/w-unix-wine, SHA761dc6697b01a7b3ff4249da22e83b129a1a96266de488152bf74723ba949b58,
not the older -aros build inferred in the preceding entry. It is preserved in
Build/w-wine-cow-build1/ntdll-guest-original.so. Isolated delta build3 replaces
only virtual.o and server.o. Baseline allocated sections and their normalized
relocations match the installed virtual.o; debug information is excluded.

Blindly trapping COW from first mapping failed before Wine installed signal
handlers (memory-cow2). The corrected implementation arms existing views after
server initialization/signal setup, then records successful first write faults.
It preserves execute permission, guard/write-watch ordering, and handles a
second writer whose fault was already pending. Native mprotect must succeed
before metadata changes. Hosts with larger pages keep baseline behavior.

Canonical Wine commit a2b325f9, wine-aros/patches-linux/0002, BUGS WINE-2.
Actual DLL Build/w-wine-cow-build3/ntdll.so SHA
d4d931aee10f89efcdd4154698436d4157e833a7e48d901d239c095fccf6b5f4.
Full Linux queue plus controller prerequisite replays at9a31b46787bead2b014a4115fe2937353c4ab446;
all three changed ntdll sources equal tested build inputs.

memory-cow3/4 demonstrated correct IMAGE8->4 and FILE_COPY8->4, but exposed a
fixture error: restoring the post-write RW protection to a FILE_MAP_COPY view
is rejected by Windows' allocation-protection compatibility rules. Corrected
probe restores its initial queried protection. No Wine access check is relaxed.
memory-cow5 expanded fixture reports MEMORY-COW PASS failures=0, [LX] done0.
It checks private control, image/file first-write metadata, readonly old-value,
untouched neighboring page, executable-copy transition, repeated writes and
writes after reapplying copy protection, independent readonly bytes and cleanup.
PE32 SHA4a55d3aa579297e7384cb97d73d2b70a0e697c18ea77cea5bbcb176eab0e67a9.
Persistent dirty history immediately after reprotection, writes before signal
setup, guard/write-watch runtime acceptance and larger host pages remain separate.

cef-probe8 now runs the unchanged probe7 binary with the corrected Wine,
software-only rendering and120s child IPC deadline. It is still initializing;
no paint/input/HTTPS/Battle.net pass is claimed yet. Current VM api36s, no GDB
breakpoints; preserve normal process rundown before starting another controller.

## 2026-11-07 — V8 breakpoint localized to write-copy protection metadata

Probe6 receives software-only mode and120s IPC deadline in browser/GPU/network/
renderer processes. It creates the window and no longer repeats the prior
Vulkan initialization failure or EnsureConnected child retirement. Its last two
forks are2903/2695ms (different run/configuration; no controlled whole-app claim).
Both renderer processes instead raise80000003 at734000e1. The program eventually
closes normally with RESULT loaded=0 input=0 error=0 closed=1, exit6. The two
WineDbg failure dialogs were dismissed through real QMP clicks; [LX] done=600
confirms complete controller rundown without reboot.

Probe7 adds a passive vectored breakpoint observer (SHA
b2355798cf6ace637e9505f19e8f9001ec49712c3df2e8d974700e693e13dbce).
Both renderers reproduce the same exception. It records libcef base71d30000,
RVA016d00e1; code contains int3/ud2. Read-only disassembly identifies the guard:
helper116d00a0 calls imported KERNEL32.VirtualProtect with PAGE_READONLY for the
4KiB V8 flags page, then checks the old protection equals PAGE_READWRITE(4).
The call succeeds but that old-value check triggers the breakpoint. Callers
include V8 flag freezing and V8 initialization. Exact register/module/frame/code
records: cef-probe7-events.log; annotated code: cef-probe7-breakpoint-disasm.txt.
Socket errors273f are unsupported-family errors; they do not establish the cause
of this local renderer failure. No page paint/input or Battle.net login pass.

A tiny independent PE32 tests VirtualQuery and VirtualProtect after writes to
PRIVATE, IMAGE and FILE_COPY pages, retaining a separate readonly file view.
Actual AROS/Wine result: PRIVATE before4/after4/old4; IMAGE8/8/8; FILE_COPY8/8/8.
Data isolation and cleanup pass; MEMORY-COW FAIL failures=2 confirms the metadata
mismatch without loading CEF. Wine11.0's own kernel32/tests/virtual.c documents
the same expected transition under todo_wine_if. Probe source:
tests/linux/win-memory-cow.c, exe Build/w-win-memory-cow1/memory-cow.exe,
SHA3c1ce20d7639637c06ff6808bfe3e6a4d71ddd8dcf8746370f4711a9ac45548b.

No Wine fix applied yet. Next work is a proper write-copy tracking fix, followed
by this tiny gate and CEF. Do not falsify protection results or patch out V8's
check. Stock get_unix_prot grants WRITE for WRITECOPY, so no user fault updates
Windows metadata. A trapping fix must handle Wine's internal loader writes and
virtual_mutex safely; blindly removing WRITE everywhere could deadlock/break
image construction. Actual Linux build is Build/w-unix-wine-aros, with source
Build/w-unix-wine-src (archive, not a git checkout). references/wine-wincompat
has the existing host-mapping-skip edit; do not overwrite it. Canonical new Wine
fixes belong in wine-aros's Linux patch queue and BUGS.md, with isolated source/
object outputs and the existing ntdll.so preserved. Existing Linux patches also
live under wincompat-aros/third_party/wine; pin/apply them when recreating source.
Current VM remains api36s, no debugger breakpoints; memory-cow1 is the latest run.

## 2026-11-07 — Probe process-type logging fixed

Probe5 faults at PE00401cfc reading address4. Disassembly locates this in our
command_line callback reading type->length: CEF passes NULL for the browser's
empty process-type string. This is a probe bug. The callback now checks NULL;
the optional console marker handler also accepts NULL for an empty message.
Probe6 builds cleanly, SHA73f697195d4d3796102f637df412acae1fe1bed0f4bb68bce12100f648030f8f,
and is delivered. Probe5's main exits500, while Wine's spawned automatic debugger
continues, so its VM was stopped/restarted before launching probe6. The api36s
memory gates had already passed; kernel and runtime inputs remain unchanged.
Probe6 retains software-only rendering,120second real IPC deadline and async
creation. No render/network acceptance is established by the failed probe5.

## 2026-11-07 — IPC startup deadline identified; api36s actual memory gates pass

The pinned Chromium child_thread_impl.cc defines a15-second connection deadline.
EnsureConnected logs the message observed in probe2, then terminates that child
with exit0 if the internal channel did not connect. This explains the mechanism
behind that observed child retirement; long20-second forks are a plausible cause
of the missed deadline, not proof that AF_INET/TLS itself failed. Source retained
under Build/w-cef-chromium108/content/child. The independent Vulkan/SwANGLE
initialization failure is unchanged in probe2. Complete events/Chromium/stdout
and host logs were copied after stopping it; no local paint/input pass.

Probe5 adds explicit inherited controls: CEF_PROBE_RENDER=software-only disables
3D software-rasterizer fallback and selects use-gl=disabled; the default retains
the prior flags. CEF_PROBE_IPC_TIMEOUT=120 requests a real channel connection
with a longer deadline (validated1–600seconds). Each process reports its type,
render mode and deadline. Creation is asynchronous. Probe5 SHA
0a0a1999f84b020b813a71b455094848f9469fd2acddd95d10ad3f222ae9b093.
No fake connection or certificate bypass; actual page load/paint/input remain
required. It is now running in the same isolated profile with fresh entropy.

Api36s (core cb37c0b4ce) boots with the unchanged15GiB/10GiB reservation profile.
Actual mmap-live-split and fork-protection-fixed both PASS and exit0; logs
index-{map,fork}-host.log. The clean core commit was fast-forwarded into aros-core.
Its isolated source worktree is retained as a recorded build input, not an active
alternative implementation. HOST lookup microbenchmark (4096 mappings,250000
identical queries,124937 hits) takes0.535799s before and0.014117s after; this is
only a HOST mechanism benchmark, not a measured whole-application speedup.
Current profile kernel bundle SHA17484e52b13dc55ec3cd5ebce50b6692d335f049176cd4eef4982d708844144c.

## 2026-11-07 — Standalone CEF reproduces GPU and network-service failures

Probe2 reaches INITIALIZED and a real visible browser window, but the local page
has no MAIN_LOAD_END/input acceptance. Its stdout at23:59:14 reports
"Network service crashed, restarting service", then at23:59:18
"Exiting GPU process due to errors during initialization". These are now
reproduced without Battle.net's Agent/catalog/Qt frontend. The existing controller
continues a child restart (fork100->220 in19639ms); observation must inspect the
specific child failures, not call the whole application hung. Evidence:
cef-probe2-current.log, cef-probe2-current-host.log, cef-probe2-events.log,
cef-probe2-created.png. Current run remains api36r, synchronous probe2.
Asynchronous probe3 and api36s are prepared but neither has run yet.

## 2026-11-07 — Isolated CEF consumer and mapping index candidate

Ready18 constructs the correct final login URL after the initial transient empty
URL report: https://account.battle.net/login/en/login.app?app=app. A host HEAD
request returns200/text-html without credentials; this is host reachability only.
The full client still has no usable login display when the run is stopped.
Application/serial logs and ready18-final.png are retained. One late observer
failed to reconnect and left QEMU paused; QMP explicitly resumed it, the GDB
server alone was restarted, and observation resumed. No VM restart was needed
for that repair. All watch breakpoints were removed before final shutdown.

A standalone PE32 C API consumer now lives in tests/linux/cef-browser.c with a
local HTML input fixture and pinned build recipe. It loads the same installed
CEF108 Blizzard DLL and resources. Probe1 reaches the DLL but fails initialization:
public settings size240 differs from the installed export's required244 bytes.
Read-only export analysis also establishes a68-byte window-info copier versus
public60 bytes and matching176-byte browser settings. The probe checks the
installed platform API fingerprint, allocates the full fork-sized buffers,
populates only verified common-prefix fields and leaves all other fields zero.
No installed DLL modification or disabled certificate validation.

Probe2 (synchronous creation, SHA46e6ae6b380a685cc674e91d8b9e91b64813c550f94dffac6760c04fb441cf80)
reaches CONTEXT_READY, BROWSER_CREATED and INITIALIZED on api36r. The native
window appears white; local page paint/load and real input remain unverified.
Its own append/close events.log is readable live without debugger breakpoints.
An asynchronous creation variant is compiled as w-cef-browser-probe3 but not yet
staged; probe2 was left advancing after creation rather than stopped prematurely.

CPU0 sampling during ready18 (40samples) finds13 in KrnMappingLookup's linear
fallback. A generic intrusive AVL index is committed as core cb37c0b4ce in the
isolated task/mapping-index-20261107 worktree Build/w-core-mapping-index.
Mapping HOST checks pass with17 semantic controls, randomized insert/delete,
root replacement, gaps, cuts and retirement; restricted-space HOST adapter also
passes on the clean commit. Kernel api36s compiles/links with baseline ELF
identity verified; SHA9f91173cc64a5ecd99f4b7813cdaac5fa1c6a8714d0bd8ed49e2299a3774ee49.
It is not yet booted/integrated. Current VM remains api36r. Next kernel checks
are mmap-live-split and fork-protection-fixed before measuring CEF on api36s.
No whole-application speedup or login acceptance is claimed.

## 2026-11-07 — Persisted URL reaches UAuth; scheme must be omitted

Ready17 accepts LastLoginAddress and logs us.actual.battle.net:1119. UAuth first
reports an empty URL at23:31:32, then resets to a nonempty URL at23:31:51:
https://https://account.battle.net/login/en/login.app?app=app. Thus the initial
empty-URL diagnostic is not terminal; observe subsequent reset before drawing
conclusions. LastLoginTassadar does reach the frontend. Adding a scheme was an
incorrect diagnostic input: the client prepends https itself. The MPQ catalog
supplies bare hostnames, and those are the correct format to test next.

Ready18 retains the same kernel/controller/launcher but supplies bare
account.battle.net and oauth.battle.net in the persisted Tassadar field and
experimental YAML defaults/region values. Previous config and complete ready17
application/serial logs are saved; staged files were reread and compared.
Fresh one-use host entropy is required again at launch. No authentication or
login-rendering acceptance yet; ready17-final.png still shows the tray window.

Observer TCP_NODELAY experiment measured approximately0.061ms versus0.048ms per
qC command, so packet coalescing does not explain the large startup delays.
No runtime performance improvement is claimed. Log-watch processes were ended
with their breakpoint-removal/resume finally block before stopping ready17.
Read-only DLL analysis confirms HardwareAcceleration=false adds disable-gpu to
CEF; forwarding of the additional compositing flag remains unverified.

## 2026-11-07 — Ready16 reaches authentication but still has no login URL

Longer observation confirms the missing Tassadar URL after the real UI/backend
initialization, at23:16:09. The software flags did not remedy this independent
configuration failure. Chromium GPU/storage/network processes exec, and the
client recovers from one Agent CURL28 timeout. Captured fork times are roughly
23–28seconds each under debugger observation. The tray icon appears; clicking
it delivers native input but does not show a functional login before stopping.
All three bounded log observers removed breakpoints/resumed; the last was
interrupted with SIGINT and completed its finally block before VM shutdown.
Evidence: ready16-application.log, live log captures, host log and screenshots.

Ready17 changes only the persisted per-install Services connection fields:
LastLoginAddress=us.actual.battle.net, LastLoginPort=1119,
LastLoginTassadar=https://account.battle.net. Existing LastLoginRegion=US stays.
These actual keys are verified in the installed DLL's constructors; the hostnames
are from its original MPQ catalog. This is an explicit diagnostic of incomplete
persisted startup selection, not a verified underlying fix. The previous config
is saved as config-before-ready17.json, and staged config was reread/compared.
The YAML and renderer settings remain identical. No executable patch, TLS bypass
or authentication response substitution; no account data entered. Ready17 uses
the same seeded controller/kernel and requires a fresh one-use seed at launch.

## 2026-11-07 — Explicit environments load; startup selection still incomplete

Ready15 confirms the experimental YAML is read and reports three environments
loaded. The initial login parameters still have an empty address (:1119).
Chromium GPU, storage and network children all exec. No terminal GPU error was
captured before stopping approximately nine minutes after boot; the application
was still advancing (SingleInstance observer at23:02:05). This run does not
establish a hang or software-rendering failure. Evidence in Build/w-linux-launch:
ready15-application.log, ready15-current-host.log, ready15-result.txt and shots.

Ready16 repeats the same configuration with a fresh consumed entropy seed and
a longer observation window. Its Agent becomes ready in24.550seconds. A bounded
fs_write observer now captures real application log writes live, so diagnosis
can proceed without stopping QEMU to read exclusively opened files. It removes
its breakpoint and resumes the VM in finally; artifact capture-ready16-log.py,
output ready16-live-application.log. Debugger pauses affect performance timings.

Read-only analysis of the installed client identifies Services keys
LastLoginAddress, LastLoginTassadar, LastLoginPort and LastLoginRegion. The saved
configuration has LastLoginRegion=US but no address/Tassadar value. SetInitialized
copies these persisted values before its initial parameter notification; thus
that early empty-address message alone does not prove YAML parsing failed.
Whether later selection repairs them remains to be observed. No new configuration
change, endpoint override or executable patch in this batch; login is unproven.

## 2026-11-06 — Software composition and explicit environment experiment

Ready14 successfully forks/execs Chromium GPU, storage and network children;
no reserve failure was observed. The bounded reserve-failure watcher was
interrupted after the GPU child exited, ran its breakpoint-removal/resume
finally block, and then the VM was stopped normally. No debugger remains armed.

Removing empty AllowedRegions/AllowedLocales did not fix the missing Tassadar
URL. The frame center remains empty. CEF now reports SwANGLE initialization
failure because VK_KHR_surface and VK_KHR_win32_surface are unavailable, then
exits its GPU process. Thus Client.HardwareAcceleration=false alone is
insufficient. Evidence: ready14-{application,libcef,serial}.log and screenshots.

Ready15 is prepared with the maintained entropy-seed controller, fresh host
entropy to be consumed after boot, and a rebuilt static launcher adding
--disable-gpu --disable-gpu-compositing. An experimental Environments.yaml in
the application directory supplies US/EU/KR connection, login and OAuth
endpoints taken from the original MPQ catalog, through the app's existing YAML
loader. No executable/catalog patch or invented authentication response.
The YAML schema is inferred from the installed client's loader and must be
validated by actual load logs; it is not yet a confirmed fix. Its exact input,
launcher source/binary and prior configs are in Build/w-linux-launch.
No login acceptance or credentials entered.

## 2026-11-06 — Native entropy for authentication workloads

LinuxHost's provisional random-device implementation was a timer-mixed xorshift.
/dev/random, /dev/urandom and getrandom now call the existing native
entropy.resource and propagate its errors. getrandom rejects unsupported flags
and does not copy a buffer when the provider fails. No timer fallback remains.

Actual AROS random-provider probe passes both random devices, syscall reads,
invalid flags, readonly-buffer refusal and distinct fork parent/child results,
with both processes exiting0. These are interface tests, not statistical proof
of entropy quality. The VM resource reports sources=1 (software only).
For authentication launches, --entropy-seed consumes exactly64 fresh host-OS
CSPRNG bytes, removes the guest seed file and mixes them into the native CSPRNG
before guest execution. tools/prepare-linux-entropy.py delivers that one-use seed
and removes its temporary host file; no seed bytes/hashes are logged by it.
Actual seeded probe and tool-driven probe pass. Reusing the consumed guest path
aborts startup with 'cannot consume entropy seed', before any guest execution.
The resource's source flags remain1; injected host entropy does not pretend to
be an attached hardware provider. Snapshots/seeds must not be reused for login.
Evidence: Build/w-linux-launch/entropy-{test,seeded-test,tool-test,reuse}-host.log,
random-provider, entropy-seed-controller/LinuxHost. Ready14 still uses the prior
controller while its browser initialization is observed; next login experiment
must use the seeded entropy controller. No account credentials entered.

## 2026-11-06 — Ready13 and region configuration diagnostic

Ready13 reaches an empty login frame and repeats missing Tassadar URL. Its
first client fork takes9278ms; the second fails reserve_memory at
0x3fffe0bc1000, before any Chromium child exec. The first child exits1.
Disabling Client.HardwareAcceleration therefore has not yet demonstrated a
successful software-rendered browser. Clicks on the region label and gear are
received by the display bridge, but show no menu.

Independent post-failure debugger measurement finds621032/1304405 arena pages
in use (2.369/4.976GiB). This is after failed-child cleanup, not peak usage;
it cannot exclude exhaustion during the fork. Kernel BSS is relocated
independently of text: decode the relocated MOVZ/MOVK reference in page_allocate
at runtime, not symbol+textbase (that initial attempt read zeros and was
replaced). Evidence: ready13-arena.json, measure-ready13-arena.py,
ready13-application.log, ready13-serial.log, ready13-current-host.log, screenshots.

Original MPQ catalog hash7e9739c5dcc01f4c7d5199fe1e6b0162 contains real US/EU/KR
connection, login and OAuth addresses. Missing installed catalog data is not
the explanation yet. Read-only DLL analysis confirms Client.HardwareAcceleration
is an actual option and identifies the existing Environments.yaml loader;
no DLL or catalog modifications, and no environment override supplied.
Ready14 removes only the existing empty AllowedRegions/AllowedLocales fields
from the saved configuration, preserving the previous files. Same kernel,
controller, loader and launcher. A bounded independent observer watches the
actual mm_fork reserve-failure branch, records arena usage before cleanup and
both mapping lists if hit, then removes its breakpoint and resumes the VM.
The login objective is still unproven.

## 2026-11-06 — Fork protection and fault callbacks

Ready12 on api36r reaches the login frame, whose center stays empty. Its log
still reports missing Tassadar login URL; CEF exits the GPU process after both
D3D11 and D3D9 EGL initialization fail. The extracted original MPQ catalog does
contain US/EU/KR login and OAuth servers, so missing installed catalog data is
not established. No login acceptance.

The new fork-protection probe fails identically on the original and batched
controllers: the child's first deliberately forbidden write terminates its
kernel thread. Our musl fork trampoline copied TLS registered=1 but created a
fresh kernel thread without its exception/demand-fault callbacks. It now resets
that flag and installs both callbacks before returning to user code. Rebuilt
probe passes under both controllers (private data, inherited read-only runs
across512-page boundaries, writable hole, RX execution and forbidden writes).
Patch replays with -p1 on pristine musl1.2.5 to source-identical changed files.
This is a downstream transport bug, not a musl upstream defect.

mm_fork now finishes copied-page protection in contiguous runs before the child
thread exists. Actual AROS probe fork/wait: original35ms, batched22ms; these small
samples do not establish Battle.net startup speed. Full copying remains.
Evidence in Build/w-linux-launch: fork-{baseline-test,fixed-test,
fixed-baseline}[-host].log; fork-batch-controller; musl-fork-patch-check2.
Ready13 uses api36r, batched controller, rebuilt shared musl loader, unchanged
launcher and Client.HardwareAcceleration=false. The prior loader/config are
preserved. Browser and environment initialization remain under investigation.

## 2026-11-06 — Continue through Battle.net agent launch

Ready11 progresses through Chromium GPU, storage and network child startup with
api36o's4.976GiB arena, but reaches no login form. Its complete application log
reports a Schannel receive-handshake failure, a channel-summary fetch failure,
and an empty Tassadar login URL. The native GnuTLS handshake to the failing
breaking-news endpoint succeeds under api36q; the host's normal HTTPS GET also
returns200. A small Windows x86 WinHTTP/Schannel probe with normal certificate
validation receives HTTP200 in5567ms under api36q, after a debugger recovery.
This is diagnostic evidence, not an uninterrupted run. API36q hit a100ms SMP
rendezvous departure timeout; the independent snapshot shows CPU1 idle, with
both its arrived/departed slots equal to the owner's token0x971f00000002.
CPU0 was trapped in a permanent timeout loop after acknowledgement had arrived.
After checking the exact token and state, the debugger resumed its normal
ownership-release epilogue; Wine and the HTTPS probe then completed. Core
0de17a2428 keeps checking acknowledgements after a diagnostic warning while
retaining ownership. API36r is built and is booting for an uninterrupted run.
Evidence: api36q-rendezvous-{snapshot.txt,state.json,recovery.txt}, winhttps-q.log.

Two measured kernel costs were addressed in core: bd692f131d skips the occupied
allocator prefix while preserving first-fit placement; ce47b3bb12 distributes
mapping lookups across page-address sets. In ready11,13/25 CPU samples were in
KrnMappingLookup, mostly during stack validation. HOST sanitizer and semantic
negative-control suites pass, including the restricted-space adapter. Isolated
microbenchmarks improve2GiB page allocation from~1.2s to~0.009s and100000 lookups
across64 active mappings among4096 from~0.43s to~0.019s; these are not application
speedup measurements. Kernel api36q boots with SMP checks and lazy-file-read2
PASS. The unchanged real client must be rerun to measure end-to-end improvement.
Evidence: Build/w-linux-launch/{arena-prefix-host-test,mapping-sets-final-test,
mapping-sets-space-test,mapping-sets-bench}, sample-ready11-code.jsonl,
ready11-application.log, tls-maintenance.log and lazy-api36q-host.log.

Ready10 keeps the prestarted Agent alive with --autoclosedelay=600000. The
real client connects to50278 and receives HTTP200 for /agent, /game/battle.net
and /gamesession. The login-window frame appears, with Select your region,
but its central content is empty. A child fork fails committing a copied page;
the kernel independently reports arena used=capacity=1044341 pages. This is
pool exhaustion, not proof of a Chromium-specific crash. Full eager copies
remain a performance and memory problem. Agent CASC index collisions also recur.

Diagnostic core514b612763 raises allocator metadata capacity to8 GiB; the
ASan/UBSan host test passes high-page and out-of-range checks. Matching stage2
and EFI loader candidates were built. A12 GiB boot reservation cannot fit the
largest firmware region with14 GiB RAM. At18 GiB RAM it boots and passes SMP
checks, but domain creation fails: debugger observes AArch64MapPage returning0
for the fixed code address0x400000000, overlapped by the native identity map.
The diagnostic uses15 GiB RAM and10 GiB boot reservation, below that
code address. Boot SMP checks and lazy-file-read2 pass, including full80 MiB
pread, adjacent lazy-page fault, zero fill and access protection (exit0).
Ready11 relaunches the same installed client and kept-alive Agent. The Agent
is ready after61.014s on a cold boot and the client receives HTTP200. Debugger
measurement gives1304405 arena pages (4.976GiB),534520 used before the fork.
Both formerly failing fork stages complete:175->231 in38389ms and231->232 in
46179ms, followed by the child's Wine exec. Its command line confirms Chromium's
--type=gpu-process. Subsequent double-forks also complete and launch Chromium's
storage.mojom.StorageService. The UI is not yet accepted. Evidence lives in Build/w-linux-launch/api36o-code-map.txt,
arena8-host-test/result.json and the matching build receipts. Client acceptance
and actual use beyond the old arena limit are pending.

Ready7 rebuilt the Agent cache successfully (CASC Update Complete, archive merge
complete); missing host CDN archives were fetched and cached, and AgentHelper
installation exited0. The helper's180s deadline expired during this first fill.
Ready8's normal Agent opened50278 and exited cleanly with no client; therefore
58358 from the earlier installer is not a valid readiness assumption here.
The previous administrative-only classification of50278 was not established.
Ready9 waits on the observed50278 endpoint and launches the client after21.647s.
A minimal loopback connect trace now records requested ports/results alongside
bind/listen, so the real client's discovery can be checked. No main-window/login
acceptance yet. Agent and AgentHelper direct imports were checked too: all are
present; libcef's optional delayed NDFAPI.DLL remains absent. These checks do not
establish full transitive/export/API compatibility.

The normal prestart comparison also exposes a separate Agent cache failure:
ready6-bc.log reports CASC rename collisions against0000000002.idx through
0000000004.idx, then failure to make initialization artifacts resident. Port50278
answers HTTP401 (administrative service), while the client port58358 refuses.
With the VM stopped, preserved Agent/data as data-before-client-startup and
started ready7 with a fresh Agent cache; installed client files remain intact.
The helper waits up to180s for58358 before launching Battle.net. Acceptance
is pending; earlier command-line hypotheses were not fixes for this cache.

Client6 without verbose Wine traces still retries Agent startup at roughly20s
intervals. A small coordinator is being tested to start Agent before the client
and wait for its HTTP listener; this is not accepted yet. Use an absolute Wine
argv[0], since the relative spelling failed to locate ntdll.so in this setup.
The Agent's --port option addresses a parent/admin relationship, not the public
listener: a diagnostic run with it served HTTP401 on50278 while58358 refused.
--trace-http now also records bind/listen outcomes and actual local endpoints,
without logging authorization headers. Runtime evidence: bnet-ready5-host.log
and agent-http-host.log. A normal Agent launch with only locale and extended
autoclose delay is the next comparison. No client main-window/login acceptance.

The client4 run initializes Chromium and launches Agent.9852, but the Agent
faults writing a retained RW page during a partial unmap. Independent debugger
inspection shows the page writable after reconstruction; CPU sampling finds
Wine exception unwinding. The mmap-live-split pthread reproducer isolates the
same failure: releasing interior pages kills a worker touching the retained
ends. Partial unmap now suspends all address-space peers, waits for the kernel's
PARKED acknowledgement, and restores their previous suspend counts after the
save/re-reserve/restore operation. This also covers partial shared reattachment.
The same guest probe changes from a fault/hung join to PASS/exit0. Evidence:
live-split-before-host.log, live-split-parked-host.log, client4-page-table.txt,
client4-slow-stacks.jsonl. Client5 passes the Agent's previous product.db fault and displays its tray
icon. The client still reports Agent connection error BLZBNTBNA00000005 and
an empty login URL; no main-window/login acceptance. A later25-sample debugger
capture spends12 samples in serial put_raw while verbose SEH logging produces
8MiB. Retry with only Wine error logging to distinguish diagnostics overhead
from the remaining startup failure. Artifacts: client5-application.log,
client5-agent*.log, client5-later-stacks.jsonl. The temporary debugger log
capture's QMP file handle initially delayed resume; it was closed, all hardware
breakpoints removed and running state confirmed before further observation.


The bnet-client2 retry loads libcef.dll and battle.net.dll successfully, then
Chromium initialization faults reading reserved BSS pages. Controller memory
state says lazy/protection3; no demand-repair request reaches it. The smaller
pe-adjacent probe writes the first low page, then faults on its neighbour.
Independent hardware breakpoints at r_deliver_exception and after
AArch64MappingPhysical capture ESR9200004f, a KMAP_RESERVED record with no
physical backing, and an inherited privileged identity leaf whose PA equals VA.
The first commit split the privileged block, making the neighbour's leaf
visible to FaultIdentity's previously unconditional PTE rejection.
Core3eae22a554 recognizes only privileged UXN identity leaves in this reserved
case, leaving owned backing, generation, publication and EL0 rejection checks
intact. The production adapter HOST ASan/UBSan suite and its57 semantic negative
controls pass diagnostically; added cases accept the inherited leaf and refuse
an EL0 identity leaf. Evidence: adjacent-{fault,identity}-debugger.txt,
pe-adjacent-host.log, reserved-fault-host-test2/result.json. Kernel api36n passes both boot SMP checks and the strengthened lazy-file-read
probe, including adjacent low pages before file copies (exit0). Evidence:
lazy-adjacent-qualified-host.log and kernel-api36n-qualification.json. Direct
client run bnet-client4 uses this kernel; client acceptance remains pending.



The cleanwrite installer completed: Agent reports installed/playable version
2.53.8.17986, download_complete and patch_application_complete true. It launched
Battle.net.exe automatically. The client then failed loading libcef.dll with
c0000005; the visible missing-DLL dialog did not identify the actual defect.
The installed libcef.dll is165,258,368 bytes. Imports from libcef and battle.net
were checked against the deployed application/system directory inventories:
all immediate dependencies exist; only delayed NDFAPI.DLL is absent. This is
presence verification, not full export or dynamically requested API coverage.
Evidence: cleanwrite-agent.log, bnet-client1.log, client-dependencies.json.

The trace catches memset at the tail of Chromium's139,419,136-byte code section.
A standalone low-address mapping probe reproduces pread EFAULT and SIGSEGV;
the same high-address mapping repairs its CPU fault. Core85ad390e81 admits
owned data permission faults at all page-table levels (the low mapping faults
at level2); ownership, page identity and continuation checks remain enforced.
Kernel api36m-built boots with both concurrent W^X/reclamation and two-core
Exec checks passing. LinuxHost materializes accessible lazy pages for controller
copies, and completes large regular-file reads/writes in bounded scratch chunks
with advancing positioned offsets. The80 MiB lazy-file-read test checks the
last marker, zeros, EFAULT on inaccessible/read-only destinations, actual CPU
SIGSEGV on a read-only page and restoration. Old kernel fails with SIGSEGV;
corrected kernel/controller passes exit0 (lazy-qualified-host.log).
LinuxHost-lazycopy3 SHA2564337bc16f85a430114ecf6a78001736c19af134c710457f2184f7afe1af5d99a
is used for the direct bnet-client2 launch with HTTP cache routing enabled.
Client outcome remains under observation; installation is not client acceptance.


John requested host prefetch and a local cache to accelerate repeated tests.
tools/bnet-http-cache.py stores complete immutable CDN objects with URL/size/
SHA256 receipts, atomic publication, transfer retries, per-object process locks
and single-range/HEAD responses. Discovery/version GETs bypass storage. The
LinuxHost --http-forward option routes non-loopback TCP port80 to an explicit
IPv4 endpoint; TLS and Agent IPC retain their routes. Host tests cover interrupted
fetch/resume, failure without publication, independent concurrent cache clients,
byte ranges/HEAD/If-Range and invalid hosts. All four pass. The cache initially
prefetched15 complete objects /742,270,199 bytes, all reread/verified.

LinuxHost-cache SHA256eb7381c4528a12df8bcf51185bf903765ed18abf8f57891e9ea818b223f8ef8a
served the actual one-MiB CDN range to AROS in0.058392 seconds, HTTP206,
FNV5a46158b7df281c9 (same as the direct reference), guest exit0 and cache HIT.
Artifacts: cache-http-host.log, cache-prefetch.log, cache-server.log and the
shared Build/bnet-cdn-cache receipts/events. The server listens on host127.0.0.1:
18864, reachable from QEMU as10.0.2.2. The ongoing cleanwrite installer keeps its
direct connections and had reached91% UI /74 MB remaining; the cache is not
being represented as active in that installer. Relaunch is required to use it.
See docs/HTTP-CACHE.md for the reusable procedure.

The retained client cache hit index-sequence collisions on the renamewrite
retry (existing0000000002.idx/0000000003.idx), ending in UI25. Its failed CASC
directory was preserved as .battle.net-before-renamewrite while stopped.
The bnet-cleanwrite run uses the same controller/kernel with fresh client CASC
metadata. Agent's older cache still logs sequence collisions, but client
download proceeds. No client KMT write errors recur during the observed
download. At20:08UTC it reports36% internal progress and298 MB remaining.
Blizzard transfers report cURL18/28/52 (partial file, timeout, empty response)
and select alternate CDN nodes. John reports current Internet problems.
The simultaneous local1 MiB pattern/EOF test passes in0.278220s, exit0, using
the unchanged stack. cleanwrite-local-tcp-host.log is the local evidence;
Internet failures are not attributed to the guest from that result.

A22-second temporary profiling window was enabled through the debugger and
restored. The first interval straddles activation and is invalid. The complete
interval shows31,197 read retries versus the prior1.5–1.9 million per10seconds;
this verifies the retry suppression, not an isolated throughput speedup.
cleanwrite-download.pcap captures7.86 MB over19.91s with no reset/zero window
on the main stream. A delayed-ACK candidate was built but neither deployed nor
qualified; its patch/build receipt lives in tcp-ack and the core source was
restored. A controlled local packet comparison is required before adopting it.

The normal alias3/profile2 run completed the agent CASC update, installed the
helper and reached95%, downloading the client. Its CASC log then repeated
`Failed to synchronize KMT data. Error (21)`. Independent hardware breakpoints
captured shmap_flush returning0 on a128 KiB index write; the native write path
reported DOS error202 (object in use). FAT requires an exclusive write lock.
After rename, disk_reacquire_handles reopened the newest read-only alias first,
then duped its shared native handle into the writer. The maintained
rename-shared-write probe reproduces this (alias3 exit3), and passes after
reopening writers before readers. Shared-alias and unlink-open also pass.
Evidence: profile2-{bc,agent}.log, sync-failure.txt, sync-mode.txt,
rename-shared-{old,new}-host.log, renamewrite-{alias,unlink2}-host.log.

The waiting optimization passes pending pipe data/EOF, futex timeout/wake/requeue,
and spawn/fork/wait/timer/signal/join tests. It skips kernel polling only when
all threads using an address space have unanswered calls, including vfork
borrowers. It also skips redispatch of empty blocking pipe reads. Pipe timing
under the active installer is5.90s candidate versus5.85s baseline: this is not
a speedup result. The separate raw-vfork experiment fails identically on both
controllers (child exit0, parent exit2); posix_spawn through the patched clone
path passes. This raw-vfork defect is unresolved and is not blamed on polling.

Setup was canceled through its UI after preserving the failed write evidence;
its Wine processes exited. The next run uses LinuxHost-renamewrite, SHA256
66313f68ced2f5a82a0bfa704bd3fbbc238b547d9ac93631d3bf4dad92273d70,
with profiling disabled and the existing download/cache retained. Its result
is pending in install-observation.json; no client-launch acceptance yet.

The alias3 ready-agent experiment ends with BLZBNTBTS0000005C. Its agent
listened, then logged its ten-second no-client shutdown before Setup reached
it; a listening port alone was not a sufficient preload strategy. Evidence:
alias-setup.log, alias-agent-logs and alias-current.png in the isolated profile.
A normal Setup launch with the same controller reaches45%, responds HTTP200
and starts a fresh CASC build update; its outcome is pending in
install-observation.json. Profiling shows roughly1.5–1.9 million retries of
read(2) per ten-second interval, mostly empty Wine pipes. A candidate skips
redispatch while a blocking read pipe is empty and has writers; data, EOF,
descriptor replacement and nonblocking mode still reach the syscall handler.
The pending-I/O test also checks reader wakeup on the last writer closing.
Candidate qualification and actual installation remain separate.

The fsync-only fresh-cache run hit the agent startup deadline (5C). A diagnostic
launcher then started Agent.9852 before Setup in the same controller. Its first
version passed argv[0]="wine" and failed to load ntdll; the corrected absolute
argv[0] works. The standalone agent exits normally before the 90-second wait
ends; the subsequent Setup starts a fresh agent in30 seconds, but remains at
45%. The agent log stops after checking HTTPS connectivity; state1007 is an
observation, not a proven shutdown state. Setup was canceled through its UI;
Agent acknowledges DELETE and later logs shutdown. The direct diagnostic run
also reaches5C before useful agent network calls. The GnuTLS probe independently
negotiates TLS1.2 with eu.version.battle.net and exits0; the host gets HTTP404 in
0.114558 seconds. These do not establish working Agent HTTPS. Logs are
warm-{agent,setup,preload-bc}.log, bnet-netdiag-host-final.log and tls-eu*.log in
the diagnostic profile.

A separate two-view MAP_SHARED regression proves another storage defect:
LinuxHost-fsync returns0/0 through aliases after writing167/90. Non-executable
disk mappings now use the existing kernel shared-object backing, cached by
inode with lazy file-range loading. Overlapping views and forked mappings use
the same pages; descriptor I/O observes this cache and fsync writes it back.
The executable mapping publication path is unchanged. Truncation clears cached
bytes so later growth cannot resurrect them, and O_TRUNC can share an existing
native writable handle. Tests cover overlaps, a readonly alias, child writes,
descriptor writes, MAP_FIXED anonymous replacement, persistence and both forms
of truncate/regrow. All pass with LinuxHost-alias3, as do the existing shared-file
and unlink-open regressions. The same abrupt-stop fsync gate preserves167/90 on
the stopped disk. SHA2566e5a3f2eac01fbbe13539c99f3340a2b581f8923b0325482a55a819d9cda4bd6;
artifacts alias3-after.log, alias3-unlink.log, alias3-sync-native.bin. These are
mechanism tests, not a Battle.net installation pass.

Stopped-disk preparation preserves old data under Agent/data/{data,indices,
ecache}-before-alias, Agent/product-before-alias.db and Program Files (x86)/
Battle.net-before-alias. The new run starts without the damaged partial client
installation database. Agent network cache/config are retained. The earlier
original profile and checkpoint images remain intact.

The epoll run passed Agent startup in 31 seconds (17:52:24 to 17:52:55), then
completed the helper/update at 17:57:03. At 17:59:19 client TACT initialization
failed with 5011; bc logs report invalid KMT hashes in agent/ecache and client
cache. The UI's later BLZBNTBTS00000025 secondary-logon message is downstream:
client update failed and Battle.net.exe could not be validated/launched. It
is not evidence that implementing a secondary-logon service is the next fix.

LinuxHost's fsync/fdatasync were unconditional success. Wine FlushFileBuffers
calls fsync, so mapped writes could remain only in controller memory. The
candidate flushes all shared views of the file's inode and invokes native
fsync, reporting failure. Mapping writes now check partial writes and errors;
msync propagates writeback failure. A paired shared-fsync test under the same
idle api36l VM kept both mappings alive after fsync; the VM was stopped during
the 30-second window, with no normal unmap/exit. Reading the stopped disk finds
4096 bytes in both files: old LinuxHost-epoll leaves offsets31/4095 at0/0;
LinuxHost-fsync retains167/90. Native fsync succeeds in this SDK. Controller
SHA256 4a0fa8a4ac49a813c02c1938782a7525d1d9108727919c2dd7aae12f34cf5f05;
artifacts fsync-{before,after}-native.bin, fsync-after.log in w-linux-launch.
The native control agent cannot reopen the live test files, hence the stopped
disk durability test, not a claimed native concurrent read.

With the VM stopped, renamed Agent/data to data-before-fsync and the client's
.battle.net cache to .battle.net-before-fsync. These preserve the damaged
caches for diagnosis while the next installer run creates fresh ones. This
run's actual client-launch result is pending.

The bnet-batch installer remains at 5%, with a Wine critical-section timeout
and repeated wineserver epoll returns. Debugger inspection shows pipe watches
returning readable repeatedly. A focused Linux regression then reproduces two
independent epoll lifetime bugs in LinuxHost-interest: closing the registered
FD while a duplicate remains incorrectly suppresses its event; after the last
close, allocator/FD reuse resurrects a stale event. LinuxHost-epoll removes
watches only when the open file description loses its last reference, across
all epoll sets, and permits polling after the original FD closes. Both failures
are eliminated in epoll-lifetime (100 reuse cycles, exit zero). Evidence:
Build/w-linux-launch/epoll-{before2,after}.log; controller SHA256
07ca0829a76a8e82fbc3a149a57ad2799e96314438e76af5c6f19d2fdf7d839c.
With this controller, the real installer passes the previous 5% stall:
Agent replies HTTP 200, its helper installs, and the UI reaches 95%
("Mise à jour de Battle.net"). Client state polling finds the retained
87.442% progress and advances from state 1000 to 1003. Client launch is not
yet established. Screenshots epoll-agent.png and epoll-install.png, plus
bnet-epoll-host.log and agent-live-response.json, are in the same profile.
The debugger captures only a status response; all diagnostic breakpoints are
removed and execution resumed. The temporary syscall trace flags are restored; --trace-http remains enabled.

Core 37c3e61870 batches native arena protection into at most 64 pages per
rendezvous and coalesces adjacent physical backing pages on restricted
allocation release. CPU samples of the failed api36k run repeatedly showed
PageFree -> PageProtect -> PageMutationBegin -> IPI. The api36l diagnostic
kernel links with baseline ELF equivalence and boots with both concurrent
page W^X/execution/reclamation and Exec two-core task checks passing.
The same LinuxHost-interest and 16 MiB release probe on api36k versus api36l
measure 0.039347 versus 0.002187 seconds; both verify bytes, zero-on-reuse,
read/write protection roundtrip and exit zero. Evidence is in
Build/w-linux-launch/{release-before.log,release-after.log,
kernel-api36l-qualification.json}. This is a mechanism result; the Battle.net
bnet-batch run is pending, not a client-launch pass.

The one-vCPU comparison could not reach the desktop: CPUPROBE.CFG first
rejected that configuration in EFI; removing it passed EFI but the guest
remained at idle. Restored the file and two vCPUs before testing api36l.
No application result is attributed to the one-vCPU attempt.

The larger-memory diagnostic profile is `Build/w-linux-launch`, cloned from
w-linux-casc-diag with its repaired Wine prefix. Core f4bbf3cc56 raises the page
arena metadata capacity to 4 GiB; its allocator HOST suite passes. Kernel
api36j is rebuilt with baseline ELF equivalence. The stage-two loader is
rebuilt with the same cap; rebuilding its reference produces identical bytes.
VM 3e4a360 permits 8 GiB bundle reservations in both schema and EFI, and reports
free/contiguous memory on allocation failure. Bundle checks admit exactly
8 GiB and reject a larger reservation. The EFI and bundle are replaced only in
the new image, with hashes in that profile's inputs.json.

A 12 GiB QEMU configuration lacks a contiguous 8 GiB firmware extent. At
16 GiB, RAM overlaps the restricted bootstrap at 0x400000000, and domain
creation does not complete successfully. The selected profile uses 14 GiB:
boot, LinuxHost and Wine launch, and fork starts both the Agent switcher and
Agent.9852. Their fork copies take under one second in the observed run.
This clears the earlier arena exhaustion without claiming copy-on-write.

The actual agent serves HTTP GET /agent and /game, then disconnects setup as
inactive and exits normally. Setup restarts it and stays at 45%. Agent logs,
controller logs and screenshots are retained under w-linux-launch; the next
run disables Wine fixme logging to separate scheduling/log overhead from
local-client liveness. The explicit objective remains opening Battle.net;
agent launch alone is not completion.

The quiet run reaches agent state 1004 but setup stops with BLZBNTBTS0000005C.
AgentErrors identifies failure to clear its broken CASC container. The guest
unlink-open regression reproduces refusal to unlink an open file (errno 13).
LinuxHost now renames such files to private native backing outside the Linux
root until their last handle/mapping closes; new names get independent inode
identity and old shared-view writes retain the removed backing. The regression
also exposed stale directory-kind cache after successful rmdir; invalidate it
after removal before recreation. The final guest test passes removed-name,
parent-rmdir, old-handle/mapping persistence and replacement independence.
Per-operation fs_fail logs and optional --trace-http (loopback HTTP start lines
only, no headers/body) support the next real installer run. These changes are
being exercised in the full setup; installer completion remains pending.

The same run reaches the client installation-folder page. Autostart is disabled
and Continue starts Battle.net 2.53.8.17986 installation, with 803,042,868 total
update bytes. Progress passes 15%; completion and client opening are still
pending. Early writes run near 400 kB/s, later around 73 kB/s. Controller timing
reports approximately 3 seconds per 10 seconds in retry_pending, including its
own per-attempt clock instrumentation. Independent QEMU samples show CPU 0
primarily executing the guest and CPU 1 idle (LinuxHost remains CPU-0 pinned).
This does not establish a single cause for the throughput drop.

LinuxHost now accepts --no-profile to omit diagnostic clock measurements while
preserving deadlines and ordinary operation, and --host-log to isolate concurrent
probe diagnostics. The pending-io-bench passes with 48 blocked readers and
20,000 byte exchanges in both modes: 31.793926 s with profiling and 26.635667 s
without it, alongside the ongoing installer. This is one diagnostic pair under
application load, not a controlled whole-application speedup. The installer is
left running with its existing controller while installation advances.

During the same run, the 8 MiB I/O probe passes: writes 2.609899 s, reads
0.529498 s; 5,000 clock calls take 0.601203 s without extra mappings and
0.670869 s with 2,048 extra mappings. These are concurrent diagnostic timings.
TaskList's CPU accounting returns zeros in this mixed SDK and cannot attribute
CPU use. Agent installation passes 74% without additions to its error journal.

Registered futex waits now retain their waiter record directly and are skipped
on unrelated world changes until wake or deadline expiration. Requeue preserves
the record; completion, cancellation and exit clear it before retirement. The
extended pending-io-bench's futex mode passes timeout, 24 direct wakes, 24
requeued wakes and every thread join on both controllers. With profiling off
in both runs, 20,000 pipe exchanges beside 48 blocked futexes take 5.996532 s
before and 3.988814 s after, alongside the continuing installer. No complete
Battle.net throughput gain is inferred from this pair. The new controller is
available as LinuxHost-futex in the diagnostic image; the installer still uses
its original LinuxHost-unlink instance.

The long install run stops advancing at agent progress 87.4421756274162%
(UI 78%), with 41,423,050 download bytes remaining. The bc journal reports
cURL 52/408 failures against archive 605fbbb3d7a768acc56fa91d845181b0;
loopback status requests still return HTTP 200. The host downloads that
73,418,901-byte archive in 16.236025 s. A direct ARM64 LinuxHost HTTP probe
verifies the first MiB against FNV 5a46158b7df281c9 but takes 15.183365 s.
Invalidating cached native socket readiness after transfers does not improve
this probe and is reverted. Raw guest TCP throughput needs investigation;
these results do not isolate the responsible layer.

System-at-client87.img retains a volume-flushed, paused-VM snapshot (not a
clean application checkpoint). Cancel is acknowledged and the agent logs
shutdown, but does not exit. System-after-cancel87.img retains the stopped
image. After reboot and removal of only the agent CASC cache, LinuxHost-futex
with --no-profile reaches BLZBNTBTS0000005C: Agent.9852 logs its arguments but
never opens its HTTP listener. Independent captures repeatedly find its main
thread in ntdll's exception unwinder, looking up FEX JIT address 3fffdf9b0130.
The preceding native fault is a store in FEX's DelayedDisownBuffer at
3fffffada9e0, FAR 3fff10070370. The addressed pool record is readable in a
later CPU-0 debugger capture; this alone does not prove a FEX allocator bug.
Runtime DLLs are copied and hashed in w-linux-launch. A comparison reboot
uses the original LinuxHost-unlink controller on the same current disk to
check the recent controller optimizations before choosing a fix. Client
installation and opening remain unverified.

The original controller comparison also displays BLZBNTBTS0000005C, but
its agent subsequently finishes initialization and shuts down without clients;
this is not the same exception-unwind hang. The only early agent warning is
an absent product.db.new. No kernel fault-resume denial is caught during the
four-minute hardware-breakpoint observation. The FEX fault remains unresolved.

A QEMU packet capture identifies a separate native TCP defect: when the peer
does not negotiate scaling, the first post-SYN receive window is 328 bytes
instead of 65,535, then closes. tcp_input incorrectly records the entire
131,400-byte receive buffer as already advertised in its SYN. Bound that
initial advertised amount to TCP_MAXWIN; the following ACK can expand it using
the negotiated scale. An isolated tcp_input rebuild matches the SDK object
byte-for-byte before editing; the baseline linked ELF is semantically equal
to the installed AROSTCP. The candidate advertises 65,535 in the guest capture.

The TCP fix alone exposes LinuxHost's missed readiness notifications in an
otherwise idle controller: a socket can drain and refill between two identical
net_tick samples, leaving ppoll asleep until its deadline. Record interests
whenever a readiness query or socket operation sees not-ready; a subsequent
tick satisfies the interest even if its cached sample has not changed. Include
connect, accept, send and receive. LinuxHost-interest with --no-profile verifies
the same CDN MiB/FNV in 0.422568 s and 0.222833 s, versus 15.183365 s and
36.810264 s in earlier diagnostics. This is a transfer measurement, not full
Battle.net startup time. The local tcp-readiness regression verifies every byte
and EOF in 0.341758 s alongside Wine startup. The actual installer is relaunched
with both network fixes, retaining the client cache; opening remains pending.

The local TCP fixture also passes on the preceding controller in 0.664298 s;
that run does not reproduce the missed-wake race. The CDN transfer and packet
captures provide the observed stall and recovery evidence. The network-fixed
installer still times out starting its agent: the agent ultimately answers
GET /agent with state 1007 after setup has become inactive, then shuts down.

Kernel core 82ee98bfd5 conditionally enables SCTLR_EL1.nAA when MMFR2.AT
identifies LSE2. Independent registers originally show nAA clear on both CPUs;
an LDAR/STLR probe across 16-byte boundaries takes two signals. Direct GDB
system-register writes are ignored by this HVF path. Executing the kernel's
existing MSR/ISB instructions under the debugger, restoring PC and x8 afterward,
sets the bit on CPU 0 and the same probe completes without a signal and with
correct bytes. No guest code is patched for that experiment.

The isolated api36k build proves baseline ELF equivalence. The first bundle
staging attempt refuses to overwrite an existing generation receipt and does
not stage the kernel; its old-kernel probe correctly still fails. A fresh
BOOT-api36k.ID is then created and installed with the matching verified bundle
while the VM is stopped. After the actual candidate boot, both CPUs report
SCTLR_EL1=0x34d499cd and the maintained unaligned-acquire test passes, exit zero.
Exact inputs and results are in kernel-api36k-qualification.json. The actual
installer is relaunched as bnet-naa with LinuxHost-interest, --no-profile and
the same cached client files. This is not yet application acceptance.

## 2026-11-06 — Linux shared-file initialization and controller teardown

A disposable clone of `Build/w-linux-profile` at
`Build/w-linux-casc-diag` reproduces lost mapped contents with the actual
LinuxHost controller. `tests/linux/shared-file.c` writes a nonzero pattern,
maps the disk file with MAP_SHARED, checks initial bytes in read-only and
read-write views, modifies the writable view, syncs/unmaps and independently
reopens the file. The inherited controller returns zero instead of the first
byte 19 and exits 5. Registering the mapping only after initialization and
protection succeeds makes both cases pass with exit 0. Previously fs_read's
shared-view overlay copied the new view's zero pages over its own disk input.
The inherited tracking of read-only views on writable descriptors is retained.

The same probe exposed a separate controller teardown fault: the watchdog
continued executing after the controller's text was unloaded. The trap PC maps
to watchdog; an atomic stop flag and pthread_join before main returns remove
the observed post-exit trap. These are focused AROS/HVF diagnostic results,
not coherent product qualification.

The official Battle.net setup is being retested in the isolated profile with
api36h, 4096 MiB and two virtual CPUs. At 25%, independent single-breakpoint
captures show Agent.9852/Agent.exe writes advancing from offset 0x398ac8 to
0x3e7f70. This is real installation activity beyond the initial CASC failure,
and setup subsequently reaches 45% (screen and UI automation journal agree).
This does not yet prove completion. Exact controller/probe hashes and logs live
in `Build/w-linux-casc-diag/diagnosis.json` and its sibling artifacts. The
reference disk and other pending source/document changes are untouched.


Performance follow-up uses api36i, built from aros-core `a71725bdbc`:
recent mapping lookup caching with retirement invalidation, and direct lookup
of the restricted region owning an arena mapping. The mapping and virtual
host suites pass; restricted-space mutation fixtures were updated for the
existing 8 GiB low window and all controls pass. LinuxHost's sorted region
list now finds the highest suitable mmap gap in one pass instead of rescanning
it for each occupied range. The guest mmap-layout probe passes before and
after, checking descending placement, holes, oversized gaps and neighbor data.

The same io-memory-bench executable on the isolated AROS/HVF guest reports
5000 clock calls with 2048 mappings in 5.222601 s before versus 0.095460 s
with the kernel and allocator changes. With no extra mappings: 0.283418 s
versus 0.087518 s. Verified 8 MiB file write/read: 0.521894/0.233995 s versus
0.183943/0.065643 s. These single-run mechanism timings are not whole-installer
speedups. Shared-file persistence also passes on api36i. Per-syscall retry
timing was added to distinguish pending-call polling from fresh dispatch.
Wine still spends time waiting for services (including RpcSs); observed fork
copies in the optimized setup launch take tens to hundreds of milliseconds.

Setup now stops at 45% with BLZBNTBTS00000011 (digital signature). The extracted
Agent.exe matches the prior reference byte for byte. The embedded Blizzard
certificate validates against the guest root bundle. The ARM64 Wine
probe successfully queries the signature and builds its chain on both
Agent.exe and Agent.9852/Agent.exe; the x86 probe fails CryptQueryObject with
0x80092009. WinVerifyTrust returns success in both architectures. A trace of the actual installer also
returns success from WinVerifyTrust. Disassembly localizes setup error 5 to
its subsequent signer-extraction helper, before the organization-name
comparison. The actual crypt32 trace fails loading the GetSignedDataMsg SIP provider for
GUID c689aab8-8e78-11d0-8c47-00c04fc295ee. The prefix registry has this provider
in the native view but lacks it in Wow6432Node. The stock command `C:\windows\syswow64\regsvr32.exe /s
C:\windows\syswow64\wintrust.dll` succeeds. Afterwards the exact x86 probe
queries both Agent files, reads organization `Blizzard Entertainment, Inc.`,
builds chains with trust-error zero and gets WinVerifyTrust zero. This repairs
registration; no signature bypass is applied. The installer journal subsequently reaches STATE_START_AGENT, with the agent
reported up to date and no signature error.
The probe's chain-error output is stale GetLastError after successful chain
creation, not the chain trust status. `tools/build-signature-check.py --out
<fresh-directory>` builds both architectures; diagnostic exit zero alone is
not a verification result.


The next blocker is now reproduced on a fresh api36i boot: the agent-launch
fork fails committing a child page. Separate operation results show
`read=1 commit=0 write=0` at 0x3ffe70b86000 in region
0x3ffe70801000+0x3ff000 (state 0x83). The independent kernel serial log reports
`code page arena allocation unavailable: requested=1 used=259469
capacity=259469 largest_free_run=0 pages`. This is exhaustion, not
fragmentation or a bad parent read. Native Avail in the preceding run still
reported about 1.85 GB free in Exec's separate pool. Adding guest RAM alone
cannot lift the compiled 1 GiB page-arena cap in
aros-core/arch/aarch64-apple/include/aros/apple/page_arena.h; stage two currently
assigns half of its reserved memory to that arena. Raising it requires matching
loader reservation, stage-two and kernel allocator builds, or implementing
copy-on-write so fork does not duplicate all private committed pages.

The first repaired setup remains visually at 5% because it skips the cached
update and stalls in STATE_START_AGENT. Its cancellation also waits. This is
not a recurrence of the CASC or signature errors. The diagnostic VM was stopped
after saving controller, console and serial evidence. The repaired x86 registry
was extracted and its SIP registration confirmed on disk. Original profile and
reference disk remain unchanged. Latest artifacts: `setup-after-repair.log`,
`system-after-repair.reg`, `fork-host-final.log`, `bnet-fork-final.log`, and
`diagnosis.json` in Build/w-linux-casc-diag. The fork diagnostic controller SHA256
is 9765b78d587e011f967fc9b53fb3252b64bc79cdf7ed3955c4bdad19c685d456.


## 2026-11-05 — Wine's unmodified Linux side under a Linux personality

Direction change approved by John: instead of reimplementing NT services one
call at a time behind a packet protocol, Wine 11.0 is built unmodified as an
aarch64-linux-musl program (unix side, wineserver, PE DLLs for aarch64 and
i386) and runs in restricted domains under LinuxHost (src/linux), a native
controller that serves Linux system calls: ELF exec with the musl
interpreter, mmap over domain reservations with demand commit, shared memory
files backed by kernel shared objects (page-offset views), fork, vfork, exec,
wait, futexes, pipes, AF_UNIX with descriptor passing, epoll, poll, signals,
and a /tmp, /dev, /proc namespace over WORK. musl carries its system calls
over the domain mailbox (third_party/musl). The only Wine change is an AROS
display driver in win32u (wine-aros/patches-linux).

Kernel additions on aros-core: owner copies into a domain (API 36), a
contiguous low window to 8 GiB, a high window from 20 GiB and a wide window
from 1 TiB to 64 TiB, page-offset shared views, and validation of stale
restricted execution records instead of a halt.

Verified in QEMU (4096 MiB, HVF, two CPUs): the Linux smoke test (threads,
fork, posix_spawn, pipes, SCM_RIGHTS, shared memory across processes, memfd,
SIGSEGV handler, unix sockets) passes; wine --version runs; wineboot starts
wineserver, services, winedevice, plugplay and explorer, and the shared
session works. Prefix creation and cmd output are in progress.

Found on the way: both CPUs writing the kernel debug console stall it
(LinuxHost logs to WORK files); a DOS context task can carry a stale
restricted execution record on SMP (now cleared and counted). Codex's runs
never met either because everything was pinned to CPU 0.

## 2026-11-05 — CEF image admission and software OpenGL exploration

The actual unchanged Battle.net client publishes the complete167264256-byte CEF
image under the larger QEMU arena, then Wine opengl32 fails Unixlib attachment
c0000135. This is image materialization, not a working browser. The independent
unwind capture finds repeated RtlEnterCriticalSection calls with a free dynamic
unwind lock; no held-lock diagnosis is established. Debugger-directed Windows
termination is explicitly recorded as forced, not normal application shutdown.

An unchanged Windows Mesa24.3.4 x86 software OpenGL stack is delivered with guest
CRC32 readback and frozen release/DLL hashes. The next genuine client runs in the
same VM with D4Mac's in-process GPU/SwiftShader arguments and software Mesa driver
selection. The7.5MiB controller update takes2.318s; no disk rebuild/reboot. Source
worktrees for four older, clean, ancestral task branches are removed after open
consumer checks, recovering host disk space. No references are removed.

Compilation-only delivery excludes unrelated packaged-image tool fingerprints;
normal image qualification keeps its existing checks. The fixture's global atom
count criterion is latched until after cleanup, with the same final rejection.
Current Mesa/application acceptance remains pending. See
[CEF evidence](docs/desktop/bnet-cef-loading.json) and the live handover.

## 2026-11-05 — Persistent client iteration and VM memory diagnosis

The native WineDev transport installs files into the existing locked QEMU guest,
verifies CRC32 by actual guest reread, and submits asynchronous launch scripts.
A warmed7.5MiB controller transfer takes2.657s; command submission0.006s is not
application startup. Build-only controller delivery avoids disk/SDK reconstruction.

Actual Battle.net17986 loading exposed missing API-set packaging and an image
window smaller than its Qt/CEF dependency graph. The genuine apisetschema DLL,
Wine patches175–177 and controller changes admit larger PE images, use tracked
low allocation gaps, marshal actual atom names, and release copied image buffers
after publication. The standard signer probe remains distinct from client trust.

The4096MiB VM first failed domain creation: independent debugger inspection traced
private DATA4GiB into inherited RAM block mappings. Core70c93d82ff prepares
private aliases. Actual client then reached CEF and displayed its real DLL error:
the W^X arena was full at63251pages despite3.46GB free native memory. This was
not exhausted host RAM. Core656ffb9f1c allows a1GiB VM arena and moves private
control/thread slots to128..132GiB; VMfef59c9 admits2GiB loader reservations.
Only affected kernel/stage2/EFI components were rebuilt. Same installed disk,
4096MiB physical RAM, current high-stack actual client execution under QEMU.
CEF/main UI/login/browser/HTTPS acceptance is pending; no M1 activity or push.
Detailed live continuation and receipts are in the Git history of the handover notes.

## 2026-11-05 — Standard PE SIP factory metadata

Schema2 prefix manifests admit bounded typed defaults only inside explicitly
owned Software keys. Native bootstrap provisions the actual REG_SZ/DWORD data
through existing registry helpers before guest entry. Four HOST admission
controls reject outside ownership, duplicates, integer overflow and booleans.
The local profile carries ten standard Wine PE SIP values, mapping five functions
for GUID C689AAB8-8E78-11D0-8C47-00C04FC295EE to WINTRUST.DLL. No cryptographic
implementation or trust decision is changed.

The unchanged Battle.net launcher now reads the10448-byte embedded signed-data
block instead of stopping after its four-byte magic read. Its captured1024-byte
prefix matches the source DLL at the actual PE certificate-directory offset.
[Evidence](docs/desktop/pe-sip-profile-evidence.json) separates this real read
progress from unproven parsing/verification, usable client UI, HTTPS and M1.
The subsequent full client still displays its required-DLL error modal. A real
x86 CryptSIPLoad call succeeds with these defaults; CryptQueryObject fails with
0x80092009 on the unchanged signed DLL. The first diagnostic accidentally omitted
the prefix argument and is retained as a missing-profile control; its SIP failure
does not describe the configured client. No signature/trust success is claimed.

Adding the genuine Wine rsaenh.dll and its original Type24 / Image Path defaults
makes the SAME x86 probe pass CryptQueryObject, signer-info extraction, certificate
lookup and name extraction: Blizzard Entertainment, Inc. Runtime exit0, exact30
stdout bytes and zero pending/pages. These operations do not establish trusted
signature verification. The actual client now loads its main DLL, Qt and CEF,
then still displays the required-DLL modal. Its static imports reveal missing
packaged system DLLs; those are being built as a batch before the next client run.
No signature checks, application binaries, FEX or crypto implementation modified.

## 2026-11-05 — Real public FindFirstFile and sustained client observation

[Public x86 FindFirstFile/Ex, FindNextFile and FindClose](docs/desktop/find-first-evidence.json)
pass through Wine/FEX under QEMU: actual file/directory metadata, independent
restart, EOF, missing parent, unsupported non-star filter,59 exact stdout bytes,
exit0 and zero pending/pages. Queue174 and the native record layout pass HOST
sanitizers, pinned Windows layout/AROS object checks and full174-patch isolated
index replay. The two discarded fixture/contract errors remain recorded.

A direct client observation reached NtCreateUserProcess. Exact independent
parameter capture identifies explorer.exe /desktop from Wine's desktop initializer;
upstream explicitly tolerates its failure and retries native roots. The capture
does not establish a Battle.net child process or a new desktop defect. No desktop
or fake-process workaround was added. An extended actual-client profile records
periodic debugger/module/frame observations beyond that normal fallback. No
usable Battle.net UI/HTTPS/login or M1 result is established.

The sustained profile captures a genuine launcher error dialog: required DLL
could not be found (artifacts/w-bnet-client-sustained/application-2.png). A full
Native file-open trace records fifteen application-scope calls and establishes
that Battle.net.17986/battle.net.dll actually opens successfully, handle0x33c,
size28882640. Optional JSON/activation-manifest refusals are not established as
the cause. A focused read/caller trace follows that successful file lease; no
speculative read-mode or desktop patch was added.

## 2026-11-05 — Actual directory creation and installed-client acquisition

Queue173 and the native CreateDir provider pass real ARM64/x86 directory creation,
collisions, missing parents, file preservation, enumeration and owned-handle
cleanup:73 exact stdout bytes, exit0, zero pending/pages. Full173-patch isolated
index replay matches93d6bdb0. The actual installer independently creates its cache
hierarchy, then rejects a non-NULL security descriptor for ProgramData/Battle.net.
See [directory evidence](docs/desktop/directory-create-evidence.json).

John confirmed no installed D4Mac prefix is available. MichaelLod/D4Mac v0.4.4's
Wine11 runtime initialized an isolated macOS prefix, installed the x86 VC++ runtime
and the official Battle.net client17986 (364 public payload files,803046110bytes).
No credentials were entered. The bootstrapper exits0 and its log records client
handoff; this is macOS acquisition only, never AROS login evidence. Provenance,
client hashes and installer logs are under ../Build/w-bnet-d4mac-host. Temporary
host runtime files were retired after prefix-specific wineserver shutdown, with
hash receipts; public client payload and diagnostics remain.

The first direct AROS client profile did not boot: application plus Wine files
filled1GiB WORK during staging. Enlarged FAT16 support and a properly regenerated
mount configuration prepare a2GiB workload; QEMU boots this candidate and the actual installed launcher opens its application
directory. Independent Native NtQueryDirectoryFile captures expose class63 and
a non-NULL search mask, both beyond the earlier raw-enumeration gates. Pinned
Wine FindFirstFileExW has no class1/3 fallback. See
[client diagnosis](docs/desktop/bnet-installed-client-diagnosis.json). The mask
content and real client operation require separate follow-up. No publication or
M1 access.

## 2026-11-05 — Owned process hard-error mode

The actual installer independently calls NtSetInformationProcess class12,
current process, ULONG value1. Queue172 implements genuine owned query/set state,
default0 as pinned Wine, with copied guest input, exact lengths and invalid-call
preservation. Real Windows ARM64 and x86 GetErrorMode/SetErrorMode probes pass:
initial/change/previous/refusal/restore,61 exact stdout bytes, exit0 and no
pending/pages. HOST independent-process/malformed-request sanitizers, AROS object,
ARM64 dispatch assembly and image-query regression pass. Full172-patch isolated
index replay matches the tested source tree. Evidence belongs to
wincompat-aros/docs/desktop/process-error-mode-evidence.json and the linked
real installer input capture. No kernel/FEX edit, publication or M1 access.
Actual installer file creation/security and browser/HTTPS/login remain separate.

## 2026-11-05 — Windows folder profile and empty registry classes

Queue171 normalizes zero-length NtCreateKey class descriptors before copied
name fragmentation. Genuine Windows ARM64/x86 RegCreateKeyExW(NULL) and A(empty)
create/reopen, refuse nonempty classes without key creation and close all public
handles:62 exact stdout bytes, exit0, no pending/pages. HOST registry/metadata
regressions and full171-patch isolated-index replay pass. Evidence:
wincompat-aros/docs/desktop/empty-registry-class-evidence.json.

The genuine x86 folder probe passes with53 exact bytes, exit0 and complete
cleanup. Same-PE controls isolate empty environment, class marshalling, owned
ProfileList metadata and WINEUSERNAME. Wine GetUserNameW uses WINEUSERNAME;
Shell32 user-profile expansion does not check a failed getter before using its
buffer. The explicit local profile stages Windows base directories and owns
Software ProfileList only; no Battle.net directory or API result is synthesized.
The partial2-class cache is observed then destroyed; standard W-CON's full-cache
assertion is preserved. Evidence:
wincompat-aros/docs/desktop/windows-folder-profile-evidence.json.

NtDeleteKey is separately unsupported; the class gate closes handles and retains
ordinary volatile metadata until profile destruction. The actual installer
valid-path/security rerun, persistent/shared registry, HTTPS/browser/login and
native M1 execution remain separate. All integration is local; no publication.

## 2026-11-05 — Real fonts and DOS64 directory metadata

Queue167..170 and native WineProcess enumerate the real font directory, transport
64-bit metadata and initialize Native RTL translations in the WoW64 GUI adapter.
Genuine Windows x86 GDI font and NT directory probes pass under unmodified FEX;
both ARM64 variants also pass. All four diagnostic profiles independently verify
stdout, exit0 and no pending/retained pages. Evidence belongs to
wincompat-aros/docs/desktop/wow64-gdi-font-evidence.json and
wincompat-aros/docs/desktop/directory-enumeration-evidence.json.

HOST sanitizer stream/lifetime/metadata and file/read/create/write/output checks
pass; the file backend compiles for AROS. Full170-patch isolated-index replay
matches the tested source tree. The native DOS64 library is demand-loaded from
LIBS; adding it as a boot resident was correctly refused by the strict resident
count. Core/boot checks and FEX are unchanged. A future coherent package must
include dos64.library; these mixed-component runs are not coherent qualification.
The first direct console run had a wrong GUI cache expectation, resolved by an
explicit verified absent-cache profile. The output regression tool's stale
marker count is corrected. The lot is integrated locally; nothing is published.
Real Battle.net installer, HTTPS/browser and native M1 acceptance remain separate.

## 2026-11-05 — Real Windows x86 window and thread timers

Queue164/f4073287 owns real monotonic timer deadlines and QS_TIMER/event wakes,
periodic coalescing, filtered/non-consuming retrieval, replacement, allocated
thread timer IDs, cancellation and window/thread teardown. The coordinator
polls actual due state; no fabricated periodic message stream is used.
HOST sanitizer suite12 groups/layout checks pass; full164 replay matches tree
e366efd7471e24e2332c11e127357afeaae9a426. Actual Windows x86 SetTimer/GetMessage/
KillTimer passes QEMU through unmodified FEX for both window and thread timers:
53 stdout bytes independently reread, exit0, zero pages/services/timers, clean
window/class teardown. This is a component diagnostic; Battle.net and native
hardware remain separate. Evidence: wincompat-aros/docs/desktop/window-timer-evidence.json.
Earlier probe profiles omitted GUI classes; their create_class203 refusals were
configuration failures, not missing-module proof. Native last-error propagation
in the PE-mode WoW64 GUI path needs separate follow-up.

## 2026-11-05 — Owned query-only process token handles

Actual installer worker capture identifies NtOpenProcessToken0xb5, process=-1,
TOKEN_QUERY8. Queue163/e6c554dd binds owned token handles to the common table;
rights, failure rollback, duplicate/close and stale identity are enforced.
The x86 Windows probe passes through unmodified FEX: short TokenUser length,
exact SID, refused adjustment rights, query denied on zero-right handle, close
and stale refusal;58 stdout bytes independently reread, exit0, zero resources.
HOST sanitizer/layout controls and full163-patch replay pass, tree
b7fa35582e504d9e3f4e43a06fb47f6d2c30b4ae. QEMU component diagnostic only.
Other token information classes and actual Battle.net/browser/HTTPS/M1 remain
unqualified. See wincompat-aros/docs/desktop/token-handle-evidence.json.

## 2026-11-05 — Real Windows x86 worker lifecycle

Queue161/162 (backend254bfde1) admits observed WoW64 thread masks, owns low
TEB64/TEB32/CPU snapshots and guarded low stacks, and transports bounded copied
thread-alert arrays to real retained alert events. Independent dispatcher
captures identify the actual creation and alert requests before implementation.
The actual x86 file/two-worker/event/resume/wait/join diagnostic passes through
unmodified FEX:66 stdout bytes independently reread, exit0, zero resources.
ARM64 CPU/exception/file regression passes:10 joined workers,105 stdout bytes,
zero pending services/pages. Both are QEMU component diagnostics.
All162 patches replay to dab9de667e51e1a2c0847ae0c3f81f875ca95e4c.
HOST parser/TEB-layout/bounded-VM/alert-fragment sanitizer controls pass.
Mixed-bitness child processes, browser, HTTPS and native M1 remain unqualified.
Evidence: wincompat-aros/docs/desktop/wow64-thread-evidence.json.

## Windows x86 named-event mechanism and installer advancement

The real installer advances beyond corrected absent CRT inheritance and holds
on NtOpenEvent. Independent dispatcher capture records a140-byte Local once
flag. The controller-local named-event provider passes actual public Windows
x86 open/create/OPENIF, fragmented names, Local alias, rights, reset, waits,
last-handle retirement and independent recreation. Exact81-byte stdout is
independently reread; exit0 and no retained event/name/page/service resources.
[Evidence](docs/desktop/named-events-evidence.json). Queue160 replay and HOST
unnamed/named event/wait/thread gates pass. ARM6410-worker CPU/exception/console regression is also terminal
DIAGNOSTIC_PASS,105 stdout bytes and clean exit. W-OBJ records the shared
broker and cross-type event/mutant naming gap. No Battle.net login/HTTPS/M1 claim.
All changes remain local under John's publication hold.

## Windows x86 IPv4 resolver execution

The public Winsock diagnostic passes under two-CPU QEMU: WSAStartup, actual
native hostname, example.com getaddrinfo/gethostbyname, numeric IPv4, freeaddrinfo,
WSACleanup, independently reread stdout and clean exit. The native controller
and networking use CPU0 affinity. No AFD sockets/TCP/HTTPS or M1 claim.
[Evidence](docs/desktop/winsock-dns-evidence.json). Sanitized HOST serialization
and both Windows ABI layout checks pass; Wine queue158 replays exactly.
The public refusal/recovery workload also passes: short hostname buffer,
numeric IPv6/invalid address/oversized name refusal, subsequent valid lookup,
independent stdout and zero-resource exit. Nonnumeric Wine FQDN fallback needs
its own Windows computer-name configuration. The installer CRT inheritance
failure is independently diagnosed; corrected application execution is pending.
All changes remain local under John's publication hold.

## 2026-11-05 — Native BSP DHCP/DNS on the selected SMP QEMU core

`artifacts/w-bnet-native-network` passes in18.2s: native socket library,
DHCP address and real example.com DNS through DHCP-provided nameservers,
normal observer return/reap and the existing two-CPU Exec gate. The exact
maintained VM network probe and builder match the product's424e06d4 tools pin.
Generic core SMP-Run confines the stack and observer to CPU0. The base image
is unchanged; disposable profile configuration starts its existing AROSTCP and
services. This is separate networking diagnostic qualification, not a change
to the maintained packager's SMP/network exclusion or a claim of unpinned SMP.
No Windows socket/HTTPS/M1 result. [Evidence](docs/desktop/network-native-evidence.json).

## 2026-11-05 — Typed certificate helper qualifies actual x86 transfer

The optional provider passes `w-bnet-root-transfer-desktop-retry`:118 roots,
127103 bytes, crc32=315475cc, explicit short-buffer/PFX-error/revocation controls,
exit0 and zero pending/retained resources. Independent mtools reread of the
Windows-created file exactly matches Python PEM decoding. The unchanged PE
with117 roots fails with the expected exit90. The first profile failed desktop
admission before Wine; its independent stopped CPU/stack capture is retained.
A fresh identical-input profile passes; no kernel patch or weakened gate.
Wine queue157 replays exactly to development tree4d9a4931083a365b1145115bdcf11987a8d11e03.
[Certificate evidence](docs/desktop/certificate-bundle-evidence.json).
Actual Battle.net `w-bnet-installer-cert-helper` now calls the real crypt32
provider's attach, then fails DLL initialization at WS2_32's missing helper
(query module329f0000/class1001). No UI or network claim. AROSTCP and native
resolver APIs are already present in the selected SDK; POSIX netdb wrappers
are commented out, so use the existing native socket provider rather than
introducing another POSIX implementation. All publication remains on hold.

## 2026-11-05 — Battle.net reaches its crypto host-helper boundary

The unchanged official installer with its62 compiled I386 dependencies loads
its system DLLs but terminates with c0000142 before UI. The independent debugger
in `artifacts/w-bnet-unix-helper-debug/call-stacks.json` captures native
NtQueryVirtualMemory class1001 for mapped bcrypt32120000 and crypt3231450000;
crypt32 DllMain requires the missing Wine host helper. No loader bypass or trust
verification change. Certificate snapshots are prepared as original MIT code:
118 public roots from the pinned Mozilla/curl export match an independent
Python decoder under sanitizers. Failure-atomic malformed suffix and capacity
controls pass. This is data preparation, not cryptographic validation.
[Certificate evidence](docs/desktop/certificate-bundle-evidence.json).
The roadmap separates host helpers and networking from thread-local-storage
fixtures. No M1 runtime or Battle.net login claim. All changes remain local.

## 2026-11-05 — Native ARM64 regression and complete static x86 DLL set

`artifacts/w-bnet-arm64-regression` returns DIAGNOSTIC_PASS against Wine155
and the complete pinned NLS tables: actual ARM64 exception/CPU/file workload,
ten joined Windows workers,105 verified stdout bytes, exit0 and zero retained
pages. The x86 bootstrap also initializes GS to Wine's documented0x2b value.
The installer I386 PE dependency closure builds62 modules (76115968bytes),
including all17 direct installer imports; .drv modules are admitted with the
same strict I386 PE header check. Dynamic browser modules, Unix helpers and
network services are not supplied merely by building those files.

## 2026-11-05 — First minimal Windows x86 application completes under QEMU

`artifacts/w-bnet-wow-stack-entry` returns DIAGNOSTIC_PASS on corebe6ff43dc6,
restricted API35, Wine backendff0b4fec and unmodified FEXd321f49. The I386 PE
writes34 bytes of its own stdout, independently reread by WineRun, and exits0
with zero retained pages. No worker threads in this probe. Actual x86 execution
is separate from earlier PE/FEX compilation and HOST admission evidence.
The exception debugger pinpointed I386 RtlUserThreadStart writing ESP+8 into its
top guard; matching Wine's StackBase-16 initial ABI fixes that failure. NLS data
is mapped low; actual sort/normalization tables and owned NtTestAlert checks
complete initialization. Full155-patch replay matches the development tree.
The cohort uses declared component deltas; no coherent distribution or native
M1 claim. Battle.net UI, network encryption/DNS, child processes and broader
x86 thread behavior remain unqualified. [Evidence](docs/desktop/wow64-groundwork-evidence.json).

## 2026-11-05 — WoW64 loader reaches x86 system DLLs

The official Battle.net installer is I386/PE32. Built the unmodified pinned FEX
WoW64 module and32 Wine I386 DLLs; added PE32 admission, bootstrap CPU/TEB/PEB,
SysWOW64 staging and a low image arena in wincompat. Wine queue147–153 supplies
32-bit process metadata, bounded allocation, current x86 context groups and
image-map ZeroBits validation. Full153-patch replay matches the development tree;
focused HOST sanitizer/layout checks pass. QEMU executes the translated loader
and maps x86 kernel32/kernelbase. The minimal x86 program then terminates with
c0000005 before its expected stdout; a debugger follow-up is in progress.
No completed x86 application, Battle.net window, HTTPS/login or native M1 runtime
is qualified. [Groundwork receipts](docs/desktop/wow64-groundwork-evidence.json).
The M1 proxy identity was observed with the native target tool; no boot or install.
All changes stay local under John's publication hold. Identical lavapipe files
in terminal profiles were deduplicated with paths/hashes preserved, recovering
about12GiB; the manifest is Build/w-bnet-night/immutable-lavapipe-dedup.json.

## 2026-11-05 — Promote the qualified graphics merge to core main

Core main was fast-forwarded and pushed to be6ff43dc6 after a fresh complete
SDK build and fourteen positive QEMU gates. ARM64 and FEX x64 Windows D3D12
windows each match all4096 pixels in an actual QMP framebuffer capture. Both
close with18 joined threads, zero pending work and zero retained pages. The
unchanged Windows program fails against the62-diagonal reference with exactly
144 mismatches. [Evidence](docs/desktop/gfx-main-evidence.json) keeps every
receipt and the separate historical sync cohort. One FEX CPU boot stopped in
EDK2 before AROS; registers/stack/instructions are retained and a single fresh
profile retry passes. Windows runs are component diagnostics with a kernel
override whose baseline ELF equivalence was checked.

John's AFS+3e677b2 passes the development packet matrix and handler shell cross
compilation with the rebuilt SDK. Core stat/List use the full-width metadata;
Hosted and exFAT implement MorphOS pointer seek/resize packets. Sanitizer checks
exercise the actual packet bodies and >4GiB sparse host IO, including null,
unaligned and aliased pointers; unported controls fail. Mounted AFS+ runtime,
full Rust handler qualification, private AGX/M1 and DXVK D3D11 are separate.
The existing Hosted OS4 scalar-seek result and Shell GL-context lifetime issues
are recorded in the sync kit. Product pins and installed hardware were retained.

The first clipboard preparation attempt passed a directory as the compiler;
its failure receipt was retained and the corrected invocation used bin/clang.
Unused downloaded LLVM/Clang test trees were removed after the completed build,
with manifests, to free space; accepted binaries and project sources remain.

## 2026-11-05 — Prepare the graphics main integration review

John authorized advancing core main and confirmed AFS+ main contains the new
DOS64 packet translator. The candidate integrates fed9e79be2, both main policy
commits and upstream6fabae71cb. Corebe6ff43 reconciles stat/lstat, List, exFAT and
Hosted pointer packets; HOST metadata mutations and source-body packet checks
pass, with unported controls failing. AFS+3e677b2 passes its development matrix
against the merged headers. The full source-bound SDK is building separately.
Runtime qualification and main promotion follow that build.

The native gate follows OOP driver admission, requires the chosen adapter's exact
prefix and zero leak, and removes the obsolete Vulkan.default command. The
window comparison offers an explicit62-diagonal negative reference while the
Windows PE remains unchanged. A read-only QMP observer captures the actual
framebuffer and checks all4096 triangle pixels. The selected Windows stack is
retained; two obsolete Windows build copies are retired with source diffs/logs
under Build/w-gfx-main-review/retired-windows-builds. Core/native product pins
and the M1 are unchanged by this preparation.

## 2026-11-02 — FEX ARM64EC as the JIT translator: first contact

Box64EC builds only its interpreter for ARM64EC and upstream has no dynarec
work there, so the performance path is FEX, whose ARM64EC JIT is the one
Wine distributions use. The unmodified `libarm64ecfex.dll` builds with the
pinned LLVM-MinGW (`Build/w-fex-arm64ec-build`, generic tuning) and the
controller now registers either translator (`--x64-translator`). FEX's
contribution rules forbid AI-written code; it is used unmodified and nothing
is contributed.

Three gaps were fixed on the way. MEM_TOP_DOWN was refused, so FEX's
rpmalloc wrote through a null heap (Wine patch 0127 places top-down
reservations). FEX reserves a 512 MiB code buffer, larger than the 256 MiB
ARM64EC window, which now spans the free 4 GiB below the bootstrap code.
FEX reads the CPU's identification registers from the CentralProcessor
"CP" registry values, as on Windows ARM64; the kernel exposes them
(AROS_APPLE_KATTR_CPU_ID_REGISTERS), Wine patch 0128 provisions REG_QWORD
and the controller publishes them per processor. `tools/inspect-exceptions.py`
records the first delivered exceptions through the debugger and located each
fault in FEX by symbol.

FEX now stops at NtAllocateVirtualMemoryEx for its JIT buffer with
PAGE_EXECUTE_READWRITE. Restricted domains enforce W^X and the generic
mapping engine refuses the JIT class there by design. Extending D-135's JIT
pages to restricted domains is a kernel decision for John. All previous
consoles and the restricted proof chain pass with these changes.
[Exploration](docs/desktop/fex-exploration-evidence.json).

## 2026-11-02 — W-CPU: x87, memory ordering, thread alerts and a stacking race

The W-CPU fixture now also runs x87 code (division, square root, rounding
control, FPREM, FYL2X, FLDPI, FCOMI and the default control word) and
100000 message-passing rounds: plain stores and loads on x64, which must
respect x86 TSO under the interpreter on a weakly ordered host, and
acquire/release on ARM64. Ten Windows threads are joined.

The x64 run first stopped on NtWaitForAlertByThreadId, which Wine uses for
contended critical sections, SRW locks, condition variables and
WaitOnAddress. Each Windows thread now owns an auto-reset alert event,
guarded against guest close, published at TEB+0x4110 and waited on through
the ordinary wait coordinator; NtAlertThreadByThreadId sets it in the
controller (Wine patch 0125). Then x87 division returned single-precision
results: Wine's ARM64-to-x64 context conversion zeroed the x87 control word,
so after the earlier exception tests Box64EC ran with precision control 0.
Wine patch 0126 uses the Windows default 0x27f there, as capture_context does.
The hybrid DLLs are rebuilt in `Build/w-cpu-wine-ec`; the EC graph HOST gate
produces the matching reference image for the startup observer. The final
x64 line reads `cpu=1 order=1 x87=1 simd=0x1fff`.

The GUI demo regression exposed a race that predates these changes: the
accepted base passed two of four runs. Wine never asks for a raise during
the scripted session, so the native stack followed whichever process showed
its window last, which only matters once beta is enlarged over alpha.
Windows raises the window the user activates; Intuition only activates. The
native input bridge now brings an activated, shown Wine top-level to the
front. The demo then passed three of three, and the accepted native focus
profile still passes. Depth requests are logged as `[WGUIDEPTH]`.
[Evidence](docs/desktop/cpu-evidence.json).

## 2026-11-01 — W-CPU core: one x64 program checks the CPU contract

The console fixture gains a W-CPU workload (`build-wcon-probe.py --cpu`):
four threads contend on fetch-add, a CAS spinlock guarding plain data, a
64-bit add and a 16-byte CAS pair; generated code is written, made
executable, flushed, run, rewritten and run again under W^X; ntdll's qsort
calls back into the program; every SIMD and bit-manipulation extension that
CPUID and XCR0 advertise runs against known values; 64-bit rotates use counts
above and below 32; two threads check their own vector state against scalar
sums. The same source builds for ARM64 as a control.

It found three gaps. NtFlushInstructionCache was not served: the controller
now answers it for the current process, since code only becomes executable
through a W^X transition whose kernel publication cleans and invalidates the
caches. ARM64 ProcessorFeatures in user shared data was all zero: Wine patch
0124 fills it from the kernel's KATTR_HWCap words (NEON, CRC32, LSE, crypto,
dot product, LRCPC, SVE) as Wine's Unix side does. And Box64EC computed wrong
64-bit results under LLP64, where `long` is 32 bits: POPCNT and LZCNT with
REX.W counted only the low half, and ROL/ROR/RORX built masks with `1L << n`.
The new local box64-aros queue fixes them (patch 0001); the unpatched DLL
fails the fixture with POPCNT, the patched one passes with SIMD mask 0x1fff
(SSE2 to SSE4.2, POPCNT, LZCNT, AVX, AVX2, FMA, BMI1/2, AES, PCLMUL). The
accepted x64 console, the x64 and ARM64 exception consoles and the accepted
W-CON console pass on the patched translator and controller. Both queues
replay to their development trees (Box64 needs `git am --keep-cr`).
[Evidence](docs/desktop/cpu-evidence.json). x87, AVX-512, dynarec and
memory-ordering litmus tests remain W-CPU work.

## 2026-11-01 — x64 exceptions continue through Box64EC

The x64 exception console now passes: av=1 brk=1 through Box64EC on the API33
kernel. After its vectored handler returned, the x64 process used to resume
at the ARM64 fault PC inside box64ec.dll: our NtContinue restored a context
whose PC was x64 code straight into ARM64 execution. Wine's Unix
signal_set_full_context instead places the context below the target SP and
enters KiUserEmulationDispatcher when the PC is outside the EC code bitmap;
patch 0122 does the same in the AROS transport, with the dispatcher address
published per thread at TEB+0x4108. The breakpoint then reached
NtRaiseException, which the transport did not serve; patch 0123 handles it in
the guest as Wine's Unix side does without a debugger (first chance into
KiUserExceptionDispatcher, second chance terminates). The x64 handler sees the
real write flag and address 0 because the violation is a host data abort
rethrown by Box64EC, not one of its synthetic signals. Box64EC resumes a
breakpoint at the int3 itself, so the fixture skips it. The ARM64 exception
console, the accepted W-CON console (73 TLS clears) and the accepted W-XLT
console all pass on the same kernel and transport, and the 123-patch queue
replays from Wine 11.0 to the development tree.
[Evidence](docs/desktop/exception-evidence.json).

## 2026-11-01 — Windows exceptions reach the real ntdll dispatcher on AROS

Until tonight a synchronous exception in a restricted Windows thread ended
its domain; only the owned-page repair path continued. Restricted API 33
adds a registered exception handler: undefined instructions, instruction and
data aborts at any address, alignment, FP traps and BRK enter it on the fault
stack with the complete context, ESR, FAR and a generation, and it continues
through RESTORE_CONTEXT. The kernel now also admits any owned writable page
as a stack: Box64EC interprets on its own emulator stack, and a context save
there used to end the domain (-3) or raise AN_StackProbe; the Exec bounds
follow the admitted stack. HOST: the exception fixture detects eight
mutations, the restore fixture covers owned stacks and the active-exception
rule. QEMU: the restricted workload takes a real data abort and a BRK through
the handler and all previous proofs pass on the delta kernel.

Wine patch 0121 adds the exception entry to the bootstrap transport: it builds
KiUserExceptionDispatcher's stack layout below the faulting SP, maps ESR to
the NTSTATUS Wine's Unix handlers report and restores into the genuine
dispatcher, whose address the controller publishes per thread. A real ARM64
Windows console (file roundtrip, two workers) then faults on a null write:
its vectored handler sees STATUS_ACCESS_VIOLATION, write, address 0, retargets
X0 and continues; a brk #0xf000 continues past the trap. The accepted W-CON
console with its 73 TLS clears passes unchanged on the same kernel.
[Evidence](docs/desktop/exception-evidence.json). The driver gained
`--kernel-delta` (receipted kernel plus header for every guest build) and
`--wine-exceptions`; a first attempt compiled the controller against the SDK
header while the delta kernel wrote a larger result record, which overflowed
a native counter: every kernel delta now also supplies its header.

x64 through Box64EC: the first vectored invocation is correct (write, address
0, RAX 0) via the ARM64EC dispatcher and Box64EC's rethrow, but after
EXCEPTION_CONTINUE_EXECUTION the emulator resumes at the ARM64 fault PC
inside box64ec.dll and raises a second violation there. Box64EC also reports
its synthetic violations as reads and resumes a breakpoint at the int3
itself. The continuation path is the next W-CPU step; nothing x64 is accepted.

## 2026-11-01 — Complete source-built technical Windows cohort passes

Canonical core537e7f8f builds the complete SMP distribution. Declared512MiB
packaging preserves component payloads and records the reservation before final
disk construction. Native API32 and packaged clipboard device need no component
substitution. Coherent ARM64 W-CON/TLS, complete paired editor/dialogue/six-resize/
redraw/documents/bidirectional clipboard, pinned real x64 console, Native clipboard
roundtrip and Native focus loss/return all pass strict supervisors. Queue/sent
sanitizer/layout/AROS-object checks also pass against the selected source/SDK.
[Evidence](docs/desktop/coherent-runtime-evidence.json). An early observer read
WM_INITDIALOG before geometry publication; debugger/state/image inspection led
to completion-based fixture observation, with failed evidence retained. Pixel
comparison uses matching alpha/beta strings and excludes only a proven inverted
caret column. APFS dedup keeps identical bytes and metadata; validated references
and product pins remain unchanged.

The goal remains active: the qualification editor enforces scripted text/counters
and is not a free manual demo. [Interactive delivery gap](docs/desktop/FINAL-QUALIFICATION.md#interactive-delivery-gap)
requires ordinary edits/resizes/save/reload/close and an explicit document bound.

## 2026-11-01 — Bidirectional clipboard refresh passes

After beta becomes the clipboard owner and alpha receives WM_DESTROYCLIPBOARD,
alpha physically pastes beta's bWine on AROS and GetClipboardOwner still identifies
beta EDIT. Physical edits restore alpha's document text; both normal document
rereads, survivor, stale sends and zero-resource teardown pass strict
DIAGNOSTIC_PASS. [Evidence](docs/desktop/clipboard-owner-evidence.json).
The [combined qualification matrix](docs/desktop/FINAL-QUALIFICATION.md) preserves
the complete goal and separates component receipts from a coherent SDK/image.
Canonical core537e7f8f contains all three required generic source ancestors;
product pins and reference images stay unchanged.

## 2026-11-01 — Real interprocess clipboard ownership and notification

Physical alpha EDIT copy/beta paste transfers exact aWine on AROS. Beta copies
bWine on AROS and becomes the actual canonical EDIT owner; alpha EDIT receives
exactly one real WM_DESTROYCLIPBOARD. No foreign-to-local alias or cleared owner
substitutes for delivery. The mapper verifies canonical identity and owner token.
Both document/Native reread cycles, real sends/stale refusal, survivor and clean
paired teardown pass strict DIAGNOSTIC_PASS. Reverse paste and final coherent
GUI qualification remain separate. [Receipts](docs/desktop/clipboard-owner-evidence.json).

## 2026-11-01 — Responsive Windows abort-if-hung pair passes

The real two-editor SMTO_ABORTIFHUNG gate passes strict DIAGNOSTIC_PASS with
full64 reply, same-HWND refusal after alpha exits, survivor document operations,
independent Native rereads and zero sent resources. The decision uses actual
Native Wine queue activity rather than a fabricated ready callback. A blocked
Windows receiver and foreign clipboard-owner notification are separate gates.
[Evidence](docs/desktop/queue-activity-evidence.json).

## 2026-11-01 — Actual Wine queue snapshots reach the resident activity service

Wine patch119/source392a92c publishes actual Native queue identity, access time
and signal-mask state. Queue sanitizer/layout/AROS checks and complete119-patch
content replay pass. Native WineProcess supplies the trusted hung callback;
advanced ARM64 W-CON/TLS regression passes with two joined workers, file/stdout
verification and zero sent resources. Responsive SMTO_ABORTIFHUNG pair is under
supervision; blocked receiver and foreign clipboard transfer remain unqualified.
[Evidence](docs/desktop/queue-activity-evidence.json). Wine queue pushed privately
at9ed1b7e. A first Native controller build failed declaration ordering and was
corrected before the fresh successful runtime; failed receipt retained.

## 2026-11-01 — Resident Native queue activity gate

Service-owned activity publication/query and thread/client retirement pass the
bounded QEMU resident-service test, including strict five-second threshold and
zero activity after thread retirement. Native timestamps are controlled samples;
real Wine queue publication and abort-if-hung remain pending. First link exposed
an unavailable resident CRT memset; explicit scalar clearing passes sanitized
HOST/AROS checks and the subsequent Native runtime.
[Receipts and limits](docs/desktop/queue-activity-evidence.json).

## 2026-11-01 — Trusted queue activity registry primitive

The original MIT bounded registry tracks Native-published access/signaled state
by client/thread and resolves hung queries through the current canonical WINDOW.
Sanitized threshold/ownership/time/capacity/rundown tests and AROS compilation
pass. [Evidence](docs/desktop/queue-activity-evidence.json) records limits: resident
binding, real queue snapshot publication and Wine abort-if-hung remain pending.

## 2026-11-01 — Real copied Windows interprocess send and reply

The paired ARM64 editors pass real SendMessageTimeoutW to alpha's WindowProc
with exact64-bit reply0x123456789abcdef0, then reject the same complete HWND
after alpha closes. Physical input drives both calls. Beta continues editing,
saving and reloading its private document; independent Native rereads and both
clean exits pass. Strict supervisor PASS219.3s, paired resources zero and both
sent adapters drained. Advanced W-CON/TLS with live provider also passes.
[Evidence and remaining gates](docs/desktop/sent-adapter-evidence.json).
Abort-if-hung activity, foreign clipboard notification and coherent combined GUI
qualification remain separate. Wine queue117/118 is integrated privately555fbb9.

## Native copied-message broker and result lifetime

Original MIT bounded scalar broker lives in src/user/messages.[ch]. Unique
non-reused tokens, canonical recipient validation, FIFO, independent source/
receiver leases, immutable early reply, deadlines, cancellation and window/client/
thread retirement pass HOST ASan/UBSan and AROS compilation. Resident vector7
binds admission/source provenance under the common semaphore; PU_RELEASE and
PC_DETACH retire associated work. Library owns all storage; no client callback
or borrowed buffer is retained.

Actual Native parent/child exchange passes QEMU, including full64-bit result,
source detach cancellation, expiry/late rejection, explicit cancellation and
window retirement. Three admitted clients/two workers finish with zero message
and identity records. Controlled clock samples are a Native mechanism test,
not a Wine timeout claim. Advanced ARM64 W-CON/TLS also passes against this
library (file/two workers/68 stdout/73 clears/zero resources).

First W-CON run ended in host ENOSPC before supervisor/result receipts were
written despite guest PASS text: it is explicitly not qualified. Retired only
owned obsolete component-run bundle copies after lock/lsof/hash checks; reference
images/SDK, executable/debug captures and coherent reference runs were preserved.
Fresh profile rerun passes strict supervision. [Evidence](docs/desktop/sent-message-evidence.json).

[Wine source audit](docs/desktop/sent-message-source-audit.json) identifies pending
send119/get122/reply123/result125 wiring, per-thread stacks, sent/result queue
bits and timeout/hung semantics. Add non-consuming readiness peek and take only
at actual get_message delivery. No Wine message procedure or cross-instance
clipboard notification is claimed from this Native service gate.

## Actual foreign Windows identity and stale refusal

Wine queue116/source918debb7 adds generated get_user_handle_info306, a matching
ordinary server handler, Native canonical provider query and fresh guest Win32u
foreign/missing-entry lookup. Copied entries contain PID/TID/type/generation with
zero private locators. HOST USER/desktop/queues and116-patch replay pass. Full
Win32u objects/DLL link pass; map relink with the same DLL basename reproduces
identical bytes for the independent locator. Actual advanced ARM64 W-CON/TLS
and23 direct Windows query assertions pass with file/two workers/73 clears and
zero resources. Existing validated PE/DLL references were preserved.

Actual two-editor QEMU gate passes: physical F8 snapshots EDIT, physical hex
input supplies alpha HWND65592 and F7 calls real GetWindowThreadProcessId in beta.
It returns alpha PID16391/TID16392; after alpha exit the same canonical handle
returns0/0. Text restoration uses the app's captured actual EDIT text; no debugger
write or fabricated service identity. Independent documents, Native rereads and
survivor editing remain intact. Strict supervisor217.3sec PASS, both exit0 and
all process/global resource counters zero. [Evidence](docs/desktop/foreign-user-query-evidence.json).
Full foreign attributes and copied synchronous clipboard-owner messages remain
separate gates. The foreign clipboard mapper remains refused until ownership
notification semantics are implemented. No core/Apple/product pin changes.

## Fresh foreign identity boundary and x64 regression

The last integrated allocation cohort also passes actual x64 console execution
with pinned Box64EC,66-byte stdout, independent32-byte Native file reread, two
joined workers, exit0 and zero resources. That run uses resident-library-final;
it does not include the subsequent alias resolver. Receipt is linked from
[allocation evidence](docs/desktop/shared-user-allocation-evidence.json).

Audited Win32u's direct USER header reads: mirroring a foreign entry without a
synchronous invalidation/revalidation boundary can retain destroyed metadata.
The selected next integration uses a fresh copied identity query for foreign
or missing entries, leaving local owned entries on the existing path. Native
PU_RESOLVE implements explicit Wine alias lookup, separately from canonical
PU_QUERY/release. It returns scalar owner metadata and a complete current handle,
never a private pointer or shared locator. Stale complete generations still fail.

HOST sanitizer/AROS-object and Native three-client/two-worker QEMU gates pass,
with foreign owner resolution, odd/truncated/wildcard aliases, detach/stale
refusal, unchanged clipboard contention/persistence and users_left0. This Native
service pass is not a Wine foreign lookup or cross-instance clipboard pass.
[Resolution evidence](docs/desktop/user-resolution-evidence.json) and
[source audit](docs/desktop/foreign-user-query-audit.json) define the next work.

## Wine USER allocation uses the resident provider

Wine source f186aff4/queue115 requires explicit Native allocate/release operations.
Canonical handles populate the local table; local owner pointers remain private.
Failed publication releases the acquired lease, and failed provider release
poisons the local table. HOST tests exercise two tables with one provider and
injected admission/release failures while preserving layout/alias/generation
coverage. USER/desktop/queues HOST/layout/AROS-object gates and full115-patch
replay pass. Native cleanup retains the resident provider until USER teardown.

Actual advanced ARM64 W-CON/TLS passes with68-byte stdout, two joined workers,
73 clears and zero pending/resource counts. The two-editor observer also records
distinct main and EDIT handles plus survivor document editing; the terminal
strict supervisor verdict is recorded in
[allocation evidence](docs/desktop/shared-user-allocation-evidence.json).
Foreign metadata/table publication and synchronous cross-process messages remain
separate required gates for actual shared clipboard; no owner bypass is added.

## Resident canonical USER service

Bound the original scalar registry to pomclipboard.library vector6 under its
resident semaphore and PC_ATTACH/PC_DETACH lifetime. Library-owned lazy storage
retains generation tombstones across final CloseLibrary; live identities drain.
First allocation binds the attached client to a PID; switching that PID and
foreign release are refused. Query returns copied owner metadata only.

Native three-client/two-worker execution passes the strict bounded QEMU gate,
including stale generations, client detach invalidation and zero live identities,
alongside existing clipboard persistence/contention. HOST sanitizer and AROS
object checks pass. Initial library link exposed a libc memset dependency;
registry initialization uses explicit entries and freestanding compilation, and
the final library links without adding a client CRT dependency.
Actual advanced ARM64 W-CON/TLS also passes with the new resident library:
68-byte stdout, file roundtrip, two joined workers,73 clears and zero pending
TLS/domain resources. This is a component diagnostic, not a coherent distro.
[Evidence](docs/desktop/resident-user-evidence.json) records receipts and limits.
Wine allocation/table publication, foreign HWND lookup and synchronous message
routing are separate pending integration steps, not implied by this Native pass.

## Canonical USER registry primitive

Added original MIT scalar-only registry in src/user for the shared Native owner.
Two clients allocate distinct indices, foreign release is denied, detach keeps
peer identities alive, and full generations reject stale handles. Exhausted
indices never wrap; canonical query refuses odd/truncated/wildcard handles.
HOST ASan/UBSan and AROS object compilation pass in
artifacts/w-user-canonical-identity-final/result.json, including all65534
usable generations and the final representable index. Initial ad-hoc cross
compile omitted the SDK's aros/stdc include directory; the maintained tool uses
the correct SDK headers. No runtime claim is made from these object checks.
Next bind the primitive to the resident service and Wine allocation/publication,
then implement foreign metadata/message delivery and run the actual pair gate.

## Global Windows thread identities qualified

Native process/thread admission shares utility's serialized identity source;
Wine admits supplied nonzero32-bit TIDs without a process-local fallback.
Main and child TEBs and USER metadata retain those IDs. The advanced fixture
compares actual main TEB identity rather than assuming thread1. Queue114
replays exactly to source7249cbf1; six HOST/layout/AROS-object gates pass.

Actual two-editor regression passes with beta PID16389/TID16390 and alpha
PID16391/TID16392, independent physical mappings/documents, survivor editing,
Native file rereads and zero-resource shutdown. Actual pinned x64 regression
and advanced ARM64 W-CON/TLS pass; the latter clears73 TLS entries and drains
pending/deferred work. All are component diagnostics, not a coherent distro.
[Evidence](docs/desktop/thread-identity-evidence.json) binds receipts and scope.
Canonical HWND/generation allocation, foreign metadata and copied synchronous
message routing are the next W-USER prerequisites for cross-instance clipboard.
No clipboard ownership bypass, generic-core change, product pin or Apple change.

## Windows process identities and client USER metadata

Removed hardcoded PID1 from Native process admission, main/child TEB client IDs
and client-owned USER allocations. Utility's global64-bit boot sequence maps
one-to-one into bounded nonzero32-bit Windows PIDs; exhaustion refuses rather
than wrapping. First GUI run exposed an IME failure: independent RSP captured
PID8195 with a null context at imm32 imc_select_ime; client USER entries were
still markedPID1. Corrected their propagation through the existing backend.
Actual pair now has PIDs16389/16390, distinct physical mappings, independent
document cycles and beta editing/saving after alpha exits; both joins and all
resource zeros pass strict supervisor217.4s. [Evidence](docs/desktop/process-identity-evidence.json).
Foreign clipboard HWNDs remain refused. [W-USER contract](docs/desktop/USER-IDENTITY.md)
records the required shared USER generations/metadata/message routing. Thread
IDs remain process-local; the broker and cross-instance paste are not qualified.

## First translated Windows x64 console

[W-XLT acceptance](docs/desktop/X64-ACCEPTANCE.md) records actual pinned AMD64
execution through unmodified Box64EC and Wine11.0 under bounded AROS/QEMU:
exact66-byte stdout, independent Native32-byte file reread, two synchronized
workers joined, exit0 and zero Native restricted resources. Wine queue113 and
its exact replay bind hybrid admission, interpreter memory, anonymous shared
sections, streamed reads and thread-object access queries. The preserved ARM64
regression passes including73 TLS clears. Failed observer/cache/TLS-scenario
iterations remain distinct from the accepted command. Full desktop goal and
broader W-CPU qualification stay active; no games, hardware or upstream claim.

## Conditional Native import and publication-origin guard

Added original PC_EXTERNAL atomic replacement/clear guarded by closed state and
pre-read sequence. Real Native worker/device import rejects delayed delivery after
a second client publishes newer local contents; open-lock exclusion, format-set
replacement, owner clear, per-format sequence change, origin reset and parameter/
size refusals pass. Native Wine protocol gate checks imported data and no feedback
on read-only close; a later local put publishes again. Wine patch104, full104-
patch replay tree match. Updated-library actual outbound GUI and Native reread
pass147.8s; W-CON passes62.7s with file/two-thread/output/worker rundown checks.
Evidence: docs/desktop/clipboard-import-evidence.json. No automatic Windows refresh
or old-owner notification claim. Next copied-server-transaction deferral and Native
version/generation/export ordering before actual Native-to-Windows editor acceptance.
Retired failed disposable image/bundle copies from53 same-SDK/same-reference-image
profiles (2835111936bytes), plus141484032bytes of older failed bundle copies; all
locks/lsof checked, references and program/log/observation artifacts preserved.

## Asynchronous Native worker and real Windows-to-Native publication

Original MIT worker passes actual two-CPU QEMU gate22.2s: copied export input,
Unicode device import, small result collection, early cancellation, two debugger-
observed TS_WAIT/SIGF_SINGLE readers, one cancelled while its peer reads Native
text, malformed stream recovery and stop during a posted read. Both tasks joined;
ports/requests/device opens0; coordinator ticks20. Native worker has one retained
job, and WineProcess adds only latest-pending transfer staging.

Wine patch103 snapshots logical CF_UNICODETEXT before close and queues Native
publication, suppressing unchanged sequences. Full103-patch replay matches. Real
Windows EDIT physical copy/delete/paste plus unit0 publication and Native parent
reread after producer exit pass147.7s, with one export and worker/domain rundown
zeros. Fresh W-CON with worker/device passes62.6s, zero exports, file/two threads/
68-byte independent stdout. Evidence: docs/desktop/clipboard-worker-evidence.json
and clipboard-native-publication-evidence.json. One host disk-full failure before
VM admission; retired533061632 bytes of failed disposable image/bundle copies
after locks/lsof, retaining source/PE/ELF/logs/proofs and validated references.
Next Native-to-Windows refresh/invalidation and cross-instance export arbitration,
then document UI and remaining GUI/x64 goal requirements. No product pins changed.

## Generic posted clipboard reads can be cancelled

Independent RSP interruption is qualified before the Native workload. Actual
reader task is observed TS_WAIT4, SIGF_SINGLE16 with its own reply port and saved
context. Baseline AbortIO leaves it blocked; a real publication rescues it.
Generic aros-core09555318b0 records the waiting request, targets cancellation
without waiting for the unit lock, avoids a clear-after-signal race and returns
IOERR_ABORTED/zero bytes/readID-1 after unlink/release. Changed component passes
without rescue and ordinary Unicode/legacy/malformed text regression also passes.
Evidence: docs/desktop/clipboard-cancellation-evidence.json. Baseline rebuild
matches allocated sections and334relocations; canonical integrated rebuild has
the exact hash of the Native executed device. No SDK/image/product pin update.
W-CON19178 input hashes unchanged; no fresh Windows or full-core runtime claim.
Next worker queue/lifetime and unrelated-waiter stress, followed by automatic
Wine/device synchronization. Native task termination and arbitrary filesystem
I/O cancellation remain unqualified.

## Unicode text codec on the Native clipboard device

Added original MIT allocation-free UTF16LE/FTXT codec with standard UTF8 chunk
preference and counted Latin1 CHRS fallback. Unicode scalars/surrogates, framing,
padding and bounds validate before output. CRLF/CR/LF normalization, unknown
CSET refusal, empty text, chunk order, overlap and partial-output negative cases
pass HOST ASan/UBSan plus20000 deterministic payloads. Actual clipboard.device
unit1 gate passes16.1s: Unicode accent/Euro/emoji and independent legacy Native
fixture decoded by three joined readers, malformed UTF8 refused, version changes
on publish, no write-version change on reads, unit cleared and ports/requests/
device opens zero. Evidence: docs/desktop/clipboard-text-evidence.json.

This is Native device/codec execution, not automatic Wine synchronization.
Existing provider-enabled W-CON19178 inputs remain identical; no new W-CON run.
Canonical source audit: delayed CBD_POST read can wait and AbortIO is a no-op.
Next worker lifetime/cancellation design and controlled delayed-post reproduction
before a generic device fix; no speculative kernel/driver change in this lot.

## Actual Windows EDIT copy/delete/paste and W-CON regression

WineProcess opens the shared resident library, qualifies HWNDs, routes real Wine
clipboard requests and detaches/closes its reference during normal rundown.
Physical Ctrl+C/Delete/Ctrl+V selects0..13, makes CF_UNICODETEXT available at
sequence2, empties EDIT and restores exact aWine on AROS. Actual Windows app
assertions, Alt-F4, independently reread54-byte stdout and zero domain resources
pass. Native windows3/3, inputs37/37, hardware40/40, no discards or pending work.
Strict runtime PASS147.7s; fresh W-CON PASS62.6s with the provider enabled, file
roundtrip/two joined threads/68 stdout/zero-resource checks. Evidence:
docs/desktop/clipboard-copy-paste-evidence.json. Mixed fixed-FAT component profile,
not a new coherent SDK or complete W-CLP/W-GUI acceptance.

Diagnostics found a header search collision (fixed with -iquote) and an observer
trace timeout reset: run_to restored60 seconds before an idle receive. Trace is
separate opt-in; final acceptance uses physical app-state reads without it.
One image-preparation failure before QEMU could not be reproduced by the isolated
bundle command. Retired641984652 bytes of terminal failed image/bundle copies
after profile locks/lsof; retained receipts, traces, source/PE/ELF and references.
Next Native clipboard worker/encoding and cross-instance routing; document UI,
full Native focus/resize and first actual translated x64 execution remain open.

## Shared clipboard protocol and opening-thread ownership

Native library now tracks opening threads, transfers same-client/same-window
opens and rejects close from the previous thread. Actual format listing and
per-format sequence metadata support the Wine adapter. Extended Native runtime
passes: artifacts/w-clp-thread-runtime/result.json. Downstream Wine patch102
adds copied protocol207–213/215 adapter; native execution against the real
resident library passes: artifacts/w-clp-protocol-qualified/result.json.
Full102-patch replay tree matches; W-CON19148 input hashes unchanged (no fresh
W-CON execution). No Windows application or Native device synchronization claim.
Next wire WineProcess and rerun actual EDIT, then asynchronous Native device
synchronization and full copy/paste acceptance.

## Native resident clipboard shared-state runtime

QEMU TCG two-CPU gate passes (16.1s): three distinct Native client identities,
two joined tasks, same-HWND contention refusal, exact copied UTF-16 bytes
including Euro, capacity refusal without partial copy, persistence across last
CloseLibrary/reopen, stale-client refusal and zero final clients. Publisher
client detaches while open; its process remains alive. No Windows/device or
forced-task-death claim. Evidence: docs/desktop/clipboard-service-evidence.json.
Next: asynchronous Native device worker and Wine adapter; W-CON remains the
regression gate when consumed by Wine.


## Native clipboard resident library foundation

Implemented original MIT copied-byte service and standard AROS library vector.
Library-owned identities, semaphore and allocations preserve immediate data after
client detach and release owned open locks. Strict original-source compilation
and generated module link pass: `artifacts/w-clp-library-linked/result.json`,
`NATIVE_LIBRARY_LINKED_NOT_EXECUTED`. No QEMU, Windows clipboard or W-CON runtime
claim for this unconsumed component. Next: independent-process native library
load/lifetime gate, then device worker and private Wine adapter.

## 2026-11-01 — Real EDIT copy reaches the missing Windows clipboard provider

Windows ARM64 clipboard workload and pinned207–218 ABI checks compile. Real
Ctrl+Home/Ctrl+Shift+End select all13characters, verified by EDIT EM_GETSEL and
independent physical probe read. Ctrl+C dispatch reaches server open_clipboard207
with actual Native response c00000bb; copy-dispatch1,format unavailable,sequence0.
Observer stops before Delete/paste and runtime stays FAIL. Final source/probe
layout assertions rebuild to the same executed PE bytes. Shared Native device
qualification remains distinct from this missing Windows provider.

Earlier attempts retained: broad packet-return tracing waited on queue services;
classic EDIT Ctrl+A did not select text, so its later metadata query was not a
valid full-copy test; early-refusal breakpoint cleanup double-remove was fixed
by tracking armed state. No Wine/OS workaround or fake clipboard data added.
All19148last W-CON input hashes revalidated unchanged; no new W-CON run claimed.
Next implement shared Native service and genuine207–218 adapter, preserving
owner/data lifetime across controller exit and worker-owned Native I/O.
[Evidence](docs/desktop/clipboard-boundary-evidence.json).

## 2026-11-01 — Native shared clipboard substrate runs under QEMU

Pinned Wine audit identifies EDIT's immediate CF_UNICODETEXT copy path and
server207–218 operations; no provider exists in the current Native dispatcher.
AROS clipboard.device is already built in the frozen SDK. Actual QEMU probe
publishes two valid FTXT/odd CHRS streams to isolated unit1 and reads both through
four independent Native clients with correct reply-port task ownership. Readers
join, EOF releases locks, versions stay stable across reads and change on write;
read-session IDs are distinguished from published version. Test unit is cleared
and owned port/request/device counters return0. Native supervisor PASS in16.1s.

Device BeginIO can block its caller and retain a semaphore until EOF/UPDATE, so
the Wine integration needs a shared service/Native worker, not private per-app
bytes or blocking GUI coordinator I/O. No Windows clipboard execution claimed.
W-CLP added as descriptive milestone; original full goal retained. Native probe
and source/build/runtime receipts integrated; core/Wine/product pins unchanged.
[Evidence](docs/desktop/native-clipboard-evidence.json), [contract](docs/desktop/CLIPBOARD.md).

## 2026-11-01 — Three real Windows resize states and exposure pass

New ARM64 workload handles actual F3 by MoveWindow640x400,360x240,480x320,
checking main/EDIT geometry and rereading aWine on AROS at every state. Fresh
flush/page bindings capture actual replacement surfaces. First run retains FAIL:
observer wrongly equated visible extent with Wine's128-pixel-rounded backing.
The source-bound correction requires fresh covering backing and independent
visible API geometry; no runtime/OS workaround was added.

Final AROS/QEMU component diagnostic passes dialogue, pointer/key, three resize
states and clean exit with independently reread stdout and zero resources.
256000+86400+153600visible source/display pixels match; every4000pixel text patch
with467dark reference pixels matches the typed reference. Reduced/restored
frames restore all51800pixels of a pre-growth desktop strip. A real grown-frame
control differs there, verifying exposure-check sensitivity without image
mutation. W-CON regression passes original file/two-worker/68byte/resource gates.
Wine/core/product pins unchanged. Border dragging, full focus/deactivation,
clipboard/documents/two instances and actual translated x64 remain required.
[Evidence](docs/desktop/resize-evidence.json).

## 2026-11-01 — Genuine Windows dialogue and editor uncover qualified

F2 opens a real CreateDialogIndirectParamW modeless dialogue with STATIC and
BUTTON controls. QMP USB clicks use its independently queried button rectangle.
Application/read-only physical counters verify creation, WM_COMMAND and destroy;
then main-window153600pixel source/display comparison matches and Alt-F4 exits0
with independently reread54bytes and zero resources. Native opens/closes4,
26events acknowledged, no forced cleanup. Final run DIAGNOSTIC_PASS.

The earlier zero-discard profile failed despite clean shutdown. An independent
ELF-bound Native hardware_remove breakpoint identifies WM_MOUSEMOVE targeting
HWND10040 at the Close button, removed by retire_window_messages after target
teardown. Patch101 counts only such removals; final29hardware records equal
28accepted+1window-retired, none unexplained or pending. W-CON regression keeps
zero-discard/zero-window-retired and passes file/two-worker/68byte/cleanup gates.
HOST queue/layout/AROS and full101 replay pass; frontend100 is unchanged.

Exploratory failures remain recorded: packaging error before VM, observer timing
before destroy, second QMP connection blocking, invalid assumption of physically
contiguous text, leftover trace breakpoint and disk-full before launch. None is
reported as runtime PASS. Observer reuses QMP and binds actual Native prologue
through stopped CPU translation. Failed disposable disks retired under lock and
consumer checks; reference cohorts/pins untouched. Broader focus, resize,
clipboard/documents/two instances and actual translated x64 remain required.
[Evidence](docs/desktop/dialogue-evidence.json).

## 2026-11-01 — Real EDIT pointer and keyboard scenario passes

Wine candidate5044428 /patch100 and explicit Native pointer profile pass fresh
locked2CPU AROS/QEMU diagnostic. Physical QMP USB input produces9EDIT moves,
2left-down,2left-up and2focus-equal-on-release snapshots. Home+A yields
aWine on AROS;153600GDI/display pixels match. All20Windows hardware records
accepted,none discarded;17Native events acknowledged. Alt-F4,application proof,
independent54byte reread and common teardown pass with zero resources.
W-CON with new frontend passes original file/two-worker/68byte/resource gates.
HOST mapping checks bind SDK button constants; full frontend objects/link and
100patch replay pass. No product pin/coherent SDK claim. Next cross-window focus
and secondary dialogue, then resize/exposure and documents/two instances.
[Evidence](docs/desktop/native-pointer-evidence.json).

## 2026-11-01 — Mouse hardware ownership implemented; W-CON preserved

Wine candidate00d67d0 /patch99 owns ordered mouse/key hardware records with
stable IDs, distinct wake/filter bits, pixel coordinates, button state and actual
mouse source/extra-info. HOST sanitizer/layout/AROS checks include24 publication
failures, mixed key/mouse retrieval and target-destruction drain. Full99 replay
tree equal; clone cleaned. Genuine W-CON with changed server passes its complete
AROS/QEMU component diagnostic:2workers,68stdout bytes,independent reread,exit0,
zero resources. No physical mouse or capture-setter acceptance yet. Next driver
translation plus explicit native mouse profile and real EDIT pointer workload.
[Evidence](docs/desktop/mouse-hardware-evidence.json).

## 2026-11-01 — Cursor publication substrate implemented and checked

Wine patch98 adds owned desktop cursor publication, preserving clip/flags and
keyboard/generation fields. Signed extrema, timestamp wrap and all four writer
failure points pass sanitized HOST tests; poisoned readers refuse unchanged
outputs and stopped-client teardown drains owners. Queue regression, Windows
layouts and AROS objects pass; full98 replay tree equal, replay clone removed.
No mouse runtime claim. Next implement typed hardware mouse records and routing.
[Evidence](docs/desktop/mouse-cursor-evidence.json).

## 2026-11-01 — Mouse path audited and real-message workload built

Native IDCMP already supplies owned move/button events, but the current driver
refuses them and server hardware_send accepts keyboard only. The pinned Wine
server consumes absolute desktop pixels internally, not normalized SendInput
coordinates. Mouse implementation must include cursor publication, button state,
target/capture routing, queue bits and accepted/discarded record lifetime.
Added pointer-proof workload: real EDIT move/down/up dispatch plus GetFocus
equality on button-up; missing observations exit10 before lifecycle output.
ARM64 PE/import compilation passes; no mouse runtime execution or focus-transition
claim. [Bound source audit and next implementation batch](docs/desktop/mouse-path-audit.json).

## 2026-11-01 — Typed Windows editor exits with zero domain resources

Explicit GUI lifecycle profile passes a fresh locked2CPU AROS/QEMU diagnostic.
The actual ARM64 PE checks EDIT text, key dispatch, system-close/destroy and
normal message-loop termination before emitting54 stdout bytes. WineRun rereads
those exact bytes independently. WineProcess executes every common teardown gate
and returns0 with no retained domain resources;3Native windows close, surfaces
and input ports drain without forced cleanup. Console-specific worker/stdout and
atom-cache counts retain their original checks outside this profile.
First run retains FAIL(timeout): all24markers occurred once but90s linger
could not fit a90s total deadline. The GUI-specific150s total permits the same
observation window and passes. No reference image/SDK/product pins changed.
W-CON regression passes with its original two-worker/68byte output and every
resource gate; [evidence](docs/desktop/editor-lifecycle-evidence.json).

## 2026-11-01 — FAT fix integrated; real editor system-close observed

Generic core main aa04e07229482a1809a4dd2af549e2d55e41e571 is pushed to
PomAROS; task branch/worktree retired. Independent Native many-open-files probe
fails at reader15 on the reference handler and passes32 held readers plus reread
and cleanup on the changed mounted handler. Recompiled baseline sections and897
relocations match the reference. WORK uses the handler inside SYS, so both
component copies must be replaced. No SDK reference or product pin changed.
W-CON with this explicit component delta is DIAGNOSTIC_PASS with its complete
console/resource gates. Editor physical typing succeeds,153600 pixels match,
and Alt-F4 reaches WM_SYSCOMMAND/CLOSE/DESTROY with all Native windows, surfaces
and ports drained. Generic teardown stops at WineProcess's console-specific
two-worker/68-byte assertion; full GUI lifecycle is unqualified. Next introduce
an explicit GUI workload/output contract while retaining common zero-resource
gates and unchanged W-CON checks. [Evidence](docs/desktop/fat-cache-diagnosis.json).

## 2026-11-01 — FAT cache exhaustion identified independently

Live DOS/Exec trace shows successful allocations and filehandle construction.
The frozen FAT handler is instruction-bound from its LockFile call; Cache_GetBlock
sees16 ranges, empty free list, all use_counts positive, then returns NULL. This
explains false NO_MEMORY with714MB globally available. Core candidate releases
file data borrows after each read/write, including errors and before metadata.
HOST actual transfer-body checks with32 handles over4 modeled ranges pass, as do
compiling read/write-removal negative controls and resize regression. Native DOS
32-open-file probe compiled; new core ops AROS object compiled. Handler link and
actual old/new Native/editor/W-CON qualification remain pending. Core sparse
worktree is intentional ongoing work, not a second source owner or product pin.
[Diagnosis](docs/desktop/fat-cache-diagnosis.json).

## 2026-11-01 — Native file refusal is not global RAM exhaustion

Independent Native open_file entry/return binds the actual loaded WineBootstrap
ELF using physical signature/relocations and startup frames. coml2.dll returns
c0000017 while64 valid Exec headers already contain714693696free bytes, unchanged
before/after. The list has more than64 headers: this is a lower bound, not a
complete total. Exec name validated as exec.library. First fixed-alias retry
missed after loader placement changed; physical locator found the current alias
in32MiB RAM scan and native frames independently confirmed it. No extra logs or
speculative DOS/kernel/RAM change. Next trace should distinguish DOS path dispatch,
filehandle allocation and FAT pool allocation. Observer-only source change;
full GUI close and x64 execution remain unqualified.
[Diagnosis](docs/desktop/native-file-allocation-diagnosis.json).

## 2026-11-01 — Native roots and Windows path metadata

Candidate6f4a073 /97patches adds valid cached native-root WND_DESKTOP recognition
and NtQueryAttributesFile copied metadata. Independent traces locate
EDIT->main->desktop, then NULL get_win_ptr for the backend-owned root without a
client WND. The fix validates the shared USER identity before recognizing it.
HOST metadata/layout/AROS and file read/create/I-O regressions pass. Full97 replay
tree equal. Actual Windows directory/file/missing-path checks preserve failure
output. Native DOS metadata preflight and full W-CON PASS_COHERENT_AROS:exit0,
two joined workers,68stdout bytes,pending0,retained_pages0. Win32u frontend built
at96 is unchanged by NT-only97. Editor progresses into COM paths, then native
Open/Lock coml2.dll returns NO_MEMORY and PC0 faults. GUI close is unqualified;
inspect native allocation/provider state before changing limits or OS code.

## 2026-11-01 — Alt-F4 reaches GetMessage; system close not dispatched

Read-only app counters extend the keyboard probe without injecting messages.
Fresh close-message-inspection debugger0 records SYSKEYDOWN2,SYSKEYUP1,lastVK115
(F4),lastLP0x203e0001 (Alt context). Main WndProc counts SYSCOMMAND0,CLOSE0,
DESTROY0. Thus physical keyboard translation reaches the Windows loop, but the
system close command is not observed by the main window. Next independent trace
must inspect GA_ROOT/class style and NtUserPostMessage request119, not bypass
DefWindowProc. Probe PE SHA9c50b465d6b610da6b1fb7768ddfed7b871f6441e48e6cc141a20824c75ac9d1.
No GUI-close claim. Superseded com-settled disk/boot copies retired under lock
and lsof; logs, screenshots, probe binaries and hashes retained.
[Diagnosis](docs/desktop/close-message-diagnosis.json).

## 2026-11-01 — Typed frame matches; Alt-F4 close remains unresolved

Lot95 integrated privately: wine-aros3144f9b, wincompat-arosddd0b49. Strict
newfrontend W-CON regression PASS_COHERENT_AROS. Fresh supervised typing proof
repeats one A and text "aWine on AROS"; moving the pointer outside the window
makes all153600 pixels match, zero differences. Physical Alt-F4 does not close
the main window after5s. Independent Native snapshot:7events pushed/acked,
FIFOlive0,driver_ready0,queue wake/changed/internal0,main window active/shown.
Next inspection must follow WM_SYSKEYDOWN through posted WM_SYSCOMMAND/SC_CLOSE;
no driver workaround justified by this observation. Initial close attempts hit
the observer65s and runtime linger45 bounds; close-only bounds90s preserve partial
output and allow the final independent stop. No GUI close/cleanup acceptance.
Receipts: artifacts/w-gui-native-keyboard-close-supervised/ and
artifacts/w-gui-native-keyboard-pointer-free-pixels/result.json.

## 2026-11-01 — First physical key reaches the Windows EDIT control

Lot95 candidate88387a4,95-patch replay tree equal, compiled frontend and mapper
checks. Independent debugger found EXCEPTION_WINE_STUB ole32.CoRegisterInitializeSpy
on activation. Built/staged genuine Wine ole32/combase/rpcrt4/coml2; no substitute
COM implementation. Ten-second initial activation observation allows DLL loading.
QMP physical A produces one WM_KEYDOWN, WM_KEYUP and WM_CHAR; after genuine
DispatchMessage/GetWindowTextW, text is "aWine on AROS", length13. Debugger exit0;
outer exploratory harness remains FAIL because editor has no W-CON shutdown.
Unmasked153600-pixel comparison differs in78 pixels, bounded100,100..111,111 at
the pointer. No exact pixel equality or clean GUI lifecycle claimed. Strict W-CON regression with the new frontend PASS_COHERENT_AROS:exit0,
two joined workers,68 verified stdout bytes,pending0,retained_pages0. Private
integration closes this keyboard lot; normal editor lifecycle remains separate.
[Evidence](docs/desktop/native-keyboard-consumer-evidence.json).

## 2026-11-01 — Legacy hardware keyboard queue qualified

Wine6037dc8 /94 patches implements keyboard121/get122/accept124 with stable copied
payload, dynamic focus, explicit acceptance and input-state lifetime. HOST11
groups/layout/AROS compile,21 publication failures and wrong-node negative control
pass. Actual Windows wire down/up wake a queue wait, survive repeated PM_REMOVE
and update key state at acceptance; enqueued2 accepted2 discarded0 pending0.
Strict W-CON/resource regression PASS. Initial fixture class mismatch corrected
after stopped-guest inspection. Full94 replay equal; real editor debugger0 and
MATCH153600 pixels; all inputs unchanged. Own disks/replay cleaned. Native driver
consumer/scan mapping and interactive typing remain pending.
[Evidence](docs/desktop/hardware-keyboard-evidence.json).

## 2026-11-01 — Keyboard state services qualified

Wine3a3b2d5 /93 patches implements190/191 and separate desktop/input state.
HOST10 groups/layout/AROS compile cover partial writes, synchronization, local/
desktop isolation and six publication failures. Actual Windows wire and real
Win32u NtUserSetKeyboardState pass with W-CON/resource regression. Full93 replay
equal; editor debugger0 and MATCH153600 pixels; inputs rehashed. Source audit
confirms builtin US tables, avoiding an unnecessary separate layout DLL for
that first path. Physical scancode mapping and hardware121/124 remain pending.
Own disks/replay cleaned, no core/hardware changes.
[Evidence](docs/desktop/keyboard-state-evidence.json).

## 2026-11-01 — Desktop foreground provider qualified

Wine1ba1865 /92 patches selects one live input per desktop with192, returns it
through188/tid0 and preserves caller-relative activation flags. HOST9 groups
cover cross-thread/desktop selection, migration/retirement and six publication
failures; AROS compilation passes. Actual Windows server/shared state plus W-CON
regression PASS_COHERENT_AROS. Two earlier fixture expectations were corrected
after stopped-guest inspection; backend unchanged. Full92 replay equal, editor
debugger0 and MATCH153600pixels; all inputs rehashed. Own disks/replay cleaned.
Hardware translation, public activation message delivery and interactive editor
remain unqualified. [Evidence](docs/desktop/foreground-evidence.json).

## 2026-11-01 — Foreground boundary audited against pinned Wine

Re-read server192/188, Win32u activation client, root detach and input retirement
at a314e78. Source-bound audit records notification flag semantics and desktop
selection/retirement acceptance cases. Root threadlessness is intentional; do
not fabricate ownership to allow activation. Provider implementation, hardware
translation and editor input remain pending. No runtime/source qualification
changes. See [audit](docs/desktop/foreground-source-audit.json).

## 2026-11-01 — Real native USB events wake a Windows Wine waiter

Winea314e78,91 patches adds internal QS_DRIVER readiness and source rearm. Original
MIT bounded event FIFO/Intuition ports copy+ReplyMsg, channel/HWND/serial peek/ack,
cleanup and opt-in test supervisor deliver actual QEMU USB click/A down+up to a
Windows probe waiting through real NtWaitForSingleObject. HOST8 queues and FIFO
sanitizers/layout/AROS compile pass. Strict coherent final run PASS: pushed7/acked7,
ports/events/forced/errors0, A/left down/up1 plus full W-CON/font/TLS73/clocks/focus/
caret/surface/message/window/resource gates. Initial runs targeted Shell; debugger
screens/public frame snapshot identify repeated ShowWindow(NULL) as back placement.
Adapter now shows only on transition, checks return and fronts explicitly; zero/
reparent reset shown state. No core/physical changes. Ordinary editor debugger0
retains153600-pixel match. Full91 replay matches; inputs rehashed unchanged.
This is raw source/wake, not Win32 MSG_HARDWARE translation or editor typing.
Own diagnostics/replay cleaned. Evidence docs/desktop/native-event-evidence.json.

## 2026-11-01 — Focus/active input state qualified under AROS/QEMU

Winea8bca33,90 patches implements193/194 with canonical own-thread windows,
independent shared focus/active and owner-chain last-active popup history.
Destroy clears matching input identities; stale popup lookup falls back to self.
HOST7 queue/14 desktop/layout/AROS compile and six publication-failure controls
PASS. Actual Windows state/history/errors/RO snapshots/destruction plus full
W-CON/font/TLS73/clock/caret/surface/message/window/resource regression PASS.
Fresh real editor debugger0 retains153600-pixel GDI/display equality. Full90-patch
replay matches; runtime/editor inputs unchanged. No native hardware input, system
foreground or public focus-message callback acceptance. Own replay/disk cleaned;
no physical target or product pin change. Evidence docs/desktop/focus-evidence.json.

## 2026-11-01 — Actual EDIT text and153600 matching display pixels

Independent debugger captures actual child0x10032 painting and three Wine DIB
flushes. Fast pre-wait screen capture differs by2596 pixels despite source text
and retired dirty bounds; slowing per-packet inspection hides the discrepancy.
Resuming the real NT0x5b wait for bounded0.5s then interrupting produces complete
153600-pixel equality, including Wine on AROS EDIT text. No Wine/Native/application
patch was needed: the earlier screenshot preceded display publication. Canonical
MIT RSP/QMP observer and PNG/BGRX comparison tool retain hashes and a real negative
control. Fresh canonical observer debugger0, comparison MATCH, and unchanged
strict surface/W-CON/resource inputs verified. No interactive GUI/wake/normal
editor close or x64 acceptance. All diagnostics terminal; own disks and duplicate
map DLL/lib cleaned. Evidence docs/desktop/editor-pixel-evidence.json.

## 2026-11-01 — First visible Wine GDI editor frame under AROS/QEMU

Wine83e5955,89 patches implements actual color DIB surfaces with copied dirty
uploads. Original MIT Native store owns public backing/staging, generations and
complete commits; native window creation replays pre-create pixels. Newly shown
windows enter the native front (ShowWindow NULL alone preserved the Shell above).
HOST sanitizer/AROS compile, frontend1544-export link, actual Windows fragmented/
invalid/pre-create/cancel/rundown and W-CON/font/TLS73/clock/caret/message/resource
regression PASS: surface commits2, all live/bytes/uploads/forced/pending0.
Independent debugger0 reaches editor wait on queue0x330; QMP screenshot shows
real Wine title/nonclient frame. EDIT content is blank; pixel comparison/input/
resize/exposure/overlap/editor/x64 acceptance remain incomplete. Full89-patch
replay matches; runtime/editor inputs unchanged. Disks/replay cleaned.
Evidence: wincompat-aros/docs/desktop/surface-evidence.json.

## 2026-11-01 — Native Windows performance counter qualified

Wine4ad4696,88 patches adds protocol32 NtQueryPerformanceCounter from existing
architectural monotonic microseconds, converted to100ns at Wine10MHz. HOST4
sanitizer markers/AROS compile and strict Windows advancing/optional-frequency/
shared-interrupt-origin/null-output plus W-CON/font/TLS73/caret/native-window/
message/resource gates PASS. Full88-patch replay matches; input hashes unchanged.
Editor debug first launch failed ENOSPC before QMP; failed profile cleaned and a
fresh isolated single-VM diagnostic observes successful QPC calls, pending122
and NT0x5b wait entry. Debugger1 interrupts before return at native PC73144158;
no message-loop wake or GUI acceptance. Both runs terminal and disks cleaned.
Evidence: wincompat-aros/docs/desktop/performance-evidence.json.

## 2026-11-01 — Owned caret state qualified under AROS/QEMU

Wine973a20e,87 patches implements196/197 with per-input HWND/rectangle, hide/state,
shared publication and window retirement. HOST six markers/layout/AROS compile
and strict Windows position/extent/toggle/RO snapshot/retirement plus complete
W-CON/font/TLS73/shared-clock/native-window/message/resource regression PASS.
Full87-patch replay matches and runtime inputs are unchanged. No rasterized
caret/blink, native input or editor acceptance. W-SRF software surface plan records
actual Wine flush coordinates/lifetime and Native opaque pixel format boundary.
Editor debugger0 passes197/queue113 and stops before NT49 NtQueryPerformanceCounter; provider status not observed. Both runs terminal, debugger disk/replay removed.
Evidence: wincompat-aros/docs/desktop/caret-evidence.json.

## 2026-11-01 — Live readonly Windows shared clocks qualified

Wine71d34b3,86 patches publishes owned KUSER_SHARED_DATA at7ffe0000 through
API31 aligned atomic writes. HOST rollover/rollback/intermediate tuple and
failure tests, pinned layout and AROS compile pass. Strict coherent Windows
busy-loop ticks, UTC/interrupt/profile/RO protections and W-CON/font/TLS73/
window/message/resource regressions PASS; updates16617, backing closed.
Independent debugger confirms AP3 readonly EL0 leaf; editor passes its old clock
fault and reaches197 set_caret_info. Full86-patch replay matches. Coordinator
publishing during blocking services is unqualified. No GUI pixels/input/editor
or x64 acceptance. Evidence: wincompat-aros/docs/desktop/kuser-evidence.json.

## 2026-11-01 — Update regions and generated WM_PAINT qualified

Wine94ce36d,85 patches: iterative update selection, screen/clip replies, deferred
NC/erase/client validation and generated WM_PAINT with real owner retirement.
HOST14 desktop/5 queue sanitizer/layout/AROS compile and strict Windows wire
paint/region plus W-CON/font/TLS73/native-window/message/resource gates PASS.
Full85-patch replay matches. Editor passes163/160 then faults at NtGetTickCount
reading7ffe0320. Independent debugger verifies live code/pointer and AP0 leaf;
KUSER data mapping is absent, no native/global permission bypass justified.
No completed user32 loop/pixels/editor acceptance. Evidence and diagnosis in
wincompat-aros/docs/desktop/update-region-evidence.json and tick-data-diagnosis.json.

## 2026-11-01 — Layered attributes and first-set repaint qualified

Wine8987e1a,84 patches: owned key/alpha/flags, style/initialization gates and
first-set staged frame/child redraw; uninitialized layered placement suppresses
repaint. Shared redraw wrapper also balances NULL-HWND desktop leases. HOST
13 desktop/4 queue markers and strict coherent Windows metadata/paint plus
W-CON/font/TLS73/native-window/message/resource gates PASS. Full84-patch replay
matches. Editor passes275 (expected ordinary-window1400), then placement, and
reaches163 NONCLIENT|ERASE update-region (debugger0, exploratory FAIL).
No alpha/color-key composition, native content or full GUI acceptance. Evidence
wincompat-aros/docs/desktop/layered-evidence.json.

## 2026-11-01 — Owned Windows posted messages qualified

Wine8240665,83 patches: native FIFO with owned binary payloads, peek/remove,
complete-size overflow, filters, quit/hotkey state, window purge and bounded
rundown. HOST sanitizer/layout/AROS compile plus6 publication failures pass;
strict coherent QEMU actual Windows1025-byte transport/parameters/filters/quit/
recursive purge plus W-CON/font/TLS73/native-window/resource gates PASS.
Full83-patch replay matches. Actual editor passes119, constructs main native
480x320 HWND0x10028, then unsupported275 layered-info is captured (debugger0,
exploratory FAIL). No pixels, complete user32 loop, input or editor acceptance.
Evidence wincompat-aros/docs/desktop/posted-message-evidence.json.

## 2026-11-01 — Wine driver reaches real Intuition window ownership

Independent debugger captures nodrv_CreateWindow returning0. Wine db51176,
82 patches installs an AROS user driver with copied window lifetime/placement
messages. Native coordinator validates HWND/thread identity and owns real
Intuition top-levels/public titles plus child records. Windows bridge fixture
opens480x320, updates/hides/closes; opened1/closed1/live0/forced0. Strict coherent
QEMU plus W-CON/font/TLS73/file/thread/output/resource regression PASS. Actual
editor creates an internal1x1 native window, then unsupported119 MSG_POSTED
WM_PARENTNOTIFY is captured (debugger0, exploratory FAIL). No pixel, native input
or usable editor claim. Evidence wincompat-aros/docs/desktop/native-window-evidence.json.

## 2026-11-01 — Native redraw transactions qualified

Wine f64393b,81 patches: owned client/window regions, descendant clipping/DPI/RTL,
invalidate/validate/erase/frame/internal flags and transactional publication.
HOST desktop/queues and AROS compilation pass; full81-patch replay matches.
Strict QEMU actual Windows redraw/constant-count QS_PAINT reassertion plus font,
W-CON/TLS/file/thread/output/zero-resource gates PASS. Editor passes165, later
exits2 during window creation; debugger1 waiting on nonreturning termination is
exploratory FAIL, no native GUI claim. Next inspect native driver callback before
presentation implementation. Evidence wincompat-aros/docs/desktop/redraw-evidence.json.

## 2026-11-01 — Editor supplies a real font and reaches redraw

The standard Windows GUI diagnostic optionally embeds Wine Tahoma with
AddFontMemResourceEx; baseline headers stay pinned, font/SFD notices recorded.
PE compiles and actual AROS/QEMU editor proceeds past its previous font fault
to redraw_window165, INVALIDATE|ERASE for EDIT HWND0x20030, rect[1,1,435,17].
Native redraw provider remains unsupported; no GUI acceptance or presentation.
[Observation](docs/desktop/editor-font-evidence.json).

## 2026-11-01 — First real GDI glyph and font metrics under AROS

Wine438bb24,80 patches: readonly font-directory backup-intent admission passes
HOST/native checks. Genuine Windows memory-font probe registers Wine Tahoma,
verifies face/metrics/Unicode extent and obtains gray8 A glyph16x18/133 ink
pixels. Windows writes PGM; maintained read-only extractor binds actual PE,
verifies unchanged stopped disk and saves raw/1x/zoom PNG. Strict coherent QEMU
W-CON/TLS/thread/file/resource gates and full80-patch replay PASS. Independent
native debugger identified14 builtin cached user32 classes with no window users
being checked before owner destruction; cleanup order fixed, all zero-resource
checks and exact atom baseline retained. No native window/presentation/input or
full editor/x64 claim. Evidence: wincompat-aros/docs/desktop/font-glyph-evidence.json.

## 2026-11-01 — Readonly file data views qualified

Backend65cb2c7,79 patches: actual read-share3 admission and immutable whole-file
raw SEC_COMMIT/PAGE_READONLY snapshots, independent of PE validation. Native
producer zero-pads/stages/publishes real RO MEM_MAPPED storage. Genuine Windows
17-byte file/section close-lifetime, exact bytes/padding, nonimage query, readonly
metadata, refused write promotion and unmap/stale checks pass with strict coherent
QEMU W-CON/resource gates. HOST sanitizers/layout/AROS compile and full79-patch
replay pass. GUI font-file opens reach genuine NOT_FOUND; next boundary is fonts
directory read80100000/share3/options4021. Fonts/metrics/glyphs pending; live
writer coherence/offset/writable mappings unsupported. No OS/SDK change.
Evidence: wincompat-aros/docs/desktop/readonly-file-evidence.json.

## 2026-11-01 — Static FreeType binding and new DLL regression

Wine3faced2,78 patches: direct FT bindings and guest NT font mapping compile,
full Win32u links1544 exports and DLLedf6371c loads under coherent AROS with
W-CON/TLS/USER/window/queue/resource gates PASS. Actual GUI reaches builtin
font-file opening after backend initialization; read-share3 is refused by the
existing file admission profile. Raw readonly sections/font deployment and
metrics/glyphs remain pending. Maintained pinned FreeType recipe records42
COFF-ARM64 objects and FTL notices. Object timestamps differ from exploratory
build, but substituting maintained archive produces a byte-identical qualified
DLL. Full78-patch replay passes. Earlier DLL394d33a5 preserved; no OS/SDK changes.
Evidence: wincompat-aros/docs/desktop/font-backend-evidence.json.

## 2026-11-01 — EDIT font metrics fault diagnosed and FreeType built

Moved retained restricted-result prints before admission checks; unchanged strict
W-CON regression passes. Actual GUI status-2/ESR92000006/FAR70 maps to gdi32
ScriptString_pSize RVA56aa4. Independent loader inventory and function probe
show valid font object but GetTextMetricsW0, E_INVALIDARG and NULL script cache.
Pinned ScriptStringAnalyse ignores shape/place errors; PE FreeType backend is
disabled. No speculative Wine null guard or fabricated metrics added. Official
unmodified FreeType2.14.3 pin0a0221a1 fetched with push disabled; Windows ARM64
static archive builds (42 COFF objects). FTL notices/attribution recorded; archive
is not linked or executed. Font integration and real glyph qualification pending.
Evidence: [font diagnosis](docs/desktop/font-diagnosis.json).

## 2026-11-01 — Native cursor query/count qualified

Backend1a63ad0,77 patches: native279 reads retained desktop cursor and owned
input handle/count, validates actual ICON USER identity and publishes staged
shared input updates. Position/clip remain explicitly unsupported. Windows
handle/type/count/RO sequence checks and strict coherent QEMU W-CON/resource
gates pass; HOST independent owners/overflow/three publication failures, layouts,
AROS objects, desktop regression and full77-patch replay pass. LLDB revealed
an existing queue destroy retry loop after poisoned desktop cleanup; retirement
now drains ownership while retaining failure. No physical pointer/native image
or graphical presentation claim. Evidence: wincompat-aros/docs/desktop/cursor-evidence.json.

## 2026-11-01 — Window parent and orphan ownership qualified

Backend646fc87,76 patches: native149 real reparent/top relink, shared DPI
inheritance, cycle/root/orphan checks and irreversible NULL detach retaining
parent ownership. Descendants of orphans reject reparent/new-child admission;
cross-thread input attachment stays explicitly unsupported. HOST sanitizers,
pinned layouts/AROS compile, full76-patch replay and actual Windows ARM64
reparent/tree/detach checks pass with strict coherent QEMU W-CON/resource gates.
Actual GUI main and IME titles pass; prior trace identifies149 during IME
teardown. Firmware timing failures and1024-step trace exhaustion are retained
as observations, not Wine failures. Evidence: wincompat-aros/docs/desktop/window-parent-evidence.json.

## 2026-11-01 — Owned Unicode window text qualified

Wine backend92d8ac1,75 patches: native157/158 exact UTF16 ownership, odd tails,
short reads/full count, clear, replacement preservation and4MiB aggregate cap.
HOST sanitizers/layout/AROS compile, queue regression, full patch replay and
genuine Windows1026-byte fragmented/independent-window fixture pass. Strict
coherent AROS/QEMU passes W-CON and all prior resource gates. First attempt
timed out inside UEFI before AROS boot (independent stopped-guest capture);
unchanged binaries pass fresh retry. Native presentation/input remain pending.
Evidence: wincompat-aros/docs/desktop/window-text-evidence.json.

## Hierarchy and point queries qualified; GUI reaches window title storage

Patch0074 implements parents/tree metadata, linked lists, class/thread/desktop
filters and iterative point candidates with DPI/custom/style rules. HOST checks
nested postorder hits, negative DPI, named-class folding, rights and both short-
reply contracts. Windows reads real parent/tree/list/class/point data after
placement, repeats at144 DPI and verifies disabled-child exclusion. Layout/AROS
compile,74-patch replay, queue regression, PE and coherent QEMU pass; W-CON/prior
gates drain. Actual GUI completes153 then requests set_window_text158 with the
54-byte UTF16 title Wine ARM64 — document probe. No physical input/pixels or
editor/x64 claim. Disk exhaustion initially blocked packaging/replay;233 identical
terminal bundle pairs were deduplicated with both profile locks, matching
SHA/mode/owner and no open consumers. All paths/bytes retained; about5.1GiB
reclaimed and accepted source/SDK/images untouched. Retry receipts remain separate.
[Evidence](docs/desktop/hierarchy-evidence.json). No core/product pin change.

## Nonzero window placement and paint ownership qualified under QEMU

Patch0073 copies real window/client/visible/surface/valid rectangles and updates
linkage, monitor DPI, SHOW/HIDE and RTL child anchors. Geometry/pending-region
staging rolls back invalid/overflow/allocation failures; queue publication failure
is fail-stop. Exposure conservatively invalidates visible affected-desktop
windows, potentially repainting more pixels than Wine's minimal algorithm.
Pending paint survives a tiny surface, validates on hide/destruction and drives
real QS_PAINT counts/wake events. HOST checks changed-bit reassertion when adding
pending windows, last-owner clearing, rollback and publication failures.
Actual Windows positions/shows main and child, reads child SCREEN[88,68,288,168],
checks actual RO paint readiness and hides/drains. Layout/AROS compile,73-patch
replay, PE and coherent QEMU pass; W-CON/prior gates drain. Actual GUI accepts
its initial[80,60,560,380] placement and reaches153 get_window_children_from_point.
No native OS presentation/pixels, paint-message delivery, editor or x64 claim.
Software-surface profile; pixel-format/layered placement explicitly refused.
OS/product pins unchanged. [Evidence](docs/desktop/placement-evidence.json).

## Region queries qualified; actual GUI reaches window placement

Patch0072 adds ordered child linkage, owned custom shapes, visible/client/surface
clipping and region queries160/161. Final coverage includes software surface
contributions from children beyond a narrow parent visible rectangle. HOST exercises nonzero sibling order, opaque/
transparent/minimized ancestors, custom/RTL/surface clipping and short replies.
Production algebra runs under AROS with nonzero area/count and overflow checks;
strict WCONREGION marker is required. Windows verifies actual initial empty
visible regions, absent custom/hidden surface state and short-buffer semantics.
Layouts/AROS compile,72-patch replay, queue regression, PE and coherent QEMU pass;
W-CON/prior resource gates drain. A compiled assertion caught the previous name
error:161 is get_window_region,160 is get_visible_region. Initial preflight
refused before QEMU; corrected names/layouts and independent trace correction
are recorded without rewriting original receipts. Actual GUI reaches set_window_pos155:
[80,60,560,380], flags0x3c, monitor96, surface1 and three extra rectangles.
No placed/presented window or editor/x64 acceptance. Pixel-format surface
composition remains explicitly unsupported. Accepted OS/product pins unchanged.

## Region algebra foundation passes HOST and AROS compilation

Patch0071 adds owned canonical y/x-banded union/intersection/subtraction and
checked translation. HOST sanitizers compare1000 rectangle sets against an
independent cell-coverage oracle, exercise aliasing/edge coalescing, five injected
allocator failures, cap exhaustion and preserved state on invalid translation.
Production AROS object compiles;71-patch replay and desktop/queue header
regressions pass. Shared rectangle declaration moves to server_region.h and
input tracking follows it. The initial desktop harness list edit shifted its
positional indexes; compilation refused before running tests. Appending the
header receipt input preserves those indexes; corrected regression passes.
No region API has executed through Wine/AROS, and server161 is not implemented
by this component. Accepted70-patch runtime remains the GUI startup reference.
Native linking/visibility/serialization are next; no native pixels/editor/x64.

## Initial rectangle queries qualified; GUI reaches visible-region calculation

Patch0070 adds owned empty-initial rectangle state and server156 coordinate/DPI
queries. Native geometry-owner API supports subsequent placement integration;
HOST tests populate it for nonzero parent/client/window/screen transforms, RTL,
negative96-to144 DPI, monitor defaults and checked overflow. Actual Windows
checks genuine initial empty rectangles, invalid/stale queries and all spaces.
Layouts/AROS compile,70-patch replay, queue regression, PE and coherent QEMU pass;
W-CON/prior gates drain. Actual GUI then requests get_visible_region161 for
main HWND0x10028,flags0. No nonzero Wine-driven placement or native pixels claim;
server155 linking/exposure/paint invalidation remains separate. Signed64 math
intentionally avoids wrapped coordinates. OS/product pins are unchanged.

## Window metadata qualified; main window requests screen rectangles

Patch0069 implements real get/init/set window information: style/exstyle,
Unicode mode,64-bit id/instance/userdata and class-sized extra bytes. Bounds
validation precedes mutation; unaligned partial accesses preserve neighboring
bytes and return real previous values. Style changes apply Wine's window-edge
rules and retain pending nonclient paint, without pretending to deliver paint.
HOST sanitizers, layouts/AROS compile,69-patch replay, queue regression, PE and
coherent Windows QEMU pass; W-CON/prior resource gates drain. Actual GUI finishes
init_window_info147 and reaches get_window_rectangles156 for main HWND0x10028,
SCREEN-relative3 at96 DPI. Geometry/presentation are next; no visible pixels,
editor/two-instance or x64 acceptance. No OS/product pin change.

## Ordinary window lifecycle qualified; application main HWND allocated

Patch0068 creates real thread-owned window records with class/window references,
desktop pins, zeroed extra bytes, native identity and shared class/DPI payload.
Native queue preparation precedes successful creation. Parent destruction walks
children iteratively; owner destruction clears independent owner relationships.
Thread/process rundown revokes USER/shared identities and releases all owners.
HOST includes six allocation/four retirement publication failures. Layout/AROS
compile,68-patch replay, queue regression, PE and coherent QEMU pass; W-CON/all
prior gates drain. The initial fixture incorrectly supplied a base atom for a
versioned class; debugger captures BAD_HANDLE. Corrected Windows fixture passes
the real full name, verifies main/child/owned metadata and complete teardown.
Actual GUI creates main HWND0x10028 then requests init_window_info147, still
unsupported. No visible pixels/native presentation or editor/x64 acceptance.
[Evidence](docs/desktop/window-lifecycle-evidence.json). No core/product pin change.

## Client USER identities qualified through genuine Windows requests

Patches0066/0067 add owned client tokens for menu/icon/window-position/
accelerator/input-context objects in the real USER allocator. Generic native
window/hook allocation is refused. Wire277/278 validates fixed request shape;
the controller resolves thread identity from its native channel registry.
Typed free preserves aliases/generation checks. Windows reads real RO entries,
checks wrong/stale frees and deliberately leaves an icon for native stopped-
process rundown. HOST sanitizers, layouts/AROS compile,67-patch replay, desktop
regression, PE and coherent QEMU pass; W-CON/all previous gates drain.
Independent GUI inspection allocates a real icon, resumes callbacks and
requests create_window142 for class PomAROSWineDiagnostic, the application
main window; native creation is the next unsupported service.
The accepted core/SDK/image and product pins are unchanged. Icon pixels,
native presentation, visible editor/two-instance and x64 remain unqualified.

## Monitor topology qualified; GUI reaches icon USER allocation

Patch0065 owns Wine-supplied monitor arrays per station and publishes their
64-bit epoch to all associated desktop shared payloads. Identical data keeps
the epoch; changes/explicit increments advance it; later desktops inherit it.
Staged allocation and fail-stop shared-write handling preserve ownership.
HOST sanitizers include six publication failures; pinned layouts/AROS compile,
65-patch replay, station/queue regressions, PE and coherent QEMU pass. Actual
Windows checks real RO mappings across existing/later desktops. W-CON and all
prior resource gates drain. Actual GUI successfully publishes monitor topology,
then reaches server277 alloc_user_handle, type3 ICON, still unsupported.
No native presentation, visible window/editor or translated x64 acceptance.

## Value deletion qualified; GUI reaches monitor topology publication

Patch0064 adds NtDeleteValueKey using owned counted names, KEY_SET_VALUE and
actual timestamp/value-byte accounting. HOST tests verify a live immutable query
completes after another channel deletes its source value; clock failure preserves
storage. Actual Windows tests delete260-byte names/513-byte data, case/default
values and link targets, preserving old target handles. HOST/layout/AROS compile,
64-patch replay, link/metadata regressions and coherent QEMU pass; W-CON/all prior
GUI gates drain. Actual GUI gets NAME_NOT_FOUND for an absent optional value,
then writes its real modes and asks set_winstation_monitors(server173): primary
raw/virtual1024x768,96 DPI, increment0. Monitor publication remains unsupported.
No fabricated value success or native display/window/editor/x64 acceptance.

## Owned registry links qualified; GUI reaches value deletion

Patch0063 implements normal/volatile symbolic key creation and owned target
resolution. OBJ_OPENLINK selects the final link; intermediate links follow.
Only REG_LINK SymbolicLinkValue may be written on actual link nodes. Existing
handles retain selected targets after retargeting; malformed/dangling/cyclic
lookups refuse and creation through a final dangling link uses the real parent.
HOST sanitizers, pinned layout/AROS compilation,63-patch replay, value/metadata
regressions and real Windows QEMU pass. Native Windows verifies create/collision,
OPENLINK versus ignored OPEN_LINK, retargeted/retained handles, intermediate
lookup, output clearing and cycles. W-CON/prior gates drain on accepted utility51
cohort; no core change. Actual GUI now creates its video links and reaches
NtDeleteValueKey0x8f before execution. No visible window/editor/x64 acceptance.

## Shared64 LUIDs qualified on SMP; display initialization reaches registry links

Generic core GetUniqueID64 uses utility51 vector67 and one resident counter,
serialized by a shared semaphore. It starts above the32-bit range and refuses
sticky exhaustion instead of reusing IDs. Frozen coherent SDK/source d0110a1e1f
build/package and actual QEMU pass; public main64fd7804ff differs only in README
and corrected AROS license comments, verified separately. Old accepted cohort
and product pins stay intact. Patch0062 uses protocol28 and this native provider.
HOST/layout/AROS compile,62-patch replay and actual Windows PE/QEMU pass. Native
workers on CPU0/1 allocate8192 distinct IDs and join; actual Windows main/two
workers verify48 IDs, an extra unaligned output and null refusal. W-CON and all
previous GUI gates drain. Actual GUI gets LUID4294975490 and reaches NtCreateKey
REG_OPTION_CREATE_LINK|VOLATILE(3), refused as unsupported. No visible window,
two independent applications or translated x64 qualification.

## Native display UUID entropy qualified; next request is a LUID

Patch0061 implements Wine SystemInterruptInformation entropy using the existing
native AROS getentropy/entropy.resource provider. HOST injected-provider tests,
pinned24-byte layout/AROS compilation,61-patch replay and genuine Windows QEMU
pass. Windows checks short sizes, unaligned output, untouched tails, optional
length and distinct reads. Provider failure never publishes partial bytes.
W-CON and all previous GUI prerequisites drain. Actual GUI receives SUCCESS for
class23 in uuid_create and proceeds to NtAllocateLocallyUniqueId0x68; no LUID
status has returned. No core/product/M1/GPU/Apple changes or cryptographic-quality
claim. No visible window or full editor/x64 qualification.

## Registry value enumeration qualified; GUI reaches UUID entropy

Patch0060 implements genuine NtEnumerateValueKey Basic/Full/Partial over owned
values, with pinned returned-prefix lengths and short BUFFER_OVERFLOW behavior.
HOST sanitizers/layout/AROS compile,60-patch replay, value regression and actual
Windows QEMU pass. Windows checks543-byte full results,249-byte overflow,23-byte
name prefixes, default values, tiny partial buffers and unchanged error outputs.
HOST verifies snapshots across replacement/handle close. Full W-CON and previous
GUI prerequisites drain. Real GUI passes value enumeration and creates Wine's
virtual-adapter registry path, then SystemInterruptInformation class23 returns
NOT_SUPPORTED inside sysparams.c uuid_create. This Wine class uses entropy,
not actual interrupt counters. SDK-frozen getentropy/entropy.resource exist;
next wire the real provider. No visible window or translated x64 qualification.

## Native registry metadata qualified; GUI reaches value enumeration

Patch0059 preserves key/value name spelling, retains modification timestamps
from the native realtime provider and implements NtQueryKey/NtEnumerateKey over
owned storage. HOST sanitizers/layout/AROS compilation,59-patch replay, existing
value/clock regressions and genuine Windows QEMU pass. Windows verifies real
time bounds, child statistics/order,384-byte enumeration, odd249-byte overflow,
short-header/error output preservation and rights. W-CON and all prior GUI
prerequisites drain cleanly. Independent GUI inspection observes NtEnumerateKey
return INVALID_HANDLE for handle0, then NtEnumerateValueKey0x13 is the next
unimplemented request. No visible window or full editor/x64 claim.

## Native mutants qualified; display initialization reaches key enumeration

Patch0058 provides typed native mutex ownership, Unicode names, recursive waits,
nonowner refusal and abandonment on thread retirement. HOST sanitizers, Windows
layout/AROS compilation,58-patch replay and base wait/queue regressions pass.
Actual Windows workers under coherent QEMU verify one thread exiting while
holding a mutex and its peer receiving abandoned ownership, then releasing it.
W-CON and prior regressions pass with zero retained mutant/domain resources.
Independent debugger captures the actual display_device_init name, successful
creation and acquisition. The next genuine GUI boundary is NtEnumerateKey0x32,
handle0/index0/class1; it is stopped before the unimplemented call returns.
No visible window, cross-process mutex or x64 execution is claimed.

## NT atom query qualified; display metadata permission denial diagnosed

Patch0057 adds real AtomBasicInformation via immutable224-byte copied fragments.
HOST/layout/AROS compile,57-patch replay, Windows PE and coherent QEMU pass.
Main/workers verify255-character names, metadata, optional lengths, sentinels,
truncation and errors; registry65534-byte and all prior regressions remain clean.
The GUI advances past atom0's correct INVALID_PARAMETER, then requests exit3.
Live-byte-verified CRT breakpoints identify sysparams.c1846 !list_empty(&gpus):
add_gpu returned when the private Enum key's parent denied creation. Explicit
GUI profile grants on three parents let Wine create its own metadata; a focused
Native Windows child-create test and full regression pass. The actual GUI then
creates Enum successfully and reaches NtCreateMutant0x7e. No fake GPU/GUID,
physical GPU change, visible window or game qualification is claimed.

## Root properties advance Wine to the NT atom query

Patch0056 owns per-window opaque properties with independent global-atom refs,
Unicode matching, enumeration and removal. HOST sanitizer/layout/AROS compile,
desktop/queue regressions,56-patch replay and coherent QEMU pass. Actual Windows
root HWNDs verify Unicode aliases, opaque64 and zero values, isolation,
enumeration/removal and named-property cleanup; global atom baseline returns23.
The real GUI now gets absent display property0 and reaches NtQueryInformationAtom
0xbf(atom0,class0,size4096,ReturnLengthNULL). Pinned unix/sync.c expects
INVALID_PARAMETER for this input; do not invent a GUID or atom info. The first
capture interrupted with T02 before property handling; isolated fresh capture
reached this boundary, without a speculative guest fix. No visible GUI claimed.

## Native thread queues advance the real GUI to window properties

Patch0055 owns actual queue/input slots, typed synchronization handles and
private manual-reset events, connected to the existing retained waiter. HOST
sanitizers cover real pending/wake/collect, close retention, desktop migration
and six retirement failures. PE/native compilation, base wait/event regressions
and55-patch replay pass. Actual Windows main/workers read RO state, poll empty
queue handles, verify mask publication and refuse NtSetEvent; coherent QEMU
preserves all previous gates and drains every queue/domain owner. The genuine
GUI consumes locator id7/offset1051168 and next asks Desktop0x10020 for property
__wine_display_device_guid (server168). No message delivery/presentation claim.

## Real Desktop and Message roots reach the Wine GUI caller

Patch0054 attaches USER/class/shared ownership to actual per-desktop roots.
HOST sanitizers/layout/native compilation and54-patch replay pass. The real
Windows fixture reads USER identities/window payloads through RO mappings,
checks repeated/per-desktop/default-thread handles and last-close invalidation.
Root detachment releases temporary class references as pinned Wine does.
Final147f15a HOST fault injection verifies compound-close fail-stop after USER
revocation; coherent QEMU preserves all regressions with zero USER/root/domain resources.
Independent debugger proves the real GUI receives both HWNDs after the native
controller explicitly refuses Explorer process creation; its next missing
request is get_msg_queue114. No visible window or input is claimed.
[Evidence](docs/desktop/root-windows-evidence.json).

## Window-owned class metadata and coherent regression

Patch0053 adds retained class references and copied real locators/window-extra
metadata. HOST tests prove two references block destroy without changing atoms,
shared bytes or the client pointer; manager teardown refuses before mutation.
Class acquisition resolves the versioned registered atom, distinct from its
returned base atom. Windows layouts, AROS compilation and53-patch replay pass.
Coherent API31 QEMU preserves desktop/class/registry/TLS/DLL/W-CON and zero
ownership at exit. No actual window exercises the new retention branch yet.
[Evidence](docs/desktop/class-window-evidence.json).

## USER identity mechanism prepared for real windows

The52-patch source adds USER ownership/publication in the actual Wine session
header. HOST sanitizers, pinned Windows layouts, AROS compilation and full
patch replay pass, including nonwrapping generation exhaustion and publication
failure tests. It is not integrated into native requests yet and does not
advance the QEMU window acceptance claim. [Evidence](docs/desktop/user-handles-evidence.json).

## Desktop ownership and actual Default binding

Patch0051 implements desktop objects, shared metadata, live thread/default
bindings, close protection and guarded invalidation. The real Windows fixture
caught a wrong BUSY status; independent packet inspection confirmed it, and
the corrected warning0x80000011 is checked against pinned ntstatus.h. HOST,
PE/native compilation,51-patch replay and coherent QEMU regression pass.
Windows verifies metadata/epochs, aliases/flags, default/current pins, invalidation,
reuse and inheritance in three threads, preserving all prior regression gates.
Actual Win32u creates/binds Default and registers built-in Desktop/Message
classes. A hardware breakpoint proves the Windows application entry; the next
missing server request is get_desktop_window144(force0). Native windows and
font rasterization are not qualified.
Evidence: wincompat-aros/docs/desktop/desktop-evidence.json.

## Common shared-object ownership qualified

Patch0050 extracts class slot allocation/publication into one session-wide
owner of offsets, IDs, sequences and poison. HOST interleaves actual classes
with another payload, checks retained-slot zeroing, independent lifetime,
ID/sequence/extent limits and every publication failure. Class and store
HOST/layout/native compilation checks and50-patch replay pass. Coherent QEMU
preserves class RO-byte checks, stations, registry65534-byte transfers, TLS73,
Win32u lifecycle and W-CON; no active slots or bookkeeping remain at shutdown.
This is a prerequisite for actual desktop metadata, not desktop/GUI acceptance.
Evidence: wincompat-aros/docs/desktop/shared-objects-evidence.json.

## Window-station lifecycle and actual WinSta0 assignment

Patch0049 adds real station names/handles/flags and process bindings, canonical
object-directory checks and counted NT close protection. HOST/layout/native
checks,49-patch replay and coherent AROS/QEMU pass. Windows exercises Unicode
NLS folding, duplicate handles, shared flags, NtClose/server-close refusal and
rebinding, then preserves the registry/TLS/DLL/class/W-CON regression. Rundown
leaves no station or binding. Actual Win32u creates WinSta0, assigns it and sets
visible flags; the next captured request is get_thread_desktop182, tid1.
No desktop/window/font rasterization is claimed.
Evidence: wincompat-aros/docs/desktop/winstation-evidence.json.

## Typed registry values and immutable query snapshots

Patch0048 stores raw typed values through copied uploads and collects immutable
partial-information snapshots. HOST covers replacement while collecting, foreign
channels, stale tokens and wrong cursors. Coherent AROS/QEMU passes65534 data
bytes with a260-byte name, large/short/overflow queries, replacement, default
values and write denial, plus73 TLS clears, Win32u lifecycle, classes and W-CON.
The source audit aligned mandatory ReturnLength and short header writes with
pinned Wine. Full48-patch replay passes. Native shutdown verifies no retained
query or value bytes. Internal transport chunks no longer consume an artificial
1024-NT-call quota; the existing supervisor bounds runs. Actual init_user passes
Codepages/LogPixels writes and reaches further registry initialization.
Evidence: wincompat-aros/docs/desktop/registry-values-evidence.json.

## Native key creation and real font hierarchy

Patch0047 supplies bounded normal/volatile key creation, parent/root rights,
failure-atomic publication and created/existing dispositions. HOST sanitizer,
PE/native compilation,47-patch replay and coherent AROS/QEMU regression pass.
The actual Wine font helper creates Software/Wine/Fonts and then requests a
REG_SZ Codepages value containing1252,437. The independent debugger captures
that next boundary; no window or font rasterization is claimed.
Evidence: wincompat-aros/docs/desktop/create-key-evidence.json.

## Extended registry opens qualified

Patch0046 admits normal NtOpenKeyEx through the existing owned-name transport,
resolves MAXIMUM_ALLOWED against real provisioned rights and clears failed
output handles. Independent GUI capture identified the current-user-key open
with zero attributes/options. HOST/native compilation,46-patch replay and
coherent AROS/QEMU pass, including granted query rights, denied extra write,
relative missing lookup, TLS, Win32u lifecycle, classes and complete W-CON.
Evidence: wincompat-aros/docs/desktop/open-key-ex-evidence.json.

## Native basic system profile qualified

Patch0045 supplies exact64-byte SystemBasicInformation from AROS-managed memory,
admitted task affinity and the restricted guest aperture. PEB processor count
uses the same profile instead of a constant. Sanitized HOST/layout/native object
checks and full45-patch replay pass. Coherent AROS/QEMU verifies lengths, geometry,
CPU/PEB coherence,73 TLS clears, Win32u load/unload, classes and W-CON with zero
retained resources. See wincompat-aros/docs/desktop/system-basic-evidence.json.
The direct GUI initialization is a separate debugger experiment; no window or
translated x64 execution is claimed.

## Process-wide TLS and complete Win32u lifecycle pass

Patch0044 adds real loader-lock ownership, counted PARKED peer snapshots,
acknowledged guest-side clearing and deferred native work/TEB retirement.
Coherent two-CPU AROS/QEMU passes73 clears, ordinary/expansion values in three
actual Windows threads, maximum index, malformed arguments, dirty scalar
padding and SIMD/FP/NZCV preservation. Win32u load/export/RX-query/unload and
W-CON finish with zero ownership/pages. HOST controls and44-patch replay pass.
[Evidence](docs/desktop/tls-evidence.json).

A fresh GUI diagnostic reaches the direct DLL's actual init_user call to
SystemBasicInformation under independent GDB. The first inspector loop re-hit
its breakpoint without stepping; the corrected inspector captures the caller,
module, TEB/PEB, loader lock and64-byte query. [Capture](docs/desktop/direct-init-evidence.json).
This is an intentional exploratory stop, not a window or GUI acceptance run.
Native SystemBasicInformation is the next provider to implement.

## Win32u DLL linked; real PE services qualified

All46 implementation objects compile and the genuine ARM64 DLL links with1540
spec exports/ordinals plus four known helper exports. Import names are checked
against the actual NT/CRT/kernel32 DLLs; executable writable sections are refused.
Native Wine UTF-8 conversion and real simultaneous SRW readers/exclusive writer
checks pass under QEMU, with classes and W-CON intact and resources drained.
The load/export/MEM_IMAGE query phase reaches FreeLibrary, then stops on
NtSetInformationThread(ThreadZeroTlsCell). Independent GDB captures TLS index1,
class10, size4 and the caller. This missing service remains a real unload gap;
no successful unload or GUI window is claimed. [DLL evidence](docs/desktop/module-evidence.json),
[PE services](docs/desktop/pe-services-evidence.json). Full43-patch replay passes.

## Win32u direct-module compilation advanced

Patch0042 adds the guest PE implementation entry and implementation-side Vulkan
wrapper types. Wine WIDL generates D3D11/D3D12 plus SDK-layer headers in isolated
output.43 of46 sources compile; FreeType, OpenGL and Vulkan still require their
host-library path to be adapted. A real link diagnostic with Wine callbacks,
server transport and existing NT/CRT import libraries identifies nine unresolved
providers and produces no DLL. All42 patches replay identically.
[Evidence](docs/desktop/module-evidence.json). This does not qualify GUI startup.

## Native class metadata read by Wine under QEMU

Patch0041 and the native integration implement create/destroy class requests,
version/base atom ownership and real shared sequence/id/payload publication.
Three Windows threads map two RO views, create/read class metadata, invalidate
and recreate identities, check duplicate/missing errors and close cleanly.
The first coherent runtime passes with W-CON and zero retained resources.
HOST sanitizer suites, actual PE layouts, AROS object builds and full41-patch
replay pass. [Evidence](docs/desktop/class-evidence.json). The user explicitly
authorized continuation below the local quota threshold; no renewed approval
is required for that threshold. Win32u initialization and windows remain next.

## Shared Wine views qualified under QEMU

Patch0040 and the native integration map real shared backing read-only, including
64KiB-offset partial views, with independent retained lifetimes. Three Windows
threads verify mapping rights, metadata, reads after handle closure, denied
write upgrade, interior/stale unmaps and surviving siblings. Full W-CON passes
with exit0 and zero retained resources on the existing API31 coherent cohort.
HOST sanitizers, AROS objects and complete40-patch replay pass. Two diagnostic
failures identified ViewUnmap admission and the wrong native commit primitive;
both are corrected. [Evidence](docs/desktop/shared-view-evidence.json).
Class allocation/seqlocks, visible GUI and translated execution remain pending.

## Named session section opened by real Windows threads

Wine patch0039 adds named shared objects and per-handle rights to the existing
section/namespace tables. The native profile creates1327104 bytes of real owned
shared backing, checked against Wine session geometry. Real NtOpenSection and
NtQuerySection calls from main and both Windows workers verify independent
rights, metadata, short-buffer/type/stale refusals and handle lifetime. W-CON
file/thread/stdout/exit checks pass and backing/domain resources drain.

Three HOST sanitizer suites, Windows layout checks, AROS compilation and39-patch
replay pass. [Evidence](docs/desktop/named-section-evidence.json) binds the native
receipt. Shared views and actual class/session object allocation remain pending;
no GUI claim. Core58162b6789 and product pins are unchanged by this lot.

## Owned shared-backing copies qualified

Generic core API31 adds bounded controller read/write through owned shared
handles, prevalidating complete ranges and refusing closing/publication states,
scratch aliases and writes to executable views. Aligned eight-byte transfers
use atomic operations and full fences. The40-record HOST suite passes. A fresh
coherent SMP SDK/image passes the full native memory regression plus two
controller updates observed through a read-only guest mapping, foreign-owner
refusal, executable-write refusal and zero-resource teardown. Real Wine console
and global/user atom regression then pass on the same core, with independent
stdout reread and two joined workers.

Core58162b67894096998745d8a1694a5deb06b104f8 is integrated on aros-core/main and
origin/main. [Evidence](docs/desktop/shared-copy-evidence.json) records both
runtime receipts. Disposable runtime disks and superseded HOST diagnostics
were removed; the source-bound SDK/image and final evidence are retained.
No product pins, Apple sources or external upstream changed. Wine session
allocation/class metadata and concurrent seqlock readers remain subsequent work.

## Box64EC interpreter DLL built

The pinned unmodified Box64 source builds its ARM64EC DLL with the verified
LLVM-MinGW20261020 archive. Binary inspection verifies CHPE metadata, the ten
interface exports and72 ntdll imports. All names exist in the console ntdll,
but its plain ARM64 ABI and limited NT service profile remain distinct. Box64EC
is the first integration prototype, with FEX retained as an alternative.
[Evidence](docs/desktop/box64ec-build-evidence.json) and
[reproduction](docs/desktop/BOX64EC-BUILD.md) record the build. No translated
Windows program has run under AROS; no upstream changes were made.

## Windows x64 acceptance fixture built

The console builder accepts explicit arm64/x64 targets. The AMD64 PE preserves
the file roundtrip, event synchronization, two workers and checked exit contract,
with a W-XLT marker. Rebuilding the default ARM64 fixture produces exactly the
qualified binary SHA256. [Evidence](docs/desktop/x64-probe-evidence.json) records
imports and identities. No translator has executed this PE. Inspection of
Box64EC additionally confirms CHPE CPU-area, EC bitmap and native NtContinue
dependencies; the plain ARM64 Wine cohort does not satisfy those contracts.

## Separate user atoms qualified under AROS

Patch0038 adds Wine's separate user atom namespace and28 standard names, sharing
one validated case map with the global table. Four HOST sanitizer suites,
real protocol layout checks and38-patch replay pass. Coherent AROS/QEMU verifies
predefined overlapping numeric IDs with different names,500-byte Unicode user
names, partial replies, shared identity across three Windows threads and user
atom survival after global deletion. Existing global-atom and console workload
checks pass, followed by table/case-map cleanup and zero domain resources.
Evidence: wincompat-aros/docs/desktop/user-atoms-evidence.json. No window/class
objects, shared multi-process session, GUI or x64 claim. Class source inspection
identifies real shared session objects as the next dependency; no fake locators
or successful initialization replies were introduced.


## First successful native Wine server operations

Patch0037 implements global add/find/query/delete atom requests using validated
pinned Wine Unicode lowercase data, standard seed names, preserved spelling and
reference counts. Three HOST sanitizer suites, real Wine layout checks and
37-patch replay pass. The opt-in native provider passes coherent AROS/QEMU:
500-byte accented/Greek names, case variants, full and partial reply payloads,
three Windows threads sharing one atom, reference release and final deletion,
checked server errors, then console exit0 and zero domain resources. This
qualifies actual server operations and native reply fragmentation, not public
GlobalAddAtom, user atoms, shared multi-process session state, windows or x64.
Evidence: wincompat-aros/docs/desktop/server-atoms-evidence.json. No kernel or
Apple changes; private profiles without the provider keep their tested refusal.


## Real Wine server call binding reaches AROS

Patch0036 connects the guest Wine server-call header to checked serialization,
native fragments, reply validation and transaction close before publishing data.
Three HOST sanitizer suites cover actual client/channel success and injected
failures. Nine Win32u objects rebuild with direct AROS client references; all36
patches replay. The Windows fixture passes on coherent AROS/QEMU using genuine
SERVER_START_REQ(add_atom), two vectors/500 bytes and wine_server_call twice on
each of three threads, followed by console file/output/exit checks and zero
resources. Missing-provider NOT_SUPPORTED is expected; no atom is added and no
successful native server operation is claimed. Evidence lives in
wincompat-aros/docs/desktop/server-client-evidence.json. No kernel/Apple changes.


## Native fragmented server channel under QEMU

Patch0035 adds bounded per-channel transactions, monotonic tokens, ordered
192-byte fragments, single execution, reply validation and explicit/thread/process
cleanup. Three sanitized HOST suites and35-patch replay pass. The optional
WineProcess native service and Windows packet helper pass coherent AROS/QEMU:
364-byte request upload, duplicate-offset refusal, expected NOT_SUPPORTED without
a provider, repeat-execute refusal, close/stale token, two workers abandoning
transactions, then console file/thread/output/exit checks and zero resources.
Evidence: wincompat-aros/docs/desktop/server-channel-evidence.json. No successful
Wine server operation, real-provider reply payload, GUI or x64 execution is
claimed. No kernel or Apple changes; no debugger was needed for this passing run.


## Checked Wine server request/reply codec

Patch0034 adds the pointer-descriptor to copied-buffer boundary needed for
Wine server transport. Four HOST ASan/UBSan suites and ARM64 COFF compilation
against genuine Wine layouts pass, including malformed/overlap refusals with
unchanged outputs and preservation of failing server status. All34 patches
replay to the recorded tree. No live runtime code consumes the codec yet;
no additional QEMU, GUI or x64 qualification is claimed. Evidence lives in
wincompat-aros/docs/desktop/server-wire-evidence.json.


## Nested ARM64 guest callbacks qualified under QEMU

Patch0033 supplies a per-thread guest callback chain and NtCallbackReturn
restoration, entering the original ntdll KiUserCallbackDispatcher. Win32u guest
objects bind the helper directly. The33-patch replay and nine-object rebuild
pass. A Windows fixture passes on coherent AROS/QEMU: nested explicit/normal
returns, copied arguments, main plus two worker threads, invalid-entry/stack
refusals, then file/output/exit checks and zero domain resources. Evidence lives
in wincompat-aros/docs/desktop/callback-evidence.json. No debugger was needed;
no speculative kernel or Apple change was made. The callback table is controlled
by the fixture: user32 windows, exception unwind, forced simultaneous overlap,
server transport and x64 execution are not qualified.


## Guest Win32u profile and real NT locks

The explicit guest PE profile builds nine genuine Win32u implementation objects
with Windows SEH metadata. An expanded audit compiles42/47 files; Unix loading,
module entry and generated Direct3D headers require further work. All32 Wine
patches replay to the recorded tree. The actual Windows lock fixture passes on
coherent AROS/QEMU using real ntdll: once, static and recursive locks, attributes
and destruction, then the full console workload with exit0 and zero resources.
Contention, SEH dispatch, a linked GUI module, windows and x64 remain unqualified.
Evidence: wincompat-aros/docs/desktop/guest-profile-evidence.json. The console
source/runtime reference is preserved; the opt-in candidate is a separate clean
Wine worktree. No kernel or Apple changes.


## Real user32 initialization reached

The post-realtime GUI run reaches NtUserInitializeClientPfnArrays0x147a. Its
full implementation initializes session/GDI/system parameters/window station
and desktop state, not just a procedure array. The independent debugger captures
ANSI/Unicode/worker tables and the PEB callbacks. A first inspector assertion
incorrectly expected raw user32 control addresses; ntdll/rtl.c returns forwarding
functions. The corrected capture matches actual ntdll Button/Edit symbols.
[Evidence](docs/desktop/user-init-evidence.json) preserves this distinction.

The GUI build now checks the pinned table/TEB/PEB/syscall ABI. The resulting
Windows PE remains byte-identical. Source-only syntax experiments expose the
Win32u Unix/CRT boundary; a declaration-only pthread model is not a runtime adapter.
[Port requirements](docs/desktop/WIN32U-PORT.md) define the next prototype and
retain the full goal. All three diagnostic runs are terminal, disks cleaned
under locks with no consumers. Core, Wine backend and W-CON baseline unchanged.

## GUI realtime service and preserved console baseline

The next real GUI initialization stop was NtQuerySystemTime0x5a. Wine patch0031
adds validated realtime conversion and copied output; integration99db4af uses
the existing shared POSIX CLOCK_REALTIME provider. Two sanitized HOST suites,
31-patch exact replay and AROS compilation pass. The debugger reads a successful
Windows return and the correct epoch timestamp from guest memory.
[Evidence](docs/desktop/realtime-evidence.json) also binds the complete unchanged
W-CON no-debugger regression: PASS_COHERENT_AROS, verified file/two threads/stdout,
exit0 and zero domain resources. No generic kernel change; no GUI window claim.
All guest/build sessions are terminal, disposable diagnostic disks removed and
replay worktree retired. Private patch/integration commits preserve source ownership.

A fetch-only Box64 comparison clone is pinned in sources.lock.json. Source
inspection identifies a dedicated Wine ARM64EC PE/interpreter target despite
stale “no emulation yet” option documentation. The boundary audit records actual
NT/context dependencies alongside FEX; selection and x64 execution remain open.

## GUI CRT ASCII profile dependency corrected

A longer coherent QEMU observation reached DLL initialization and
STATUS_DLL_INIT_FAILED. Pinned source review rejected the initial suspicion
that the preceding SystemBasicInformation refusal caused it: kernel32 ignores
that result. A separate entry/return debugger capture instead proved
NtGetNlsSectionPtr(type11,20127) returned STATUS_OBJECT_NAME_NOT_FOUND.
Wine CRT C-locale initialization requires that actual codepage.

Integration commit b1dfd62 adds --wine-nls-codepage with range/dependency checks,
clean-tree file resolution and existing input hashes. The default four-file
W-CON profile is preserved. A fresh native capture verifies successful ASCII
mapping, all66082 source bytes and zero padding through the69632-byte mapping.
[Evidence](docs/desktop/ascii-evidence.json) retains both failing and corrected
calls; exploratory harness FAIL is not relabelled GUI PASS. Earlier diagnostic
disks were removed under locks after lsof checks. No kernel or Wine backend
change was needed. The next run observes initialization beyond this fix.

## First GUI PE build and loader exploration

Built eight genuine ARM64 Wine GUI/CRT DLLs and a Windows GUI diagnostic with
an EDIT child, resize/focus handling and a message loop. The source-bound
[build receipt](docs/desktop/build-evidence.json) verifies imports and leaves
all three qualified W-CON DLL hashes unchanged. Compilation initially needed
the recorded LLVM tool PATH; the diagnostic uses explicit Win32 headers to
avoid requiring unrelated generated IDL headers.

A fresh coherent QEMU profile executes the loader with these inputs.
[Debugger evidence](docs/desktop/loader-evidence.json) observes image mappings
and ongoing imports at the 35-second observation deadline, not window creation
or a diagnosed failure. The exploratory harness intentionally reports FAIL;
debugger_exit is zero. Runtime session 97076 and both builds are terminal.
Disposable disk images were removed with exclusive profile lock and no lsof
consumer. Logs, binaries and identities remain. No generic core changes.

The [boundary audit](docs/desktop/BOUNDARIES.md) identifies win32u host init,
server state and user callback requirements, plus FEX ARM64EC metadata/NT hooks.
Next: inspect GUI initialization with a longer bounded observation or a selected
loader breakpoint; do not patch a presumed missing service from this capture.

## Desktop application and translated x64 goal

John authorized going beyond the first Wine window. The active goal requires
W-GUI plus a document editor with secondary dialogue, clipboard, overlap/repaint,
file persistence and two independent simultaneous instances (W-APP), and a first
translated Windows x64 console with file/output/exit verification (W-XLT).
The full W-CPU gate retains its broader semantics. See
[the acceptance contract](docs/desktop/GOAL.md). Initial pinned-source inspection
identified the win32u PE/host split; no graphical or x64 runtime result is claimed.
W-CON's qualified cohort stays unchanged. Plan, roadmap and continuation state
are updated; no question is pending.

## W-CON qualified: unchanged Windows ARM64 console and clean shutdown

The no-debugger coherent run passes in62.3 seconds with no supervisor failures.
The unchanged PE verifies34-byte file I/O, two synchronized/joined workers,
values100/101 and both exit codes0; stdout68 bytes are independently reread by
the native caller. Real Wine process detach, native exit0 and zero domain/
service resources complete. All19082 recorded inputs match after the run.
See docs/console/runtime-evidence.json and the requirement-by-requirement audit.
The full W-MEM regression on the same core is preserved; no extra kernel change
was required for final Wine shutdown. No GUI/x86/x64/game/M1 claim is made.

Both private repositories and integrated source revisions were verified; public
core remains93305c7a54e and upstream push is disabled. Replay trees and diagnostic
disks are removed. The supervisor removed the successful run's temporary disk,
so an optional host disk read was unavailable; independent native output reread
and complete receipts establish acceptance. The superseded file-info source was
retired after73 clean submodule reviews and no-consumer checks; local branch
commits were contained in pinned or published refs. Qualified references remain.
Roadmap, plan, consumer/backend contracts, upstream classification and handover
identify the completed console profile and explicit capability limits.

## Complete console path observed; final qualification prepared

Patch30 preserves real Wine process detach before final native EXIT. Three HOST
suites, Windows/AROS compilation and30-patch replay pass. The independent debug
capture verifies both exit phases and all application checks; native joins,
independent68-byte stdout reread, exit0 and zero domain resources follow.
See docs/console/process-exit-evidence.json. The first capture left QEMU stopped
on GDB detach; QMP status proved this, and explicit resume fixed observation.

Enable maintained no-debugger acceptance gates for the real process marker,
unique Windows PASS, independently reread stdout, file preflight and rc0. Full
qualification/audit are pending. Both diagnostic disks and replay worktree were
removed after no-consumer/lock checks. Core/image/product pins unchanged.

## Native stdout write reaches NtTerminateProcess

Patch29 binds a typed inherited output stream with explicit lease ownership.
Three sanitized output suites, the two existing file-I/O suites, Windows/AROS
compilation and complete29-patch replay pass. Native debugger evidence verifies
stdout handle4, the exact68-byte PASS message, NT status0 and IOSB information68,
then NtTerminateProcess(NULL,0). See docs/console/output-evidence.json.
WineRun owns synchronous SYS_Output redirection and an independent reread after
child return, which has not executed yet. Process/domain shutdown is incomplete.
Runtime disk removed under lock after no-consumer check; replay worktree removed.
Core and product pins unchanged; no full console acceptance claim.

## Both exit-code queries reach the exact PASS stdout request

Patch28 adds retained basic thread information; eight sanitized HOST suites,
Windows/AROS compilation and full replay pass. Native capture verifies WaitAll,
values100/101, both GetExitCodeThread results0, handle closes and NtWriteFile's
exact68-byte PASS message. Stdout remains handle0: delivery and process shutdown
are not proven. See docs/console/thread-basic-evidence.json.

Two actual failures were preserved and corrected in integration. SetTaskPri
requires FindTask(NULL), not a null task; the first run crashed there. The next
run exposed exit21 because result.value was used; EXIT returns in result.status,
while value snapshots domain data. Native joins now publish the correct status.
Actual inherited affinity is1 and native priority0 maps to Windows normal8;
this run is not both-CPU Windows scheduling evidence. All diagnostic disks were
removed under their locks after no-consumer checks; replay worktree removed.
Core/image/product pins are unchanged. Full console acceptance is incomplete.

## Native worker exits release the real Windows WaitAll

Integrate patch27 self-termination routing. Seven sanitized HOST suites and
Windows/AROS compilation pass; 27-patch replay matches
8d36f8a9012807536a33a021f5f34c809462ec99. Independent debugger evidence observes
successful parent WaitAll over handles44/48 and values100/101, after both
self-termination requests. The controller publishes readiness only after native
pthread join. The program reaches GetExitCodeThread's class0 query, not yet
implemented. See docs/console/thread-exit-evidence.json. Exploratory harness
FAIL is retained; debugger_exit0 supports this limited observation. Runtime disk
removed under lock after no-consumer check; replay worktree removed. No product
pins changed. Stdout and process shutdown remain incomplete.

## Native last-thread query reaches Wine self termination

Integrate patch26 query routing. Six sanitized HOST suites and Windows/AROS
compilation pass; 26-patch replay matches tree9414ad20066f46c11dc1e15b3a9078035b0f7eb1.
The independent debugger observes class12 returning success/false to the same
worker, followed by NtTerminateThread(-2,0). Native termination/join remains
unimplemented. See docs/console/thread-query-evidence.json. Exploratory harness
FAIL is retained; debugger_exit0 is limited evidence. Runtime disk removed under
lock after no-consumer check; replay worktree removed. No product pins changed.

## 2026-10-31 — Both workers start; an event wait and worker return succeed

Protocol19/native coordination retains event/thread references, deadlines and
terminal wait results, using pre-registration generations and kernel waits.
Four HOST suites, native compilation and25-patch replay pass. A duplicate
NTSTATUS include initially failed compile checks before guest launch and was
removed. The corrected native run creates/resumes both Windows workers and
observes SetEvent, a successful wait return and worker return0; it stops at
ThreadAmILastThread. The returning worker is thread3 while the first wait entry
was thread2, so both waits/parking/join are not claimed. Native exit queries and
termination are next. [Evidence](docs/console/wait-runtime-evidence.json).
The runtime disk is cleaned under lock; no guest remains.

## 2026-10-31 — First actual Windows worker executes through Wine thread startup

The native controller starts a restricted pthread, initializes its separate TEB
and stack, acknowledges native initial suspension, then returns real Windows
handle/CLIENT_ID/TEB outputs. The debugger observes NtResumeThread, child
LdrInitializeThunk, NtContinue and the actual worker entry with argument0. It
stops at the worker event wait. Five HOST transport/lifetime suites, AROS link
and24-patch replay pass. The exploratory harness remains FAIL by design;
debugger_exit0/capture establish only this boundary. The disposable runtime disk
is cleaned under lock after no-consumer verification. [Evidence](docs/console/thread-start-evidence.json).
Wait coordination, both workers joining, stdout and full exit remain required.

## 2026-10-31 — Retained thread metadata foundation integrated

Wine patch23 separates pending/live native ownership from public handles and
retained wait/query references. Close-before-exit, exact live membership,
retained exit259 readiness, foreign/type/access refusals and startup rollback
pass HOST sanitizers. Windows layouts and AROS objects compile;23-patch replay
matches. Native thread transport/scheduling remain the next implementation.
[Evidence](docs/console/thread-object-evidence.json). No guest run was repeated
for this unlinked object layer.

## 2026-10-31 — Actual Windows file roundtrip and event creation observed

Coherent core93305c7a54e builds and passes the full memory regression with zero
retained pages. Native DOS creation/truncation and both sharing refusals pass.
The unchanged Windows console writes34 bytes, repositions, reads identical
bytes, closes its file and creates a manual-reset event. The independent
debugger captures the subsequent NtCreateThreadEx inputs and exits0; overall
exploratory harness FAIL is intentional and not a complete W-CON verdict.
Generic DOS/FAT changes are integrated/pushed to aros-core; product pins and
accepted reference images are untouched. Runtime disk cleanup is recorded.
[Evidence](docs/console/file-runtime-evidence.json). Threads/waits/stdout/shutdown
remain required. Both build54099 and continuation42694 are terminal.

## 2026-10-31 — Retired the superseded failing DOS candidate SDK

With the corrected frozen source building in session54099, the older DOS50.88
SDK was removed after two lsof checks found no consumers. Configuration and
distribution logs were retained alongside the native failure captures and
cleanup receipt in artifacts/w-con-file-info-smp-build/retired-sdk. This frees
about2.4GB; accepted context reference SDK/images remain untouched. The old
frozen source remains available for diagnosis.

## 2026-10-31 — Actual Wine exit dependencies inspected

Inspection of pinned ntdll/thread.c and loader.c identifies ThreadAmILastThread
(class12) before worker cleanup, and the two-stage NtTerminateProcess sequence
around DLL process detach. The thread plan records live-membership semantics
and native join/service cleanup requirements. These paths remain unimplemented;
no runtime claim is added. Coherent FAT build session54099 remains active.

## 2026-10-31 — Thread creation ABI checked against pinned Wine

The existing Windows ARM64 layout gate now checks the two creation attributes,
CLIENT_ID, suspended flag, access mask and ThreadBasicInformation offsets. It
compiles without diagnostics. The next debugger inspector decodes and checks
the actual two attribute records. Native thread creation remains unimplemented;
the coherent FAT correction build continues in session54099.

## 2026-10-31 — FAT exclusive-lock defect diagnosed before Windows entry

The coherent DOS50.88 memory regression passes with zero retained pages. Native
preflight then fails at its readonly sharing check. An independent debugger
captures two distinct successful handles: FAT admitted a reader while an
exclusive lock was held. Generic candidate93305c7a54e rejects conflicts in both
directions. The extracted production admission passes HOST sanitizer checks;
the previous implementation fails the added assertion. A fresh frozen SMP SDK
is building in session54099. Both exploratory disks were removed under their
profile locks after confirming no consumers. No Windows file/event success is
claimed. [Evidence](docs/console/native-open-evidence.json).

## 2026-10-31 — Event transport linked; coherent runtime qualification started

The DOS50.88 SMP SDK and full distribution finish successfully. Packaging passes
and the complete memory regression is running in session87911. Wine patch0022
passes HOST object/transport/layout tests, ARM64 compilation and22-patch replay;
WineProcess links with event creation/signaling. The prepared debugger now also
checks NtCreateEvent return and captures the first NtCreateThreadEx request.
No native Windows file/event result is claimed until that run completes.
[Event transport evidence](docs/console/event-transport-evidence.json).

## 2026-10-31 — Event state foundation and loader wait dependency

Wine patch0021 passes HOST sanitizer/layout and AROS object checks for retained
event state, access and lifetime. It has no event syscall or wait integration.
Pinned Wine critical-section contention can use thread-ID alert waits; the
thread plan records that dependency separately from user APCs. Distribution
build session65707 remains active; its detailed log is vm-distribution.log.
[Event evidence](docs/console/event-object-evidence.json).

## 2026-10-31 — SMP core and WineProcess link pass

The corrected a58239cae6d SMP core build completes with exit0, including the
new DOS/FAT implementation. WineProcess and the complete patched backend link
against that SDK without diagnostics. Distribution construction remains active
in session65707; no QEMU execution is claimed. The compilation receipt is bound
in [file I/O evidence](docs/console/file-io-contract-evidence.json).

## 2026-10-31 — File data contract and corrected SMP build

Wine patch0020 passes six sanitized HOST suites, pinned layouts, AROS backend
compilation and20-patch replay. Native provider syntax checks against the new
headers; runtime remains pending. The first SDK configure omitted --smp and
failed with missing restricted wait symbols. Its unused SDK was removed after
consumer checks; the corrected SMP build is running on unchanged core source.
The debugger workload is prepared to check the real Windows file roundtrip
and stop at NtCreateEvent. [Contract evidence](docs/console/file-io-contract-evidence.json).

## 2026-10-31 — Native open outcome candidate building

Core task branch a58239cae6d adds DOS OpenWithInfo and a FAT outcome packet.
Actual helper/operation HOST sanitizer checks pass with mocked IPC/storage.
A frozen coherent SDK/distribution build is running; no native acceptance yet.
The WineProcess provider and separate native create/truncate/sharing preflight
are prepared locally, pending compilation and supervised execution. See the
continuation document for the live session and exact commands.

## 2026-10-31 — Create-file contract and mutation ordering

Wine patch0019 handles the captured create request and reserves the Windows
handle before any provider mutation. Sanitized create/directory/read/section/view
checks pass; Windows layout, ARM64 assembly and the API30 WineProcess compile.
No new runtime run: native create provider awaits atomic DOS result reporting.
The19-patch replay matches; its temporary worktree is removed.
[Evidence](docs/console/create-contract-evidence.json).

## 2026-10-31 — Windows console enters and calls NtCreateFile

The full coherent API30 QEMU suite passes37 required markers, rc0 and zero
retained backing. Generic core changes and the extended HOST admission check
are integrated/pushed to aros-core/main11fb65d52c7; the frozen production SDK
remains bound to a45bc86104d. The owned task worktree/branch were removed.
Actual Wine NtContinue restores distinct GP/SIMD/FP/NZCV patterns and preserves
x18 for FULL. A separate unmodified run reaches mainCRTStartup through kernel32
BaseThreadInitThunk. Its real NtCreateFile targets the roundtrip file with
access0xc0100080, disposition5 and options0x60; stack ULONG padding is nonzero.
The missing writable-file path is next. Stdout, Windows threads and complete
shutdown remain unqualified. All debugger runs exit0 but keep exploratory FAIL
receipts; their disks were removed under locks after no-consumer checks.
[Kernel evidence](docs/memory/context-restore-evidence.json),
[Wine/console evidence](docs/console/context-evidence.json). Product pins and
previous qualified references are unchanged. No upstream submission was made.

## 2026-10-31 — Wine context adapter prepared against API30

Patch0018 adds full-context conversion and an explicit alert-provider admission
check. FULL preserves x18; partial/debug contexts and APC delivery are not
implemented. The initial native provider admits no APC producers and checks
that the service channel names a live native thread. HOST sanitizer admission,
pinned Windows layout and AROS object tests pass; the eighteen-patch replay
matches tree1ff6f0ea95a63b5199e6ff8fec26f11c2ad09196. The native integration
binary links against the API30 SDK. Core construction passes; distribution
construction is running in session41723. QEMU restoration and console execution
remain unqualified. The driver adds the required restore-context runtime marker.

## 2026-10-31 — NtContinue boundary and context restoration candidate

The independent debugger captures the actual loader's NtContinue context,
including RtlUserThreadStart, console entry, PEB, TEB and aligned SP. It does
not execute the console. [Evidence](docs/console/continue-evidence.json).
Generic core candidate a45bc86104d adds copied ARM64 context restore at API30;
HOST sanitizer restore/continuation/admission checks pass. A native register
snapshot probe compiles; coherent SDK construction precedes runtime testing.
The API29 references and product locks are unchanged. No Wine adapter or
runtime success is claimed. Debugger session terminated and its disk cleaned.

## 2026-10-31 — Actual Wine NLS initialization passes

Patch0017 maps real pinned locale/case/1252/437 files through staged protocol12;
protocol13 returns the explicit en-US LCID. Data is MEM_MAPPED/RO, with refused
writable/executable upgrades. Native provider reads DOS files, zero-pads pages
and publishes real permissions. HOST sanitizer NLS/view/protect/virtual tests,
AROS objects and pinned layout checks pass;17-patch replay matches sourcef04ad34
treead035c3ffed1b5f1758ba29364bf8c940b6f6b52.
QEMU debugger exit0 verifies all four byte-sampled mappings and zero tails,
LCID0x409, locale_init return, Wine-installed PEB tables and ANSI codepage1252.
This establishes NLS consumption, not console entry or full shutdown.
First heap/query regression failed before AROS in UEFI. Independent QMP capture
PC0x7fdf74ac and EFI inspection show identical correct ARM64 loaders in reference
and runtime. Cause remains unknown; no code correction inferred. Fresh-profile
repeat with unchanged binaries passes coherent AROS, rc0 and retained_pages0.
Sessions36811/58681/55221 terminal; owned runtime disks and replay worktree
removed, with locked no-consumer check for debugger disk. No product/core pins
changed. [Evidence](docs/console/nls-evidence.json). W-CON active.

## 2026-10-31 — Kernel32 relocation verified; loader reaches NLS

Patch0016 retains section/file identity throughout view lifetime and compares
VM provenance, including explicit bootstrap system images and native DOS locks.
HOST sanitizer file/view/section tests and directory regression pass; actual
hard-link identity differs from equal-byte distinct files. Sixteen-patch replay
matches source5ecbf3d tree9e2de75d15b80ca643087fc32b21310b429fdc0f.
AROS inspector verifies system-image NOT_SAME_DEVICE,24 successful protection
returns, and kernel32 DIR64 rva0x423d8 from0x1800425e8 to0x2400425e8 exactly.
Ordinary exploratory run then maps kernelbase0x2401d0000 and holds NT0x9e;
independent stopped-register capture retained. Next debugger verifies all three
image comparisons, including actual native DOS inequality, and observes
console.exe.manifest open(access0x80100000,share5,options0x10) NOT_SUPPORTED,
then actual NtInitializeNlsFiles at0x200065aa0. No NLS data or console acceptance.
Both debugger exits0; overall exploratory results remain FAIL. No assembly/core
change, so targeted backend regressions suffice; prior heap/query proof retained.
Sessions59486/73360/6334 terminal; owned debugger disks removed with locks and
no-consumer checks, normal-run disk removed by harness, replay worktree removed.
[Evidence](docs/console/identity-evidence.json). W-CON active.

## 2026-10-31 — Wine maps the real kernel32.dll image

Patch0015 adds staged protocol12 view preparation/copy/publication and unmap.
The native provider copies unrelocated PE sections, publishes actual permissions
and registers MEM_IMAGE; independent view storage survives section close.
HOST sanitizer view/section tests and AROS objects pass. Initial compile found
an assembly forward-label mistake, corrected before guest execution. Fifteen
patches replay to source6b60231 treeee4363c2f58c590a5ae52c08609f9dbda4ddc4b1.
First debugger reached map success but waited for protection; native inspection
showed earlier unsupported NtAreMappedFilesTheSame0x6c, not a mapping fault.
Adjusted inspector confirms status0,base0x240000000,size1900544, complete headers,
samples of12 sections, x18 preservation, then exact compare
arguments ntdll0x200000000/kernel32 view. debugger_exit0; overall exploratory
FAIL remains, not Windows console acceptance. Heap/query regression passes
coherent AROS with rc0 and retained_pages0. Native view-unmap is not qualified. This DLL has no virtual tail beyond raw
section bytes, so the conditional zero-tail check did not run; zero extension
is HOST-only evidence.
Sessions24805/70599/66648/98810 terminal; debugger disks removed under exclusive
locks/no-consumer checks. Staged/replay copies removed; core/product pins intact.
[Evidence](docs/console/view-evidence.json). W-CON active.

## 2026-10-31 — Image section created; Wine requests mapping

Patch0014 implements anonymous SEC_IMAGE object creation and image metadata
query with protocol11. Native DOS reads supply the full snapshot; the existing
MIT PE parser validates it and Wine owns its retained backing. HOST sanitizer
object/lifetime/refusal tests and AROS compilation pass;14-patch replay matches
source4080130 treecd1448cfd1408eba267ba69197fddbf3ee2f1471.
QEMU debugger_exit0 verifies create status0/section24, query status0, metadata
matching raw kernel32.dll, file20 close status0, then NtMapViewOfSection on24.
Mapping is pending. Overall exploratory result remains FAIL; no console claim.
Legacy heap/query regression passes coherent AROS, checked rc0 and zero retained
pages. Sessions31829/79563 terminal; runtime disks removed (debugger disk under
locked no-consumer check);
staging image and replay worktree removed. Core/SDK/product pins unchanged.
[Evidence](docs/console/section-evidence.json). W-CON active.

## 2026-10-31 — Real DLL open reaches SEC_IMAGE request

Wine patch0013 retains real read-only file backing independently of NT handles.
HOST ASan/UBSan read/lifetime and directory regressions pass; 13-patch replay
matches tree f0a51a0b095f1802d4e228d4c2fd74cf535c61a5. Native code compiles.
Initial loader-debug failed before QEMU because windows/system32 was absent.
The owned driver prepares directories in a disposable staged image; reference
and product pins are unchanged. Loader-ready debugger_exit=0 confirms actual
kernel32.dll DOS open (2097152 bytes), NT status0, handle20, FILE_OPENED1;
FSCTL_GET_OBJECT_ID returns NOT_SUPPORTED and Wine reaches NtCreateSection
with SEC_IMAGE, PAGE_EXECUTE_READ and handle20. That call is not implemented.
Exploratory overall result remains FAIL, not console acceptance. Both sessions
are terminal; runtime disks removed under exclusive lock/no-consumer checks.
[Evidence](docs/console/read-file-evidence.json). W-CON remains active.

## 2026-10-31 — TEB activation fault fixed; Wine requests kernel32.dll

After the qualified relocation, the debugger confirmed ntdll memory-query
success but no later NT call. Ordinary run exited restricted status-2 at
PC0x20002808c,FAR0. Independent GDB breakpoint at that instruction confirmed
x8=0 and null TEB.ActivationContextStackPointer before its dereference.
Integration782989c initializes the embedded activation stack, circular frame
cache and Unicode scratch descriptor; pinned layout assertions cover all fields.
The fixed debugger run validates those bytes and Wine's own SXS_KEY_NOT_FOUND
return, then KnownDlls/kernel32.dll NAME_NOT_FOUND and actual NtOpenFile for
\??\C:\windows\system32\kernel32.dll,access0x80100000,share5,options0x60.
No file open, DLL mapping or console entry is claimed. Initial faulty/baseline
runs remain FAIL; fixed exploration also remains FAIL with debugger_exit0.
Only process bootstrap/layout changed; dispatcher/heap/kernel inputs unchanged,
so no redundant legacy heap regression. Sessions14738/17431/56923/83508 terminal,
all disposable disks removed with locked no-consumer checks where required.
No Wine patch/core/SDK/product pin change. W-CON active.
[Evidence](docs/console/activation-evidence.json).

## 2026-10-31 — Wine relocates the main image exactly once

Patch0012 adds NtProtectVirtualMemory protocol10, real permission callbacks,
page rounding/old-protection copyback and rollback with poisoned-ledger handling.
HOST sanitizer protection and allocation-regression tests and AROS objects pass.
Twelve-patch replay matches source06a0cf4. Integration6572b33 adds explicit
unrelocated main-image copying; ntdll remains pre-relocated. HOST PE tests pass.
Initial inspector repeated a hardware breakpoint without stepping; second one
observed relocation/restoration but failed a later guest-root read. Neither is
presented as complete. Targeted inspector selects the stopped RSP thread and
ends successfully at the following NtQueryVirtualMemory in build_ntdll_module.
GDB verifies first RX->RW return0, size4096, oldprotection32; all remaining seven
protect returns are0. Restore flags are RX,RO,RW,RO. Relocation slot0x204003000
changes from0x140002028 to0x204002028, exactly one delta. This is real Wine
relocation, not console entry or DLL-loading acceptance. Exploratory verdict
remains FAIL with final debugger_exit0. Coherent dispatcher heap/query regression
passes,rc0,zero retained pages. All sessions terminal; disposable disks, replay
worktree and HOST temporary binaries removed. No core/SDK/product pin changes.
Evidence: wincompat-aros/docs/console/protect-evidence.json. W-CON remains active.

## 2026-10-31 — Actual image metadata reaches Wine relocation

Patch0011 supplies ProcessImageInformation from the validated native PE and
actual published base, with exact64-byte output and ULONG length semantics.
HOST sanitized field/bounds/failure-atomic tests, pinned layouts and AROS-object
checks pass. Eleven-patch replay matches sourcef73f1a4/tree3a42ca7a3c4e984f52cf320aa27da7c66dba7204.
Integration067dd3c connects the actual console image to protocol9. Independent
GDB sees successful return and all fields match the source PE. It then stops
at NtProtectVirtualMemory; a second capture dereferences base0x204001000,size0x400,
newprotection4 and identifies perform_relocations at caller0x200047308.
This reveals a required bootstrap correction: Wine will apply the main image's
relocation delta, already applied by wcon_pe_materialize. Hand that relocation
to Wine when implementing real protection changes; preserve ntdll pre-relocation.
No relocation success or console entry is claimed. Both exploratory receipts
remain FAIL with debugger_exit0. Coherent dispatcher heap/query regression
passes,rc0,zero pages. Sessions52884/68900/30873 terminal; all disposable disks,
replay worktree and HOST temporary executable removed. No OS/product pin change.
Evidence: wincompat-aros/docs/console/image-info-evidence.json. W-CON stays active.

## 2026-10-31 — Wine opens KnownDlls and reaches process image information

Patch0010 supplies a provisioned NT directory namespace, typed shared handles
and counted-name transport for directory/section lookup. KnownDlls is empty;
missing sections fail actual lookup, no successful mapping is fabricated.
HOST sanitizer tests, Windows DDK layout/constants and AROS object checks pass.
Initial layout check needed the DDK headers and WIN32_NO_STATUS include ordering;
fixed before the retained candidate tests. Ten-patch replay matches source4aa1164.
Integration6b0ab85 provisions the namespace and cleans typed handles before nodes.
GDB observes KnownDlls returnstatus0/handle16, then ProcessImageInformation
(class37,64 bytes) in actual Wine. Exploration is FAIL by design, debugger_exit0.
Coherent dispatcher heap/query regression passes,rc0,zero retained pages.
Sessions67373/74046 terminal, both disposable disks removed, replay worktree and
HOST temporary executable removed. Core/SDK/reference and product pins unchanged.
Next: actual main-image metadata, then DLL file/section loading. W-CON active.
Evidence: wincompat-aros/docs/console/namespace-evidence.json.

## 2026-10-31 — Wine opens its current-user registry key

Patch0009 provides TokenUser and open-existing NtCreateKey with per-key grants.
HOST sanitizer/layout/AROS-object tests pass; nine-patch replay matches source
4e4476c and tree eca0619db45de7b8c1ca001f362f54bc8360fd9e. Integration a192d3f
uses native getuid and provisions the corresponding Wine local-user key.
GDB observes Wine constructing the correct SID path, NtCreateKey returning
status0/handle12, then entry to NtOpenDirectoryObject. The exploration remains
FAIL by design, debugger_exit0; it is not full process acceptance.
Coherent dispatcher heap/query regression passes with rc0 and zero retained
pages. Both sessions are terminal; disposable disks, replay worktree and HOST
temporary executables removed. Core/SDK/image/product pins unchanged.
Next: NT object-directory semantics and actual DLL loading. Full W-CON active.
Evidence: wincompat-aros/docs/console/token-evidence.json.

## 2026-10-31 — Actual metadata reaches Wine, next user token

Added bounded SystemWineVersionInformation copyback, using clean Wine VERSION/
backend identity and native AROS uname. The SDK POSIX include path corrected the
initial compile error; no generic OS change. Actual guest metadata is11.0,
wine-11.0-aros-20c76e92dad6,AROS,1.12. Independent GDB capture at the following
TokenUser query reads those four strings in Wine's buffer. A late live attach
had no endpoint; the preinstalled breakpoint provided the retained evidence.
HOST sanitizer/short-buffer/alias tests, layout and AROS-object checks pass.
Eight-patch replay matches tree97fa7705330d5d2f1e6014475a4422d86912d558;
coherent heap/memory/query regression passes,rc0,zero resources. Full loader and
console acceptance remain incomplete. Next: token identity and user registry.
Evidence: wincompat-aros/docs/console/system-evidence.json and
wine-aros/docs/system-evidence.json. Sessions terminal, disks/replay/temp binary
removed; reference core/SDK/image untouched. No upstream submission.


## 2026-10-31 — Registry profile consumed by the real loader

Added shared typed object handles, channel-owned fragmented names and a volatile
read-only registry profile. Wine sends the132-byte Session Manager name in two
requests, reads both configured DWORDs, closes key8 and reaches system version
metadata. Independent QMP/GDB capture confirms path_safe_mode changed from0 to1.
This is real lookup/copyback/consumption, not full loader or console completion.
HOST sanitizer/layout/cross-object suites and shared-file regressions pass.
Seven patches replay to tree6e287f8406bf052f41bd6479491e0f0d2176529a.
The224-byte dispatcher frame also passes the existing coherent heap/memory/query
runtime with rc0 and zero resources. Next: actual Wine/AROS metadata marshalling.
Evidence: wincompat-aros/docs/console/registry-evidence.json and
wine-aros/docs/registry-evidence.json. Sessions terminal, disks and replay tree
removed; reference SDK/image/core untouched. No upstream submission.


## 2026-10-31 — Real directory backend advances Wine to registry

Added Wine-owned directory identities and copied NtOpenFile/volume-query
protocols, backed by existing AROS DOS Lock/Examine/UnLock. Actual Wine loader
opens C: and queries its device, then reaches NtOpenKey; independent GDB capture
confirms the Session Manager path and retained current-directory handle4.
The132-byte registry name exceeds the initial128-byte directory wire bound,
so larger/segmented owned name transfer is next. No complete console startup.
HOST real-directory tests, sanitizers, layout checks and AROS object compilation
pass. Six-patch replay matches tree0f51736f175c2b8dd982385a09fe3cbbca0eb44f.
Memory/heap/query regression with the extended dispatcher passes coherent QEMU,
62.3s,rc0,zero resources. Held loader runs remain exploratory failures; native
close and final process teardown are not yet proved by that path.
Evidence: wincompat-aros/docs/console/directory-evidence.json and
wine-aros/docs/file-evidence.json. All sessions terminal and run disks removed;
references untouched. No upstream submission.


## 2026-10-31 — Real Wine loader reaches NtOpenFile

Integrated the actual console image, tracked parameters, TEB/PEB/CONTEXT and
LdrInitializeThunk startup. The initial replacement-stack refusal was captured
at loader entry and corrected using run_domain_stacks; no kernel modification.
The real loader performs heap allocations and initial-parameter release, then
requests the current directory through NtOpenFile. GDB confirms `\??\C:\` and
its access/share/options. Full loader/console execution is incomplete; held-call
runs fail the acceptance harness deliberately. One pre-AROS firmware stall at
PC0x7fdf74ac is retained; identical binaries reached Wine on retry.
[Evidence and remaining work](docs/console/process-entry-evidence.json).
All sessions terminal; isolated disks and own Python cache removed; references intact.


## 2026-10-31 — Initial Wine process parameter serializer

Added normalized Windows ARM64 process parameters with explicit guest addresses,
UTF-16 strings/environment, real-handle inputs and failure-atomic native staging.
ASan/UBSan tests, pinned Wine layout assertions and AROS object compilation pass.
Five patches replay to tree 7b204ffc2fbda2ee2746471dadd1f368e5cc3736.
Source ddafcb6427be56833fc1ab89e9e721ff7f6fa583. No guest startup claim:
tracked NT allocation, transfer and LdrInitializeThunk integration are next.
Evidence: wincompat-aros/artifacts/w-con-process-params/{result,replay}.json.
Temporary replay worktree removed cleanly; qualified runtime cohorts unchanged.


## Actual Wine memory queries cover loader images and heap

Wine backend fdbe5f4e975 extends the copied dispatcher with MemoryBasicInformation.
The real ntdll thunk queries its executable image and a writable heap allocation,
returning information on the Windows stack, with optional length present/null.
The coherent API29 QEMU run passes alongside heap and NT memory tests and closes
without retained resources. [Evidence](docs/console/query-runtime-evidence.json).
HOST sanitizer checks, AROS object compile and four-patch replay pass; the replay
worktree is removed. Full process-loader, file and thread work remains.

## API29 low mappings qualified and integrated

Production3fd6fde6b281 and test-only f50c2bca0ef pass the complete coherent
2CPU QEMU memory regression:36 expected markers,64.4s, normal exit and zero
residual resources. The same SDK also passes actual Wine heap/NT memory calls.
Core main and authorized review/memory-domain-substrate are f50c2bca0ef;
product pins remain unchanged. [Evidence](docs/console/low-address-evidence.json).
Merged task branches and superseded failing source/SDK/package were removed
after clean-state/ancestry/consumer checks. Exact failed debugger binaries and
receipts remain; all qualified references are retained. No live processes.
Full W-CON process startup, Windows files and two threads remain outstanding.

## Wine heap executes through the NT memory backend

Actual ntdll heap exports create, allocate512 zero bytes, accept writes and free
under coherent AROS/QEMU. Seven NT memory calls and process teardown pass.
[Evidence](docs/console/heap-runtime-evidence.json) retains the initial firmware
timeout and identical-binary successful retry. Full Wine startup and the W-CON
console remain incomplete. Low-address core build passed; distribution build
is live on session32131.

## Low-address private-map correction candidate

Core 3fd6fde6b281 adds privileged leaf eviction and native transition-range
exclusions after the debugger-confirmed inherited identity-map collision.
HOST sanitizer replay plus 13 negative controls pass; native changed objects
compile. No new linked kernel or QEMU result, no core integration. Details and
continuation in [handoff](when%20john%20is%20back.md) and
[evidence](docs/console/low-address-evidence.json).



## First Wine ntdll PE code execution under AROS

A coherent two-CPU QEMU guest executes relocated ARM64 ntdll RtlCompareMemory
with checked equal/unequal results, then joins and drains the owned domain.
Supervisor PASS in62.3 seconds, rc=0 and no retained resources. The debugger
identified an invalid test expectation about snapshots from an open domain;
no production OS fix was needed. [Evidence](docs/console/ntdll-runtime-evidence.json).
The console EXE and Wine NT process initialization remain W-CON work.


## W-CON eager import graph

The real console/ntdll/kernel32/kernelbase graph resolves1,362 imports before
writing any IAT. HOST sanitizer checks cover named/ordinal imports, forwarded
exports, missing dependencies, cycles, capacity and overlapping addresses;
failed plans leave every image unchanged. The component also compiles with
the qualified AROS SDK. [Evidence](docs/console/import-evidence.json).
No PE has executed; guest mappings/transport and Wine NT initialization remain.


## W-CON bootstrap image loader

The original PE bootstrap component validates and materializes ARM64 images,
applies DIR64 relocations and resolves named exports without confusing
forwarders with code. Sanitized HOST tests pass with malformed fixtures and
all four actual PE inputs; AROS object compilation also passes. The acceptance
executable contains a real data relocation. Import binding and the actual
AROS/Wine process initialization remain. [Evidence](docs/console/loader-evidence.json).


## W-CON bootstrap

The pinned Wine11.0 host tools build on macOS. The actual Windows ARM64
acceptance PE builds with thirteen kernel32 imports; it checks file content,
two event-synchronized threads, thread exits, output and process exit. This
is compilation/import inspection only. [Workload](docs/console/README.md) and
[receipts](docs/console/bootstrap-evidence.json). Wine ARM64 DLL compilation
and host-backend investigation follow; no PE has executed under AROS.


## W-MEM final QEMU qualification

Coherent API28 production ab1924adc2e with test-only probeb6cdf4c32eb passes
all W-MEM and W-ISO runtime gates on two QEMU CPUs. Final supervisor PASS in
64.3 seconds, no failures, native rc=0 and disposable disk removed.
[Receipt](docs/memory/final-runtime-evidence.json),
[requirement audit](docs/memory/ACCEPTANCE-AUDIT.md),
[consumer contract](docs/memory/W-CON-CONTRACT.md).

The completion audit added full asynchronous suspension context checks and a
native ABI wrapper for normal/cancelled returns; each passed a full coherent
regression before integration. Core changes are on the authorized review branch;
product pins and validated references remain intact. No upstream submission,
physical M1 run, Wine PE or game execution is claimed.

## 2026-10-31 — Acceptance audit binds controls and exposes a publication gap

Nine suites reran against frozen API28 sources: 73 semantic negative controls
and the allocation baseline passed, with every input hash checked.
[Inventory](docs/memory/final-controls-evidence.json). Historical W-ISO receipts
remain unchanged. The [requirement audit](docs/memory/ACCEPTANCE-AUDIT.md) records
qualified API27 behavior separately from missing API28/combined/context evidence.

Source review found the prior publication workload rewrote code then executed
on CPU0, but did not revisit CPU1 where the old instructions had run. Test-only
be487e65ce9 adds a fourth request, returns both private/shared clients to CPU1
without another publication, and checks the rewritten values. C/assembly
compile; [evidence](docs/memory/code-revisit-evidence.json). This strengthens
the runtime proof, not the kernel implementation.

Frozen w-mem-acceptance-probe supersedes the unused transition-only worktree,
removed after clean-state/ancestry/consumer checks. Queued qualification61116
still uses7c; build65321 remains live in distribution. No newly compiled test
is labelled as a guest pass.

## 2026-10-31 — Full context comparisons compile across three transitions

Test-only07ac93f4c51 adds snapshots around YIELD, collection/callback and the
faulting store. GP/SIMD/FP/NZCV/TLS/SP compare on return; fault x0 is preserved,
while scalar x0 uses the defined result. Callback and handler change FP state
to distinguish their saved contexts. C/assembly compile;
[evidence](docs/memory/context-transitions-evidence.json). The dedicated driver
gate follows the combined test. No runtime result is claimed for this probe.

Frozen w-mem-transition-probe includes combined and full-SIMD work. The unused
combined-only worktree was removed after clean-state/ancestry/consumer checks.
Queued qualification61116 still uses7c9bc1b8ead; it is not retargeted. Build65321
completed core successfully and entered distribution. Final combined/context
execution will reuse that SDK with the explicit transition-probe override.

## 2026-10-31 — Combined memory/thread scenario compiles

Test-only d953394e518 combines two domains/four threads, distinct private
values at identical VAs, a shared barrier, eight alternate-stack repairs,
two-CPU migration, parked waits, decommit/recommit-zero and close under four
held worker leases. It requires two final snapshots with four unchanged output
sentinels and zero remaining ownership. [Compile evidence](docs/memory/combined-evidence.json).
Source review corrected an assertion before freezing: lifetime.pending counts
abandoned contexts, not requests. The test checks each held lease through its
actual request state.

Frozen w-mem-combined-probe differs from API28 SDK source only in the two probe
files. Driver --combined-proof requires the dedicated marker after --timeout-proof.
It also includes the expanded SIMD tests. No guest run at this revision yet.
Build65321 remains live and qualification61116 still waits; that queued run
uses7c9bc1b8ead, so combined qualification must be a subsequent fresh run on
the same matching production SDK.

## 2026-10-31 — New-layout physical audit passes; firmware timeout retained

Independent inspection72587 passed the relocated CODE window and expanded
private-page checks. After preserving the inspector’s old W-ISO default,
replay98627 timed out before AROS in UEFI. Debugger96324 reached AROS, passed
wait/suspend assertions and captured both CPUs; it did not reproduce that boot
stall. No speculative kernel change followed. The inspector now attempts
interruption/all-CPU capture on future breakpoint timeouts; this branch remains
unexercised. Final96784 passed layout-only assertions with matching tool hash.
[Evidence](docs/memory/layout-evidence.json). Exploratory outer FAIL is deliberate
and is not a replacement for the separate coherent runtime PASS.

Core29d390ae04e expands task/callback/fault SIMD checks to all registers and
compiles; a failed nested-assembler-loop attempt was replaced by explicit
register expansions. [Compile evidence](docs/memory/full-simd-evidence.json).
This is beyond frozen probe7c9bc1b8ead and has not run. API28 build65321 remains
live; qualification chain61116 now awaits it and will stop on first failure.
Do not duplicate its package/runtime operations.

## 2026-10-31 — Suspension and wait cohort qualifies in coherent AROS

Build21746 and qualification chain49839 completed successfully. API27 runtime
passed all required gates on two CPUs in 64.4 seconds with 17,918 input hashes,
no supervisor failures and command rc0. Reserved faults, waits, independent
suspension ordering and CPU-bound suspend/resume/close passed along with all
prior phases. [Evidence](docs/memory/suspend-runtime-evidence.json). Core main
and origin review/memory-domain-substrate advanced to exact d4e68e64233.
The disposable runtime disk was removed; qualified image/source/SDK retained.

Test-only 7c9bc1b8ead expands returned-wait checks to all preserved GP and SIMD
registers, FP/NZCV, TLS and SP; target C/assembly compilation passes.
[Evidence](docs/memory/full-wait-context-evidence.json). It does not qualify
all context transitions. Frozen w-mem-full-context-probe replaces unused
w-mem-timeout-probe, removed after clean-state/ancestry/consumer checks.

API28 build65321 started against unchanged frozen ab1924adc2e SDK sources.
Use the full-context probe override for its eventual runtime. Product pins and
all earlier qualified references remain intact; no Wine PE or full W-MEM
completion is claimed.

## 2026-10-31 — Deadline retirement probe and queued coherent run

Core test-only bce25486287 removes a native task while its finite restricted
wait is parked, then requires cleared timer/wait counts, stale-channel refusal,
drained backing and an untouched native result buffer. The C probe compiles;
[receipt](docs/memory/timeout-retirement-evidence.json). Frozen probe
`w-mem-timeout-probe` differs from the API28 SDK source only in RestrictedTasks.c;
use `--probe-source` rather than retargeting that configured SDK.

Build21746 was repeatedly confirmed live and progressed into preferences.
Qualification chain49839 waits for its successful terminal receipt, packages a
fresh isolated distribution, then runs all API27 coherent gates. It stops on
first failure. No duplicate runtime should be started while this chain is live.
API28 build has not started. Previous turn made documentation progress; this
turn added compiled guest assertions and the bounded qualification chain.

## 2026-10-31 — Consumer contract and review decomposition

Reviewed the API28 public header, scalar trap cases, native memory wrappers and
changed-file inventory against W-ISO. Added the [W-CON consumer contract](docs/memory/W-CON-CONTRACT.md)
with controller ownership, service/callback and fault protocols, wait generation
ordering and unsupported Windows semantics. It distinguishes the implementation
from qualified API24 and pending API27/API28 guest work. Added a
[preliminary upstream classification](docs/memory/UPSTREAM-REVIEW.md) by source
group; no submission, visibility change or product pin update. Local links in
the five changed documentation files and diff whitespace checks pass.

The previous turn made source/configuration progress (ab1924adc2e and successful
API28 configuration99390). This turn re-polled build21746 live in distribution;
its log advanced through network/font/codecs and datatype compilation. No
restart occurred. API28 build remains configured but not launched, pending the
end of that heavy build. W-MEM runtime and full acceptance remain open.

## 2026-10-31 — Timed-wait guest scenario prepared

Core ab1924adc2e adds four guest modes for elapsed expiration, controller wake,
suspended expiration with a late notification, and close with an active timer.
Each checks zero and overflowing intervals; returned waits check selected
register/FP state. Teardown requires zero wait/deadline/suspension and backing
counters. The C probe and assembly compile; this is not AROS execution evidence.
[Receipt](docs/memory/timeout-guest-evidence.json). The driver requires the
new marker with `--timeout-proof`, after the existing suspension gate.

The prior goal turn was a verified wait: build21746 reported core success and
entered distribution. It remains live in distribution; no restart or reference
change occurred. API28 source was frozen separately at ab1924adc2e, and SDK
configuration99390 passed. The API28 build has not started. Full acceptance, idle-only/race coverage and
outstanding-deadline context-retirement coverage remain open.

## 2026-10-31 — Timed waits component passes ownership and delivery checks

Core de0df32198a/API28 adds monotonic timed waits, post-handler timer expiry,
late-wake ordering and one-shot result delivery during save/dispatch. Expiry
retains suspension; close restores the native return. Finish, close and context
retirement clear deadlines; lifetime includes waits, timers and suspensions.
21 wait/timeout, four dispatch, three admission and 41 lifecycle controls pass
with matching inputs. Six target objects compile.
[Evidence](docs/memory/timeout-evidence.json). No guest timeout proof yet.

The lifecycle fixture now extracts the real cancellation cleanup instead of
leaving the new call unresolved; its added controls check resource accounting.
An accidental Python cache in the local commit was removed before publication
and the unpublished commit amended; the worktree is clean.

Superseded API26 build94838 completed compilation but cannot qualify its new
APIs due to the proven admission defect. Cleanup17144 removed only its unused
clean source/SDK after provenance, ancestry and live-consumer checks, retaining
receipts. Corrected API27 build21746 remains live; all validated references and
product pins remain intact. Full W-MEM acceptance is still open.


## 2026-10-31 — Outer native admission defect reproduced and fixed

The timeout entry-path audit found that the outer restricted trap gate still
ended at R_TABLE_GROW: new native wake/state/suspend/resume services could not
reach their tested inner handlers. The extracted real gate fails the baseline
before the fix. d4e68e64233 extends it through R_RESUME; baseline and three
semantic controls pass, and the kernel object compiles.
[Evidence](docs/memory/admission-evidence.json). Prior helper fixtures were
insufficient to prove admission; no guest success was claimed for these APIs.

Live API26 build94838 contains the defect and is superseded as a qualification
candidate. Its core passed and distribution is still running. A separate frozen
API27 cohort prepares the corrected gate plus suspension workload. Its
configuration1071 passed and build21746 is live in core. Qualified API24 is
unaffected. Timeouts remain outstanding.


## 2026-10-31 — CPU-bound suspension guest workload compiles

Core ddfd2b06f03 adds a CPU1 reader looping without SVC, a CPU0 shared-flag
writer, counted suspension and 256 parked-state checks after publication. The
normal case resumes on CPU0 and checks selected GP/TLS/SP/SIMD/NZCV/FP state;
the close case requires a native return with saved PC in the no-SVC region.
The wait scenario also exercises both wait/suspend orderings and closes both
reasons together. Foreign ownership and native-SVC refusals are asserted.
[Evidence](docs/memory/suspend-guest-evidence.json). Five objects compile.

The driver adds `--suspend-proof`; no guest run or real IPI timing is claimed.
Frozen API26 build94838 remains live in core and excludes this change. The
canonical reference is still qualified API24; timeouts remain unimplemented.


## 2026-10-31 — Counted suspension component implemented

Core candidate 89825d543f9/API27 separates suspend and wait reasons under the
scheduler task lock. Running suspension requests an IPI and reports pending
until PARKED; ready tasks already have saved contexts and park atomically.
Nested suspension, early resume, counter exhaustion, independent wake/wait,
close cancellation and native freeze ownership pass fifteen semantic controls.
Five AArch64 objects compile. [Evidence](docs/memory/suspend-evidence.json).

The wake-only fixture mutation was narrowed to its owning helper after adding
a second legitimate domain comparison; the test refuses ambiguous mutations.
No guest suspension proof yet. Frozen API26 build94838 is still live and excludes
this change; main remains qualified API24. Timeouts and full W-MEM remain open.


## 2026-10-31 — Coherent shared executable code and continuations pass

Runtime 25812 qualifies f83999044ef/API24: supervisor PASS, no failures,
64.3 seconds and 17,918 inputs. Ten dynamic-continuation cases, shared
code publication/rewrite and every earlier guest phase pass with zero retained
pages. [Evidence](docs/memory/shared-code-runtime-evidence.json). Canonical core
main and the authorized review branch integrate that exact revision. No product
pin or official upstream changed; no Wine executable ran.

Build7933/package85264 are terminal. API26 candidate 641e38fb7a9 is frozen
in w-mem-wait-source; configuration84923 passed and build94838 is live.
Its reserved-fault and waiting workload is not guest-qualified. The runtime
disposable disk was removed; validated references and active build/worktree
remain. Timeout/suspend and full W-MEM acceptance are outstanding.


## 2026-10-31 — Wait guest scenario and parked acknowledgement compile

Candidate 641e38fb7a9 adds a task-lock-protected thread-state snapshot and the
two-domain/four-thread wait scenario. It requires actual parked acknowledgement
before controller/peer wake or close, checks foreign/stale/controller ownership,
rejects native SVCs from payloads and preserves selected register/FP state across
CPU migration. Nine HOST controls and five target objects compile/pass.
[Evidence](docs/memory/wait-guest-evidence.json). No guest execution claim.

Frozen API24 build7933 finished core and distribution; package85264 is live.
The driver adds `--wait-proof` for the later API26 cohort, requiring reserved
fault coverage as well. Timeouts, suspension and combined qualification remain.


## 2026-10-31 — Native wait/wake component implemented

Core candidate 2653e291ebf/API26 parks restricted members after complete context
save and serializes wake before/after parking with the task lock. Channel and
generation checks prevent foreign or stale registration; domain close wakes
parked members. Native signals cannot bypass an unsatisfied wait. An external
freeze retains ownership while its thaw destination remembers a successful wake.
Eight extracted-code semantic controls and four AArch64 objects pass.
[Evidence](docs/memory/wait-evidence.json). The first fixture failed because its
current-task macro referred to the function parameter, not the modeled current
task; fixing the fixture restored the baseline. Inspection of Exec thaw then
identified and fixed the lost-wake-after-freeze path, with its own control.

No guest waiting workload or SMP claim yet. Timeouts, suspension/reprise and
combined W-MEM qualification remain open. Frozen API24 build7933 is live in
distribution; canonical main and product pins remain unchanged.


## 2026-10-31 — Dispatch checks closure before restoring user execution

Core candidate 97f7fc450a1 closes the save-to-dispatch validation gap: a domain
closed while its member is off-CPU returns through the retained native frame.
The check follows register/SIMD restore and task-lock release, precedes root/TLS
selection, and is followed by interrupt-mask and SP updates. Four extracted-code
semantic controls pass with sanitizers and the target object compiles.
[Component evidence](docs/memory/dispatch-close-evidence.json). No guest claim.

Build 7933 completed the frozen API24 core and is running distribution. It
excludes API25 and this dispatch change; canonical main remains qualified API22.
The native wait audit rules out carrying TaskSpin across restricted context save
because that save acquires the coordinator. Park/wake must serialize after save
without reversing the lock order. Synchronization and full W-MEM remain open.


## 2026-10-31 — Reserved-page fault repair candidate passes component checks

Core 5ecb0379ece/API v25 admits owned empty reservations for alternate-stack
repair and validates exactly one commit at resume. Recreated reservations and
extra commit cycles cannot authorize old continuations. 36 adapter and nine
continuation controls pass; four guest scenarios compile with kernel/service
objects. [Evidence](docs/memory/reserved-fault-evidence.json). No exception-context
allocation is introduced: the native controller performs commit.

The driver adds `--reserved-fault-proof`. Frozen API v24 build 7933 remains
live and excludes this change; canonical main stays qualified a1c105b1e8a.
Native wait/wake integration requires a scheduler transition, since native
Wait explicitly forbids supervisor callers. No full W-MEM claim.


## 2026-10-31 — Coherent private executable publication passes

Runtime 82034 qualifies a1c105b1e8a/API v22 on two CPUs: supervisor PASS,
no failures, 62.3 seconds, 17,918 inputs. Three-page images, four private
publications/two rewrites, CPU migration, write/scalar refusals and zero retained
pages pass alongside every preceding workload. Main and the authorized core
review branch integrate the exact source. [Evidence](docs/memory/publication-runtime-evidence.json).

Build 95918 and package 62580 are complete. The next frozen candidate f83999044ef
contains API v24 continuations/shared executable views; configuration 83453 passed
and build 7933 is live. Product pins and qualified references remain unchanged. Synchronization,
uncommitted-page repair and full combined acceptance remain open; no Wine PE.


## 2026-10-31 — Shared generated-code guest workload compiles

Core f83999044ef adds the API v24 two-domain/three-view shared executable
workload. Both clients execute 51 then 77 from shared generated instructions,
migrating CPU 0→1→0; controller barriers enforce revocation before rewriting.
Four alias conflicts, two write faults and two scalar refusals are asserted,
then all domains/views/backing must drain. Kernel/probe/payload compile.
[Evidence](docs/memory/shared-publication-evidence.json). The driver adds
`--shared-code-proof`; this is not guest qualification. Frozen v22 build 95918
continues distribution without retargeting.


## 2026-10-31 — Shared executable publication component passes

Core d00de4d3d4f/API v24 extends publication to shared views with explicit
writer/executor exclusion and object-wide pending transaction ownership. Native
aliases remain RO while any peer executes. HOST checks pass 31 adapter controls
and 38 lifecycle/cache-alias controls; five target objects compile.
[Evidence](docs/memory/shared-publication-evidence.json). The pending-owner
negative control was strengthened to detect state mutation before a modeled
native failure could mask it.

Shared executable guest phases remain to implement. Frozen v22 build 95918 is
still live in distribution, with gmake/mmake verified. Canonical main remains
qualified f4bb; no product pins or public candidate branches were changed.


## 2026-10-31 — Continuation replacement cases compile

Core 1730b925201 expands the guest continuation suite to ten cases. Separate
page reservations allow controller decommit/recommit and release/re-reserve
while the fault handler or callback runs from a different retained code page.
The saved fault PC, registered handler, pending callback entry and saved return
must fail identity validation before entering replaced code. All target objects
compile; no guest run is claimed. The driver marker and evidence match the ten
cases. [Evidence](docs/memory/continuation-identity-evidence.json).

Publication SDK build 95918 remains live in distribution; gmake was verified
running. The frozen source and qualified product pins remain unchanged.


## 2026-10-31 — Dynamic continuation guest workload compiles

Core 0d1b76f5d5b adds six real guest scenarios for API v23: generated faulting
code and handler repair, a successful dynamic callback, then stale fault code,
handler, callback entry and saved return after native re-publication. Every
client must execute on both CPUs and teardown must retain zero pages. Kernel,
probe and assembly compile. [Evidence](docs/memory/continuation-identity-evidence.json).

The driver adds `--continuation-proof`; no guest execution is claimed. Frozen
v22 build 95918 completed core and continues distribution. It must first qualify
publication before selecting the later v23 coherent build. Main remains f4bb.


## 2026-10-31 — Dynamic continuation identity integration candidate

Core bdd3097abdb, API v23, binds dynamic fault and callback continuations to
physical backing, generation and reservation incarnation. Handler dispatch,
fault resumption, callback collection and callback return revalidate identities.
A refused submit preserves the existing pending callback identity.

Clean HOST replay 43869 passes eight semantic controls against extracted actual
SVC cases. Kernel/probe/payload target objects compile. [Evidence](docs/memory/continuation-identity-evidence.json).
The guest probe version is updated but dedicated dynamic continuation phases
remain to implement. This is not runtime qualification. The frozen v22 build
95918 is still live; it excludes this later integration. No product pin changes.


## 2026-10-31 — Executable page identity prerequisite

Core b2c8b68023a admits execute queries only for hardware EL0 read-only leaves
with UXN clear and binds them to owned backing/generation/reservation identity.
Eleven mapping controls and the adapter suite pass; target kernel/service
objects compile. [Evidence](docs/memory/execute-identity-evidence.json). An initial
mutant survived a missing RO/NX fixture case; the added case detects it.
Dynamic continuations remain unimplemented. Frozen v22 build 95918 remains
live and excludes this component; canonical main stays qualified f4bb.


## 2026-10-31 — Coherent explicit stacks and native task-list churn pass

Normal replay 72518 passes on source f4bb4241fb6 (API v20), with supervisor
PASS and no failures. Large guarded stacks/alternate repair and 128 native
thread lifetimes with two CPU-pinned readers pass alongside the complete v19
workload. Main and the authorized core review branch integrate the same commit.
[Runtime evidence](docs/memory/stacks-runtime-evidence.json).

The initial firmware timeout and the exploratory capture-script failure are
retained separately; neither is erased by this replay. Product pins stay intact.
The a1c105b1e8a publication candidate is building in frozen source (95918).
No obsolete owned branch/build was removed: the task branch contains active
work and frozen cohorts remain qualified references or diagnostic evidence.


## 2026-10-31 — Native private-code publication candidate

Core a1c105b1e8a, API v22, integrates private-page publication with native
PageMap locking, remote rendezvous, retained-root alias updates and owned-backing
cache synchronization. Scalar payload protection cannot reopen RX pages.
Seven HOST bridge controls and 37 lifecycle controls pass; five AArch64 objects
compile. [Evidence](docs/memory/publication-native-evidence.json). The compiled
guest generates different functions at one VA in two domains, migrates to CPU 1,
rewrites and republishes, then executes on CPU 0 with checked results.

Frozen a1c105b1e8a is building as a separate coherent SDK (95918). The v20
build/package passed; bounded SMP runtime 65794 failed before AROS after 92.5s.
CPU0 was in UEFI MetronomeDxe; loader/firmware identities match v19. The X64
warning also occurs in the passing reference. Diagnostic 92354 inspects both
CPUs and the framebuffer; [boot evidence](docs/memory/stack-boot-evidence.json). Neither
new guest phase is qualified by compilation. Shared executable views, dynamic
continuation identity and synchronization remain open; W-MEM stays active.


## 2026-10-31 — Retryable private publication transaction component

Core 44f670d4450 adds an adapter transaction that revokes guest access before
native-alias protection and final publication. It advances generation once,
rejects pins/shared/W+X cases, retains no-access state on failure, and permits
same-page retry or region detach. Ordinary mutation cannot bypass pending
publication or restore writable permissions on an executable page.

Clean sanitized HOST adapter checks pass 25 controls; kernel/service objects
compile. [Evidence](docs/memory/publication-transaction-evidence.json). The native
callback is modeled: no SVC integration or dynamic execution is claimed. Build
30389 passed core and continues in distribution on unchanged frozen f4bb/v20.

## 2026-10-31 — Multi-page immutable image candidate

Core 09ae4b3bd36, API v21, moves code to the separate 16 GiB image window and
loads the rounded image allocation page by page. Storage lengths, lifetime
accounting and release use the complete allocation; executable continuations
remain bounded by actual bytes. Cache synchronization resolves each page's
native alias instead of repeatedly cleaning the first page.

Clean HOST lifecycle checks pass 36 semantic controls; mapping and allocation
checks cover partial construction and full-length release. Kernel, guest probe
and payload compile. The three-page/two-domain cross-page fault scenario is
unexecuted. [Evidence](docs/memory/code-size-evidence.json). The driver adds
`--large-code-proof`; the independent layout inspector accepts an explicit
code VA while preserving its earlier-reference default. Frozen v20 build
30389 continues unchanged. No dynamic executable-region support is claimed.

## 2026-10-31 — Arena alias propagation candidate

Core 9349556baf3 propagates native arena protection into retained privileged
roots while peers are quiesced. It validates exact physical ownership, UXN and
absence of EL0 access, allocates no tables, skips retiring roots and reports
partial failures without authorizing release. Native writable/JIT sources
produce privileged NX aliases.

Clean HOST bridge checks pass four exact semantic controls; the generic
4K/16K mapping suite passes nine controls including user-alias refusals. Three
AArch64 objects compile. [Evidence](docs/memory/alias-propagation-evidence.json).
No native execution, no dynamic executable region support, no claim for other
native mapping regions. Frozen v20/f4bb build 30389 continues unchanged.

## 2026-10-31 — Coherent dynamic domains, threads and tables PASS

Run 21702 passes on the coherent b508 SDK/image with test-only e586 probe:
64.3 seconds, two CPUs, 17,918 input bindings, supervisor PASS/no failures.
Twelve domains, 32 simultaneous threads with held native workers, TLS/x18/vector
checks, and sparse mapping-driven table replenishment drain to zero. The prior
private/shared memory, fault repair/replacement, cancellation, migration and
W-ISO phases pass as well. [Evidence](docs/memory/tables-runtime-evidence.json).

Core main and authorized origin review branch advance to e844, whose tree
matches the qualified production plus probe. Product pins remain unchanged;
no upstream submission. No VM remains live. The intermittent task-list stall
is not closed by this pass. Frozen v20/f4bb build 30389 starts after successful
configuration 82840, to qualify the task-list candidate and explicit stacks.

## 2026-10-31 — Confirmed executable-alias propagation gap

A sanitized HOST diagnostic runs the actual clone and protection engines with
4K/16K synthetic roots. Native RW→RX leaves an earlier clone writable; native
RX→RW leaves an explicitly protected clone read-only. Explicit per-root updates
restore policy without granting EL0 access. This is a confirmed prerequisite
gap, not a production fix or native/SMP result.
[Evidence and propagation contract](docs/memory/alias-publication-evidence.json).
The coherent v19 build remains live and unchanged.

## 2026-10-31 — Explicit normal and alternate stack sizes

Core candidate f4bb4241fb6, API v20, adds `run_domain_stacks` with explicit
page-aligned sizes, guarded per-domain intervals and release acknowledgement.
It updates table preflight, every-page mapping/unmapping, fault continuation
bounds, native release lengths and lifetime accounting.

Clean sanitized HOST lifecycle checks pass 34 negative controls. The separate
mapping harness passes every partial construction point, physical mismatch,
unmap refusal/retry and shortage before mutation. Kernel, probe and payload
objects compile. The guest 17/3-page repair and four-guard scenario is not yet
executed; `--large-stack-proof` requires a future coherent v20 cohort.
[Evidence](docs/memory/stack-size-evidence.json). Frozen v19 build 66058 continues
unchanged; test-only probe e586 is prepared at `../Build/w-mem-tables-probe`.

## 2026-10-31 — Task-list churn acceptance probe

Core candidate 57a0d0f3813 adds two CPU-pinned readers alongside 128 native
thread creations/joins, requiring reader progress during churn. The driver
requires its marker with `--task-list-proof`. The clean AArch64 object compiles;
no guest execution or stall-elimination claim follows.
[Evidence](docs/memory/task-list-evidence.json). This phase requires a future
coherent SDK containing ae5's task-list changes; the active frozen b508 build
continues independently and must use its test-only orphan-retirement probe.

## 2026-10-31 — Task-list lock discipline candidate

Independent debugger run 2356 captured both CPUs and an unlocked task list;
the intermittent stall did not reproduce. Inspection of the previously
identified path found unmasked list-lock owners and FreeMem under the lock.
Candidate ae5a854781e masks acquisition, detaches before reclamation and
serializes publication/iterator links. Clean HOST helper tests and three
semantic controls pass; six AArch64 objects compile. This is not native proof
or a claim that the stall is fixed. Frozen v19 build 66058 passed core and is
building its distribution; it excludes this candidate.

## 2026-10-31 — Coherent regions pass; native lock stall remains open

Production 2dd3267decf with test-only probe 57e8179207f passed the complete
two-CPU v16 scenario in 68.6 seconds with 17,918 input bindings and zero retained
resources. Core main/review now includes 57e. The orphan proof first failed
because pthread completion preceded native context deletion; independent GDB
inspection identified the still-owned object, and the probe now waits boundedly
for retirement. No production patch was needed for that assertion.

An intervening replay stalled in TaskListSpinLock before ISOVM markers. Its
CPU0/lock capture is retained; CPU1 was not captured correctly. A subsequent
debugger run and the full normal run reached all markers, but the intermittent
lock issue remains open. The v19 coherent build is session 66058 on frozen
b508b642a61; its metadata, dynamic context/table changes remain unqualified.

## 2026-10-31 — Native tables replenish outside coordinator locks

Candidate b508b642a61 (API v19) replaces the 1024-table slab with owned chunks.
Preparation and memory commits request missing capacity, release locks for
native allocation, validate ownership on transfer and retry. Table backing and
metadata are accounted separately through release acknowledgement. HOST models
exercise 2051 table pages, refusals and allocation/publication failure; target
objects compile. The 32-sparse-commit guest phase is unexecuted. Fixed code and
stack capacities, executable publication and synchronization remain.

## 2026-10-31 — Read-only table sizing prerequisite

Core candidate 312ec70efd8 adds a validated table-count preflight sharing the
privileged-root clone traversal. Clean 4K/16K sanitized HOST checks and six exact
negative controls pass; the AArch64 kernel compiles. It permits sizing native
allocation outside the coordinator, with revalidation after dropping the source
lock. The fixed slab is not yet replaced; replenishment and ownership of partial
clones remain implementation work. Frozen v16 distribution build 35472 remains
live and excludes this helper as well as dynamic domains/contexts.

## 2026-10-31 — Contexts allocate on demand

Candidate a891133f355 (API v18) removes the sixteen-thread array. Each context
retains its per-domain stack/TLS interval and page-arena metadata until release
acknowledgement. HOST checks cover 32 contexts, foreign releases, premature
reuse and cleanup; AArch64 kernel/probe/payload objects compile. The compiled
guest holds 32 requests before answering any, but has not run. Frozen v16 build
35472 completed core compilation and is building its distribution; it excludes
these context changes. Fixed code/table/stack sizing and the full memory/thread
qualification remain work.

## 2026-10-31 — Execution domains allocate on demand

Candidate 0f8f8aa034f (API v17) replaces the four-domain array with page-arena
records, coordinator registration and unlink-before-free acknowledgement.
Domain metadata is included in accounting. Thirty-two managed domains pass the
HOST model; target kernel/probe/payload compile, including a twelve-domain
create/run/join/close guest phase. Runtime qualification is pending. The sixteen
thread slots and fixed code/table/stack storage remain implementation work.

## 2026-10-31 — Metadata avoids waiting allocation callbacks

Candidate 1e4bbb62055 replaces reservation/shared metadata AllocVec with owned
page-arena storage: Exec low-memory callbacks could Wait inside the unpublished
Forbid transaction. Metadata now participates in page accounting and exact
cleanup. Extracted wrapper failure injection and clean target compilation pass;
[receipt](docs/memory/metadata-allocation-evidence.json). Frozen build 35472
continues at 2dd3267decf and does not include this fix or its changed page counts.

## 2026-10-31 — Managed domains qualified on coherent two-CPU AROS

Core 5c95317a722 passes the complete v13 domain workload: two domains, four
threads migrating across both CPUs (33/41/38/42 moves), private TLS, native
replies and joins, stale handles, CPU-bound explicit close and creator retirement
with held worker requests, cancellation without late writes and zero backing.
The legacy W-ISO/fault-stack regression also passes. Supervisor and post-run
input checks give PASS_COHERENT_AROS; [receipt](docs/memory/managed-runtime-evidence.json).
Integrated core main and authorized review branch. No later region API or Wine
execution is implied.

## 2026-10-31 — Dynamic channel registrations pass component checks

Candidate 2dd3267decf removes the sixteen-channel adapter cap. Thirty-two
channels submit, alternating requests cancel, remaining replies complete and
all registrations drain. Twenty adapter semantic controls and target compilation
pass; native execution slots remain fixed separately.

Frozen v13 build 54824 and package 44803 passed. Runtime 57078 has emitted
all expected shared-domain migration and CPU-bound close/orphan markers; final
supervisor/post-hash qualification is pending.

## 2026-10-31 — W-BUF registry no longer caps spaces at four

Candidate 1e71821f54c moves buffer registration storage to its owning space,
with linked lookup and monotonic 64-bit handles. Thirty-two spaces register and
retire in the HOST fixture. The freestanding QEMU real-MMU buffer proof passes
its baseline and seven negative variants; target kernel/service objects compile.
This removes the registry bottleneck, not the native execution-domain/thread/
channel limits, and does not qualify production AROS/SMP.

## 2026-10-31 — Fault continuation rejects reservation reuse

Candidate d33758811e1 fixes a reuse hole: physical address plus page generation
can repeat after release/re-reserve. A monotonic reservation identity now joins
the fault continuation check. The HOST fixture deliberately reuses the VA, page
and metadata; target code and two guest stale-handler scenarios compile.
The guest cases replace a page while its fault handler waits on native service,
then require refusal of the obsolete continuation. Execution remains pending.

## 2026-10-31 — Region fault identity and repair compiled

Candidate 327272f3737 (API v16) generalizes delivery to owned resident region
guards and permission faults. Resume requires the saved physical identity,
generation and original access to match current metadata/PTEs. A scalar own-domain
protection operation lets handlers repair regions. Target objects compile; the
new guest phase checks two alternate-stack repairs and refusal before repair.
No guest execution is claimed. Dynamic executable publication remains pending: its
cache callback and privileged aliases cannot use the fixed-code assumptions.

## 2026-10-31 — Shared controller handles and orphan reclamation compiled

Candidate 3502cb36be8 (API v15) adds controller-owned shared-object handles,
explicit attach/commit/close, one-time physical accounting and orphan reclamation.
Native freeing occurs after a coordinator release claim, with acknowledgement
before metadata removal. Target kernel/probe/payload objects compile cleanly.
The compiled guest phase covers two roots sharing a counter, independent
permissions, recommit preservation and final close/orphan cleanup. No v15 guest
execution is claimed. Frozen v13 build 54824 passed core and builds distribution.

## 2026-10-31 — Shared backing and view lifetime adapter

Candidate 5f2617c5de7 adds a registered anonymous backing ledger and retained
views across domains. Decommit of a view transfers no page ownership; recommit
preserves shared contents. Closing blocks admission and waits for all views.
Seventeen semantic adapter controls pass from clean sources; target objects
compile. Native shared-object handle API and coherent guest execution remain
pending. Frozen v13 build 54824 continues independently.

## 2026-10-31 — Controller memory API and guest assertions compiled

Candidate d349fdd2be0 exposes API v14 private reservations, one-page commit/
decommit/protect and reservation release, with controller ownership and domain
close reclamation. Native allocations stay outside the coordinator. Target
kernel/probe/payload compile cleanly. The guest assertions include real guard
faults, private same-VA data, zeroed recommit, foreign-controller refusals and
zero backing after close; these have not run in AROS. The driver adds
`--memory-proof` without changing the frozen v13 workload.

## 2026-10-31 — Owned private regions pass component checks

Candidate ff99dc1e56d adds fixed reservations, eager zero-backed commit, guards,
decommit and retryable detach with a native backing ledger. Eleven adapter,
seventeen mapping and five virtual-memory semantic controls pass on clean
sources; AArch64 restricted/service objects compile. Generation exhaustion,
conflicting PTEs, pinned workers and partial unmap preserve ownership.
[Evidence and limits](docs/memory/private-region-evidence.json).

Native guest API wiring and shared/executable backing are pending. Coherent
v13 build 54824 continues from the separate frozen 5c95317a722 source; it
excludes these region changes. No new guest execution claim.

## 2026-10-31 — Alternate fault stacks qualified on coherent AROS

Core 01059346192 passes the v11 two-CPU workload in 62.3 seconds, including
alternate-stack guards, nested-fault policy and the W-ISO regression. Integrated
into core main and authorized origin review/memory-domain-substrate.
[Curated receipt](docs/memory/context-runtime-evidence.json). No Wine execution
or managed-domain v13 qualification is claimed.

The next frozen source is 5c95317a722, with a separate managed-domain SDK.
The editable worktree contains dynamic-region adapter changes; eleven HOST
semantic controls pass, including partial-unmap ownership retention. Guest
allocation wiring and coherent qualification remain required.

## 2026-10-31 — Shared-domain migration and cancellation scenarios compiled

Candidate 5c95317a722 (API v13) publishes bulk snapshot permission under the
coordinator only after the last closing context and worker leases drain. Open
managed domains cannot expose a racing snapshot. Twenty extracted HOST controls
pass, including open-domain/peer snapshot refusals; clean target compilation passes.

The guest probe now requires all four shared contexts to migrate. Two additional
cases explicitly close or orphan a domain while its client spins without syscalls
and a native worker holds a request. Assertions require a positive spin counter,
retained backing until acknowledgement, cancellation with no late output write,
and final zero domain/context pages. These are compiled tests, not guest results.
The driver `--domain-proof` requires migration, shared-domain and close markers.

Frozen v11 build session 25992 has completed core and is building the distribution.
The implementation worktree remains separate at 5c95317a722. No v13 runtime
cohort or integration is claimed; the last integrated coherent core is still 8c.


## 2026-10-31 — Explicit managed domains and shared attachment candidate

Core candidate 8a3184266b9 adds native API v12 domain create/run/close, deriving
handles from the buffer-space generation. Per-thread detach closes only its
channel and removes stack/TLS translations before release. Domain close is
controller-only, stops admission and requests cancellation; orphan domains are
reaped after all context acknowledgements. CPU-bound cancellation is wired at
scheduler save and remains to qualify in the guest.

[Component checks](docs/memory/managed-domain-evidence.json) pass eighteen
extracted lifecycle controls, the actual adapter/generation checks, and clean
target compilation. The compiled guest phase creates two domains/four pthread
callers, checks peer rendezvous, private TLS/SIMD, four native replies, join,
retained idle domains, explicit close and stale/foreign handle refusal. Clients
are pinned across CPUs; this is not a shared-thread migration result. The driver
adds `--domain-proof` for its marker and 46 privileged-call refusals.

The independent frozen v11 build remains session 25992. API v12 is neither
integrated nor runtime-qualified yet; original references and pins are intact.


## 2026-10-31 — Space/channel split passes coherent AROS regression

Core 8c5673b1e49 is integrated into main and origin review/memory-domain-substrate
after [coherent two-CPU AROS regression](docs/memory/space-channel-evidence.json):
supervisor PASS/no failures in 62.3 seconds, 17,918 bound inputs, migrations 34/28,
402 replies, 200 callbacks, remote retirement and zero retained pages. This
qualifies the adapter with the W-ISO workload, not shared-root thread execution.
The source is retained detached with its SDK/image; its task branch is removed.
Original validated references and product pins are intact.

Frozen follow-on source 01059346192 at `../Build/w-mem-context-source` is configured
for SMP. Session 25992 builds the new coherent SDK, core then distribution. The
implementation branch/worktree remains independent. The later API v11 fault-stack
and private-TLS cases still require their own guest run with `--fault-stack-proof`.


## 2026-10-31 — Domain allocation and per-context storage separated

Follow-up test commit 01059346192 replaces the lifecycle fixture's close helper
with extracted production `r_close`. Thirteen sanitized controls pass, including
shared-domain close refusal and retained mapping drain. This strengthens HOST
ownership evidence without claiming shared-root guest execution.

Candidate 0a4f901730d separates domain allocation records from execution slots,
retains table callbacks by domain identity and counts common backing once. Its
HOST checks cover independent pool exhaustion, retained release and shared-page
accounting. Candidate be937ceb325 adds slot-specific guarded stack ranges and
separate zeroed TLS backing; the guest payload checks a TLS sentinel across
context switches. Native control API v11 identifies that layout.

[Component evidence](docs/memory/thread-layout-evidence.json) passes ten then
eleven HOST controls and clean target object compilation. A control initially
missed early thread-slot reuse because all domains were occupied; the fixture
now tests a free domain alongside a reaping context. No guest result is claimed.
Explicit multi-thread attachment and independent domain close remain next; the
existing run wrapper still owns one domain per invocation. The unchanged 8c
cohort's full distribution build remains live in session 65800.


## 2026-10-31 — Guarded alternate fault stack candidate

Core candidate ba3e318239e, on the anonymous-memory worktree, adds a separate
fault stack, switches native Task bounds during delivery and restores them on
resume. The stack and immutable handler code stay retained through teardown.
Idle unregister is supported; active replacement/removal is refused and a nested
fault terminates the invocation. API v10 identifies the changed layout/accounting.

[Component checks](docs/memory/alternate-stack-evidence.json) pass nine actual
helper/lifecycle HOST controls and target compilation of kernel, C probe and
assembly payload. Five new guest cases cover handler lifetime, nested fault and
both guards; they are compiled, not executed. The private diagnostic driver has
`--fault-stack-proof` to make their marker mandatory for the eventual runtime.
The initial assembly-only compile incorrectly reused the kernel's general-regs
flag; compiling the SIMD payload with its correct target flags passes.

The unchanged 8c5673b1e49 cohort completed its core build and is constructing the
full distribution in session 65800. No new runtime milestone is claimed.


## 2026-10-31 — Anonymous commit/decommit component checked

Core candidate ffac1545b75 adds a reserved-but-uncommitted state and private
anonymous reserve/commit/decommit primitives. Decommit retains VA ownership,
requires removal acknowledgement before returning backing, and advances the
page generation. The actual zero pager clears deliberately reused backing.
[Sanitized HOST checks](docs/memory/virtual-commit-evidence.json) pass five
semantic controls plus 17 mapping and three production-adapter regression
controls. Guest allocation wiring and real SMP invalidation are not claimed.

The component is isolated in work/w-mem-commit, based on 8c5673b1e49. The latter's
coherent build continues in its unchanged source worktree, session 65800;
canonical core main stays 0ab4863efd4 pending the full W-ISO regression.


## 2026-10-31 — Production space/channel split enters coherent build

Candidate core 8c5673b1e49 separates AROSRestrictedSpace from per-thread service
channels. Work handles use persistent channel generations independent of domain
handles; channel close preserves the shared domain, while space close waits for
all channels before removing mappings. The native test API is v9. The old run
wrapper still owns one space per invocation, so this is not yet multi-thread
execution in one root.

[Actual-adapter HOST checks](docs/memory/space-channel-evidence.json) pass with
ASan/UBSan and three semantic controls: domain stopped by channel close, stale
channel accepted after slot reuse, and backing unmapped before channels detach.
Slot lifecycle regression also passes. The candidate remains on work/w-mem-domain
until full AROS regression; canonical main is unchanged at 0ab4863efd4.

Fresh SMP SDK `../Build/wincompat-mem-domain-candidate` is configured from the
clean candidate. Session 65800 runs core then full distribution build through
`artifacts/w-mem-domain-build/build.py`; exact stage/logs are in that directory.
The source checkout must stay unchanged while this process consumes it.

## 2026-10-31 — Domain memory authority separated from thread requests

Core 0ab4863efd4 separates the domain principal used by W-BUF from the requester
used by service queue ownership/cancel/collect. All callers use the new internal
signature. HOST checks cover two requesters in one domain/queue: cancellation
and departure of one preserve the other's reply and the domain's retained
memory. Eleven HOST negative controls pass, including two identity mutations;
seven real-MMU buffer controls pass with distinct requester/domain identities.
The production AArch64 adapter passes a target syntax check. These are
[component results](docs/memory/request-identity-evidence.json), not a full
AROS kernel or multi-thread execution result.

The [integration contract](docs/memory/README.md#domainthread-integration-contract)
uses the existing buffer-space retention to keep a domain alive after thread
departure. The next production change separates the address-space record from
per-thread contexts and gives worker channels independent generation identities.
Core main/review branch are integrated; the temporary branch/worktree is removed.
No SDK, validated image, product pin or physical target changed.

## 2026-10-31 — W-MEM begins with exact-address reservations

The active [W-MEM goal](docs/memory/README.md) covers general domains, memory,
alternate fault stacks and multiple threads, with coherent SMP qualification.
The source audit identifies the existing mapping/domain mechanisms to reuse and
W-ISO's single-owner/service assumptions that must be removed for shared domains.

Core 9777796652d adds KrnMappingReserveAt without changing first-fit behavior.
The [clean HOST suite](docs/memory/fixed-reservation-evidence.json) passes under
ASan/UBSan with 17 semantic controls, including new overlap and out-of-arena
mutations. Positive checks cover independent arenas, insertion order, metadata
preservation, reuse, alignment, capacity, permissions and arithmetic boundaries.
This does not qualify backing allocation or W-MEM in AROS.

The change is integrated in core main and origin review/memory-domain-substrate.
Its task branch/worktree were removed after validation; no SDK/image was changed.
W-ISO's frozen reference and historical review branch remain intact.

## 2026-10-31 — W-ISO coherent two-CPU qualification passes

[Final evidence](docs/isolation/coherent-smp-evidence.json) binds frozen production
core 4ce0003ac32, its complete SDK/distribution and probe-only revision 833972704cc.
No system component overrides were used. Supervisor PASS has no failures,
observes command return zero and finishes in 62.4 seconds. Both clients migrate
(24/20), 402 replies and 200 callbacks pass, two faults resume, all three
cancellations drain, and eight CPU-1 owners plus the remote worker are reclaimed
under a competing reaper (167 polls). No backing remains. Native heartbeat
continues after the confined fault (2060 ticks); invalid-stack and native SMP
mapping/register/wake checks pass.

The completion audit rechecked all 17,918 input hashes, source/SDK/package
identities, 33 semantic controls, independent production table walks and the
[P0–P8 requirements](docs/isolation/EXPERIMENT-AUDIT.md). W-ISO is PASS in the
roadmap; this is the bounded isolation/service experiment, not Wine execution.
General memory/fault/thread interfaces remain W-MEM.

The integrated task worktree/branch and both obsolete mixed diagnostic SDKs
were removed; cleanup receipt and metadata remain in `artifacts/w-iso-cleanup`.
Qualified SMP, coherent UP, native SMP baseline and original product references
remain intact. No VM is left running, product pins are unchanged and no hardware
access occurred. Public VM tooling commit 98d1847 remains locally integrated
pending publication review; private evidence and generic core review branch are
published to their authorized origins.

## 2026-10-31 — Independent production layout verified; complete SMP SDK built

The [layout inspector](tools/restricted-layout-debugger.py) stops the actual
restricted payload at EL0 entry and reads TTBR0/TCR plus physical page tables.
[Both clients pass](docs/isolation/layout-evidence.json): distinct roots and
code/data/stack backing, distinct seed bytes, user RX code, user RW/NX data and
stack, absent guard pages and an EL1-only system page. This intentionally stopped
debugger session is layout evidence, not completed workload acceptance.
The [P0–P8 audit](docs/isolation/EXPERIMENT-AUDIT.md) records the implemented
contract and separates those observations from full execution.

Session 96422 completed both coherent core and distribution builds at frozen
4ce0003ac32 with exit zero. Packaging runs in session 62326 under
`artifacts/w-iso-coherent-smp-distribution`; no runtime verdict is claimed yet.

## 2026-10-31 — Restricted SIMD callback and fault context checks pass

The acceptance review found that native SIMD tests did not cover restricted
callback restoration. Probe-only core commit 833972704cc adds distinct full-width
v0/v8/v31 sentinels to task, callback and fault handler, with TLS checks at each
transition. The [two-CPU diagnostic](docs/isolation/register-context-evidence.json)
passes: 34/22 migrations, 169 competing reaper polls, all service/lifetime checks
and return zero. Core main and its authorized review branch include this change.

The coherent SDK continues building from frozen 4ce0003ac32; production sources
are identical. The driver can take an independently recorded `--probe-source`,
but rejects any difference outside the selected test directory. A deliberate
production-mismatched source was refused before VM launch. The complete image
and its coherent execution are pending, as is the final P0–P8 evidence audit.

## 2026-10-31 — Candidate negative controls bound to exact sources

The [control audit](docs/isolation/CONTROLS.md) passes 33 semantic controls
against frozen core 4ce0003ac32. Twenty root/entry/buffer/MMU mutations were
rerun on this cohort; seven retirement and six lifecycle mutations retain
byte-identical implementation/fixture inputs. Each failure matches its
intended oracle. Receipt: `artifacts/w-iso-smp-qualified/control-audit-final.json`.
This is mechanism evidence, not coherent AROS execution. The full SMP core
build has completed successfully; distribution build continues in session 96422.

## 2026-10-31 — Restricted migration and remote lifetime pass on two CPUs

Core 4ce0003ac32 integrates API v8 and [actual SMP evidence](docs/isolation/smp-restricted-evidence.json).
Both private-root clients visit both CPUs (28/26 migrations) while preserving
same-address data, TLS, 200 callbacks and two fault resumes. CPU 0 removes the
CPU-1 worker and eight CPU-1 owners while a second reaper polls on CPU 1 (151
polls). All backing drains; return is zero, with heartbeat 3983 and 2078 after
the confined fault. The matching UP regression also passes. Six HOST mutations
reject broken publication/reaping claims in the [lifecycle protocol](docs/isolation/slot-lifecycle-evidence.json).

Frozen source/build `w-iso-smp-qualified-source` / `wincompat-iso-smp-qualified`
are configured at 4ce0003ac32; full core then distribution build is running.
Session 96422 owns it; exact stage state is in
`artifacts/w-iso-smp-qualified/build-result.json`. No VM is live.
Maintained VM distribution packaging gains an explicit bounded SMP profile;
four closure/profile checks pass. Tools commit 98d1847 is integrated locally,
not published; product pins are unchanged. Its temporary worktree/branch were
removed after integration. Final coherent runtime qualification remains open.

## 2026-10-31 — Scheduling releases the coordinator; invalid-stack recovery passes

Core db1ab8da955 defers all three restricted scheduling paths until after
coordinator unlock. This allows context-save stack failure to take that lock
without recursive acquisition. Native Wait frames bypass the lock. Executable
cache synchronization broadcasts with ic ialluis after cleaning owned backing.

[Actual AROS proof](docs/isolation/stack-coordinator-evidence.json) passes
invalid stack through YIELD, COLLECT and STATUS, each returning status -3 and
releasing all backing. The complete owner/worker/callback/fault regression also
passes (heartbeat 2304, after-fault 1039). SMP compiles, but restricted migration
is not qualified. Shared native slot publication/reaping is the next task;
the audit records the required lock ordering and publication protocol.

## 2026-10-31 — Remote native retirement passes on two CPUs

[Supervised mixed-SDK proof](docs/isolation/retirement-fence-evidence.json)
passes with 24 remote victims (eight each computing, switching and waiting),
controller removal and observed-command-rc=0. The native SMP compute/register,
wake, load and shared mapping reclamation proof passes in the same run.
The supervisor completes normally after the bounded observation interval;
native ticks continue after the retirement workload. Core integrates through
633061a2003; product pins and physical hardware remain untouched.

The corrected asynchronous runner waits for desktop admission. An intermediate
compile failed on DOS unsigned buffer typing; another launch failed because my
Run command and the harness each redirected stdout. The shell rejects duplicate
redirection; the retained debugger capture and source predicate identified it.
Those failures remain failures, not hidden retries of a qualified workload.
The private bridge requires paired Exec, kernel and task.resource replacements.
Restricted SMP admission and coherent latest-service qualification remain open.

## 2026-10-31 — Native SMP baseline qualified; remote workload launch corrected

[Native two-CPU evidence](docs/isolation/native-smp-evidence.json) passes on the
frozen c412 baseline. The desktop uses a CLI ABI probe; the candidate driver no
longer demands the headless-only platform probe for this profile. The original
strict failure and independent register captures remain available.

Private bridge ABI audit found task.resource as a third consumer alongside
Exec and kernel. Its 25 objects were rebuilt in the explicitly mixed SDK.
The first remote-removal attempt failed its CPU-count assertion because the
synchronous Initial CLI had not exited, preventing secondary startup. QMP
captured that state before shutdown. Probe-only commit 234623561fb waits for
desktop admission; the harness launches it asynchronously with bounded linger.
Core fence changes remain local pending the corrected real SMP workload.

## 2026-10-31 — Remote retirement fence implementation, runtime pending

Task branch 517b60013e7 terminally freezes externally removed tasks, prevents
thaw, and uses the memory rendezvous to wait for remote dispatch/frame/TLS
detachment before context deletion. The frozen-state list-removal path also
acquires the wait-list lock. Paired Exec/kernel API v5 is required.
[HOST and compilation evidence](docs/isolation/retirement-fence-evidence.json):
12 actual-body cases pass with seven semantic negative controls; five changed
SMP objects and the native remote-removal probe compile. These changes are not
in core main pending real two-CPU runtime qualification.

Native SMP baseline core build 67566 completed; supplemental driver build 9815
is live. The candidate boot driver accepts explicit --smp and checks the native
two-CPU runtime contract; it does not claim restricted admission. The remote
probe pins its controller to CPU 0 and removes 24 CPU-1 victims in compute,
voluntary-switch and waiting states.

## 2026-10-31 — Coordinator lock and SMP lifetime audit

Core a0f996de7bd serializes restricted traps and cooperates with mapping
rendezvous while waiting. Full UP owner/worker regression passes;
[evidence](docs/isolation/coordinator-evidence.json). [SMP audit](docs/isolation/SMP-AUDIT.md)
found that registry retirement is not remote dispatch quiescence. A terminal
frame/TLS handoff is required before context deletion. SMP admission remains
disabled. Frozen c412b0dc159 SMP baseline build 67566 is running separately.

John reported Ferail Preferences obscured by the main window on M1. Read-only
GPU source inspection points to an overlay claim persisting until its owner
presents again; details are in the handoff. No target access or GPU edits.

## 2026-10-31 — Coherent AROS restricted admission

The frozen 06ca9a527f8 SDK and complete distribution pass supervised AROS
execution without component overrides. [Receipt](docs/isolation/coherent-admission-evidence.json):
two restricted tasks, 3,072 yields, six refused SVCs, one contained fault, one
survivor, heartbeat 2,082 (1,042 after fault), three joined threads and parent
rc=0. The corrected distribution package contains the WORK runtime, verifies
source/component hashes, and records all SDK/runtime and packaging inputs.

This coherent admission cohort predates worker/callback/lifetime changes. It
does not qualify those later mixed-build results or SMP. The failed boot-only
package and pre-QEMU installation attempt retain their logs and receipts;
their obsolete generated trees/disks are removed after the replacement passes.
Validated original references, active SDKs and the passing coherent image remain.

## 2026-10-31 — Restricted owner removal and deferred reclamation

Core c412b0dc159 uses bounded kernel control slots and publishes non-waiting page
allocations under UP Forbid. External owner removal closes the service and
retains root/backing until worker acknowledgement; native-context reaping frees
them after drain. Normal cleanup also protects the final close/free transaction.
Eight raw Exec owner removals exceed the four slot capacity and demonstrate
reuse: each retains 1,027 pages while a worker holds a cancelled request, then
reports zero retained pages/domains. Duplicate completions fail and the removed
caller result storage stays untouched. [Evidence](docs/isolation/owner-evidence.json).

The supervised mixed-build AROS run passes with all preceding reply/callback/
fault/cancellation/worker-removal checks: 402 replies, 200 callbacks, 24 refused
SVCs and parent rc=0. SMP admission remains disabled. Distribution build 7393
completed successfully; the frozen admission SDK/image packaged successfully
in `artifacts/w-iso-admission-coherent-package-full`. Its runtime qualification
is separate from the later lifetime implementation. The first runtime attempt
failed before QEMU: the wrapper had packaged only the boot payload and an empty
WORK volume, so probe installation had no System/C directory. The wrapper now
uses the maintained distribution packager and hashes all SDK runtime inputs;
`artifacts/w-iso-admission-coherent-distribution` is the corrected attempt.

## 2026-10-31 — External worker retirement in AROS

Core ab8bb9776e1 connects native context deletion to worker lease retirement.
The probe parks a raw Exec worker after it takes a request, removes it with
RemTask, and verifies cancellation/drain without publishing a reply or touching
the freed worker stack. The surviving restricted client exits and its output
sentinel is intact. [Receipt](docs/isolation/retirement-evidence.json): five
joined threads, one removed worker, four drained domains, 402 replies, 200
callbacks, two resumed faults, 22 denied SVCs and parent rc=0.

Focused kernel/stage2 compilation and supervised single-CPU mixed-build AROS
diagnostic pass. The first probe compilation caught a task-name pointer type
mismatch, corrected before execution. This is not coherent qualification or
Wine execution. Restricted owner removal and SMP reclamation remain open.
The frozen 06ca9a527f8 distribution build continues separately.

## 2026-10-31 — Cancellation and held-worker close drain in AROS

Core 72f8cfc25a9 passes queued cancellation before worker creation, two running
cancellations and owner termination by a contained fault while a worker lease
is held. A native worker waits for cancellation, acknowledges each held lease,
and checks duplicate completion refusal. The native caller receives a final
page snapshot only after drain; cancelled outputs remain unchanged. Three
domains close, the held-worker close waits, and all four threads join.
[Receipt](docs/isolation/close-evidence.json): 402 replies, 200 callbacks,
two resumed faults, three explicit cancellations, three worker acknowledgements,
20 denied SVCs, 16 rejected submissions and parent rc=0.

This tests cooperative worker completion and the restricted fault-to-native
close path. It does not handle an externally removed owner or worker. Reviewed
`RemTask`/`KrnDeleteContext` routing: context deletion currently just frees the
context, so resource retirement needs an architecture-aware hook and deferred
reclamation outside exception stacks/Forbid. Do not infer this missing lifetime
contract from the passed close test. SMP remains disabled.

The frozen coherent distribution build continues on its original source;
no validated references or product pins changed. This result is mixed-build
actual AROS integration, not coherent/full W-ISO qualification.

## 2026-10-31 — Fault upcalls resume inside restricted callbacks

Core ffd6b0e68ce passes actual AROS owned-page fault resumption inside both
callbacks. Each callback makes its own data page read-only and faults on a
store; the owned executable handler verifies fault metadata, repairs access,
uses the native worker and retries the original instruction with a kernel-held
context. Resume before permission repair, a forged PC and a forged generation
are refused. The outer callbacks and tasks then continue; the later foreign
kernel-memory read still terminates only its domain. The diagnostic passes
402 worker replies, 200 callbacks, two resumes, 18 refused SVCs, 16 rejected
submissions and four joined threads with parent rc=0.
[Receipt](docs/isolation/fault-evidence.json). This is one-CPU mixed-build
integration, not full W-ISO, general demand paging or Wine exception support.

The frozen 06ca9a527f8 coherent core build completed (session 54950, exit 0).
Candidate packaging refused a missing pci.hidd; its failed receipt is retained.
Started the maintained distribution build graph to supply the QEMU disk/device
cohort, without copying another product's binaries. Its log is
`artifacts/w-iso-admission-candidate/distribution-build.log` and the detailed
SDK log is `Build/wincompat-iso-admission-qualified/vm-distribution.log`.

## 2026-10-31 — Kernel-owned callbacks and worker reentry pass

Core 9bbae8d5f44 passes the real AROS callback diagnostic: 200 callbacks, 400
verified worker replies, 12 denied privileged/forged-return SVCs, 12 rejected
buffer/callback submissions, confined fault, surviving payload, heartbeat and
four joined threads. Callback continuations remain in kernel-owned frames;
a callback can make a nested worker request but cannot install another callback
frame. [Receipt](docs/isolation/callback-evidence.json). Integrated into common
core and its public review branch; no product pins advanced.

A preceding run at 1cb226589b0 failed an existing idle-wake boot gate before
callback execution. Independent QMP inspection is retained under
`artifacts/w-iso-callback-reentry-fixed/startup-debugger.json`. Its unchanged
repeat passed; the precise failed timing predicate remains unresolved. No boot
guard was relaxed and the failed receipt remains a failure.

Added coherent disk packaging and a strict coherent mode to the runtime driver.
Mixed-SDK rejection is verified; complete packaging/runtime awaits the frozen
06ca9a527f8 build. It is not evidence for this later callback source. Full W-ISO
still requires resumable faults, cancellation/close races, external task removal
and two-CPU migration/TLB/reclamation.

## 2026-10-31 — Restricted tasks connected to the native worker

Core e1fa5c7e618 connects the actual W-BUF/service mechanisms to restricted
submit/collect SVCs and a distinct native worker task. The real AROS diagnostic
passes 200 exact replies, eight invalid buffer refusals, duplicate-completion
refusal, 3,072 explicit yields, six forbidden calls, confined fault, surviving
payload, continuing heartbeat and four joined threads. Parent exit is zero.
[Receipt](docs/isolation/worker-evidence.json). Normal close drains the registry,
mapping and domain before backing reclamation; adversarial cancellation timing,
callbacks, resumable fault upcalls and SMP still need runtime qualification.

Core 1916834f479 adds a read-only inactive-root user-page permission check,
avoiding TTBR changes in C. Sanitized HOST checks cover 4K/16K leaves, privilege,
write access, AF, memory index and parent restrictions; all seven semantic
mutants fail the intended assertions (`artifacts/w-iso-user-admission-host`).
The receipt is a dirty-source diagnostic whose code was subsequently committed.
The e1fa5c7e618 kernel/stage2 and actual worker run use committed clean sources.
The separate coherent build remains frozen at 06ca9a527f8; its result must not
be attributed to the later worker implementation. No product pin changes.

## 2026-10-31 — Admission failure localized with independent debugger

Paired kernel/stage2 focused builds pass. The first diagnostic exposed an ABI
guard mismatch with the old stage2; replacing both components reaches the
AROS desktop. GDB checkpoints then show successful privileged-root cloning
and refusal to overwrite the existing PCI leaf at guest code VA `0x10000000`.
Captures: `artifacts/w-iso-admission-debug` and `artifacts/w-iso-mapping-debug`.
Core candidate a905c7e9ff1 relocates the experimental mappings to 4 GiB and
cleans code through its owned native alias while constructing the inactive root.
A second independent capture shows stale task nesting bytes `00 00` while
active Exec nesting is `ff ff` and CPU IRQ depth is zero. Candidate 06ca9a527f8
uses active UP Exec counters for admission; the restricted payload had not run
before this correction. The driver validates both rebuilt components and supports bounded exploratory
GDB scripts. The corrected real AROS diagnostic passes 3,072 yields, six refused SVCs,
a contained fault, surviving payload, continuing heartbeat, three joined threads
and parent exit zero. [Receipt](docs/isolation/admission-evidence.json).
Fast-forwarded canonical core and its existing public review branch to
06ca9a527f8. Product pins remain unchanged. This is mixed-build diagnostic work,
not full W-ISO acceptance. A detached source freezes coherent qualification.

## 2026-10-30 — Native transition boot passed; admission prototype compiled

The a550b6b4740 coherent candidate build completed. Locked supervised TCG boot
passes native dispatch masks, timer waits, IRQ chain and platform gates in
8.19 seconds. [Receipt](docs/isolation/boot-evidence.json).

Integration worktree commit e132c89e6a8 adds task-owned root/TLS metadata
(context allocation 848 bytes), a bounded single-CPU restricted control API,
scalar yield/exit, native fault return and the two-payload/native-heartbeat demo.
Five kernel objects compile and the updated HOST context/assembly suite passes.
No restricted runtime acceptance yet; worker bridge, callbacks, fault upcalls,
external removal and SMP reclamation are pending. Preparing a disposable APFS
build clone for diagnostic iteration while preserving the coherent candidate.


## 2026-10-30 — Dedicated integration worktree and iteration policy

John approved the proposed worktree and two-speed iteration workflow. Created
`Build/w-iso-integration-source` on `work/w-iso-integration` in the canonical
core Git repository at a550b6b4740, leaving the running candidate build source
untouched. Recorded diagnostic versus coherent qualification requirements and
end-of-batch cleanup. No second maintained kernel repository or product pin
change.


## 2026-10-30 — Candidate boot qualification prepared

The source-bound core build is running in session 91418; the fresh EFI loader
build completed successfully. Added `tools/candidate-boot.py` to package the
coherent SDK and run native timer/IRQ/platform checks with stopped-register
preflight and retained diagnostics. Python syntax check passes; actual driver
execution waits for the core build. No restricted admission result is claimed.


## 2026-10-30 — Production exception root/TLS seam

Core a550b6b4740 carries interrupted TLS and entry/destination TTBR0 through
the actual vector assembly; native dispatch/idle select their return state.
The frame grows to 864 bytes while task allocation and GPR/SIMD offsets stay
fixed. HOST TLS/assembly checks pass. Real-MMU production-vector test passes
2,000 switches, nested EL1 traps and three semantic mutations. The original
root-clone fixture also passes its regression. [Receipt](docs/isolation/entry-evidence.json).

Prepared a fresh VM candidate build with an explicit experimental lock. John
prioritized a visible single-CPU integration demonstration before completing
callbacks and SMP. W-ISO retains its full acceptance and remains active.


## 2026-10-30 — W-ISO entry audit and privileged-root prerequisite

Audited actual production vectors, CPU anchors, task TLS, dispatch/idle and
shared bootstrap mappings. Added AArch64ClonePrivilegedRoot with a bounded,
unpublished private table tree and conservative descriptor refusal. HOST
4K/16K baseline plus five semantic controls PASS. The real-MMU combined
root/buffer baseline PASS: two cloned roots, unchanged template, 2,000 context
switches, full buffer baseline and kernel/guard/NX faults; retaining user access
fails the required assertion. Existing AArch64 mapping HOST regression also
passes, with its own preceding source identity. Final core is
5d0d389183a018311040524f11158ccea77cd991.

A snapshot cannot mirror later module/protection changes automatically. Recorded
the proposed fixed entry/return-region transition to the trusted root/TLS before
C, including idle/nested/fault constraints. Restricted production task admission
remains disabled; no context/frame ABI, product pin, SDK, image or physical
target changed. This is progress toward W-ISO, not milestone completion.

[Audit](docs/isolation/ENTRY-AUDIT.md) · [Evidence](docs/isolation/root-evidence.json)

## 2026-10-30 — W-BUF qualified with retained copying and worker generations

Implemented generic owned-buffer registry/leases and the actual service adapter
in canonical core. HOST baseline and nine semantic mutations pass; real-MMU
QEMU baseline and seven mutations pass across two EL0 domains. Final QEMU also
passes the original 2,000-switch/fault/kernel-access/guard/NX assertions. The
original standalone MMU baseline and four controls separately passed after the
shared-hook change. Receipt identities remain separate and exact.

Review exposed a cross-queue stale-worker risk: queue token values can collide
when a request record is reused for a different domain. Added record-scoped
generations retained through completion/cancel and tested an intentional token
collision in HOST and QEMU. Final controls require the exact stale-worker and
retained-output assertions. An earlier QEMU control reached the later drain
assertion first; that run remained FAIL until the more direct pin assertion was
added. Two initial test-fixture mistakes (an owner pointer alias and a wrong
foreign-principal expression) were also retained as failed diagnostics.

The goal's copy, refusal, cancellation/unmap, reassigned-backing and resource
drain requirements pass. No kernel ABI, production restricted scheduler or SMP
acceptance is implied. Public generic code is on the common-core review branch;
product pins, SDKs, installed images and hardware are unchanged.

[Evidence](docs/buffers/README.md) · [Acceptance audit](docs/buffers/ACCEPTANCE.md)

## 2026-10-30 — Stable roadmap IDs and next buffer goal

Replaced numbered milestone IDs in the maintained Markdown documentation with
descriptive codes. Added completed W-SVC as its own acceptance gate and W-BUF
as the next owned-buffer mechanism goal; W-ISO retains the full restricted
integration requirement. Updated dependency edges and the handover. Immutable
receipts and artifact paths retain their original identities.

## 2026-10-30 — Tonight's AROS service integration goal passed

Implemented and committed the actual AROS task proof in common core
a1b1deac7667c5db5f93cf3a25e9c82a8eddb60b. Two clients, worker and heartbeat
start behind a barrier that checks four distinct Exec tasks. The single-CPU TCG
run passed 200 exact replies, four cancellations (before and during work), two
worker acknowledgements, three heartbeat ticks, stale-token refusal, empty
queue, reclaimable domain, four joined threads and parent-observed exit 0.
QMP register inspection was admitted before guest execution. The retained
9b25c245 SDK and matching image were unchanged; the final disposable guest
harness passed in 16.1 seconds and post-run input hashes matched.

The first exploratory run passed. The first stricter compilation then rejected
SDK static pthread initializer missing-field warnings under -Werror; switched
the proof to explicit mutex/condition initialization, preserving strict flags.
The final committed-source run passed. Full receipts are under
`artifacts/w2-service-vm-qualified2/`; earlier failed/exploratory artifacts
remain distinct. Published the generic proof on the common-core review branch.
No product pin, installed image, physical target or AROS upstream was changed.

The coordinator is linked into a trusted user-space proof executable; no kernel
ABI, protected process, checked user-buffer bridge or SMP claim follows.
Full W-ISO stays in progress. The next gate is the actual restricted-task boundary.

[Evidence](docs/w2/vm-evidence.json) · [Acceptance audit](docs/w2/GOAL-ACCEPTANCE.md)

## 2026-10-30 — W-ISO request ownership and cancellation

Implemented `rom/kernel/mapping/service.c` in canonical aros-core and committed
it as 2d2b4d63802d01b8ec80cb65289bb753aebec2b0. It reuses domain membership to
retain each request, copies staging buffers, refuses stale/foreign-owner
request access and permanently retires slots on generation exhaustion. Running
cancellation holds retention until worker acknowledgement; late replies are
discarded. Queue drain is deliberately separate from domain reclamation.

The committed-input ASan/UBSan HOST suite passed deterministic cancellation and
close orderings, mixed-state shutdown, mapping retention, size boundaries and
1,000 full-size cycles. All five deliberately broken implementations failed
at their required assertions. The component is not registered in a production
build; caller locking, domain-handle validation, user-memory copying and actual
worker scheduling remain integration responsibilities.

Published both generic commits on the common-core review branch, without
changing public main or any product pin. No AROS upstream submission, private
ancestry import or hardware access occurred. Updated the handover with the
next integration boundary and the separate HOST evidence class.

[Evidence](docs/w2/service-evidence.json) ·
[Review branch](https://github.com/pomaros/aros-core/tree/review/restricted-domain-services)

## 2026-10-30 — W-ISO real-MMU diagnostic

Implemented a freestanding QEMU diagnostic in canonical aros-core, committed
as 40608fb1e90a93de237f63fcc39fa037a3add9d2 (local, not published).
The committed-input run passed: two roots, 2,000 context switches, independent
backing, RO fault/retry, denied raw services, bounded synchronous byte service,
kernel read/write denial, NX and guard faults. All four semantic mutations
failed at their expected assertions. QMP entry preflight and timeout capture
are part of the runner. This is not an AROS boot or full W-ISO acceptance.

The first kernel-exposure mutation changed the entire privileged code block
and hung before READY. Independent QMP captured EL1 vector recursion; that
run was classified FAIL, not accepted as a semantic negative control. Replaced
the mutation with exposure of one aligned secret-data page, preserving kernel
instruction access; it then failed at the intended guest assertion.

Reviewed the production service dispatcher and dispatch/TLS path. Restricted
admission must precede both legacy scheduler dispatch and platform service
fallback. Native TLS anchors reside in saved context storage and require an
explicit restricted-task alternative. No production code, product pins, SDKs
or physical hardware were changed. No processes from the diagnostic remain.

[Evidence](docs/w2/README.md) · [Integration sequence](docs/w2/INTEGRATION.md) ·
[John's handover](when%20john%20is%20back.md)

## 2026-10-30 — W-AUD capability audit and W-ISO specification

Selected the retained 9b25c245 VM SDK/reference and audited clean canonical
core 2f3145a; seventeen central files matched the retained baseline exactly.
Recorded SDK/receipt fingerprints and ran the actual mapping engine/domain,
pager and AArch64 leaf HOST suites: all passed, with 15, two and five negative
controls respectively. No new VM or physical target run occurred.

The audit found missing process/fault/IPC integration behind reserved POSIX
interfaces and a trusted Supervisor callback path that restricted processes
must not inherit. The W-ISO proposal therefore includes a restricted service
allowlist, same-VA separation, a native worker bridge, resumable faults,
callback reentry and SMP teardown. FEX's PE/ARM64EC path merits further study;
its Linux helper and exact Wine-version contract remain unqualified.

[Audit and evidence](docs/w1/README.md) · [W-ISO experiment](docs/w1/ISOLATION-EXPERIMENT.md)

## 2026-10-30 — Self-contained Diablo IV profile

John highlighted D4Mac's bundled application model as a way to simplify delivery.
Inspected the locked fork's launch environment, prefix setup and component
inventory. Recorded a versioned profile requirement, CrossOver-specific Wine
patch dependency, both VC++ architectures and portable versus backend-specific
settings in the [target card](docs/DIABLO-IV.md). Updated the
[plan](docs/PLAN.md) and [roadmap](docs/ROADMAP.md) to qualify one complete runtime
combination, including provision, upgrade and rollback. No runtime code or
third-party binaries were imported; no compatibility claim was added.

## 2026-10-30 — Private project bootstrap

Created the project documentation and pinned external inspection inputs.
The plan treats the prior upstream POSIX refusal as a delivery constraint:
PomAROS maintains the required facilities, while selected generic improvements
can be offered upstream later with evidence and authorization.

Diablo IV through Battle.net became the stretch target. D4Mac's README supplied
an early mixed-bitness dependency warning; no game or launcher was executed.
The implementation starts with the capability audit and an isolated-process
service-boundary proof. No OS source, target image or accepted SDK was changed.

See the [program roadmap](https://github.com/pomaros/wincompat-aros/blob/main/docs/ROADMAP.md).

Verified both GitHub repositories are private. Local Markdown links and JSON
parse checks passed; source commits, URLs, clean checkouts, disabled upstream
push URLs and agreement of the two Wine locks were checked. The Wine patch
series is empty. These checks qualify setup only, not build or runtime support.


## W-CON NT transport batch

Qualified real Wine NtYieldExecution through the restricted dispatcher under
coherent two-CPU AROS/QEMU,16 calls plus unknown-service refusal, rc0 and zero
resources in62.6s. [Evidence](docs/console/dispatch-runtime-evidence.json).
Debugger first established that fixed stacks are not service-buffer regions;
per-thread admitted mailbox resolves the transport without a core change.
Wine LGPL patch exported/replayed with identical tree, AROS assembly checked;
replay worktree and disposable debugger disk cleaned. Full Windows process
initialization/file/thread acceptance remains open; W-CON stays active.


## W-CON low-address prerequisite candidate

Generic core candidate0e5b2104bde adds a distinct [64KiB,4GiB) reservation
window while retaining [8GiB,16GiB) and excluding all bootstrap/thread addresses.
API29 identifies the capability. The channel data page uses exact reservation
inside the expanded arena. HOST baseline plus36 semantic controls pass; recorded
inputs match the frozen commit. [Evidence](docs/console/low-address-evidence.json).

The full SDK/image build is active in session33225, source Build/w-con-low-va,
SDK Build/wincompat-con-low-va-candidate. No guest result or core-main integration
is claimed. The prepared guest workload repeats private-memory isolation,
zero/recommit, protection and close at0x7ffe0000 alongside the complete W-MEM
regression. Driver --low-address-proof requires its separate marker. Existing
qualified API28 references and product pins are unchanged. Next poll this build,
package, execute/debug, then integrate only after guest qualification.


## W-CON VM backend preparation during coherent build

Prepared Wine patch0002, a native allocation ledger using controller callbacks.
HOST ASan/UBSan and AROS object compilation pass; no NT allocation or Wine heap
has run. Failed commit rolls back fresh pages, failed cleanup retains ownership,
and unsupported policies fail explicitly. Full patch replay matches its source
tree and the replay worktree was cleaned. See wine-aros/docs/virtual-evidence.json.
The separate core API29 distribution build remains session33225; poll that live
session and its build-result.json before starting dependent guest qualification.


## Real Wine NT memory calls qualified

Protocol2 marshals guest base/size parameters to the native VM ledger and copies
successful outputs back in the guest root. Coherent AROS/QEMU passes four actual
DLL calls (allocate/decommit/recommit/release), checked zeroing on both pages,
16 NT yields, unknown-service refusal, rc0 and zero retained resources. The
runtime uses the qualified API28 cohort, independent of the API29 build.
HOST packet admission/ledger fixtures and AROS object compilation pass; the
three-patch series replays to the same tree, and replay worktree is cleaned.
Full heap/process initialization, invalid-pointer exception conversion and
file/two-Windows-thread console acceptance remain open.


## Low-address guest failure independently diagnosed

Coherent candidate0e5b2104bde builds/packages successfully, but full regression
fails low commit at line238 after the high-address phase passes. Debugger7122
records inherited privileged identity leaf0x6000007ffe0707 at0x7ffe0000, new
backing0x7410e000 and commit return0. [Evidence](docs/console/low-address-evidence.json).
HOST empty-root tests missed the inherited mapping. No speculative kernel fix
or core-main/review publication was made. Next preserve the exception transition
footprint while admitting low guest pages. Breakpoint stepping and native48-bit
walk geometry were corrected in exploratory tooling. All runs are terminal;
three disposable debugger disks cleaned after locks/consumer checks.

## Executable delivery scope clarified

John confirmed that a simple working Windows executable suffices. Removed the
uncommitted free-editor extension, preserving the accepted GUI PE unchanged.
Revalidated SHA256 of all five coherent runtime receipts and the GUI executable.
Added `tools/replay-windows-demo.py` using the accepted command manifest with a
fresh output path; `--check` passes without starting a guest. This is a supervised
scripted application demonstration, not a general-purpose editor or game port.

## Wine assertion subset execution and GUI ordering regression

Four exact upstream uitools function bodies pass their fail-fast36-assertion
entry sequence in each of two real Windows processes under coherent AROS/QEMU.
The combined session nevertheless FAILS beta's exposure check: alpha is above
beta after beta enlarges; the accepted reference has the opposite order.
Independent debugger maps/registers and both screenshot sets were inspected.
No speculative patch or weakened gate. See desktop/wine-subset-evidence.json
for paths and hashes; investigate activation/native z-order synchronization.

## Native stacking loss localized

Independent failure/reference traces agree on beta Windows foreground restoration;
the screenshots disagree on native order. Source inspection identifies dropped
after/flags in Wine aros_WindowPosChanged and show-only WindowToFront in the MIT
backend. Geometry-only notifications cannot convey Wine stacking intent. Recorded
versioned position-protocol correction contract and ownership boundary in
desktop/window-stacking-diagnosis.json. No speculative core change made.

## First application/x64 milestone acceptance

Corrected native position-v1 GUI passes coherent supervision218.9s and independent
pixel MATCH. Both dialogues, six resizes, overlap/uncover, paired documents,
bidirectional clipboard/owner notification, scalar sends/stale refusal, survivor
and zero-resource teardown pass. Four source-exact Wine uitools functions execute
36 fail-fast assertions per instance. Full winetest runner/other suites unexecuted.
Corrected-backend W-CON passes coherent supervision62.5s after two packaging-only
failures were diagnosed as ENOSPC before guest admission. Obsolete failed and
exploratory disks retired with profile locks/lsof/hash/extracted-log receipts;
validated references untouched. All120 Wine patches replay from the pinned base
to matching source treec190abec; private wine-aros60893a8 integrated. Final audit
links every original requirement and limits; demonstration selects the corrected
DLL/PE. First coherent translated AMD64 console remains separately qualified;
full W-CPU/arbitrary applications/games are not claimed.

## 2026-11-01 — Build and upstream compatibility cache cleanup

At John's request, retired46 superseded Wine SDK/source/probe entries after
open-file checks, clean Git/submodule checks and ancestor verification against
origin/main. Git worktree removal preserves the shared core history; submodule
worktrees required --force only after clean/remote-contained checks. Selected
native/recovery/VM/Wine SDKs, toolchains and application references remain.
Build falls87GiB to22GiB. Root Build/README.md explains retained roles; original
build metadata, Git identities, action journal and verification are retained in
artifacts/build-cleanup-20261101. Selected GUI/console/x64/library/probe input
paths and the retained PE/Win32u/Box64EC hashes pass, as does the demo replay
preflight. No target or guest execution and no product/source changes.

xsysinfo-upstream-compat falls10GiB to658MiB: four generated2GiB SD images,
their unpacked base and the clean inspection-only AROS clone are retired.
The exact downloaded archive hash, extracted guest binaries/startup/log files,
image hashes/directories, all screenshots/runtime observations, the compact SDK
and the clean published application worktree remain. Its RETENTION.md documents
reconstruction. Filesystem free space is73GiB after cleanup (APFS shared extents
mean directory-size reduction is not the same as physical space reclaimed).
