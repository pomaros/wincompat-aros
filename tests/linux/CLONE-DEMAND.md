<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Clone callback bootstrap

`clone-demand.c` starts a CLONE_VM|CLONE_VFORK child with inherited TLS and an
untouched demand-zero stack. Its first C function writes48KiB of local stack
before making any syscall. The parent checks the shared result and joins the
child, then checks an ordinary posix_spawn/exec/exit round trip.

Build the identical source against the reference and candidate musl transport,
both statically and dynamically. The shared-library case uses an explicitly
named private interpreter until it passes; replacing the live Wine loader is a
separate deployment step after all old consumers retire.

```sh
musl-clang -O2 -Wall -Wextra -Werror -static \
  tests/linux/clone-demand.c -o clone-demand
```

Require `CLONE_DEMAND PASS`, child exit0 and final controller done status0.
Reference failure with an absent child result is a negative control, not a pass.
The callback bootstrap in musl patch0003 installs the exception and demand-fault
handlers directly from assembly, before touching the new user stack. It does
not modify the parent's shared TLS registration flag. Registration refusal ends
the child with status127 instead of executing without handlers.

Also run the [clock/signal/dynamic-TLS checks](CLOCK-COUNTER.md) against the
candidate libc. A successful clone fixture does not establish Wine or Chromium
startup; those require the actual application session and its independent logs.
