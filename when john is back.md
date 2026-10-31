<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-CON

The goal is unchanged: an actual Windows ARM64 console PE through real Wine
process initialization, verified stdout, file write/read, two Windows threads
synchronized/joined, expected exit and no residual service/domain resources.
**Not complete.** No console entry, Windows file I/O, Windows thread creation,
Battle.net, game, x86 translation or GPU result is claimed. No question needs
John. QEMU only; do not touch his M1/GPU work or publish private Apple sources.

## Latest: actual loader reaches current-directory open

Source b7bf3ca integrates WineProcess.c/process-payload.S and --wine-process.
The actual LdrInitializeThunk executes under coherent API29 QEMU with the real
console image at0x204000000, tracked initial parameters at0x220000000 and
run_domain_stacks(256KiB). It performs three allocation NT calls and one release,
then reaches NtOpenFile for current directory. Independent GDB breakpoint at
0x200064d40 captures OBJECT_ATTRIBUTES, Unicode name `\??\C:\`, access0x100020,
share3 and options0x21. Evidence: docs/console/process-entry-evidence.json.
No console entry, complete loader, file backend or Windows thread execution.

Sessions23339 (first build error),78500 (external-stack refusal),95058 (entry
capture),20368 (firmware timeout),35133 (corrected stack reaches NtOpenFile),35176
(open-file debugger capture) are terminal. All run disks removed; debugger-only
disk cleanup checked lsof and exclusive profile locks. SDK/image/core unchanged.
The stack failure was inspected before correction: custom high SP was outside
native thread bounds. Use the existing managed stack API, not a parallel stack
mapping or weakened kernel validation. One corrected-stack run stalled before
AROS, PC0x7fdf74ac; identical binaries reached Wine on retry.

Next implement actual NT directory/file services, beginning with NtOpenFile for
`\??\C:\`. Protocol1 currently transports only numeric pointers; extend the
Wine dispatcher/backend with bounded copies of OBJECT_ATTRIBUTES/UNICODE_STRING
and output handle/IO_STATUS_BLOCK. Never dereference guest pointers in native
root. Use existing AROS DOS/POSIX provider for real backing and explicit handle
ownership. RtlSetCurrentDirectory_U next queries volume-device info and may close
handles. Preserve true failures and advance the Wine loader from observed calls.
No user question is needed. Full W-CON remains the goal.

## Process parameter preparation (HOST component)

Wine work/w-con is clean at ddafcb6427be56833fc1ab89e9e721ff7f6fa583.
Patch0005 provides process.[ch]: size and build functions serialize normalized
Windows ARM64 parameters with explicit guest pointers, UTF-16/environment and
caller-provided real handles. HOST sanitizers, actual Wine layout assertions
and API29 SDK AROS object compilation pass: artifacts/w-con-process-params/result.json.
Five-patch replay matches tree 7b204ffc2fbda2ee2746471dadd1f368e5cc3736;
replay cb33fc233c616020e22bea0f1d57292d14961769, temporary worktree removed.
The helper is wired into the separate WineProcess bootstrap described above.
The latest successful component acceptance remains the query run below.
No live process/session remains from this batch.

See ../wine-aros/docs/AROS-PROCESS.md and process-evidence.json for contract.

## Qualified reference: actual NT memory queries

The qualified query source is fdbe5f4e975e0696ad8d16bf15a8b7ab1f72db47.
Patch0004 adds MemoryBasicInformation with protocol3 and controller-registered
image metadata. --wine-query extends --wine-heap. Actual ntdll queries for code
and heap pass under the qualified API29 SDK, with allocation-base/type/access
checks, output on guest stack, optional length both present and null, existing
heap/NT tests and zero resources. Session34077 terminalPASS; receipt
artifacts/w-con-query-guest/result.json. [Evidence](docs/console/query-runtime-evidence.json).

HOST sanitizer and AROS object checks: artifacts/w-con-query-backend/result.json,
session4428 terminalPASS. Four patches replay to identical tree
03004260b4d2719cbeca3a862b195a054e245fd3; replay6c042552a767ab5e367817b21b313d834d0acb2d.
Replay worktree removed after clean/tree checks. Native core unchanged.
Unknown addresses outside the private pool or registered images are unsupported,
not fabricated free ranges. Image metadata must be unregistered before native
permission/mapping changes. Query supports current-process basic info only;
mapped filenames, sections, protect and guest fault-to-NTSTATUS conversion remain.

## Qualified API29 low mappings

Core local main and origin/review/memory-domain-substrate are
f50c2bca0eff6e948e3570729bd6c24574c4aa99. Product CORE.lock/TOOLS.lock unchanged;
o external upstream submission. Production3fd6fde6b281d6fffe9fb76eb755c78368646eac
is frozen detached in ../Build/w-con-low-map-fix. Test-only f50c2bca0ef is frozen
detached in ../Build/w-con-low-map-probe. These are canonical-core worktrees.
SDK: ../Build/wincompat-con-low-map-fix-candidate.
Image: artifacts/w-con-low-map-fix-distribution/Resources.
Build32131 completed core/distribution0; package89369 completed0.

Full regression49381: artifacts/w-con-low-map-fix-regression/result.json,
PASS_COHERENT_AROS,2CPU,64.4s,36 expected markers, no failures, rc0, disk removed.
It covers full W-MEM, two domains at0x7ffe0000, zero/recommit/guards, foreign
refusals, window exclusions and actual refusal of kernel code/API data inside
the low window. [Evidence](docs/console/low-address-evidence.json).

Wine heap consumer17172 also passes on that exact coherent SDK:
artifacts/w-con-low-map-wine-heap/result.json. Actual Wine RtlCreateHeap,
RtlAllocateHeap (512 verified zero bytes then written), RtlFreeHeap and seven
NT memory calls execute; controller frees process heap reservations after join,
then closes with zero residual resources. The original API28 heap run8434 also
passes,64.4s. [Heap evidence](docs/console/heap-runtime-evidence.json).
Its first attempt64257 timed out before AROS; independent capture PC0x7fdf74ac
was in firmware MetronomeDxe. Identical binary hashes passed the retry. This
firmware issue is retained, not claimed fixed.

The core excludes the entire loaded kernel image (vectors, CPU anchors, static
AP stacks) and retained allocation containing boot EL1 SP. stage2.ld includes
the stack before image_end; stage2_ownership requires that allocation RETAIN.
Import runs before EL0 transitions. Do not use the retained boot-image API for
this: it describes the ramdisk. Missing bounds disable low reservations.
Exact privileged UXN leaves may be evicted only in private clones, outside these
ranges. Unsupported blocks are not split. API29 adds64KiB..4GiB beside8..16GiB;
it is not a promise of arbitrary Windows preferred bases or WoW64 compatibility.

## Wine integration and remaining implementation

Private wine-aros carries patches0001–0005, replayed against Wine11.0
base db11d0fe6a169c457e23d007e20404643d067aa8. Wine source worktree
../Build/w-con-wine-source, branch work/w-con, clean at
ddafcb6427be56833fc1ab89e9e721ff7f6fa583. Historical four-patch replay tree
03004260b4d2719cbeca3a862b195a054e245fd3 matches. Tools/DLL build stays
../Build/w-con-wine-tools; genuine ntdll/kernel32/kernelbase PEs are available.
No DLL rebuild was needed for the heap: the controller patches its dispatcher
slot and resolves actual heap exports.

--wine-heap requires --wine-virtual/--wine-dispatcher/--wine-bootstrap-dll and
coherent mode. It checks tests/w-con/wine-layout.c against pinned Wine headers,
then initializes only the diagnostic TEB/PEB subset. Four TEB pages and one
mailbox are at0x201000000; three PEB pages at0x201010000, debug-option terminator
at PEB+8192. OSPlatformId is0x124, verified by layout assertions. Debug output
is disabled by that terminator. This is NOT loader_init or full process state.

Transport uses Wine's TEB-private mailbox pointer at0x378 and 256-byte copied
packets. Protocol2 marshals base/size pointer values for NT allocate/free in the
guest root. Native VM callbacks own actual domain reservations. Fixed stacks
are not service buffers; keep the dynamic mailbox. Bad/unmapped/read-only guest
parameter pointers still fault the context rather than return NTSTATUS. No
arbitrary stack-argument, I/O buffer, APC/SEH or context-editing support yet.

Next implement complete process state and enter actual LdrInitializeThunk /
loader_init. Source audit: loader_init creates its own heap; env.c
init_user_process_params copies parameters, releases their original NT VM
allocation, then opens the current directory. Seed parameters must therefore
belong to the NT VM ledger. Native file/handle/section services must load the
real DLLs. NtQueryVirtualMemory now describes registered loader image ranges as well
as the heap pool; register each image after publishing its actual protections. Initialize real KUSER_SHARED_DATA now that low mapping
works. Registry absence must use appropriate NT failure semantics; do not
replace Wine initialization with a fake success path. Thread creation and NT
wait semantics remain required for the acceptance program.

Acceptance PE: artifacts/w-con-pe-relocatable/console.exe,13 imports, relocatable,
not executed. HOST PE layout/relocation/export/import tests and four-image graph
(1362 bindings) pass. The actual console source is tests/w-con/console.c.

## Cleanup and retained references

No build/QEMU/debugger or push is live. Sessions32131,89369,49381,17172,47094,
85611 are terminal. Merged work/w-con-low-va, work/w-con-low-map-fix and
work/w-con-low-map-probe branches deleted; current production/probe worktrees
remain frozen for reproducibility.

Failed0e5b2104bde cohort was retired after clean-source, ancestry and lsof checks:
../Build/w-con-low-va, ../Build/wincompat-con-low-va-candidate and its packaged
Resources/distribution removed. Exact debugger kernel/stage2 binaries and build
configuration survive in artifacts/w-con-low-va-retired/; cleanup.json records
hashes and checks. Original result/capture/logs remain, including
artifacts/w-con-low-va-debug-geometry/low-commit-capture.json (privileged identity
leaf0x6000007ffe0707 at0x7ffe0000, commit0). Its build command can recreate the
old revision if needed; those retired paths are not current build inputs.

All qualified API28 and earlier references are untouched. In particular:
source ../Build/w-mem-timeout-source at ab1924adc2e,
SDK ../Build/wincompat-mem-timeout-candidate,
image artifacts/w-mem-timeout-distribution/Resources,
final test-only ../Build/w-mem-native-context-probe at b6cdf4c32eb.
[Final W-MEM audit](docs/memory/ACCEPTANCE-AUDIT.md) and
[consumer contract](docs/memory/W-CON-CONTRACT.md) remain the baseline and API
reference. HOST service regression37 records and mapping13 negative controls
pass for the new candidate, distinct from actual QEMU evidence.

Continue normal autonomous work; keep exact source/SDK/profile ownership and
use the debugger on a new native failure. Read the existing quota watcher state
before each work stage; last checked window had43% remaining, no handover flag.
