<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows thread and wait implementation plan

This is planned work, not a runtime capability claim. The acceptance workload
remains [the complete console program](../../tests/w-con/console.c), including
file roundtrip, two synchronized/joined Windows threads, stdout and clean exit.
The retained event object layer and unnamed create/set transport pass HOST
checks and native compilation; [transport evidence](event-transport-evidence.json)
is separate from runtime execution and waits. Inspect the file/event boundary
in the coherent guest before connecting thread creation and the wait coordinator.

## Pinned Wine consumer requirements

Wine11.0 kernelbase/thread.c CreateRemoteThreadEx always passes
THREAD_CREATE_FLAGS_CREATE_SUSPENDED to NtCreateThreadEx. It requests two output
attributes: PS_ATTRIBUTE_CLIENT_ID and PS_ATTRIBUTE_TEB_ADDRESS. It initializes
activation-context state before NtResumeThread when the Win32 caller did not ask
for a suspended thread. Thus even CreateThread with flags0 requires correct
initial suspension, both output records, and resume semantics.
The process-mode [layout gate](../../tests/w-con/wine-layout.c) checks the ARM64
attribute IDs/strides,72-byte list, CLIENT_ID and48-byte THREAD_BASIC_INFORMATION
against the pinned headers. These are compile checks, not thread execution. A handle pointing
to an already running pthread would violate the consumer's ordering.

GetExitCodeThread queries ThreadBasicInformation and uses its ExitStatus.
Worker return must travel through the real RtlUserThreadStart/BaseThreadInitThunk
and Wine's thread-exit path; the native service must retain exit state after the
worker stops until its Windows handle and any wait references are released.
The second-thread path in ntdll/loader.c loader_init performs TLS/FLS and DLL
thread attachment. Enter through the real LdrInitializeThunk/NtContinue path;
do not bypass it by jumping directly to the application's worker function.

The program creates an unnamed NotificationEvent (manual reset), initially
unsignaled. Both workers wait on it with a10-second timeout. The parent sets it,
waits for both thread handles, queries both exit codes and closes all handles.
Manual-reset signaling must satisfy both waiters; WaitAll must observe both
thread completions. A SetEvent call preceding waiter registration must not lose
the signal. No named-object, APC or arbitrary synchronization support is implied.

## Ownership and startup sequence

- Wine backend: typed event/thread handles, access masks, retained objects,
  event state, pending waits, checked PS_ATTRIBUTE outputs and Windows statuses.
- Native integration: one real pthread/restricted execution per Windows thread,
  controller-owned domain/channel binding, distinct TEB/mailbox and stack,
  native result/join and resources. The existing common core owns isolation,
  suspension, park/wake, deadlines and register preservation.
- Bootstrap: distinguish first-process image copying from child-thread startup.
  Child threads must not recopy/reinitialize shared PEB, process parameters or
  images. Their TEBs share the process ID/PEB but have unique thread IDs, stacks,
  mailbox, activation scratch and loader-managed per-thread data.
- Admit/create resources before publishing a Windows handle. Obtain the child's
  actual service channel, hold its startup, establish the requested native
  suspension, and verify the corresponding state before releasing initialization
  and completing NtCreateThreadEx. Exercise resume-before-child-ready and
  allocation/thread-start failure paths without exposing partial objects.

Use the API30 generic counted suspend/resume facilities and their prior counts.
Do not assume a native Task or outstanding request is a PARKED acknowledgement;
check thread_state. The controller must keep servicing other channels while a
parent creation request awaits child registration. Keep pending native work
leases explicit, including all error and process-close paths.

## Wait protocol

The native ABI provides THREAD_INFO (channel and wake generation), WAIT/WAIT_FOR
and controller wake_thread. Capture the generation before registering a wait,
then use a serialized Wine-side object check/registration and repeat the check
after wake. This closes the signal-before-park race. A wake is notification,
not a Windows success result: the ledger decides whether the predicate won.

Retain every waited object independently of its public handle. For WaitAll,
validate all handles and the whole predicate before consuming synchronization
state. Use monotonic relative deadlines derived from Windows100ns units with
checked conversion; preserve the original deadline across retries. Distinguish
finite timeout, immediate poll and infinite wait. Do not silently claim support
for absolute wall-clock deadlines without a corresponding clock provider.
Serialize signal-versus-timeout completion so one waiter receives one terminal
status and releases its references once. Alertable APC delivery remains outside
the initial profile and must refuse rather than consume a nonexistent queue.

## Wine loader contention

Pinned ntdll/sync.c uses RtlWaitOnAddress/RtlWakeAddressSingle for critical
sections whose LockSemaphore has no real semaphore handle. Those functions
call NtWaitForAlertByThreadId and NtAlertThreadByThreadId. Child loader/heap
contention can therefore reach thread-ID alert waits even though the application
imports only event/thread APIs. Implement the observed path when exercised;
do not avoid it by relying on spin counts or serial timing.

Thread-ID alerts latch a per-thread flag and are distinct from user APC
callbacks. Preserve wake-before-wait and timeout races, map actual Windows IDs
to live domain channels, and consume one pending alert per satisfied alert wait.
The no-user-APC profile must not conflate this flag with APC delivery. Semaphore
and keyed-event paths are separate capabilities to inspect if reached.

## Completion evidence

HOST tests must cover event state, wait-any/all predicates, retention, stale and
foreign handles, signal-before-registration/park, multiple manual-reset waiters,
timeout races, failure rollback and exact close counts. These are not guest
thread evidence. Native tests must observe distinct channels/TEBs/stacks, real
suspension/resume, actual Windows TLS/loader paths and kernel parking where a
wait is needed. Inspect freezes through the independent debugger.

The final unchanged Windows PE must check worker values100/101 and exit codes0,
close its objects, write the unique PASS message through an actual stdout
handle, and call ExitProcess(0). Native joins, pending requests/waits and domain
backing must drain. Record compilation, component tests, exploratory debugger
captures and full application acceptance separately. Until that end-to-end run
passes, W-CON remains incomplete.
