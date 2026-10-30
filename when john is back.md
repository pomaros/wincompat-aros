<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Goal and boundaries

W-ISO is active, not complete. Coherent AROS/QEMU restricted admission passes. Native worker
and callback/reentry and owned-page fault resumption have mixed-build runtime
evidence. Queued/running cancellation and held-worker close also pass. External parked-worker and restricted owner removal also pass, including
deferred backing reclamation. Two-CPU migration/TLB/reclamation still need
implementation and qualification. Wine has
not run. Product pins and validated reference images remain unchanged.

John/other agents own Ferail/Zed GPU and the M1. This work is QEMU only. Follow
`../pomaros-qemu/AGENTS.md`: isolated locked profiles, debugger before speculative
fixes, targeted verification and cleanup of our obsolete resources only.
Generic OS work belongs to the canonical `aros-core` Git repository; Apple
hardware-specific code stays private. No upstream submission is authorized.

## Authoritative source and build locations

- Canonical `../aros-core` and its public review branch are at `a0f996de7bd`:
  restricted execution, worker, callbacks, fault upcalls, cancellation/drain, worker and owner retirement.
- Active implementation worktree `../Build/w-iso-integration-source`, branch
  `work/w-iso-integration`, is at `517b60013e7`: terminal freeze and remote
  dispatch retirement fence, paired Exec/kernel API v5. HOST and compilation
  pass; two-CPU runtime and integration into core main are pending.
- Mixed diagnostic SDK `../Build/wincompat-iso-admission-diagnostic` matches
  a0f996de7bd through `DEVELOPMENT-DELTA.json`; the implementation worktree
  has advanced to 517b60013e7, so rebuild before using it with that source. Base SDK is
  a550b6b4740; image base is 9b25c2456d7. Never label this coherent qualification.
  Focused kernel/stage2 builds pass. The retained command script is
  `artifacts/w-iso-entry-candidate/focused-build.py`; exact commands and hashes
  are in the delta. Regenerate a changed kernel mmakefile with source
  `tools/genmf/genmf.py config/make.tmpl .../mmakefile.src .../mmakefile`.
- Frozen detached source `../Build/w-iso-admission-qualified-source` remains
  at `06ca9a527f8`, with coherent SDK `../Build/wincompat-iso-admission-qualified`.
  Build session **54950** completed, exit 0, target `apple-wanderer-payloads`.
  Log: `artifacts/w-iso-admission-candidate/build.log`. Distribution build session **7393** completed exit 0; log
  `artifacts/w-iso-admission-candidate/distribution-build.log` and detailed
  SDK `vm-distribution.log`. Keep its source frozen. It predates worker/callbacks.
- Passing older coherent native-entry SDK `../Build/wincompat-iso-entry` and
  `../Build/wincompat-iso-entry-efi/BOOTAA64.EFI` are retained. The original
  product SDK/image at 9b25c2456d7 is also unchanged.
- `wine-aros` remains at bootstrap d402333aaa82f9940783366190548a5f84f6103b;
  its patch series is empty.

The implementation worktree, frozen source, mixed SDK and coherent build are
active resources, not obsolete copies. Failed run disks are disposed by the
supervisor; their receipts/debugger captures are retained.

## Runtime evidence and active handles

- [Native-entry boot](docs/isolation/boot-evidence.json): coherent a550b6b4740,
  native dispatch/idle, timer and IRQ/platform regression PASS.
- [Restricted admission](docs/isolation/admission-evidence.json): actual AROS,
  two isolated tasks, 3,072 yields, six refused SVCs, confined fault, surviving
  task and heartbeat, three joined threads; mixed-build DIAGNOSTIC_PASS.
- [Native worker](docs/isolation/worker-evidence.json): actual AROS, 200 replies,
  eight invalid buffers, stale worker completion refusal, four distinct joined
  threads and parent rc=0; mixed-build DIAGNOSTIC_PASS at e1fa5c7e618.
- `artifacts/w-iso-callback-reentry-repeat/result.json`: candidate 1cb226589b0,
  200 callbacks/400 verified worker replies and ten rejected buffers/callback
  targets; actual AROS DIAGNOSTIC_PASS, heartbeat 2,459, after-fault 1,042.
- [Callback evidence](docs/isolation/callback-evidence.json): session 4682
  completed DIAGNOSTIC_PASS at 9bbae8d5f44, artifact
  `artifacts/w-iso-callback-admission`: 400 replies, 200 callbacks, 12 denied
  SVCs, 12 rejected submissions, heartbeat 2,298 (1,042 after fault), joined=4,
  parent rc=0. No QEMU guest remains live.
