<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Anonymous memory residency

`anon-demand.c` reserves a32MiB private anonymous mapping, below the former
64MiB eager-allocation threshold. Its initial eight-second hold permits an
independent debugger to sample the owning restricted domain before the payload
touches that mapping. Run the same ELF with and without `--populate`.

```sh
musl-clang -O2 -Wall -Wextra -Werror -static \
  tests/linux/anon-demand.c -o anon-demand
```

Require `ANON_DEMAND PASS`, joined child exit0, root exit0 and complete controller
rundown. The payload checks zero fill around512page metadata boundaries, partial
read-only protection and an expected write fault, a writable hole, an empty
pathname in an untouched readable page, controller reads/writes through a pipe,
private child writes and partial unmap. The independently captured domain's
`memory_pages - memory_metadata_pages` distinguishes data backing from metadata;
virtual reservation size alone does not establish residency.

The controller reserves anonymous pages without committing their backing until
a permitted CPU or controller access. `MAP_POPULATE` requests eager backing.
String copies use the same demand-aware reader as other syscall buffers. The
initial ELF segments, including BSS, and initial process stack are populated
before entry because libc must install its fault callbacks before it can repair
an absent page. This applies to both the executable and its interpreter.

A queued anonymous fault can arrive after another thread commits the page.
The controller accepts a retry when the current protection permits that
access, preserving the existing backing and bytes. The kernel independently
checks the saved reservation, page generation and fault continuation; current
protection refusals retain their ordinary exception path. The
[HOST handler controls](lazy_fault_host/README.md) check delayed read/write
repairs, unchanged data and refusal cases.

The [clone bootstrap](CLONE-DEMAND.md) and [signal-stack admission](SIGALT-DEMAND.md)
checks cover callbacks before the first child syscall and during an active
exception. Run the [fork/protection](FORK-PROTECTION.md),
[private memory-file](MEMFD-PRIVATE.md) and
[clock/signal/dynamic-TLS](CLOCK-COUNTER.md) diagnostics after a change to this
boundary. Component passes establish neither whole-application memory savings
nor successful Chromium startup. Fork still copies committed anonymous pages;
this mechanism does not implement fork copy-on-write.
