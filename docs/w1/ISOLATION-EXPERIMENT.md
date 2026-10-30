<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-ISO experiment: restricted address spaces and native service access

**Status:** proposed experiment, not a committed public ABI or implemented
kernel feature. This specification is the W-AUD deliverable. Implementation must
follow the canonical core's review/source rules and qualify a separate build.

## Question and scope

Can two restricted EL0 tasks use independent mappings at the same virtual
address, recover a controlled protection fault, and request a native service
without exposing AROS's shared pointers or privileged trusted-task services?

Run first on the selected apple-aarch64 VM profile under QEMU with an independent
QMP/debugger channel. Use the existing generic core platform plumbing; do not
use the unrelated Raspberry Pi EL1t execution profile. The first prototype is
single-CPU and anonymous-memory only. Full W-ISO acceptance includes two CPUs,
coexistence, cancellation, teardown and negative controls. W-MEM owns file paging,
complete POSIX interfaces and the general Wine exception contract.

## Minimal execution model

- Retain the existing trusted native task profile. Add an explicit restricted
  task classification held in kernel-owned state, not writable guest memory.
- A domain owns a table root, backing-page ledger, task membership, outstanding
  requests and teardown state. Reuse KrnMappingDomain for lifetime accounting;
  add the missing address-space and coordinator state separately.
- Restricted roots contain their own EL0 code/data/stack, a guarded fault stack
  and narrowly selected shared pages. Kernel text, exception vectors, per-CPU
  exception stacks, scheduler data and page-table aliases remain EL1-only and
  reachable through every root needed during entry and root switching.
- Never expose native SysBase, library bases, Task pointers or shared native
  RAM as general EL0 mappings. The native service worker runs in the trusted
  domain. Private task addresses are not meaningful to its native APIs.
- Specify switch ordering for root, TLS, exception frame, barriers and TLB
  invalidation. Start without ASID optimization if needed; reuse of identifiers
  or backing still requires real invalidation/quiescence. CPU participation and
  acknowledgement must be recorded before reclaiming mappings.
- Admit only a bounded SVC allowlist for restricted callers. Deny Supervisor,
  interrupt-mask control, raw timer-control pointers, arbitrary platform service
  dispatch and legacy scheduler entry points unless a reviewed restricted
  wrapper validates them. Test direct SVC instructions, not only library calls.

Before coding, audit actual virtual layout and exception-entry dependencies.
Choose a test VA from an asserted-free range disjoint from kernel mappings;
record it in the fixture rather than assuming that an arbitrary address is free.
Run the freestanding payload without loading shared native AROS libraries into
its domain. Its fixed entry and stack are mapped by the trusted harness.

## Prototype interface proposal

These operation names describe contracts, not allocated vectors or stable ABI.
Use one internal versioned request structure first; publish an interface only
once the experiment establishes the required semantics.

| Operation | Contract |
|---|---|
| CreateDomain / CloseDomain | Return opaque generation-tagged owner-bound handle; reject reuse and new work after close; asynchronous drain before final reclaim |
| MapOwned / ProtectOwned / UnmapOwned | Check domain, range, overflow, alignment, ownership, permissions and physical alias policy; never replace unrelated mappings |
| StartRestricted / JoinRestricted | Validate entry, stack and TLS mappings; retain domain before scheduling; wait and report checked exit/fault status |
| SubmitService / CollectReply | Copy a bounded versioned request from validated resident pages; queue owned storage; return request token; copy response to a validated buffer |
| RegisterFault / ResumeFault | Install owned handler entry and fault stack; deliver full frame with one-shot token; validate resume PC/SP/PSTATE and retain domain through completion |
| CancelRequest | Close admission, resolve completion/cancellation race once, drain ownership and prevent late writes into retired memory |

First service: bounded byte transformation (e.g. XOR with a supplied byte) by a
native worker, plus a fixed scalar native clock query. No filesystem dependency.
Limit request and response payload to one page and at most one outstanding
request per task for the first implementation. Validate every crossed page and
integer addition; hold a pin or copy before releasing the mapping lock. Do not
rely on resident translation alone: AArch64TranslateResident explicitly does
not check permission or pin lifetime.

A callback is a queued event identified by a token, delivered at a controlled
return to the originating task's domain. It never invokes a guest function
pointer on the native worker stack. The callback can submit a bounded nested
request after releasing the original admission slot; verify that no service
lock is held across guest execution. This tests reentry without defining a
universal AROS callback ABI prematurely.

## Ordered experiment and independent oracles

| Stage | Test | Required observation |
|---|---|---|
| P0 | Layout/privilege admission | Debugger/table walk confirms private EL0 pages and EL1-only system pages; invalid roots/entry/stack refused before execution |
| P1 | Same-address separation | A and B use the same VA backed by distinct physical pages, write distinct patterns and retain them over 1,000 forced switches; a trusted observer checks backing independently |
| P2 | Restricted services | Raw calls to Supervisor and other forbidden SVCs fail without executing a sentinel callback or changing IRQ state; ordinary trusted native calls still work |
| P3 | Fault and resume | Write to a read-only page produces the expected address/access/PC in the domain's fault frame; handler uses a permitted service to change its owned page and resumes once; wrong/reused token, kernel PC and invalid stack rejected |
| P4 | Service bridge | Known input gives independently calculated bytes; cross-page, overflow, unmapped and foreign-domain requests rejected; no native pointer crosses the boundary |
| P5 | Callback/reentry | Event returns in the originating domain; nested request completes; x18, native TLS and SIMD sentinels survive switches and callbacks |
| P6 | Lifetime/cancel | Exit creator while a worker remains; race close/unmap with a queued request; cancellation/completion occurs once; stale handles fail; no access after final drain |
| P7 | Coexistence | Trusted heartbeat/native worker continues while restricted tasks run and one faults; unhandled fault terminates/suspends only its owned domain according to explicit policy |
| P8 | SMP and repeat | Repeat with two CPUs and migration; stale translations are rejected after permissions/unmap/reuse; all CPU acknowledgements precede free; repeated runs return page/table/request counts to baseline |

Negative controls must deliberately share a backing page, omit a required
permission/owner check, admit Supervisor, skip invalidation or allow a stale
reply. Each must fail its corresponding independent assertion. An unrelated
crash or compile failure does not count as a detected semantic control.

Initially use deterministic handshakes to schedule close/completion races.
Report bounded timeouts as failures with debugger capture; do not rely on
random stress or visual desktop inspection as the sole oracle.

## Evidence and verdict

Record source/patch identities, build commands and SDK hashes, payload hashes,
CPU count, virtual/physical layout, table-root/permission snapshots, fault
contexts, service transcripts, scheduler ordering, allocation high-water and
final counts, negative controls, debugger availability and final exit status.
The host observer emits a single result with a separate boolean for each stage.

A single-CPU P0-P4 pass is an intermediate result. W-ISO passes only after all
stages, required negative controls and clean teardown pass under generic guest
execution. No M1 acceptance follows from QEMU. Hardware access remains governed
by the native product's holds and target-control procedure.

## Decision after the experiment

If preserving EL1 access through private roots or restricting native service
entry requires a large redesign, stop and compare alternatives before growing
the API. Alternatives are a narrower native-service broker, translator-managed
guest memory, or VM-backed compatibility. Record semantic and performance
tradeoffs; do not weaken isolation to claim a pass.

Upstream candidates are the generic domain/context/mapping operations and their
standalone tests. Wine-specific object/SEH conventions stay outside the kernel.
Upstream review can follow evidence; acceptance is not a delivery dependency.