- HOST inactive-root access checks: `artifacts/w-iso-user-admission-host`,
  ASan/UBSan, 4K/16K, seven semantic mutants rejected. It is a diagnostic
  dirty-source receipt for the code subsequently committed as 1916834f479.

- [Fault resumption](docs/isolation/fault-evidence.json): session 87666 completed
  DIAGNOSTIC_PASS at ffd6b0e68ce, artifact `artifacts/w-iso-fault-resume`. Two
  owned-page write faults resume inside callbacks after permission repair and
  worker use; 402 replies, 200 callbacks, 18 denied SVCs, 16 rejected submissions,
  heartbeat 2,301 (1,044 after fault), four joined threads, parent rc=0.

- [Cancellation/close evidence](docs/isolation/close-evidence.json): session
  21899 completed DIAGNOSTIC_PASS at 72f8cfc25a9, artifact
  `artifacts/w-iso-cancel-close`. Queued cancellation before worker creation,
  two running cancellations and a fault-driven close with held worker lease
  pass; final post-drain data snapshots preserve both output sentinels. Three
  domains drain, three held worker acknowledgements, four threads joined,
  heartbeat 2,305 (1,039 after fault), parent rc=0. No QEMU remains live.

- [Worker retirement](docs/isolation/retirement-evidence.json): session 6704
  completed DIAGNOSTIC_PASS at ab8bb9776e1, artifact
  `artifacts/w-iso-worker-retirement-run`: externally removed parked Exec worker,
  output sentinel unchanged, five threads joined, four domains drained,
  heartbeat 2,305 (1,040 after fault), parent rc=0. No QEMU remains live.

- [Owner retirement](docs/isolation/owner-evidence.json): session 63632 completed
  DIAGNOSTIC_PASS at c412b0dc159, artifact `artifacts/w-iso-owner-retirement`.
  Eight externally removed owners retain backing while work is outstanding,
  then drain/reap all pages and reuse slots. Parent rc=0; no diagnostic QEMU live.
- [Coherent admission](docs/isolation/coherent-admission-evidence.json): session
  **87632** completed PASS_COHERENT_AROS at frozen 06ca9a527f8, artifact
  `artifacts/w-iso-admission-coherent-distribution-run`. Complete matching SDK,
  kernel/stage2 and distribution, no overrides: two tasks, 3,072 yields, six
  denied SVCs, confined fault and surviving task, heartbeat 2,082/1,042 after,
  three joins, parent rc=0. No QEMU remains live. SMP baseline build is listed below.

## Boot failure requiring follow-up

`artifacts/w-iso-callback-reentry-fixed` failed before the workload with
idle-wake compute FAIL, stage2 return 0x25/detail 0x40d. Independent QMP capture
`startup-debugger.json` confirms the terminal loop at 0x730df604; callback code
had not executed. The unchanged-source repeat passed, but that does not erase
the failure. The boot gate uses a 100 ms pending timer, a 10 ms wait and a
250 ms compute bound. Which predicate failed was not captured; sensitivity to
host scheduling is only a hypothesis. Inspect the predicate at failure before
changing the gate or claiming reproducible qualification. That guest is gone.

Earlier diagnosed failures are preserved: old stage2 expected an 848-byte
frame while the kernel reported 864; paired rebuilding fixed the ABI mismatch.
Guest code VA 0x10000000 collided with PCI, confirmed by debugger leaf
0x6000001000060f; mappings moved to 4 GiB. Saved task nesting bytes were 00 00
while active Exec counters were ff ff; admission now uses the active counters.

## Coherent qualification continuation

Distribution build 7393 and corrected package session 35811 completed exit 0.
Passing package: `artifacts/w-iso-admission-coherent-distribution`, Resources
contains the complete source-bound distribution. Runtime 87632 passes. Keep
this package, frozen source and SDK as the coherent admission reference.
The original boot-only package left WORK empty; run 3759 failed before QEMU.
Logs/receipts remain, obsolete generated files are removed. The private packager
uses maintained `distribution.py package`, checks WORK/System/C, and hashes
all SDK runtime inputs and packaging tools.

Next coherent cohort must include the later services/lifetime and SMP work;
do not promote the old admission result into that claim. The active mixed SDK
continues to serve focused iteration while its source branch evolves.

Diagnostic worker/callback runs use the retained product Resources directory:
`../pomaros-qemu/artifacts/consolidation-common-reference/PomAROS QEMU.app/Contents/Resources`.
Select `--service-proof` for e1fa5c7e618, `--callback-proof` for 9bbae8d5f44,
`--fault-proof` for ffd6b0e68ce, `--lifetime-proof` for 72f8cfc25a9, `--retirement-proof` for ab8bb9776e1, or `--owner-proof` for c412b0dc159.
Optional `--debugger-script` receives GDB port/output path and always produces
an exploratory result, never acceptance. Its timeout is 65 seconds.

