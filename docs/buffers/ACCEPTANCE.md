<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-BUF acceptance audit

**PASS for W-BUF's stated mechanism goal.** Evidence and limits are in the
[buffer report](README.md). W-ISO keeps its production integration requirements.

| Required outcome | Authoritative implementation and observation |
| --- | --- |
| Generic boundary for the actual coordinator | `user_buffer.c` and `user_service.c` in canonical core; both suites link actual mapping/domain/service components |
| Trusted domain/owner selection | Registry generation and kernel principal checks; QEMU SVC derives identity from current context; foreign owner/domain and generation controls fail as intended |
| Overflow-safe, per-page admission | Length/address and pin-count overflow tests; page and adjacent-object preflight; foreign second object, unmapped tail and guard tail rejected without partial retention |
| Access permissions | Independent ledger and hardware checks; QEMU uses real EL0 read/write translation instructions, including hardware permission change after lease creation |
| Retained lifetime | Mapping `in_flight` and domain membership held through lease; actual `ReleasePage` refuses while a cancelled worker is outstanding |
| Valid bounded copies | HOST byte comparisons across pages and mapping objects; both EL0 contexts verify the service transform, and QEMU checks cross-page physical backing bytes |
| Guard/unmapped/foreign/read-only refusal | Explicit named HOST/QEMU assertions; rejected copies leave output untouched, including valid first page plus invalid second page |
| Stale identities | Domain/page generations, client tokens and captured worker tokens checked; identical queue tokens across different domains cannot impersonate a later request record; exhaustion refuses wrap |
| Cancellation and close/unmap ordering | Actual adapter tests queued/running cancellation, close/unmap during work and after completion; cancelled workers acknowledge before lease release |
| No late writes to retired/reassigned backing | QEMU unmaps only after drain, reassigns backing, then refuses stale completion/collection; completion-before-close also leaves the output sentinel unchanged |
| Drained resources | Queue empty, request record inactive, mapping counts zero, arena emptied, registry detached and domain reclaimable assertions for both QEMU domains; HOST verifies complete drain per case |
| Sanitized actual-code HOST tests | Clean committed-input PASS, ASan/UBSan, baseline plus nine exact semantic negative controls |
| Two-domain real-MMU tests | Clean committed-input PASS, baseline plus seven exact controls; original private VA/fault/NX tests remain active |
| Independent supervision and bounded verdict | QMP preflight before every run; timeout register capture and exact output/exit checks; machine-readable source/build/executable-bound receipts |
| Publication and documentation | Generic commits on our common-core review branch; private roadmap, evidence, acceptance audit and handover updated |
| Pins and hardware unchanged | No product-lock changes or physical-target operations; freestanding builds use fresh ignored artifact directories |

The acceptance tests deliberately break ownership, generation, permission,
close and retention checks. They require the corresponding semantic assertion;
a build failure, unrelated exception or timeout is not accepted as a detected
control. The final cross-queue lifetime control checks retained output before
worker acknowledgement, rather than relying on a later generic drain failure.
