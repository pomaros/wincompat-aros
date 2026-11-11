<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Private memory-file mappings

`memfd-private.c` checks shared and private views of the same memory file.
Untouched private pages observe the file, while the first private write copies
the whole page and preserves the original shared bytes. A controller copy into
a guest buffer must perform the same detachment as a guest store fault.

```sh
musl-clang -O2 -Wall -Wextra -Werror -static -pthread \
  tests/linux/memfd-private.c -o memfd-private
```

Run the unchanged ELF through LinuxHost in the locked, bounded QEMU profile.
The candidate requires restricted API37. Require `MEMFD_PRIVATE` with zero
failures, exit0, joined child/threads and controller rundown. The fixture covers
protection transitions through read-only and no-access, partial unmap, offsets
crossing64KiB backing chunks, private data inherited by fork, and concurrent
first writes by four threads. A signal or an incomplete output is a failure.

The bridge keeps each untouched private memory-file page in an independently
reserved read-only shared view. On the first write, the owning controller asks
the kernel to copy its backing while preserving the reservation and renewing
only matching pending write-fault identities. The page then follows anonymous
private mapping semantics. Shared views continue referencing the memory file.
This per-page representation adds reservation metadata; its performance must
be assessed separately from correctness and from actual browser acceptance.

`win-section-copy.c` checks the Windows consumer boundary with an anonymous
`CreateFileMapping`, shared and `FILE_MAP_COPY` views, protection changes and a
pipe read into an untouched private page. Build with LLVM-MinGW for ARM64 and
x86, run both in the same bounded Wine session, and require all16 checks and
exit0 independently for each PE. This test does not use the disk-file mapping
path exercised by `win-memory-cow.c`.


The shared-mapping insertion cursor is checked on the host with
`python3 tests/linux/shared-map-host/run.py --out <fresh-build-directory>`.
The harness compiles the production mapping function with modeled kernel
operations and ASan/UBSan. It checks shared and private offsets across 64 KiB
chunks, sorted neighbours among 8,192 existing regions, and rollback after
reserve/attach/commit failures. This is separate from the unchanged AROS ELF
fixture above. Host timings do not establish a Battle.net speedup.

## Anonymous neighbours of a file overlay

`anon-overlay.c` fills nine anonymous pages with full byte patterns, applies
one of four access masks (none, read, write, read/write), then replaces the
middle page with a shared memory-file mapping. Restoring access must recover
every neighbouring byte and expose only the file bytes in the replaced page.
Build it with the same static musl compiler and require all four cases with
zero mismatched bytes and exit0 through LinuxHost.

`python3 tests/linux/anon-overlay-host/run.py --out <fresh-directory>` injects
metadata-allocation, decommit and cut failures into the production slicing path
under ASan/UBSan. All retained neighbours keep their bytes and protections.
Preparation failure leaves the entire original mapping unchanged. After a
successful decommit followed by cut refusal, the removed page remains an
explicit hole in the original reservation; this is not rollback of removed data.
The controller now requires API39, whose cut keeps retained PTEs and backing
in place. Metadata is retained until all native slice frees finish.

`anon-overlay-bench.c` compares the old copy/rebuild controller and the slicing
controller on the same kernel. Each of three rounds overlays three4KiB shared
file views in a touched16MiB anonymous mapping, checks both boundary bytes of
every page, verifies subsequent file writes reach all shared views and unmaps
the whole region. Require nine timing records, shared_coherence=1, exit0 and
native rundown. These timings cover the overlay operation, not Battle.net.

Partial replacement currently rebuilds private reservations with peer threads
held. Every retained committed page is saved, including temporarily no-access
or write-only data. Temporary read permission is restored before rebuilding,
and failed backup propagates to the caller without discarding that region.
Avoiding these copies requires a kernel facility that preserves retained page
ownership while splitting a reservation.

`memfd-admission-bench.c` maps1024,4096 and16384 private memory-file pages
three times each, checks the file markers, and reports mapping/unmapping
times separately. Build as a static musl ELF. Require nine completed cases
and controller exit0. Compare identical ELF/controller inputs on cold
reference and candidate kernels; an old busy VM versus a fresh VM is not
a controlled performance comparison. This measures reservation admission
and retirement, not application startup or UI latency.
