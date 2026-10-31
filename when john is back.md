<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-CON

### In-flight low-address prerequisite

Candidate generic core is0e5b2104bde7fe16acb1c3fae03c0105c8e940ac, frozen detached
in ../Build/w-con-low-va; branch work/w-con-low-va retains it. Canonical core
main/review and product pins have not moved. API29 admits [64KiB,4GiB) plus the
existing [8GiB,16GiB), excludes the entire thread/bootstrap gap, and keeps the
channel data page at its exact existing address. HOST ASan/UBSan baseline plus
36 semantic controls pass; all recorded source hashes match the committed
candidate. [Evidence](docs/console/low-address-evidence.json).

Build session33225 completed configure, core and distribution (exit0);
artifacts/w-con-low-va-build/build-result.json is BUILD_PASS_NOT_EXECUTED.
Packaging session37098 prepares artifacts/w-con-low-va-distribution. Poll the
existing session/process before any restart.
SDK: ../Build/wincompat-con-low-va-candidate. Build record/logs live in
artifacts/w-con-low-va-build. Never edit the frozen source while consumed.
No low-address guest claim yet. After core/distribution build passes, package
with tools/package-restricted-candidate.py --smp, --build that SDK,
--efi ../Build/wincompat-iso-entry-efi/BOOTAA64.EFI,
--out artifacts/w-con-low-va-distribution. The exact full W-MEM plus low-address
regression command is artifacts/w-con-low-va-build/guest-command.json.

Uncommitted private integration adds --low-address-proof, accepts API29 in the
Wine diagnostic and documents candidate state. Qualify complete W-MEM plus low
address, then rerun the Wine NT diagnostic with this coherent SDK/image. Only
then integrate core via authorized review branch/local main, commit/push private
integration and clean obsolete task resources. Keep old references intact.

### Qualified NT memory backend

Wine worktree work/w-con is clean at2cc37efb9a3559877d7e06ec9b99c31b6b53086f;
patches0001–0003 are exported in wine-aros. Protocol2 copies base/size values
from guest stack pointers, native controller callbacks use the real domain API,
and successful replies are copied back in the guest root. Four real Wine DLL
calls allocate8192 bytes, decommit, recommit with zero checks on both pages,
and fully release. Sixteen NtYieldExecution calls and unknown-service refusal
also pass, with normal exit and zero ownership. Session88799 is terminal PASS;
artifacts/w-con-nt-virtual-guest/result.json and
[VM evidence](docs/console/virtual-runtime-evidence.json) bind API28 production
source/SDK/image ab1924adc2e. No new core is needed for this high-address test.

HOST protocol/ledger tests and AROS object compile pass at
artifacts/w-con-virtual-protocol/result.json. Full replay tree
1403828e7f08695b4c4ff9e2e4fb6cbce9b6d01d matches; replay worktree cleaned.
Wine probe flag --wine-virtual points to dlls/ntdll/aros/virtual.c and requires
--wine-dispatcher. No actual Wine heap or loader_init has run. Next initialize
TEB/PEB/process state and exercise real RtlCreateHeap toward loader_init, while
completing the API29 low-address qualification above. General I/O and stack
argument copies, sections, query/protect, files and Windows threads remain.
Unmapped/read-only pointer storage still faults the restricted context; no
NT exception conversion is claimed. The native root never dereferences a guest
pointer. Do not replace the full file/two-thread console acceptance with this
component diagnostic.

### Last qualified Wine execution

**Wine NT transport qualified; full application acceptance remains open.**
`artifacts/w-con-nt-dispatch-mailbox/result.json` is PASS_COHERENT_AROS:
62.6 seconds, two CPUs, supervisor PASS/no failures, rc0, disk removed.
Session12978 is terminal success. [Evidence](docs/console/dispatch-runtime-evidence.json).
The genuine Wine NtYieldExecution thunk executes16 times, traverses the copied
service bridge to KrnSwitch, and returns with checked SP/x18. An unknown-number
thunk returns INVALID_SYSTEM_SERVICE. Exact17 NT replies, join and zero domain/
page/pending/wait ownership are checked. RtlCompareMemory16/7 also runs.

The first stack-packet attempt53638 failed; debugger52171 captured normal
status=-9, value16, replies13569, rejected1, drained1. Fixed stacks are not owned
service-buffer regions. No kernel fix: the dispatcher uses a per-thread dynamic
mailbox referenced by the Wine TEB-private frame pointer at0x378. Only that TEB
field is initialized; full Windows TEB/PEB/process setup remains missing. The
native controller detects premature caller exit instead of spinning. Debugger
disk removed after lock/lsof checks; captures retained. All NT diagnostic runs are terminal; the low-address build above is separate.

The qualified dispatcher comes from commit2ae00e74b5f0ff712d6aa8545cd0d76b4fc1befc,
exported as patch0001 in wine-aros/patches/series. The editing worktree also
contains the prepared memory-ledger commit described above. Clean replay b0031586
has treef7c14e067b6e3f19e2fff43e0b5e65ceb217ff03; AROS assembly passes.
Replay worktree removed after verification. Existing tools/PE DLL build remains
`../Build/w-con-wine-tools`, from immutable Wine11.0 base db11d0fe6a169c457e23d007e20404643d067aa8.
No DLL rebuild was needed: the controller installs the dispatcher slot.

Use the coherent W-MEM diagnostic command with --wine-bootstrap-dll and
--wine-dispatcher ../Build/w-con-wine-source/dlls/ntdll/aros/dispatch_arm64.S,
fresh --out, no W-MEM proof flags. Exact command/inputs are in the result receipt.
Keep ab1924adc2e source/SDK/image and all qualified references unchanged.

**Next:** implement pointer/stack-argument copying and actual ntdll process
startup: TEB/PEB/process parameters, loader_init, memory/file/section/handle and
thread/wait services. SharedUserData0x7ffe0000 needs generic mapping support;
current dynamic window is8–16GiB. The acceptance console remains
artifacts/w-con-pe-relocatable/console.exe,13 imports and real relocation, not
executed. The HOST four-image graph has1,362 bindings. Do not replace the full
file/two-thread acceptance with the NT diagnostic. No question needs John.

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
