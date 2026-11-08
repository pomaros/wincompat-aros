<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Linux NT synchronization bridge

LinuxHost implements the Linux v6.14 `/dev/ntsync` ioctl ABI in its controller.
Wine retains its object namespace, access checks, handles and Windows dispatch;
the bridge supplies events, semaphores, recursive mutexes and atomic wait-any /
wait-all operations. This is a compatibility interface, not the AROS public
synchronization API. See the [Linux ABI contract](https://docs.kernel.org/userspace-api/ntsync.html)
and [pinned UAPI](https://github.com/torvalds/linux/blob/v6.14/include/uapi/linux/ntsync.h).

Each opened device has an independent context. Object file descriptions retain
that context across dup, fork and descriptor passing. A pending wait retains its
original files even if the caller closes or replaces the original descriptors.
The controller serializes acquisition, signal/reset/pulse and cancellation;
an awarded wake remains awarded when another operation resets the object.
Wait-all acquires every object together. Alert events can end either wait mode;
regular objects take priority when both are ready. Mutex owner identifiers are
opaque nonzero values; Wine communicates owner death explicitly.

Absolute nanosecond deadlines use the controller's existing global monotonic or
realtime clock. Object transitions award queued results synchronously. The
service loop reexamines a registered wait only after an award or at its deadline;
unrelated file/socket traffic does not redispatch its ioctl. Signals and process
death release registered wait resources.
There is no separate per-process timebase or approximate clock. Final controller
logging reports remaining contexts, objects and active waits, plus blocked and
cancelled wait counts.

Build `tests/linux/ntsync.c` with the musl compiler and the pinned v6.14 UAPI
header, retaining its Linux syscall-note license. Run the unchanged executable
with the reference and candidate LinuxHost in the same isolated locked QEMU
profile. Require reference ENOENT/exit1, then NTSYNC PASS, parent/child exit0,
the deliberately killed child9, Native controller status0 and zero remaining
contexts/objects/waits. Pipe polls bound child progress; the parent kills its
child on fixture failure. Preserve the Native serial and both controller logs.
The [HOST helper checks](ntsync_host) cover additional refusal and pulse cases.

Wine must be built with the pinned Linux ntsync header available and
HAVE_LINUX_NTSYNC_H enabled for both ntdll's Unix library and wineserver.
A controller mechanism pass does not establish that Wine selected this path.
Require actual Windows event/mutex/semaphore/wait behavior and verified use of
the device, then compare the Qt reproduction and retest real Battle.net.
