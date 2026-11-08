<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Signal-stack population

`sigalt-demand.c` registers an untouched64KiB alternate signal stack, catches a
synchronous write to a backed read-only page, verifies the handler's own local
variable lies on the alternate stack, and returns through siglongjmp. Build
static and dynamic versions with the maintained musl toolchain; require
`SIGALT_DEMAND PASS`, root exit0 and complete controller rundown.

The transport builds the Linux signal frame while the kernel's exception record
is active. A nested fault cannot repair absent or copy-on-write backing there.
Musl patch0004 therefore calls MADV_POPULATE_WRITE while registering the alternate
stack in ordinary context. Population failure is returned before publishing the
new alternate stack. This admission needs mapped writable storage; it does not
make a later unmap/protection change safe for signal delivery.

`populate.c` checks the controller's MADV_POPULATE_READ/WRITE boundary. Require
`POPULATE PASS`, joined child exit0 and controller rundown. It verifies preserved
bytes and zero fill, write refusal on read-only pages, holes, address alignment,
private-file detachment and per-page shared protections inherited by fork.
Population commits or detaches backing and checks tracked access without writing
user bytes; reading and rewriting an old byte could lose a concurrent writer.
Other madvise operations are outside this diagnostic's acceptance scope.

Run with the matching controller and libc queue. A component pass does not
establish Wine signal integration or actual Chromium startup; retain those
application receipts separately.
