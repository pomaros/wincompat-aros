<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Goal and boundaries

W-ISO stays active, not complete. Actual two-CPU AROS migration and full service /
fault / lifetime diagnostics pass. The final coherent SDK/distribution proof is
open. Wine has not run. John owns Ferail/Zed/M1; QEMU only here. Keep product pins,
validated references and physical hardware unchanged. Questions stay in this file.

## Authoritative source and active handles

- Core main/review branch and owned integration worktree advanced to
  **833972704cc**, a probe/documentation-only change. Production sources match
  frozen 4ce0003ac32 exactly. The SMP diagnostic SDK metadata identifies 8339727
  with the explicit probe-only delta; its system modules remain unchanged.
  `artifacts/w-iso-smp-register-context` finished DIAGNOSTIC_PASS (session 32439
  closed): full-width restricted SIMD/TLS through callbacks and faults, 34/22
  migrations, 169 reaper polls. The driver snapshot is retained with its receipt.
  For final coherent execution use `--source ../Build/w-iso-smp-qualified-source`
  plus `--probe-source ../Build/w-iso-integration-source`; the driver rejects
  production-tree differences and records both identities separately.
- Canonical aros-core main and origin review/restricted-domain-services are at
  the probe revision above. Owned worktree `../Build/w-iso-integration-source`, branch
  work/w-iso-integration, is clean at that commit. API v8 includes CPU masks and
  migration counts; SMP admission uses live per-CPU nesting.
- Frozen detached source `../Build/w-iso-smp-qualified-source` is 4ce0003ac32.
  Coherent SDK `../Build/wincompat-iso-smp-qualified` configured with --smp.
  **Live session 96422** runs `artifacts/w-iso-smp-qualified/build.py`: first
  build-core apple-wanderer-payloads, then distribution.py build. Poll this
  handle; do not restart based on an observation timeout. The stage state is
  `artifacts/w-iso-smp-qualified/build-result.json`, logs core-build.log and
  distribution-build.log there, with detailed SDK vm-distribution.log.
- Mixed UP/SMP SDKs `../Build/wincompat-iso-admission-diagnostic` and
  `../Build/wincompat-iso-smp-diagnostic` bind source 4ce0003ac32 and kernel
  binaries 8b45af0524a (last commit changes the probe only). Both focused builds
  pass. These are diagnostics, never coherent qualification.
- pomaros-vm main is clean at **98d1847**, a local-only tooling commit providing
  `distribution.py package --smp-exec`. Four distribution closure/profile tests
  pass; no product pin changed. Its short-lived tooling branch/worktree were
  removed. Public publication has not been performed for this tooling change.
- No QEMU is live. Source worktrees/SDKs above are active or qualified resources.
  The runtime harness removed its disposable disks and retained captures.

## Strongest runtime evidence

- [SMP migration + remote lifetime](docs/isolation/smp-restricted-evidence.json):
  `artifacts/w-iso-restricted-smp-remote-lifetime`, session 84414 completed
  DIAGNOSTIC_PASS. Both clients cpus=3, moves=28/26; caller CPU 0 removes worker
  CPU 1 and eight owners CPU 1; competing reaper CPU 1 polls 151 times. 3072
  yields, 32 denied SVCs, 402 replies, 200 callbacks, two resumed faults, eight
  reaped owners, zero retained pages, three invalid-stack recoveries, parent
  rc=0. Native SMP compute/register/wake/mapping proof passes in the same VM.
- `artifacts/w-iso-slot-lifecycle-api-eight-up`, session 12912 completed
  DIAGNOSTIC_PASS for the same source/API on UP. Heartbeat 2304/1039 after fault.
- [Slot lifecycle](docs/isolation/slot-lifecycle-evidence.json): six semantic
  negative controls against actual extracted claim/publication/reaping helpers;
  d6ca1409c63 UP regression passes. FREE/ALLOCATING/LIVE/REAPING states use the
  coordinator. Allocator work runs outside it with an exclusive claim; Forbid
  blocks remote terminal freeze while native backing is unpublished/released.
