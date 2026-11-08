<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Descriptor table HOST checks

Run `python3 tests/linux/fdtable_host/run.py --api-include SDK_API_INCLUDE
--out FRESH_DIRECTORY` with the selected restricted API headers. The fixture
includes the production descriptor implementation and actual controller types.
It checks growth beyond 1024, lowest-free allocation, sparse high descriptors,
duplication aliases, copied references and close flags, reduced limits retaining
existing descriptors, allocation failures and complete reference cleanup under
ASan/UBSan. This is HOST evidence; `fd-limits.c` checks Linux syscall integration
in AROS and NTSync has a separate lifetime regression.
