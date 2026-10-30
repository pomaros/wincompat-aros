<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-BUF: owned-buffer boundary

**PASS for the bounded anonymous resident-buffer mechanism.** Actual generic
code in canonical aros-core passes sanitized HOST and supervised real-MMU QEMU
qualification. This is not production restricted-task isolation or a Wine run.

`rom/kernel/mapping/user_buffer.c` selects a kernel-owned space through an
owner-bound generation handle. Each copy preflights every page, checks mapping
ownership, access permission, state and generation, and requires a platform
callback to validate current EL0 translation and physical backing. A resident
translation or privileged alias alone is not authority to access a buffer.

Leases retain existing mapping `in_flight` counts and domain membership, so
unmap cannot return backing before the lease drains. Closing or changing a
mapping can refuse a copy immediately while retaining backing for cleanup.
Copies validate all parts before touching output, including ranges crossing
page and mapping-object boundaries.

`user_service.c` stages input before submitting to the existing coordinator and
retains output until collection or cancellation acknowledgement. Workers receive
bytes and a captured record token. The adapter's record generation survives
retirement, is distinct from the underlying queue token, and never wraps;
reuse across domains/queues cannot make a delayed worker completion valid.

## Evidence

| Suite | Result | Scope |
| --- | --- | --- |
| [HOST](host-evidence.json) | PASS; baseline plus nine semantic controls | Actual buffer, adapter, mapping, domain and service code with ASan/UBSan; serialized caller-lock contract |
| [Real-MMU QEMU](qemu-evidence.json) | PASS; baseline plus seven semantic controls | Two EL0 domains, real `AT S1E0R/W` permission checks, cross-page copying, rejection cases, cancellation, reassigned backing and ownership drain |
| [Original MMU regression](original_mmu_regression-evidence.json) | PASS; baseline plus four controls | Original shared harness without the buffer extension; source identity retained separately |

The QEMU baseline also retains the original 2,000-switch private-backing,
register, fault, kernel-access, guard and NX checks. Its buffer summary requires
both domains to drain and the deliberate cross-queue token collision to be
handled. QMP stopped-register preflight precedes every guest run; timeouts,
unexpected crashes and unrelated failure assertions fail qualification.

Each receipt records input and executable hashes, source revision, compiler
identity, exact per-variant outcome and the full local receipt's hash. The HOST
receipt is from the production-code commit before two QEMU-only test edits;
all of its input hashes match the final checkout. The original regression
predates the worker-record hardening, which changes only the optional buffer
path. No older receipt is relabelled as execution of a newer revision.

[Requirement-by-requirement audit](ACCEPTANCE.md)

## Reproduce

From canonical `aros-core`, use fresh output directories outside the checkout:

```sh
python3 developer/debug/test/kernel/user_buffer_host/run.py \
  --out /absolute/output/buffer-host
python3 developer/debug/test/kernel/restricted_domain_qemu/run.py \
  --buffer-proof --cc /absolute/aros-crosstools/bin/clang \
  --out /absolute/output/buffer-qemu
```

Full local receipts are `artifacts/w-buf-host-final/`,
`artifacts/w-buf-qemu-qualified/` and
`artifacts/w-buf-original-mmu-regression/` in wincompat-aros. Earlier failed and
diagnostic attempts are retained separately. The common-core review branch is
[review/restricted-domain-services](https://github.com/pomaros/aros-core/tree/review/restricted-domain-services).

## Limits and integration contract

The internal experiment bounds copies to 256 bytes/four pages and the registry
to four spaces. Buffers must be anonymous and resident; shared/file-backed and
faulting admission are refused. Request records and kernel staging buffers
remain caller-owned under one common mapping/service lock. Registry and request
record generations cannot be reset while stale references may remain.

The platform must supply an owned permanent alias and verified EL0 permissions
without changing caller execution state. QEMU supplies this through real CPU
translation checks and known fixture allocations. The native AROS backend,
restricted task classification, production root/TLS switching, callbacks and
fault return still belong to W-ISO. No public kernel ABI has been allocated.

The QEMU fixture is freestanding, single CPU, with caches disabled and a
privileged RWX identity map. Its service transform is synchronous EL1 fixture
work; trusted AROS worker scheduling is separately qualified by W-SVC. Only
registered buffer/request ownership is reclaimed here; full address-space/table
teardown, cache coherency, alias-wide W^X and SMP are not qualified. Product pins,
retained SDKs, installed images and physical hardware are unchanged.
