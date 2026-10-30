<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W2 intermediate evidence

**W2 is in progress.** A freestanding QEMU MMU diagnostic passes; the
[full experiment](../w1/W2-EXPERIMENT.md) requires AROS integration and its
lifetime, native-service, callback, coexistence and SMP checks.

The machine-readable [evidence](evidence.json) records the exact source,
compiler/QEMU versions, source and ELF hashes, results and limits. Full local
receipts are under `artifacts/w2-domain-committed/`. The generic diagnostic
lives in sibling `aros-core/developer/debug/test/kernel/restricted_domain_qemu/`;
its README supplies the reproducible command. Core commit
`40608fb1e90a93de237f63fcc39fa037a3add9d2` is local and unpublished, so a remote
checkout alone does not yet reproduce this result.

| Observation | Result | Scope |
| --- | --- | --- |
| Distinct backing at identical VA | PASS | Two fixed roots, 2,000 alternating SVC switches |
| RO fault/retry | PASS | Exact write PC/address/access; EL1 handler repairs mapping |
| Denied Supervisor and other raw calls | PASS | Fixture dispatcher only |
| Bounded service buffers | PASS | Synchronous EL1 transform; kernel and crossing-page requests refused |
| Kernel read/write, guard, NX | PASS | Real MMU faults, exact address/PC and expected syndrome |
| Context preservation | PASS | x18 and v8 sentinels; not native TLS or exhaustive register testing |
| Deliberately wrong implementations | PASS | Shared backing, admitted Supervisor, skipped RO protection, exposed kernel secret all fail their intended assertions |
| Production AROS and native worker | NOT RUN | No product image changed |
| Callbacks, cancellation, teardown, SMP | NOT IMPLEMENTED | Required before full W2 acceptance |

These results reuse the actual generic mapping/protection C helpers. All other
execution machinery is a purpose-built test harness. Caches are off, all TLB
entries are invalidated at each root switch, and allocations live until exit.
The kernel identity block is privileged RWX: user NX checks do not establish
production alias-wide W^X. No Wine PE, translated x64 code, Battle.net or game
was executed. No physical target was accessed.

Proceed with the [integration sequence](INTEGRATION.md); do not promote the
fixture's service numbers, fixed address layout or recovery rules into an ABI.
