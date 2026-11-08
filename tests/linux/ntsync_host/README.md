<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# NTSync production-helper checks

Run `python3 tests/linux/ntsync_host/run.py --uapi UAPI --out FRESH` with clang
and AddressSanitizer/UBSan on the host. UAPI contains the unmodified Linux v6.14
`include/uapi/linux/ntsync.h` and `include/uapi/asm-generic/ioctl.h`, under
`linux/` and `asm-generic/`; retain their original notices. Their required hashes
are checked by the runner. Supply a HOST-only `linux/types.h` defining __u32 as
uint32_t and __u64 as uint64_t. Do not install this fixture as a platform header.

The fixture executes the production ioctl helper with modeled protected guest
memory, file descriptions and clocks. Requests and argument layouts come from
the independent pinned Linux UAPI. It checks acquisition, atomic wait-all,
alerts, auto/manual reset and pulse, recursion and abandonment, overflow,
instance isolation, deadlines, duplicate rules, cancelled waits and retained
files. Retry eligibility covers unrelated traffic, awarded notifications,
expiration and cancellation. Ten deliberately broken production variants must
be rejected.

Require HOST_PASS in result.json and actual exit0. This does not qualify Native
process copies, scheduling, Wine integration, Qt timing or Battle.net login.
See the [Native mechanism procedure](../NTSYNC.md).