- [Remote native fence](docs/isolation/retirement-fence-evidence.json) and
  [native SMP baseline](docs/isolation/native-smp-evidence.json) remain valid
  for their earlier source cohorts. [Stack recovery](docs/isolation/stack-coordinator-evidence.json)
  passed on UP at db1ab8da955; scheduling now releases the coordinator before
  dispatch and stack-failure finalization takes it safely.

## Next qualification steps

The [33-control audit](docs/isolation/CONTROLS.md) passes against frozen 4ce:
`artifacts/w-iso-smp-qualified/control-audit-final.json`. Twenty MMU/root/entry/
buffer mutations were rerun; retained retirement/lifecycle fixture inputs are
byte-identical. These are semantic controls, not AROS runtime qualification.
Core build completed with exit zero; session 96422 continues distribution build.

1. Poll 96422. On a build failure, inspect its terminal log and fix the actual
   failure; never restart a live build. Keep the frozen source unchanged.
2. Once BUILD_PASS_NOT_EXECUTED, package a fresh candidate:
   `python3 tools/package-restricted-candidate.py --smp --build
   ../Build/wincompat-iso-smp-qualified --efi
   ../Build/wincompat-iso-entry-efi/BOOTAA64.EFI --out artifacts/FRESH`.
   Full runtime files are staged through distribution.py. The SMP profile uses
   a bounded 120-second desktop, starts both CPUs, excludes network startup.
3. Run restricted-vm-diagnostic.py with `--coherent --smp-restricted
   --owner-proof --stack-proof --lifecycle-proof`, this SDK/frozen source and
   resulting Resources/kernel/stage2. It must pass without component overrides.
   The asynchronous runner waits for desktop admission and the native proof;
   the harness retains independent debugger preflight and stopped captures.
4. Audit the full objective against exact coherent inputs, negative tests and
   runtime markers before finishing W-ISO. Do not substitute the mixed-SDK pass.

The P0–P8 experiment specification must also be reviewed explicitly: P5's
restricted SIMD gap is now exercised, but do not silently equate the concise
acceptance matrix with every proposed diagnostic deliverable. In particular,
identify the authoritative production layout/table-walk evidence, fault-stack
contract and per-stage observation evidence before declaring completion. General
Windows exception support remains W-MEM; record any experimental ABI decision
explicitly rather than implying the original interface proposal was implemented.

## Retained references and diagnosed failures

Keep coherent UP source `../Build/w-iso-admission-qualified-source` at 06ca9a527f8,
SDK `../Build/wincompat-iso-admission-qualified`, and passing complete image
`artifacts/w-iso-admission-coherent-distribution/Resources`. It predates workers.
Keep older coherent entry SDK `../Build/wincompat-iso-entry`, its EFI loader at
`../Build/wincompat-iso-entry-efi/BOOTAA64.EFI`, and original product reference at
9b25c2456d7. The c412 SMP baseline/source stay intact. wine-aros remains at
bootstrap d402333aaa82f9940783366190548a5f84f6103b, empty patch series.

The first SMP baseline package lacked Assign/MakeDir; after building commands,
the first boot failed only an inappropriate headless-platform marker. Corrected
desktop gating passes. First remote test ran synchronously before Initial CLI
exit, so CPU 1 was not started; debugger captured this, not a kernel fence bug.
A later Run command duplicated stdout redirection; Shell convertRedir refuses
it. Both failures are retained. Async startup fixed the ordering, then native
retirement passed. Initial restricted SMP setup incorrectly requested libtask.a;
Task resource calls are inline with an explicit opened base, so no archive is
needed. The subsequent two SMP runtime runs both passed, the latter with forced
remote lifetime and competing reaping. No speculative kernel fix followed these
packaging/launch mistakes.

An older callback run at 1cb failed the idle-wake compute gate before the
workload (return 0x25/detail 0x40d); same-source repeat passed. Its debugger
capture remains and it is not claimed fixed. Inspect the predicate before
changing that gate if it recurs.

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