## Remaining design questions

None requires interrupting authorized QEMU development.

1. External removal of native workers and restricted owners passes on UP.
   Static control slots avoid unpublished heap state; non-waiting page arena
   allocation and publication run under Forbid. Owner retirement cancels work,
   retains backing until leases drain, then reaps on native stacks. Eight
   repeated removals demonstrate slot reuse and zero retained backing. This
   does not establish arbitrary native allocator interruption or SMP: replace
   the UP scheduling exclusion with shared lifetime locking/quiescence before
   enabling multi-CPU admission.
2. Callback targets are checked inside immutable owned code, and continuation
   frames remain kernel-owned. A separate retained fault frame supports a
   resident owned-page write-permission upcall, including worker use inside a
   callback; PC/token/access refusal tests pass. General fault policies and
   arbitrary user register-context replacement are not implemented.
3. SMP admission remains disabled. A shared lock, CPU migration and remote TLB
   acknowledgements/quiescence are mandatory before enabling it.
4. Alias-wide executable-memory policy and Windows/translator JIT semantics
   remain separate work. These tests do not establish complete W^X policy.
5. Upstream acceptance is not a delivery dependency after the earlier POSIX
   refusal. Generic changes can be proposed later with evidence. D4Mac provides
   packaging guidance, not an AROS Metal/GPTK backend; no proprietary binaries
   have been imported.

Earlier qualified mechanisms remain in [W-SVC](docs/w2/GOAL-ACCEPTANCE.md),
[W-BUF](docs/buffers/ACCEPTANCE.md) and [root evidence](docs/isolation/root-evidence.json).

## SMP continuation and active build

[SMP audit](docs/isolation/SMP-AUDIT.md) identifies that Exec_RetireTask hides
identity but does not prove remote CPU quiescence. Remote removal needs a
terminal dispatch/frame/TLS acknowledgement before freeing context storage.
Coordinator locking at a0f996de7bd passes the full UP owner/worker regression
in `artifacts/w-iso-coordinator-lock` (session 1225 completed).

Frozen source `../Build/w-iso-smp-baseline-source` at c412b0dc159 and isolated
SDK `../Build/wincompat-iso-smp-baseline` are configured with --smp. Core build
67566 completed exit 0. Supplemental PCI/virtio/USB driver build **9815** is live;
log `artifacts/w-iso-smp-baseline/drivers-build.log`. Poll before packaging or
cloning its SDK. The baseline source deliberately keeps restricted admission
disabled and does not include the remote retirement fence.

After drivers finish, run `tools/candidate-boot.py --smp --build
../Build/wincompat-iso-smp-baseline --efi ../Build/wincompat-iso-entry-efi/BOOTAA64.EFI
--out artifacts/FRESH`. This packages a bounded 12-second SMP desktop and checks
native compute/wake/teardown, register state, timer/IRQ and widget evidence.
Then prepare a distinctly marked diagnostic SMP SDK for worktree 517b60013e7,
rebuilding BOTH Exec and kernel (private bridge v5), and paired stage2. Do not
patch only the kernel against baseline Exec v4. Native test sources are
`developer/debug/test/kernel/remote_retire_vm/{RemoteRetire,RemoteRun}.c`.
Use a locked fresh profile with two CPUs and require both RETIRE markers.

[Retirement fence evidence](docs/isolation/retirement-fence-evidence.json):
12 HOST actual-body cases pass (seven negative controls), plus five modified
kernel/Exec objects and RemoteRetire compile with SMP headers. Artifacts:
`artifacts/w-iso-retirement-fence-host-committed` and
`artifacts/w-iso-retirement-fence-objects`. No linked runtime claim. Changes are
committed locally on the task branch only; core main/review remain a0f996de7bd.
No QEMU is live. The task branch and all source-bound builds remain active.

## Reported Ferail overlap on M1

John reports Ferail's own Preferences window is clipped behind its main window
on M1. Read-only source inspection finds a strong overlay-lifetime hypothesis:
GL and Vulkan presentation share a single DCP overlay claim; other windows fall
back to copying. Visibility is checked during present; the claim operation has
no window-stack visibility check. If the existing owner does not redraw after
Preferences opens, its hardware plane can persist above the framebuffer.
This is not evidence of a one-GPU-window rendering limit. Confirm against the
installed binary and observe overlay release when opening/raising another window.
John clarified this discussion belongs to another thread; no GPU work is
part of the active W-ISO goal. No M1 access or GPU source edits were made; John owns that work.
