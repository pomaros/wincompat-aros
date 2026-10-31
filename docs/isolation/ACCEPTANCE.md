<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-ISO acceptance

**PENDING: coherent SMP SDK and distribution execution.** The integrated
[two-CPU diagnostic](smp-restricted-evidence.json) passes the workload below.
It uses a mixed SDK and cannot complete this gate. The
[control audit](CONTROLS.md) qualifies its specified mechanisms separately.
The [register-context diagnostic](register-context-evidence.json) additionally
checks full-width SIMD sentinels through callbacks and fault resumption.
The [P0–P8 audit](EXPERIMENT-AUDIT.md) maps the original experiment and records
the concrete internal ABI, independent layout evidence and remaining gate.

| Requirement | Required runtime observation |
|---|---|
| Distinct backing at identical virtual addresses | Both payloads retain their separate checked values over 3,072 yields |
| Root/TLS identity and migration | Both kernel-observed CPU masks equal 3, positive migration counts, payload TLS/x18 checks succeed |
| Restricted service admission | 32 forbidden calls refused; native worker receives bounded staging copies only |
| Buffers, callbacks and reentry | 402 checked replies, 16 rejected operations and 200 callbacks |
| Restricted SIMD | Distinct task/callback/fault-handler v0, v8 and v31 sentinels survive yields, nested services and context restoration |
| Fault confinement and validated recovery | Two owned-page faults resume; kernel-memory fault terminates one domain while the survivor and native heartbeat continue |
| Cancellation and close | Three cancellations acknowledged, held-worker close observed, cancelled output sentinels unchanged |
| Remote lifetime | CPU 0 removes CPU-1 worker and eight CPU-1 owners; competing CPU-1 reaper polls; all owners reaped and no retained pages |
| Invalid-stack containment | YIELD, COLLECT and STATUS each terminate and drain their domain |
| Native coexistence and synchronization | Native SMP compute/register, wake and shared-mapping reclamation proof passes in the same supervised VM |
| Complete execution result | Parent observes command return zero, full proof markers pass, bounded supervisor completes with no unresolved failure |
| Artifact coherence | Frozen clean source matches SDK and packaged runtime; no diagnostic deltas or component overrides; exact input hashes retained |

The production test is
`developer/debug/test/kernel/restricted_vm/RestrictedTasks.c` plus `payload.S`
in the selected core. The private driver checks its output and the independent
supervisor result. Host-side mutation tests do not replace these observations.

Completion applies to the bounded restricted execution/service experiment.
General memory reservation and mapping APIs, Windows exception semantics,
arbitrary process workloads and Wine PE execution belong to later roadmap
gates. Native M1 hardware and GPU behavior are outside this QEMU qualification.
