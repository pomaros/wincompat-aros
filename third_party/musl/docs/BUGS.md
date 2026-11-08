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
