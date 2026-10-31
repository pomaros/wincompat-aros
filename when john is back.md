<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-MEM

**Latest qualified and integrated candidate: 1f25e259751.**
The expanded acceptance runtime `artifacts/w-mem-combined-drain-regression`
passed PASS_COHERENT_AROS: supervisor PASS, 62.3 seconds, two CPUs, no failures,
command rc=0 and disposable image removed. Session12127 is terminal success.
[Evidence](docs/memory/combined-runtime-evidence.json).
Production source/SDK/image remain ab1924adc2e; the clean test-only probe is
`../Build/w-mem-combined-drain-probe` at1f25e259751. Production-tree equality is
verified by the driver. Editable branch `work/w-mem-commit` lives in
`../Build/w-mem-commit-source`, same commit. Canonical core fast-forwarded;
authorized publication targets only origin review/memory-domain-substrate.
No product pins changed; no M1/GPU work; no Wine PE or game has run.

The full run passes combined two-domain/four-thread execution, eight repaired
faults, shared slots, private same-VA values, migrations, recommit-zero, four
held worker leases, two final snapshots, no late writes and zero resources.
It also passes full wait/yield/callback/fault context checks, private/shared
code revisit on CPU1 after rewrite on CPU0, task-list churn and W-ISO regression.

## Debugger findings

Two failed test assumptions were corrected without changing production code.
The first capture showed state(work)=RUNNING immediately after domain close;
commit684bdaf05e1 waits boundedly for cancellation acknowledgement. Its next
runtime passed cancellation/snapshots but found two retained pages. The second
capture showed shared_objects=1, metadata_pages=1, all other ownership counters
zero. close_shared stops admission but requires retry after views drain when
the controller remains alive. Commit1f25e259751 explicitly closes that object
and verifies stale-close refusal. [Diagnostic evidence](docs/memory/combined-close-debug-evidence.json).
Both debugger sessions35732/48424 and failed runtime44523 are terminal.

## Remaining work before completing the goal

- Reconcile every row of [the acceptance audit](docs/memory/ACCEPTANCE-AUDIT.md)
  against the final receipt and actual assertions. Some rows retain earlier
  cohort wording; do not infer completion from this successful run alone.
- Complete changed-hunk/configuration review and refine
  [upstream classification](docs/memory/UPSTREAM-REVIEW.md). No upstream submission.
- Review complete native-return/asynchronous-suspension context evidence at its
  actual scope. Full guest wait/yield/callback/fault checks do not replace it.
- Normalize stale phase documentation and roadmap, verify links, commit/push
  private evidence and verify authorized core review publication.
- Remove only our superseded clean test worktrees after checking consumers and
  ancestry. Keep final probe, production source/SDK/image and validated references.

## Preserved resources

- Production: `../Build/w-mem-timeout-source`,
  `../Build/wincompat-mem-timeout-candidate`,
  `artifacts/w-mem-timeout-distribution/Resources`.
- Final probe: `../Build/w-mem-combined-drain-probe`.
- Earlier qualified API28 full-wait probe: `../Build/w-mem-full-context-probe`.
- Superseded failed probes `w-mem-acceptance-probe` and `w-mem-close-ack-probe`
  were removed after clean-state, ancestry and consumer checks (session58648
  terminal success). Their commits, captures and receipts remain.
- Earlier qualified suspend/shared-code/publication/stacks/tables/regions/
  managed/context/domain/W-ISO cohorts remain intact; see their evidence JSON
  files under docs/memory and docs/isolation for exact identities.

73 current-source semantic negative controls plus allocation baseline are
recorded in [the control inventory](docs/memory/final-controls-evidence.json).
Timer/wait/lifecycle/dispatch/admission controls are additional evidence.
The independent relocated layout walk is recorded in layout-evidence.json;
its exploratory outer failure is not a runtime failure or full acceptance.
Historical intermittent firmware/task-list stalls are not claimed fixed.

No question currently requires John. Ferail Preferences overlap belongs to his
other thread. Continue QEMU only, with fresh locked profiles and debugger
inspection before speculative fixes.
