<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Downstream integration defects

No upstream musl defect is claimed by these patches. Linux normally supplies a
vDSO clock implementation; the AROS transport replaces that Linux boundary.
Its uncached clock path sent every read through a controller rendezvous, making
clock-heavy Wine consumers expensive. Patch0002 supplies a bounded counter path
using the real Native clock as its reference. This is our integration fix, not
an upstream submission.

Patch0001 also preserves musl's dynamic-TLS invariant: dtv is the final word of
struct pthread. Transport fields precede explicit alignment padding, with a
compile-time assertion protecting the thread-pointer-relative lookup.

Patch0003 fixes our clone entry: a new restricted kernel context did not inherit
the parent's registered exception/fault callbacks. A CLONE_VM child with shared
TLS could fault on an untouched stack before its first syscall and exit139.
The assembly trampoline installs both handlers without using that stack or
changing the parent's TLS flag. This is an AROS transport defect, not an
upstream musl defect.

Patch0004 fixes an AROS signal-delivery integration defect: building a signal
frame on an untouched alternate stack faulted while the kernel's exception
record was active, terminating the process. Registration populates writable
backing through the controller before publishing the stack. It returns an
allocation/access error when that admission fails. This is our transport
requirement, not an upstream musl bug.

Patch0005 fixes our asynchronous signal dispatcher dropping signals received
while masked. This also lost signals sent by musl's raise(), which temporarily
masks application signals around its send. A per-thread bitset coalesces ordinary
pending signals; mask restoration and handler completion drain eligible entries.
Ignored arrivals are discarded, and private fork clears the child's copied
pending set. The field occupies transport padding and preserves the dtv tail.
This is a transport defect, not an upstream musl bug. Cooperative interruption,
realtime payload queues and shared-TLS spawn signal state have separate limits.

Patch0006 removes our transport's20ms timeout on every blocked service request.
Generation-checked parking already prevents missed completion wakes; timeout
polling unnecessarily expires and reschedules idle threads. LinuxHost owns Linux
syscall deadlines and wakes replies, so an untimed transport wait preserves those
deadlines. The controller, kernel wait ABI and completion/wake pairing are part
of this integration contract. This is not an upstream musl defect.

Patch0009 fixes a second masked-signal transport defect. Libc retained masked
signals, but LinuxHost could first complete their blocked syscall with EINTR.
Wine masks signals around server requests and treats an interrupted request
write as a fatal protocol error. Publishing the current mask with the request
lets the controller retain the blocked operation and its deadline. The signal
can accompany a normal reply and remains pending in libc until unmasked.
The paired controller change prioritizes eligible signals when more than one
is pending. This is our integration defect, not an upstream Wine or musl bug.
