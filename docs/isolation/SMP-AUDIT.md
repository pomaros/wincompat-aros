<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Restricted SMP integration audit

SMP restricted admission is disabled. The passing [coordinator regression](coordinator-evidence.json)
is single-CPU AROS execution, not SMP qualification.

## Service coordination

Restricted exceptions and native service SVCs serialize through a common
coordinator lock. Generic Exec IRQ save/restore calls bypass it. Entry already
masks local interrupts, so acquiring the lock must not alter the interrupted
task's IRQ-depth admission state. Contenders cooperate with the mapping
rendezvous using AROSAppleMemoryRendezvousPoll, including while masked.

Lock order: PageMapLock before coordinator before scheduler/task locks.
No native allocator, blocking Exec call or PageMutationBegin runs while the
coordinator is held. Native slot publication/reaping and stack-failure finish
still require the complete shared lifetime protocol before SMP admission.

## Remote task lifetime gap

Source inspection distinguishes three separate events:

- rom/exec/task_registry.c Exec_RetireTask only hides the task identity.
- arch/aarch64-all/exec/smp_tasks.c Exec_ReschedTask changes state/list membership;
  TS_REMOVED does not itself wait for another CPU to leave the task.
- rom/exec/freeze_smp.c can request a running remote task to park; the scheduler
  publishes TS_FROZEN before kernel_cpu.c finishes replacing its frame/TLS.

Therefore neither identity retirement nor list removal proves that task context
storage is reclaimable. A terminal handshake must prevent redispatch, park the
remote task and acknowledge the end of all outgoing frame/TLS references before
KrnDeleteContext or backing reclamation. It must also cover the ready/wait
publication window during a switch, not only a task observed in TS_RUN.
Ordinary Forbid only excludes local scheduling; native resource publication
must become safe against the remote remover, without blocking under spinlocks.

## Native retirement fence

The integrated core implements a terminal freeze flag that ThawTask(s) cannot
clear, followed by the existing memory rendezvous. Each participating CPU
records its current task and whether a dispatch transition is in progress.
Reclamation is refused until both outgoing references are absent. Successful
retirement broadcasts TLBI before the rendezvous releases peers. A participant
paused cooperatively during dispatch is released to finish and retried; failure
retains task storage. Frozen tasks are removed from the wait list under its lock.

The private bridge requires version 5 in Exec, kernel and task.resource. The
[native baseline](native-smp-evidence.json) passes independently. The
[HOST and cross-compilation receipt](retirement-fence-evidence.json) covers
actual extracted callbacks and semantic mutants, not real CPU rendezvous or
linked execution. remote_retire_vm supplies a controller on CPU 0 and 24 victims
on CPU 1, including continuous computation, voluntary switching and Wait.
Its two-CPU mixed-SDK runtime passes with all 24 removals and command return
zero. This establishes the native prerequisite, not restricted SMP lifetime.

## Mapping and executable state

The current private-root operations broadcast TLBI with barriers; exception
entry/return flush local translations when switching roots. The existing shared
mapping implementation provides a stopped-CPU rendezvous. Integrating the
private-domain mutation contract must account for scheduler migration, final
root retirement and lock ordering. Executable cache synchronization currently
uses local ic iallu and needs a cross-CPU instruction-visibility audit.

## Required runtime proof

Use a separately configured SMP SDK and matching Exec/kernel ABI. Prove native
two-CPU boot first, then restricted task migration with distinct data at the same
VA and correct native/user TLS on each CPU. Include remote removal of executing
and switching owners, worker completion/removal races, stale completion refusal,
no retained backing, and mutation/reuse after remote TLB synchronization.
Negative controls must reject missing handoff, premature release and missing
remote synchronization. Freeze source only when the full implementation is ready
for the final coherent build; preserve the existing admission reference.
