<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-CON

### Wine heap executed on qualified API28

Integration6ee7c3b adds --wine-heap. Actual RtlCreateHeap, RtlAllocateHeap
(512 verified zero bytes then written), RtlFreeHeap, three additional NT memory
calls and process reservation cleanup pass in coherent AROS/QEMU2CPU,64.4s,
native rc0, zero residual pages. Receipt artifacts/w-con-heap-guest-retry/
result.json; session8434 terminal0; disk removed. Identities and exact scope:
docs/console/heap-runtime-evidence.json. No full loader, file I/O or threads yet.

First attempt64257 is terminalFAIL before AROS: independent stopped capture
shows PC0x7fdf74ac in firmware MetronomeDxe; no Wine/AROS markers. Inspected
before unchanged retry. Installed binary hashes match; disks removed, captures
retained. This is not a Wine heap failure or a firmware fix. No QEMU live.

Minimal heap state uses4 TEB pages and3 PEB pages at0x201010000 with Wine debug
option terminator at+8192. Layout assertions against Wine headers corrected
OSPlatformId to0x124 before execution. No additional Wine patch was needed.

### Live coherent build and strengthened probe

Previous turn made concrete progress: native fix committed and HOST checked.
The fix source ../Build/w-con-low-map-fix is now frozen **detached** at
3fd6fde6b28; work/w-con-low-map-fix retains it. Fresh SMP SDK configured at
../Build/wincompat-con-low-map-fix-candidate. **Build session32131 is live**,
last polled successfully; it runs artifacts/w-con-low-map-fix-build/build.py
(core then distribution). Re-polled live on the next goal turn; log has
completed core with exit0 and advanced to distribution. Poll that handle; do not restart because observation
expires. Configure session11384 completed0. Logs and build-result.json in the
same artifact directory; terminal success must say BUILD_PASS_NOT_EXECUTED.

Test-only worktree ../Build/w-con-low-map-probe, branch work/w-con-low-map-probe,
commit f50c2bca0ef adds actual refusal checks for low native run_domain code and
API data pages; both must lie inside the low admitted window. Driver now requires
kernel_exclusions=2 in the low-address marker. Probe compiles against the prior
API29 SDK (session94349 terminal0), not yet executed. Runtime driver will rebuild
against the new coherent SDK, with --probe-source and identical production-tree
verification. Prepared full runtime argv: artifacts/w-con-low-map-fix-build/
guest-command.json. No QEMU is running. Additional production service HOST sanitizer regression
passed all37 records (baseline+36 semantic controls), session74912 terminal0:
artifacts/w-con-low-map-space-host/result.json. This does not execute the native
low-page eviction wrapper.

After build success, package with tools/package-restricted-candidate.py --build
../Build/wincompat-con-low-map-fix-candidate --efi
../Build/wincompat-iso-entry-efi/BOOTAA64.EFI --out
artifacts/w-con-low-map-fix-distribution --smp, then run that guest-command argv
from wincompat-aros. If it fails, inspect using the independent debugger before
changing code. The initial failing cohort remains intact.

Source audit confirmed stage2.ld includes the full EL1 stack before image_end;
stage2_ownership.c requires the module allocation to cover that image and RETAIN
it. Memory import precedes the runtime/EL0 proof in stage2_main.c. Runtime
transition exclusions therefore use the retained allocation containing SP, not
the ramdisk boot-image bounds. Kernel text/data bounds cover vectors, anchors
and static AP stacks. Native execution must still prove the complete path.

### Low-map fix candidate: 3fd6fde6b281

Canonical-core task worktree ../Build/w-con-low-map-fix, branch
work/w-con-low-map-fix, clean commit 3fd6fde6b281d6fffe9fb76eb755c78368646eac. Not merged/pushed;
main/review and product pins stay unchanged. Primitive HOST sanitizer suite and
13 semantic controls PASS (artifacts/w-con-low-map-eviction-controls/result.json).
All receipt input hashes were rechecked after commit. restricted.c and
startup_prepare.c cross-compile to AROS objects; commands and logs in that same
artifact folder. One existing startup char-pointer signedness warning. These
are component objects against the prior SDK, NOT a linked/qualified kernel.

Implementation excludes the complete loaded kernel range (vectors, CPU anchors,
static AP stacks) and retained boot allocation containing EL1 SP during validated
memory import. This intentionally pins whole ranges. The ramdisk's retained boot
image API is NOT the stage2 stack. Native low reservations fail closed if bounds
are unavailable. Before private/shared commit, an unowned inherited low leaf can
be removed only if privileged/UXN and matching the observed physical page; owned
pages/guards keep the normal service path. Trusted roots are never mutated by
this operation. Unsupported blocks still fail closed rather than being split.

Next: review footprint assumptions against loader layout, add native exclusion
coverage, build/link a diagnostic candidate in a separate build (do not mutate
frozen SDK), then isolated QEMU low-memory regression. Once it passes, coherent
full W-MEM and NT memory runs are required before integration. At the end of that earlier iteration no build, QEMU or debugger was live;
host sessions96882/38818 and dry-run68056 are terminal. Source
worktree is needed for continuation; no new obsolete SDK/image was created.

### Low-address candidate: actual commit failure diagnosed

Core candidate0e5b2104bde7fe16acb1c3fae03c0105c8e940ac remains frozen detached
in ../Build/w-con-low-va; branch work/w-con-low-va retains it. Main/review stay
b6cdf4c32eb, product pins unchanged. HOST baseline+36 controls pass. SDK
../Build/wincompat-con-low-va-candidate and complete image
artifacts/w-con-low-va-distribution/Resources build/package successfully;
sessions33225/37098 are terminal. Full regression59863 FAILS at RestrictedTasks.c
line238: high-address memory completes, low-address commit returns0. This is NOT
qualified API29 and must not be integrated as working low mapping support.

Independent debug session7122 captured the actual low-address failure:
artifacts/w-con-low-va-debug-geometry/low-commit-capture.json. VA0x7ffe0000 has
inherited privileged identity leaf0x6000007ffe0707, EL0 access clear; requested
new backing0x7410e000, commit returns0. Root0x776d4000, native TCR has48-bit VA.
[Evidence](docs/console/low-address-evidence.json). Earlier debugger attempts
14467/67843 were corrected to single-step past rearmed hardware breakpoints and
to derive table levels from TCR instead of the HOST fixture's39-bit assumption.
All three exploratory disks were removed after locks/lsof; captures retained.
No build/QEMU/debugger is live.

**Original failure follow-up (candidate above implements the first fix):** inspect native root clone and exception transition footprint,
then implement safe low-page replacement in isolated roots. Native vector entry
saves onto the EL1 stack and reads CPU metadata before switching to trusted root;
return also restores registers after switching back. Those mappings must remain
pinned/excluded. Do not simply overwrite arbitrary inherited privileged leaves.
Relevant files: arch/aarch64-all/kernel/mapping.c (ClonePrivilegedRoot/MapPage),
arch/aarch64-apple/kernel/restricted.c:r_prepare_domain,
restricted_service.c:install, runtime_vectors.S (entry/return root switches).
The frozen0e5 SDK/capture remains a reproducer; do not edit its source in place.
Use a separate canonical-core task worktree for the fix and diagnostic delta
iteration before another coherent build. Exact full regression command remains
artifacts/w-con-low-va-build/guest-command.json (select fresh output/cohort).

After a fix, qualify full W-MEM+low-address, rerun NT memory diagnostic against
the new coherent SDK, then integrate via authorized core review branch/local
main and clean obsolete candidates. Original API28 references remain intact.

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
