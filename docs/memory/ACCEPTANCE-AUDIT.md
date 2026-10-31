<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-MEM acceptance audit

**Overall: incomplete.** A successful component or earlier coherent cohort does
not close a requirement changed by a later candidate. The current evidence
separates qualified API28 behavior from the expanded acceptance probe, which
now passes the full coherent combined runtime. Final source/configuration review
and integration cleanup remain; see [runtime evidence](combined-runtime-evidence.json). Wine PE and game execution belong to later milestones.

| Requirement | Evidence inspected | Status / remaining proof |
|---|---|---|
| Exact-address reserve, commit/decommit/release, zero/recommit and refusal semantics | API27 coherent `private-memory` phase; mapping/space negative controls | Qualified in API27; repeat in final coherent cohort |
| Private isolation at identical VAs; explicit shared objects/views and retained contents | API27 `shared-domains`, `private-memory`, `shared-memory`; physical table inspection | Qualified separately; combined scenario pending |
| Permissions, guards, ownership and generations | Coherent negative accesses and stale-continuation phases; current-source MMU/buffer/space controls | Qualified API27 behavior; retain exact final-source binding |
| Remote invalidation, executable publication and alias W^X | Private/shared publication and rewrite phases on two CPUs; alias quiescence controls | API28 regression passes; revisit marker observed in failed expanded run, not full qualification |
| Replace fixed prototype capacities with managed allocation | Coherent twelve-domain, thirty-two-thread and sparse-table growth; large stacks and multi-page images | Qualified API27; native API retains documented VA/layout limits |
| Guarded alternate stacks and repairable read/write faults | `fault-stack`, `region-fault`, `reserved-fault`, `large-stacks` | Qualified API27; combined eight-fault sequence pending |
| One-shot continuation identity, nested faults, handler removal/replacement | Fault policy and dynamic continuation phases; nine current-source continuation controls | Qualified defined policy; arbitrary Windows SEH context editing is not this API |
| Multiple threads, create/start/exit/join, domain/controller ownership | Four-thread shared domains, growth and close/orphan phases | Qualified API27; final combined scenario pending |
| TLS/x18 and complete saved context | Selected-register API27 checks; compiled full wait and yield/callback/fault snapshots | Incomplete until expanded guest probes pass; native return and asynchronous suspension evidence must be assessed with their actual scope |
| Counted suspend/resume and wait/wake, independent park reasons | API27 CPU-bound loop, nested suspension, wait ordering and parked close | Qualified API27; do not substitute a suspend request for PARKED acknowledgement |
| Finite waits, late wake ordering, timeout cleanup and native retirement | API28 coherent timed-wait, timed-retirement and wait-context phases; HOST controls | Qualified in coherent API28; preserve final regression |
| W-BUF services, callbacks, cancellation, no late writes and worker acknowledgement | API27 service/callback/lifetime phases; current buffer controls | Qualified API27; four held-worker combined close pending |
| Native AROS coexistence and two-CPU migration | Coherent heartbeat, native SMP and task-list churn; migration assertions | Qualified API27; retain in the final workload |
| Full combined demonstration with no residual ownership | `combined` probe: two domains/four threads, shared barrier, private values, eight repairs, waits, recommit, four held workers, snapshots | Debugger confirmed asynchronous cancellation, then retained shared ownership after refused early close; corrected probe1f25e259751 passes full coherent runtime, including zero resources and native rc=0 |
| Preserve W-ISO regression and exact source/binary provenance | Retained W-ISO reference; API27 coherent regression; refreshed root/entry/buffer/MMU controls | Reference retained; final API28 integration must bind matching source, SDK, image and probe |
| W-CON interface and limits | [Consumer contract](W-CON-CONTRACT.md) reviewed against native header/trap implementation | Written; reconcile with the final qualified cohort |
| Generic changes and optional upstream disposition | [Review classification](UPSTREAM-REVIEW.md), canonical core routing and authorized review branch | Preliminary classification written; no submission or acceptance claim; final changed-hunk review pending |
| Integration and cleanup | Qualified core/review at API28 (7c9bc1b8ead); private evidence; frozen candidates isolated | Final probe pending; retain validated references and remove only our unused candidates |

## Acceptance sequence

1. Inspect the terminal API28 build and queued timed-wait runtime receipts.
   A live process is waited on; an observation timeout never authorizes a restart.
2. On failure, inspect the guest with the independent debugger before choosing
   any kernel correction. Retain the firmware/task-list history separately.
3. Run the acceptance probe on that same coherent production SDK/image with
   `--timeout-proof --combined-proof --context-proof` and all prerequisites.
   The explicit test-only override must pass production-tree equality checks.
4. Inspect every required marker, native command status, supervisor verdict,
   source/input identity and cleanup result. Review the actual assertions behind
   each marker; a green name alone does not prove the requirement.
5. Reconcile the table, interface and source classification; integrate the exact
   qualified changes in the owning repositories, then clean obsolete resources.
   Keep the goal active while any required evidence is missing or incomplete.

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
