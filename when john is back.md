<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-CON

**First Wine PE DLL execution qualified, not application acceptance.**
`artifacts/w-con-ntdll-guest-verified/result.json` is PASS_COHERENT_AROS:
62.3 seconds, two guest CPUs, supervisor PASS/no failures, native rc=0 and
disposable disk removed. Session56421 is terminal success. Production SDK/image
remain ab1924adc2e. [Evidence](docs/console/ntdll-runtime-evidence.json).

src/aros/WineBootstrap.c and payload.S load the real Wine ARM64 ntdll PE at
0x200000000, transfer13,568 chunks via owned services, publish permissions and
call RtlCompareMemory twice. Results16/7 and zero retained ownership are checked.
Use tools/restricted-vm-diagnostic.py --wine-bootstrap-dll with coherent W-MEM
paths and fresh output, no other proof flags. Original command:
artifacts/w-con-bootstrap/guest-command.json (select a fresh --out).

Initial compilation failed due kernel/pthread SCHED_RR header ordering, fixed
in the private probe. Runtime83821 then failed an invalid bulk-snapshot test.
Debugger41815 captured status0/value16/drained1/replies13569/snapshot_valid0;
the corrected native assertion checks ordinary return status/value. No OS fix.
Debugger43685 encountered a firmware watchdog reset before AROS; retain its
firmware log, do not claim it fixed. Both disposable debugger disks are removed
after consumer/lock checks; logs and captures remain. All runs are terminal.

The acceptance console executable is artifacts/w-con-pe-relocatable/console.exe;
it imports13 kernel32 functions and requires a real data relocation. It has
not executed. tests/pe/run.py validates the four-image graph under sanitizers:
1,362 eager bindings, named/ordinal/forwarded exports, missing dependencies,
cycles, malformed inputs and no partial IAT writes. Loader compiles for AROS.

Wine source `../Build/w-con-wine-source`, branch work/w-con, remains clean at
pinned db11d0fe6a169c457e23d007e20404643d067aa8. Build directory
`../Build/w-con-wine-tools` contains macOS host tools and actual ARM64 PE DLLs
ntdll/kernel32/kernelbase. wine-aros patch series remains empty. Upstream is
fetch-only. Tool builds5271/88237 are terminal success; initial build failures
and exact LLVM/bison paths are recorded in artifacts/w-con-bootstrap.

**Next:** implement the real ntdll dispatcher/NT backend and process startup,
including TEB/PEB/process parameters, loader_init, file/section/handle and thread/
wait services. The guest bootstrap transport/publication path is proven, but no
Windows console, Wine server, file operation or Windows thread has run. The
Wine fixed shared-user-data address0x7ffe0000 needs explicit mapping support;
current W-MEM dynamic reservations only cover8–16GiB. No fake success or bypass
of Wine initialization. No question currently needs John.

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
