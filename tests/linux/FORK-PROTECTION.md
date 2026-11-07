<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Linux fork byte and protection diagnostic

`fork-protection.c` verifies every byte of a private patterned mapping in both
parent and child. It checks private writes, inherited read-only pages around
the512page metadata boundary, a writable hole, execution of a copied RX page
and rejection of writes to protected data and code. It joins the child, removes
both mappings and reports fork/wait elapsed time. Deliberately rejected writes
must reach the installed signal handler; terminating the child is a failure.

Build with the maintained musl toolchain, whose fork trampoline registers the
new restricted thread's exception callbacks:

```sh
musl-clang -O2 -Wall -Wextra -Werror -static fork-protection.c -o fork-protection
musl-clang -O2 -Wall -Wextra -Werror -static -DN=16390 \
  fork-protection.c -o fork-protection64
```

The default1030pages cross two metadata boundaries;16390pages exercise64MiB
plus a partial block. Run through the selected LinuxHost controller in the
locked, bounded QEMU profile. Use the same compiled fixture when comparing
controllers. Require the PASS line, exit0 and complete controller rundown
before starting another controller. Native write-fault diagnostics are expected
for the deliberately forbidden writes.

The controller copies readable committed pages in runs of up to64KiB through
API36, retaining each page's metadata and restoring protection before starting
the child. This is eager copying. It does not implement kernel copy-on-write,
prove whole-application startup speed or qualify other fork mapping classes.
