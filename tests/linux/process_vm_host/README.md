<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Cross-process memory handler checks

Run `python3 tests/linux/process_vm_host/run.py --out /ABS/FRESH-BUILD` from
the repository root. The harness extracts sys_process_vm from production host.c
and exercises it under address/undefined sanitizers with modeled memory rights.
Seven semantic controls must fail. Reads/writes, unequal vectors, cross-page
copies, partial errors, protection failures, zero lengths, invalid flags/counts,
overflow, thread IDs, missing and exited peers are covered. Native memory APIs,
concurrent guest execution and Wine are outside this HOST gate.

The controller's processes share its uid1000 session. Peer lookup is limited to
that controller's process/thread table; another controller's domains cannot be
addressed through these syscalls. This does not implement Linux ptrace or a
multi-user credential model.
