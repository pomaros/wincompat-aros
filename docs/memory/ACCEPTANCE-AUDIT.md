<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-MEM acceptance audit

**Overall: qualified for the W-MEM QEMU scope.** The
[final coherent receipt](final-runtime-evidence.json) binds production source,
SDK and image ab1924adc2e to test-only probeb6cdf4c32eb. The supervisor passed
on two CPUs in64.3 seconds with no failures, all required markers, native rc=0
and disposable disk removed. This is AROS integration, not Wine execution.

The table below maps the original requirements to final runtime assertions,
component failure controls and explicit interface limits. Earlier compile-only
receipts do not substitute for the final run. Changes to production after this
cohort require new qualification.

| Requirement | Evidence inspected | Status / remaining proof |
|---|---|---|
| Exact-address reserve, commit/decommit/release, zero/recommit and refusal semantics | Final API28 coherent `private-memory` and `combined` phases; mapping/space negative controls | Qualified: fixed reservations, zero/recommit and refusal checks pass in final cohort |
| Private isolation at identical VAs; explicit shared objects/views and retained contents | Final API28 `shared-domains`, `private-memory`, `shared-memory`, `combined`; physical table inspection | Qualified separately and in combined two-domain/four-thread scenario |
| Permissions, guards, ownership and generations | Coherent negative accesses and stale-continuation phases; current-source MMU/buffer/space controls | Qualified in final API28; source-bound negative controls retained |
| Remote invalidation, executable publication and alias W^X | Private/shared publication and rewrite phases on two CPUs; alias quiescence controls | Qualified in final coherent run, including CPU1 revisit without another publication |
| Replace fixed prototype capacities with managed allocation | Coherent twelve-domain, thirty-two-thread and sparse-table growth; large stacks and multi-page images | Qualified in final API28; native API retains documented VA/layout limits |
| Guarded alternate stacks and repairable read/write faults | `fault-stack`, `region-fault`, `reserved-fault`, `large-stacks` | Qualified, including eight repaired faults in the final combined scenario |
| One-shot continuation identity, nested faults, handler removal/replacement | Fault policy and dynamic continuation phases; nine current-source continuation controls | Qualified defined policy; arbitrary Windows SEH context editing is not this API |
| Multiple threads, create/start/exit/join, domain/controller ownership | Four-thread shared domains, growth and close/orphan phases | Qualified, including final combined close/join/snapshot checks |
| TLS/x18 and complete saved context | Full wait/yield/callback/fault snapshots and [asynchronous suspension snapshots](suspend-context-runtime-evidence.json) pass coherent API28 | Restricted full context qualified, including asynchronous suspension/migration; native x19–x29, low d8–d15, FPCR, x18/TPIDR and SP pass four wrapper calls, including cancellation; caller-clobbered registers are not ABI invariants |
| Counted suspend/resume and wait/wake, independent park reasons | API27 CPU-bound loop, nested suspension, wait ordering and parked close | Qualified in final API28; assertions require PARKED acknowledgement |
| Finite waits, late wake ordering, timeout cleanup and native retirement | API28 coherent timed-wait, timed-retirement and wait-context phases; HOST controls | Qualified in coherent API28; preserve final regression |
| W-BUF services, callbacks, cancellation, no late writes and worker acknowledgement | Final API28 service/callback/lifetime/combined phases; current buffer controls | Qualified: four cancelled worker leases, duplicate completions refused, unchanged output sentinels |
| Native AROS coexistence and two-CPU migration | Coherent heartbeat, native SMP and task-list churn; migration assertions | Qualified in final workload: heartbeat and two task-list readers progress; 128 creations/joins |
| Full combined demonstration with no residual ownership | `combined` probe: two domains/four threads, shared barrier, private values, eight repairs, waits, recommit, four held workers, snapshots | Debugger confirmed asynchronous cancellation, then retained shared ownership after refused early close; final probeb6cdf4c32eb passes full coherent runtime, including zero resources and native rc=0 |
| Preserve W-ISO regression and exact source/binary provenance | Retained W-ISO reference; final API28 coherent regression; refreshed root/entry/buffer/MMU controls | Reference retained; production ab1924adc2e and probeb6cdf4c32eb bound to 17,918 input hashes with matching SDK/image |
| W-CON interface and limits | [Consumer contract](W-CON-CONTRACT.md) reviewed against native header/trap implementation | Written; close acknowledgement and explicit shared-object retry clarified from debugger evidence |
| Generic changes and optional upstream disposition | [Review classification](UPSTREAM-REVIEW.md), canonical core routing and authorized review branch | Changed-hunk/configuration review recorded; generic candidates separated from experimental adapter and platform hooks; no upstream submission |
| Integration and cleanup | Qualified core/review atb6cdf4c32eb; private evidence; frozen candidates isolated | Final probe integrated; failed probe worktrees removed after checks; validated source/SDK/image references retained and product pins unchanged |

## Completion checks

- Final receipt and supervisor agree on PASS; both CPU execution, command exit,
  all positive and negative runtime phases and zero residual ownership are
  asserted. The driver validates unchanged inputs and production-tree equality
  for the test-only source override.
- Private reserve/recommit, shared views, generation/continuation refusals,
  guarded fault repair, wait/suspend/timeout, growth, migration and teardown are
  exercised in the full cohort, not inferred from HOST fixtures.
- Restricted context checks cover preserved GP, all SIMD lanes, FP/NZCV, TLS
  and SP. The no-SVC suspension loop has thirty stable GP registers and one
  checked load result. Native return is checked separately against its ABI.
- W-ISO's isolated entry/services/retirement regression remains in the final
  workload, alongside independent layout and current-source negative controls.
- Consumer contract, changed-hunk/configuration classification and retained
  limitations are recorded. Official upstream remains fetch-only. No physical
  target access or product pin change belongs to this batch.
- Final code is integrated in canonical core and the authorized review branch;
  private evidence belongs to wincompat-aros. Validated references are retained.

## Boundaries retained in the audit

The native table has a bounded address profile, page-at-a-time mapping
operations, controller ownership and an experimental versioned ABI. The W-CON
contract lists unsupported Windows semantics; this audit does not silently
turn them into promises. The combined test does not load a PE.

The independent layout inspection deliberately stops the guest and reports
`PASS_LAYOUT_ONLY`; its outer exploratory result is not a runtime PASS.
An intervening UEFI timeout did not reproduce in the subsequent all-CPU debugger
capture. Neither that observation nor a later passing run proves the intermittent
boot issue fixed. Physical M1 and GPU validation remain outside this workstream.

The [current-source control inventory](final-controls-evidence.json) binds 73
semantic negative controls and an allocation baseline across nine HOST and
freestanding MMU suites. Separate timer/wait/lifecycle/dispatch/admission
fixtures remain separate evidence; none alone qualifies production AROS.
