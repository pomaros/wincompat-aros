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
