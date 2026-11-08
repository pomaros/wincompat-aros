<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# First-touch alignment over privileged identity mappings

`reserved-device-alignment.c` reserves an anonymous page at `0x082df000`,
inside the QEMU guest's inherited privileged Device identity range. Its first
access is a vector pair store to an address aligned to four bytes. Device memory
can raise an alignment abort before the EL0 permission abort that would normally
enter the demand-page repair handler. After backing is committed, the identical
store is valid on ordinary user memory.

The restricted kernel admits this alignment abort to repair only for an owned
reservation with no resident backing. Page identity and generation checks bind
the repair; alignment faults on resident backing reach the exception handler.
The controller and libc transport use their ordinary fault path.

Build a static AArch64 Linux executable with the maintained musl sysroot and run
it through LinuxHost in the isolated QEMU profile. Argument `1` describes the
reference kernel's first-touch SIGBUS; argument `0` requires successful repair.
Both modes verify the resulting bytes, a genuine resident misaligned exclusive
pair load (SIGBUS), a read-only store (SIGSEGV), and an inaccessible unowned
address. The final PASS requires all controls and process exit0. This is a
component test; application login requires separate execution evidence.
