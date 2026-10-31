<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-ISO production entry and dispatch audit

This document records the initial entry prerequisite cohort. Its disabled
admission and context-size statements describe that cohort, not the integrated
candidate. See the [SMP audit](SMP-AUDIT.md) for the integrated protocol and
[roadmap](../ROADMAP.md) for qualification status.

**Initial prerequisite scope.** The root snapshot and production exception assembly have HOST and
real-MMU evidence; production restricted-task creation/admission is not enabled.
The [receipt bundle](root-evidence.json) records exact source, test and audit
input identities. The inspected sources are in canonical public aros-core, including its shared
VM guest target named `aarch64-apple`. This audit does not import native Apple
platform sources.

## Existing dependencies

| Path | Observed contract | Restricted integration requirement |
| --- | --- | --- |
| `kernel/runtime_vectors.S` | Every vector allocates an 864-byte frame, captures TLS and entry root, enters the CPU-owned trusted root/TLS before C, and restores the selected destination on return | Preserve vector code and EL1 exception stack in every root; select trusted root/TLS before C and validated destination root/TLS before return |
| `kernel/runtime.c` | CPU accounting runs before IRQ/FIQ/SVC classification; IRQ/FIQ and guard/crash routing precede legacy SVC dispatch | Root/TLS entry transition must precede all these accesses, not merely Supervisor dispatch |
| `kernel/cpu_monitor.c` | TPIDRRO_EL0 points to a CPURecord whose runtime prefix owns accounting and Exec TLS references | Restricted mappings must make CPU record and Exec TLS inaccessible at EL0; classification must come from kernel-owned state |
| `exec/tls.h` and `exec/smp_api.h` | Trusted EL0 native code reads CPU anchor and follows Exec TLS/API pointers | Do not map these pointer-bearing structures into restricted EL0 or load native libraries directly there |
| `kernel/task_tls.h` | Native TPIDR_EL0 is the TLS-anchor address at offset 280 in the saved context, before SIMD at 288 | Give restricted tasks separate user TLS and preserve the native anchor for kernel/native execution; never derive policy from guest-writable TPIDR_EL0 |
| `kernel/kernel_cpu.c` | Native dispatch/idle select trusted return root and TLS in the exception frame; restricted saved-context metadata is not yet connected | Save restricted TLS from entry state, not the temporary kernel TLS; select root/TLS for both trusted/restricted destinations and idle |
| `kernel/createcontext.c`, `cpu_init.c`, runtime header | Context allocation is 816 bytes with a 280-byte public register prefix and fixed SIMD offset | Any private metadata extension must update allocation/initialization and validate ABI consumers together; no layout change made by this prerequisite |
| `bootstrap/stage2_mmu.c` | Shared normal RAM is EL0 RW/NX; executable ranges are shared read-only; mutable ranges are pre-split before enabling MMU | A private root must remove EL0 access from inherited kernel mappings while retaining correct EL1 text/data access |
| `kernel/setprotection.c` | Protection operations act on the current root and coordinate CPU/table mutation | A snapshot is not a live mirror; avoid accidentally changing only a private root or executing newly mapped kernel code through a stale snapshot |

## Qualified root preparation

`AArch64ClonePrivilegedRoot` builds a separate, unpublished TTBR0 table tree.
It removes EL0 data access, sets UXN and preserves physical/cache/read-only
attributes. It makes EL1 execute denial explicit on formerly writable user
pages and refuses already privileged RWX leaves. Source tables are untouched;
allocation is budgeted and every allocation remains caller-ledgered on failure.
Hierarchical/unsupported table attributes, guard/contiguous descriptors and
out-of-range root entries are refused conservatively.

HOST tests cover 4 KiB and 16 KiB tables and five semantic mutations. The
freestanding QEMU proof derives two roots from a trusted template, verifies the
template fingerprint, runs the existing 2,000-switch/fault/access suite and
executes the actual W-BUF adapter on those roots. A clone retaining EL0 access
fails the kernel-memory assertion. This qualifies construction and static use,
not a production scheduler or module-mapping coherence protocol.

## Implemented transition seam

