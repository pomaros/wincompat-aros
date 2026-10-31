<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## W-MEM qualified

Canonical aros-core and origin review/memory-domain-substrate are at
**b6cdf4c32ebd5151ad9100d14fe30a83e11db997**. Final runtime
`artifacts/w-mem-native-context-regression/result.json` is PASS_COHERENT_AROS:
two CPUs,64.3 seconds, supervisor PASS/no failures, native rc=0, disposable disk
removed. Session47443 is terminal success. No QEMU/build remains live.
[Final evidence](docs/memory/final-runtime-evidence.json) and
[requirement audit](docs/memory/ACCEPTANCE-AUDIT.md).

Production source/SDK/image stay **ab1924adc2e**; final test-only probe
`../Build/w-mem-native-context-probe` is b6cdf4c32eb. The driver verifies
production-tree equality and records17,918 inputs. Keep source
`../Build/w-mem-timeout-source`, SDK `../Build/wincompat-mem-timeout-candidate`
and image `artifacts/w-mem-timeout-distribution/Resources` immutable.
Earlier qualified combined, suspension-context, full-wait and W-ISO references
are retained. Failed acceptance/close-ack worktrees were removed; their commits,
receipts and debugger captures remain. Product pins are unchanged. The clean integrated editing worktree
`w-mem-commit-source` and branch `work/w-mem-commit` were removed after
ancestry and live-consumer checks; the final frozen probe remains.

The full scenario covers two domains/four threads, separate values at the same
private addresses, shared slots, eight repaired faults, migrations, zero after
recommit, four cancelled worker leases, unchanged outputs and zero resources.
Full restricted context preservation includes asynchronous no-SVC suspension.
A native wrapper additionally checks preserved ABI state after three normal
returns and one cancellation. Every existing runtime phase passes together.

The close test failures were diagnosed independently before correction:
close_domain needs cancellation acknowledgement; close_shared needs retry once
views drain. Production code was unchanged by those test corrections.
[Debugger evidence](docs/memory/combined-close-debug-evidence.json).

## Next work

W-CON is the next roadmap package: use the
[native consumer contract](docs/memory/W-CON-CONTRACT.md) to implement the
minimal Wine ARM64 backend and qualify an actual PE, file I/O and two threads.
No Windows program or game has run. Native APIs do not yet promise arbitrary
Windows context editing, WoW64 low addresses, file-backed COW or NT alertable
multi-wait semantics; preserve those explicit boundaries in adapter design.

[Upstream classification](docs/memory/UPSTREAM-REVIEW.md) separates generic
mapping/task-list candidates from the experimental PomAROS adapter. It includes
changed-hunk/configuration review; no upstream submission is authorized or done.
The previous POSIX refusal does not block our maintained core/library path.
Physical M1/GPU validation remains John's work; this qualification is QEMU TCG.
Historical intermittent firmware/task-list stalls are not claimed fixed.

No question currently requires John. Quota watcher remains the existing
aros-watch process; its state must be read before a subsequent work stage.
