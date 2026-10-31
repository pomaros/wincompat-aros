<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Isolation control audit

`tools/audit-isolation-controls.py` checks retained negative-test receipts and
their source identities against a clean candidate checkout. It requires each
injected defect to trigger its specific semantic failure, not merely a crash
or timeout. Its verdict is `PASS_CONTROLS_ONLY`; actual AROS execution requires
the separate coherent distribution and restricted-task VM proof.

| Suite | Controls | Evidence |
|---|---:|---|
| Privileged root cloning | 5 | HOST permission, execution, budget and unused-entry failures |
| Production exception entry | 3 | Real-MMU root and TLS transition failures |
| Cloned-root confinement | 1 | Real-MMU kernel access failure |
| Owned buffers | 7 | Real-MMU generation, ownership, permission and cancellation failures |
| Restricted MMU | 4 | Real-MMU backing, admission, repair and kernel access failures |
| Native retirement | 7 | HOST transition, publication, lifetime and TLB-fence failures |
| Slot lifecycle | 6 | HOST publication, context, reclamation and reuse failures |

The first five suites are rerun against the candidate. Retained native
retirement evidence is reusable only when every recorded source and fixture
input is byte-identical. Slot lifecycle evidence requires identical extracted
production helpers and fixture inputs; unrelated changes elsewhere in the
containing source file do not qualify or invalidate those helpers.

The audit binds receipt hashes and HOST assertion logs, checks successful
baselines and rejects dirty source. Python optimization is refused because
the audit uses assertions. Retained artifacts must be available locally;
missing evidence is a failure.

```sh
python3 -B tools/audit-isolation-controls.py \
  --source ../Build/w-iso-smp-qualified-source \
  --out artifacts/FRESH-control-audit.json
```

The output path must be fresh. Input artifact names are explicit in the tool;
changing the test cohort requires reviewing those bindings. These fixtures do
not prove the complete scheduler, general Windows fault handling or Wine.
