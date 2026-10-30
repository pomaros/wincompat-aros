<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Outcome

W-AUD is complete as a bounded audit. The trusted AROS service-integration goal and W-BUF owned-buffer goal passed. W-ISO also has a passing
real-MMU mechanism experiment and sanitized HOST service-coordinator suite.
Full restricted-process integration and Wine execution remain separate gates. See the
[roadmap](docs/ROADMAP.md), [evidence](docs/w2/README.md) and
[next implementation sequence](docs/w2/INTEGRATION.md).

The AROS VM proof passed 200 replies between two clients and a native worker,
four cancellations, stale-token rejection, continued heartbeat and fully joined,
drained teardown. The parent observed exit code 0. See the
[goal acceptance audit](docs/w2/GOAL-ACCEPTANCE.md).

The diagnostic passed 2,000 context switches with private backing, checked
fault/retry and forbidden memory accesses. Four deliberately broken variants
failed at their expected assertions. The production exception path and native dispatch/idle now carry root/TLS
return state; restricted task admission passes the mixed-build demonstration. POSIX is unchanged. The generic diagnostic and coordinator are committed in canonical `../aros-core`
and published on our [review branch](https://github.com/pomaros/aros-core/tree/review/restricted-domain-services).
The branch changes no product pins and is not an AROS upstream submission. The private project records the evidence, without copying a
second OS source tree into this repository.

## Shared workspace coordination

John and other agents own the Ferail/Zed GPU and M1 work. This goal stays on
QEMU. Read `../pomaros-qemu/AGENTS.md`; hold an isolated profile lock for each
run and preserve validated references. Finish each batch with targeted checks
and removal of our obsolete temporary builds/worktrees/branches. Never delete
another agent's state. Inspect stalled guests with the debugger before fixes.
The candidate boot driver now holds `profile.lock` across package and runtime;
its fresh runtime ESP is the private virtual disk profile.

## Working locations

John approved dedicated worktrees and separate diagnostic/qualification cycles.
The coherent build at `../Build/wincompat-iso-entry` completed successfully
(session `91418`, exit 0). Its source was canonical `../aros-core` at
`a550b6b4740`. The supervised native boot passed in 8.19 seconds. The next
implementation worktree is `../Build/w-iso-integration-source`, branch
`work/w-iso-integration`, in the same `aros-core` Git repository. It contains candidate `e1fa5c7e618`, an experimental restricted admission
API, saved root/TLS metadata, fault-to-native return and a three-task demo.
Five changed kernel objects and the demo compile; the context HOST gate passes.
The corrected two-task admission demonstration passes in actual AROS on the mixed diagnostic SDK; details are below. SMP admission is disabled pending its
quiescence/teardown implementation. Integrate its reviewed work
before removing it; do not create a separately maintained core clone.
Future coherent qualification builds should read a detached candidate snapshot
so the implementation worktree can continue. The two result classes and batch
cleanup procedure are in [Development](docs/DEVELOPMENT.md#concurrent-work-and-iteration).

## Active W-ISO continuation

John requested an ambitious full W-ISO goal, with fast visible integration:
first demonstrate two restricted tasks and a surviving native heartbeat on one
CPU; then complete callbacks, fault return, cancellation and two-CPU retirement.
This ordering does not reduce the full goal acceptance.

Core commit `a550b6b4740` adds the actual vector root/TLS transition and native
dispatch/idle return selection. [Entry evidence](docs/isolation/entry-evidence.json)
passes 2,000 switches and three intentional faults in the implementation.
The C scheduler in that proof is a fixture. Restricted admission and trap policy have a diagnostic PASS;
worker integration is pending; the coherent native boot regression passed.

A fresh single-CPU candidate configured successfully in
`../Build/wincompat-iso-entry`, using the experimental lock at
`artifacts/w-iso-entry-candidate/CORE.lock`. Product pins and the retained
reference SDK/image are unchanged. No hardware access. Completed build session `91418` used `../pomaros-vm/tools/build-core.py --build ../Build/wincompat-iso-entry
--jobs 6 apple-wanderer-payloads`. Its log is
`artifacts/w-iso-entry-candidate/build.log`. The first native regression passed; its receipt is
`docs/isolation/boot-evidence.json`.
The fresh EFI build has completed successfully in
`../Build/wincompat-iso-entry-efi/BOOTAA64.EFI` (log:
`artifacts/w-iso-entry-candidate/efi-build.log`). The boot regression driver is
committed and its first runtime check passed:

```sh
python3 tools/candidate-boot.py --build ../Build/wincompat-iso-entry \
  --efi ../Build/wincompat-iso-entry-efi/BOOTAA64.EFI \
  --out artifacts/w-iso-entry-boot
```

It packages only the candidate SDK and checks native boot, dispatch masks,
timer waits, IRQ chain and platform under supervised TCG. A PASS there is a
native coexistence regression prerequisite, not restricted task acceptance.

## Diagnostic admission and debugger state

The isolated APFS diagnostic build has base `a550b6b4740` and active source
`e1fa5c7e618`. The broad retry `38970` was deliberately stopped because its
regenerated dependency graph rebuilt the full SDK. No such build is live.
Focused kernel and paired stage2 builds pass, using the retained script
`artifacts/w-iso-entry-candidate/focused-build.py`. Exact commands and component
hashes are in `Build/wincompat-iso-admission-diagnostic/DEVELOPMENT-DELTA.json`.
This is a mixed SDK/image diagnostic, never coherent qualification.

The first kernel-only run stopped on the stage2 frame ABI guard (864 versus
848 bytes); `artifacts/w-iso-admission-runtime/startup-debugger.json` retains
inspection. Rebuilding and replacing stage2 with the kernel fixes that mismatch.
The paired run booted the desktop but both restricted API calls failed.
Independent GDB checkpoints in `artifacts/w-iso-admission-debug` and
`artifacts/w-iso-mapping-debug` establish that privileged-root cloning succeeds,
then mapping CODE at `0x10000000` fails because the PCI mapping already exists.
The actual leaf is `0x6000001000060f`; the map helper correctly refuses overwrite.

Candidate `a905c7e9ff1` moves experimental guest mappings to `0x100000000`
and synchronizes executable backing through its native alias while the new
root is inactive. The focused rebuild passes. Its runtime receipt is
`artifacts/w-iso-admission-relocated/result.json` (consult its verdict).
The relocated run still refused entry. The independent checkpoint in
`artifacts/w-iso-nesting-debug` records task nesting bytes `00 00`, live Exec
nesting `ff ff`, and CPU IRQ depth zero. These saved task snapshots do not
represent the running task's active state. Candidate `06ca9a527f8` uses the live
UP Exec counters. The next runtime receipt is
`artifacts/w-iso-admission-live-nesting/result.json`.

The live-nesting run passed: 2 restricted tasks, 3,072 yields, 6 forbidden SVCs
refused, 1 contained fault, 1 surviving payload, heartbeat 2,082 (1,041 after the
fault), 3 threads joined and parent exit 0. Checked-in receipt:
[admission evidence](docs/isolation/admission-evidence.json). This is actual
AROS execution on a mixed SDK/image, not full W-ISO qualification or Wine.

A detached qualification source at `Build/w-iso-admission-qualified-source`
freezes `06ca9a527f8`; the fresh coherent SDK target is
`Build/wincompat-iso-admission-qualified`. Configure completed (exit 0).
Coherent build session `54950` is running with six jobs and target
`apple-wanderer-payloads`; log: `artifacts/w-iso-admission-candidate/build.log`.
Poll that session before packaging/testing; no QEMU guest remains live.
Retain the passing older coherent
entry SDK and image. Continue with coherent image/SDK proof, the worker bridge,
callbacks/fault resumption and SMP retirement.

Candidate `2b213609b87` also corrected the context-size allocation assertion.
The canonical checkout was fast-forwarded to `06ca9a527f8`, published on the
existing public review branch after the diagnostic PASS. Product pins remain
unchanged. The integration worktree and mixed SDK are retained as the active
diagnostic pair, not obsolete copies.

The diagnostic driver requires both `--kernel` and matching `--stage2`, validates
their build hashes, and locks the fresh profile. Optional `--debugger-script`
receives the GDB port and output path, runs with a 65-second bound, and cannot
produce acceptance. Debug scripts and captures are retained in ignored artifacts.
No hardware access or Wine execution. Continue from the live-nesting runtime
verdict, then connect the worker, callbacks/fault resume and SMP retirement.

## Native worker integration continuation

Canonical core and the integration worktree advance to `e1fa5c7e618`, after
`1916834f479` adds inactive-root user-page access validation. The private
diagnostic driver accepts `--service-proof`; omit it for the frozen admission
candidate at 06ca9a527f8. Mixed SDK metadata and component hashes identify
e1fa5c7e618. Focused kernel/stage2 build and actual AROS runtime pass.

`artifacts/w-iso-native-buffer-worker/result.json` proves 200 replies, eight
invalid-buffer refusals, duplicate worker-completion rejection, four distinct
threads, 3,072 yields, six forbidden calls, one confined fault and surviving
payload. Heartbeat=2,199, after-fault=1,042, all four threads joined, parent rc=0.
Compact receipt: [worker evidence](docs/isolation/worker-evidence.json).
Normal service close drains buffer leases, mapping and domain before freeing;
the API uses kernel-owned identity, generation-scoped domain/request handles
and trusted worker identity. No guest pointer is handed to the worker.

The coherent build session `54950` still belongs to the detached 06ca9a527f8
source; poll it before qualification. Worker diagnostic session `17954`
completed with DIAGNOSTIC_PASS; no diagnostic QEMU is live. The integration
worktree and mixed SDK are active resources for the next feature, not obsolete.
Next: coherent image packaging plus an admission driver mode that rejects
mixed input; then callback/reentry, resumable fault return, cancellation/close
races and two-CPU quiescence/migration. The worker path is one CPU only.
A worker that disappears with a lease is not handled yet; do not call full
lifetime acceptance complete until external task removal is integrated.

## Questions and doubts for later

None needs to interrupt the diagnostic work already completed.

1. **Public generic review:** the common-core review branch contains generic
   APL code only, with no Apple native sources or private ancestry. It includes
   the MMU fixture and service ownership coordinator. It has not been sent to
   AROS upstream. Upstream acceptance is not a delivery
   dependency, especially given the previous POSIX refusal.
2. **Scope of the first restricted process:** recommendation is a freestanding
   payload with a narrow native-service broker, followed by an ARM64 PE.
   Native AROS libraries expect shared pointers and native TLS; loading them
   directly into the isolated process would defeat the boundary being tested.
   The native TLS anchor currently lives in saved task-context storage, so
   restricted TLS needs an explicit separate allocation/contract.
3. **Executable memory policy:** the fixture tests user NX, but its EL1 identity
   alias is RWX. Production alias-wide W^X and Windows applications that expect
   writable executable code need a considered policy, including translator
   invalidation. Do not claim the present leaf helpers solve that problem.
4. **Full integration cost:** trusted native worker request lifetime now has
   VM evidence. W-BUF qualifies the buffer mechanism; production restricted
   integration, callbacks, fault upcalls,
   root switching through idle/exit and SMP reclamation remain open. Implement
   and test ownership before adding broad POSIX interfaces. No delivery date
   or Diablo IV feasibility conclusion follows from this mechanism pass.
5. **D4Mac reuse:** its versioned application bundle/profile is useful packaging
   guidance. Its Metal/GPTK backend is not an AROS graphics implementation.
   The CrossOver Wine changes, ARM translation and Vulkan/Direct3D capability
   audits retain their own gates. No third-party binaries were imported.

## Exact continuation state

- Work root: `/Users/jkn/Source/aros-project/wincompat-aros` (private origin).
- Generic diagnostic/coordinator: sibling `aros-core`, coordinator commit
  `5d0d389183a018311040524f11158ccea77cd991` includes the root prerequisite, W-BUF and earlier VM proof; source tree clean after committing. Product `CORE.lock` files were not advanced.
- Wine patch queue: sibling `wine-aros`, bootstrap commit
  `d402333aaa82f9940783366190548a5f84f6103b`; patch series empty.
- W-AUD retained VM source/SDK cohort: core
  `9b25c2456d74a3970dd8c3829849a0f9064bf056`, SDK
  `../Build/pomaros-vm-common-reference/bin/apple-aarch64/AROS/Developer`.
  W-ISO did not rebuild or qualify that product image; it built a separate ELF.
- Passing receipts: `artifacts/w2-domain-committed/result.json` and
  `artifacts/w2-service-committed/result.json`; checked-in summaries are
  `docs/w2/evidence.json` and `docs/w2/service-evidence.json`.
- OS service PASS: `artifacts/w2-service-vm-qualified2/result.json`; summary
  `docs/w2/vm-evidence.json`. The separate guest ELF uses the retained SDK
  and matching QEMU image; it does not rebuild/replace kernel modules.
- Earlier exploratory artifacts are retained under `artifacts/w2-domain-*`.
  `w2-domain-access` is a FAIL caused by an overly broad negative mutation;
  do not confuse it with the corrected committed-input PASS.
- No diagnostic QEMU/build processes are left running. No board/retired agents
  were restarted and no physical target access occurred. Existing holds apply.
- Quota watcher last consulted reported OK, 80% weekly remaining and no
  handover request; this document is the requested continuation note.

Reproduce into a fresh output directory:

```sh
cd /Users/jkn/Source/aros-project/aros-core
python3 developer/debug/test/kernel/restricted_domain_qemu/run.py \
  --cc /Users/jkn/Source/aros-project/aros-crosstools/bin/clang \
  --out /Users/jkn/Source/aros-project/wincompat-aros/artifacts/w2-domain-review
```

Reproduce the coordinator suite separately:

```sh
cd /Users/jkn/Source/aros-project/aros-core
python3 developer/debug/test/kernel/service_host/run.py \
  --out /Users/jkn/Source/aros-project/wincompat-aros/artifacts/w2-service-review
```

The trusted AROS worker connection passed. The next substantive change should
integrate the qualified domain/owner lookup and owned-buffer staging with
production restricted task entry, dispatch and fault handling.
Before modifying production dispatch, audit the actual guest exception mapping
and TLS dependencies. The coordinator uses four bounded 256-byte slots and
queue-scoped request tokens as an internal experiment, not a stable public ABI.
HOST tests exercise serial call orderings; the VM test exercises concurrent
AROS tasks on one CPU. SMP remains unqualified. Keep the fixture as a regression, not as a replacement
for the required AROS VM acceptance run.


Reproduce the complete OS service proof on a fresh disposable image:

```sh
cd /Users/jkn/Source/aros-project/wincompat-aros
python3 tools/service-vm-proof.py --out artifacts/w2-service-vm-review
```

The driver requires the retained matching SDK/image and existing private native
packaging harness. Its full hash receipt records these dependencies. The probe
sources themselves are generic APL code on the common-core review branch.


## W-BUF outcome and next work

W-BUF passes the [acceptance audit](docs/buffers/ACCEPTANCE.md): actual generic
buffer and service-adapter code, nine sanitized HOST controls, seven real-MMU
controls, two EL0 domains and full registered-buffer/request drain. Worker
completion uses a captured record generation independent of queue tokens,
including reuse across domains whose queues issue identical token values.

The [roadmap](docs/ROADMAP.md#next-work-package-w-iso) identifies W-ISO as the
next integration package. It retains restricted task admission, production
root/TLS switching, fault return, callbacks, native coexistence and SMP.
No new physical-hardware access is needed for the immediate source/layout audit.

Final buffer receipts:

- `artifacts/w-buf-host-final/result.json` (source e0ba8b35b07; all tested inputs
  still byte-identical at the final checkout).
- `artifacts/w-buf-qemu-qualified/result.json` (final source ea304b504ab).
- `artifacts/w-buf-original-mmu-regression/result.json` (source 98eb3601b3a;
  original default harness regression before buffer-only worker hardening).

W-BUF was qualified at `ea304b504ab`; the current root-prerequisite revision is
recorded in the exact continuation state above. The prior
W-SVC VM proof and SDK/image identity remain unchanged. No diagnostic processes
are left running. The quota watcher last read OK, 80% remaining, no handover
request. Earlier diagnostic/failed artifacts are retained, not relabelled PASS.

Reproduce W-BUF from canonical core using fresh paths:

```sh
python3 developer/debug/test/kernel/user_buffer_host/run.py \
  --out /absolute/output/buffer-host
python3 developer/debug/test/kernel/restricted_domain_qemu/run.py \
  --buffer-proof --cc /absolute/aros-crosstools/bin/clang \
  --out /absolute/output/buffer-qemu
```

The platform admission callback is mandatory; production must verify actual
EL0 permissions and owned backing, not just return a privileged alias. Registry
and request-record generations must never be reset while stale references can
exist. The freestanding fixture checks real translation with caches disabled;
shared/file-backed/faulting buffers, SMP and full address-space teardown remain
outside this qualified mechanism.


## Retained W-ISO prerequisite evidence

The production exception path switches to the trusted root/TLS before C
handlers and restores the validated destination root/TLS on return. The
restricted API and context metadata are integrated at the revision above.
See [entry audit](docs/isolation/ENTRY-AUDIT.md) and the diagnostic admission
receipt. Full service, lifetime and SMP acceptance remain open.

Root prerequisite receipts: `artifacts/w-iso-root-host-final/result.json` and
`artifacts/w-iso-root-buffer-final/result.json`; mapping regression:
`artifacts/w-iso-mapping-regression/result.json`. The checked-in bundle is
`docs/isolation/root-evidence.json`. Retained references and installed images
are unchanged. Live build state belongs in the continuation section above.
