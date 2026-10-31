<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-ISO experiment audit

This maps the W-AUD [experiment specification](../w1/ISOLATION-EXPERIMENT.md)
to the implemented bounded contract. The [coherent SMP distribution](coherent-smp-evidence.json) passes the full
workload. Diagnostic observations and mechanism controls complement that
execution; they do not replace it.

| Stage | Authoritative evidence | Qualification limit |
|---|---|---|
| P0 layout and admission | [Independent EL0 entry/table walk](layout-evidence.json), root controls, kernel-owned context classification and raw forbidden-entry calls | Layout capture intentionally stops execution; no full-workload verdict |
| P1 same-address separation | Two physical data pages and seed values independently read by debugger; payload/native result checks over 3,072 yields | Full workload passes on coherent two-CPU AROS |
| P2 restricted services | 32 forbidden SVCs return refusal; trusted heartbeat/worker and native SMP services continue | Full workload passes on coherent two-CPU AROS |
| P3 fault/resume | Both handlers check FAR, write fault class and exact fault PC; unrepaired page, forged PC/token refused; two original stores resume; three invalid-stack paths drain | Bounded owned resident-page write fault, not general Windows exceptions |
| P4 service bridge | 402 independently checked XOR replies, 16 rejects; W-BUF ownership/range/generation controls | One outstanding request per domain; copied staging buffers |
| P5 callback/reentry | 200 callbacks with nested worker requests; [distinct full-width SIMD and TLS sentinels](register-context-evidence.json) survive task/callback/fault restoration | Full workload passes on coherent two-CPU AROS |
| P6 lifetime/cancel | Queued and held-running cancellation; no late sentinel writes; worker removal; eight externally removed owners retain 1,027 pages until acknowledgement, then drain | Deterministic handshakes, not exhaustive race exploration |
| P7 coexistence | One domain's kernel-memory fault is confined; survivor and heartbeat continue; native SMP compute/wake/mapping tests pass | QEMU generic AArch64 only |
| P8 SMP/repeat | Both clients visit both CPUs; CPU-0 removal of CPU-1 worker/owners and competing CPU-1 reaper; repeated slot reuse returns page/request counts to zero; broadcast invalidation plus retirement controls | Coherent SDK/image execution passes with zero retained pages |

## Concrete experimental ABI

The proposed operation names were not adopted as a public ABI. Internal API v8
owns domain creation, fixed code/data/stack addresses and kernel context metadata.
Restricted callers cannot supply a root, Task pointer or native control slot.
Each domain has one immutable code page, one mutable data page and one stack page
with unmapped guards. The fault handler uses this owned guarded stack, with a
validated SP and a kernel-retained continuation; there is no separately
registered alternate stack. Invalid-stack scheduling terminates and drains the
domain. General alternate-stack/nested-exception policy belongs to W-MEM.

The byte-transform worker proves the native service boundary; a separate scalar
clock operation from the initial proposal was not needed for that proof. Native
heartbeat and scheduler/timer tests exercise trusted clock progress. Arbitrary
MapOwned/UnmapOwned operations and general memory allocation are W-MEM work.
The experiment supplies fixed owned mappings, controlled data-page protection,
generation-bound fault return and lifetime accounting using the W-BUF domain.

No native library or SysBase is exposed as a restricted EL0 mapping. Callbacks
execute in the originating private domain after the original reply slot is
released; they do not call guest pointers on the native worker stack. Saved
callback/fault frames are kernel-owned and restored only through validated
continuations.

## Independent layout procedure

Pass `--debugger-script tools/restricted-layout-debugger.py` to the ordinary
restricted diagnostic driver using a fresh output directory. It stops at the
fixed EL0 entry with hardware breakpoints, discovers QEMU's system-register map,
reads TTBR0/TCR and walks physical tables through the debugger. The two client
roots, code/data/stack backing, guard absence and system-page privilege are
asserted; raw table entries and seed bytes are retained.

Its `layout-verdict.json` can report `PASS_LAYOUT_ONLY`. The outer diagnostic
receipt deliberately reports an exploratory session rather than runtime PASS:
the workload was interrupted. Full supervised execution must pass separately.
Both receipts retain exact debugger, payload and system input identities.

For the W-MEM CODE window set `AROS_RESTRICTED_CODE_ADDRESS=0x400000000`.
This selects additional alternate-stack/TLS and guard checks; the default
retains the earlier W-ISO layout. [W-MEM inspection evidence](../memory/layout-evidence.json)
is separate from the earlier reference. If the entry breakpoint times out,
the inspector attempts interruption and all-CPU register capture in
`layout-interruption.json` before propagating the failure.
