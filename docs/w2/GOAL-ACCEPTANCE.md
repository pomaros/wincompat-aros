<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Tonight's service-integration goal: acceptance audit

**PASS for the stated trusted-task service integration goal.** Full W-ISO is
qualified separately by the [coherent SMP acceptance](../isolation/ACCEPTANCE.md).
The authoritative service-only result is the [VM receipt](vm-evidence.json),
backed by `artifacts/w2-service-vm-qualified2/result.json`, its input hashes,
build logs, independent preflight and runtime transcript/verdict.

| Goal requirement | Evidence and scope |
| --- | --- |
| Generic AArch64 AROS VM/QEMU | Retained SDK and image both identify core 9b25c245; QEMU TCG, Cortex-A72, one CPU; provenance and source-image hashes recorded |
| Two trusted AROS clients and native worker | Actual AROS pthreads execute the core probe; start barrier asserts four distinct Exec Task identities for clients, worker and heartbeat |
| Actual coordinator and bounded copied requests | Build commands compile canonical `service.c` and `domain.c`; input hashes bind those sources; 32-byte input and reply copies pass through the coordinator |
| Exact replies | Each client checks every transformed byte over 100 requests; final result requires 200 replies |
| Cancellation before work | Each client submits and cancels under the coordinator mutex before worker admission; stale-token take/cancel are rejected after slot reuse |
| Cancellation during work | Worker signals a held lease, client waits for heartbeat progress and cancels, worker acknowledges and discards the reply; output and length sentinels stay unchanged |
| Continued native heartbeat | Native `Delay(1)` heartbeat runs independently; each held-lease client requires heartbeat advancement; final count is three |
| Clean service shutdown | Queue drained, creator detached, domain reclaimable, worker/heartbeat stopped, four threads joined, condition/mutex destroyed; final marker asserts exact counts |
| Actual command return | Parent `ServiceRun` observes `SystemTags` return 0, and harness sees startup-command completion |
| Bounded machine-readable verdict | Driver returns PASS; underlying runtime verdict PASS in 16.1 seconds; guest workload deadline 90 seconds, independent outer timeout 120 seconds |
| Independent debugger | QMP reports stopped prelaunch status and registers before `cont`; failure capture is provided by harness and outer supervisor |
| Source/build/binary identity | Committed core revision, matching retained SDK metadata, compiler/QEMU versions, source/header/archive/tool hashes, executable hashes and generated bundle/image hashes recorded; post-run inputs match |
| Committed implementation and evidence | Generic probe/coordinator on common-core review branch; private driver, receipt summaries, roadmap, journal and handover committed in wincompat-aros |
| Product pins and physical hardware unchanged | No product lock or reference image writes; seed hash unchanged; only a disposable copied disk is patched and then removed; no physical-target commands |

The source-to-result checks are in
`aros-core/developer/debug/test/kernel/service_vm/ServiceCoordinator.c` and
`ServiceRun.c`. The reproducible driver is
[tools/service-vm-proof.py](../../tools/service-vm-proof.py).

This goal tests OS scheduling and trusted service ownership. The coordinator is
linked into the test executable; it is not a registered privileged kernel
service. Restricted-process isolation, user-pointer validation, callback reentry,
production root/TLS switching, SMP and Wine execution are not qualified. Service
teardown passed; whole-machine persistent filesystem shutdown is not asserted.
