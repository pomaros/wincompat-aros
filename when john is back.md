<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-CON

The true Windows ARM64 acceptance program is built/import-checked, NOT executed.
Sources: tests/w-con/console.c and kernel32.def. Reproducible builder:
tools/build-wcon-probe.py; receipt artifacts/w-con-pe-relocatable/result.json reports
PE_BUILD_PASS_NOT_EXECUTED. Thirteen real kernel32 imports; no implementation
stubs. [Plan and workload](docs/console/README.md).

Wine source worktree `../Build/w-con-wine-source`, branch work/w-con, is clean
at pinned db11d0fe6a169c457e23d007e20404643d067aa8. Upstream is fetch-only;
private wine-aros patch series is still empty. Out-of-tree host build:
`../Build/w-con-wine-tools`. Initial configure failed because Apple's bison
was too old; retry with /opt/homebrew/opt/bison/bin first in PATH succeeded.
Host tools session5271 is terminal HOST_TOOLS_BUILT_NOT_AROS.
`artifacts/w-con-bootstrap/tools-build.json` records commands.

Initial ARM64 DLL build42240 is terminal FAIL: llvm-dlltool was missing from
PATH. Retry88237 is terminal PE_DLLS_BUILT_NOT_EXECUTED with LLVM/bison/Homebrew paths; inspect
`artifacts/w-con-bootstrap/pe-dll-build-retry.json` and log. All three modules were inspected as ARM64 PE DLLs; see
docs/console/pe-dll-evidence.json. No build remains live.
This is a PE cross-build using macOS host tools, not an AROS Wine runtime.
Next: inspect actual module imports/entry/TEB/syscall dispatch requirements,
implement the Wine AROS backend and its owned memory/service transitions.
No Windows PE, Wine server or game has executed. No question needs John yet.

Latest implementation: src/pe/image.[ch] validates/materializes ARM64 PE images,
applies DIR64 relocations and looks up named exports/forwarders. Sanitized HOST
suite passes on a synthetic negative fixture plus the real executable and three
Wine DLLs. AROS object compilation passes. Neither result executes PE code.
Receipt: artifacts/w-con-pe-loader-cohort/result.json; docs/console/loader-evidence.json.
The executable now has a volatile initialized data pointer so relocation is
required; its authoritative build is artifacts/w-con-pe-relocatable.
Module import binding/forwarder recursion is implemented: the actual four-module
graph resolves1,362 eager imports (application13) before changing any IAT.
Missing modules, insufficient scratch capacity, overlapping VAs, bad ordinals
and forwarded cycles are tested. HOST sanitizer suite and AROS object compile
pass: artifacts/w-con-import-graph-verified, docs/console/import-evidence.json.
Next implement guest loader transport/publication and real ntdll initialization/NT
backend. A relocated ntdll pure-function guest diagnostic can first verify the
transport without claiming W-CON completion. All commands this lot are terminal.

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
