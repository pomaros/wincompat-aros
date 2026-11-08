<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Cooperative pending signals

`signal-pending.c` checks ordinary signals through the LinuxHost/musl transport:
blocked signals remain pending, repeated arrivals coalesce, restoring the mask
delivers them, and handler masks defer nested self-signals. Ignored arrivals
must not become deliverable after a handler is installed. A private fork must
clear the child's pending set while retaining the parent's.

Build identical source against reference and candidate musl sysroots, preserving
the full patch queue and compiler/runtime identities. Run the static binaries
through the same LinuxHost and isolated QEMU kernel. Require the exact failure
on the reference, then candidate PASS, process exit0 and complete controller
rundown. Repeat the candidate with its private dynamic interpreter before
replacing the system loader. Dynamic clock/fork/exec and joined GnuTLS workers
check the clock transport and the pthread/dynamic-TLS layout after state changes.

This tests cooperative signal delivery at syscall return. It does not establish
arbitrary-instruction interruption, realtime payload queues, pending-signal
inheritance across exec or shared-TLS spawn semantics. Windows context control
and actual Battle.net execution require separate checks.
