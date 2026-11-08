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