The actual runtime assembly passes the [entry receipt](entry-evidence.json):
two cloned roots, 2,000 switches, nested EL1 SVC on each guest exception,
checked entry/destination roots and TLS, plus three semantic negative controls.
The exception frame is 864 bytes with existing GPR/SIMD offsets retained;
thread TLS occupies offset 312 and destination/entry roots occupy 848/856.
CPU binding records the trusted root. Native dispatch and idle explicitly
select their destination TLS/root. The entry and return assembly share a
pinnable executable section. Local full TLB invalidation supplies the initial
ASID-zero transition policy.

This test executes production assembly with a fixture C scheduler. It does not
qualify an AROS boot, scheduler preemption, native service worker or SMP. The
production admission API is disabled until its task metadata and trap policy
are connected. Native task context allocation remains 816 bytes.

## Remaining production integration protocol

Use a small fixed entry/return region mapped EL1-only in every private root:
vectors and transition instructions, per-CPU exception stacks, and the minimal
CPU-owned transition state. Switch to the trusted root before C handlers.
This avoids requiring every later native module/protection change to be
mirrored into every private root before kernel C can execute it.

1. Save the interrupted frame and guest TLS without trusting guest values as
   metadata pointers. Obtain current execution identity from kernel-owned CPU
   state. Preserve the trusted native path and bootstrap behavior.
2. Enter the trusted root with explicit barriers/TLB policy and select trusted
   TLS before accounting, IRQ/FIQ handlers, syscall or crash routing executes.
3. Route restricted synchronous traps before legacy scheduler SVC, Supervisor,
   raw timer pointers, IRQ masks and platform-service fallback. Start with a
   narrow internal allowlist; do not reuse a pointer-bearing native ABI.
4. Dispatch chooses a validated destination context/root/TLS. SaveContext must
   retain the interrupted restricted TLS rather than the temporary kernel TLS.
   Return to idle/EL1 keeps the trusted root. Nested EL1 entries must not restore
   a guest root just because the CPU had previously run a restricted task.
5. In the final fixed return region, restore only a validated destination
   root/TLS and permitted EL0 SPSR. Never interpret a guest-provided root, context
   pointer, stack pointer or resume token as trusted kernel state.

The user-buffer platform callback also needs a no-fault translation-check
interval: switching roots for `AT` is safe only while its instructions, stack
and transition metadata are pinned in both roots and interrupts/mutation are
controlled. The freestanding fixture demonstrates this on static mappings;
it does not supply the production entry protocol.

## Tests required before restricted admission

A production candidate must run the actual vector/dispatcher/idle paths with a
trusted heartbeat and two restricted payloads. Prove root/TLS identity across
preemption, explicit yield, return-to-same-task, idle wake and task exit. Direct
forbidden SVCs must fail before any pointer callback or mask change. A failed
restricted task must retire only its domain and let the native worker drain.
Then add fault upcalls, callback/reentry and SMP quiescence/reclamation required
by the [W-ISO experiment](../w1/ISOLATION-EXPERIMENT.md).

No restricted creation API or service admission path should be enabled merely
because the snapshot helper passes. The current root tests assume static kernel
mappings, one CPU, 4 KiB runtime tables and caches disabled. TTBR1, dynamic
mapping coherence, cache publication and production alias-wide W^X need their
own platform checks.

## Candidate native regression

The [native boot receipt](boot-evidence.json) passes the actual AROS dispatch
mask, timer wait, IRQ-chain and platform gates in a locked, supervised TCG
profile. It qualifies the exception-transition candidate, without restricted
task admission. The separate integration worktree carries the experimental
admission implementation and its larger task-context allocation; that candidate
has compile/HOST checks only until its own runtime receipt exists.


After the source-bound SDK build succeeds, run:

```sh
python3 tools/candidate-boot.py --build ../Build/wincompat-iso-entry \
  --efi ../Build/wincompat-iso-entry-efi/BOOTAA64.EFI \
  --out artifacts/w-iso-entry-boot
```

The driver packages a new headless image from that SDK, retains its source and
binary provenance, and runs the actual native dispatch, timer, IRQ-chain and
platform regression through a bounded TCG guest. Register inspection is checked
before the guest starts; failure diagnostics and process cleanup belong to the
maintained VM supervisor. A passing native regression does not demonstrate
restricted task admission or the service bridge.
