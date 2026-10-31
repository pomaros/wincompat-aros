<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Active goal: W-CON

The goal is unchanged: an actual Windows ARM64 console PE through real Wine
process initialization, verified stdout, file write/read, two Windows threads
synchronized/joined, expected exit and no residual service/domain resources.
**Not complete.** Console entry and its first NtCreateFile call are observed. No
successful Windows file I/O, Windows thread creation,
Battle.net, game, x86 translation or GPU result is claimed. No question needs
John. QEMU only; do not touch his M1/GPU work or publish private Apple sources.

## Active candidate: native atomic open result

The event transport is committed in wine-aros157a2d9; its runtime qualification
is pending. wincompat-aros integrates the event hook and diagnostic evidence.
Generic core candidate a58239cae6d is on work/w-con-file-info in
../Build/w-con-file-info-work; it is NOT merged/pushed/qualified yet.
Frozen source ../Build/w-con-file-info-source has that production commit.
DOS50.88 adds OpenWithInfo vector232, MODE_NEWFILE only. Packet1038 returns
OPENINFO_CREATED/OPENINFO_TRUNCATED from the serialized FAT open operation.
Existing Open uses its old packets. Unsupported handlers refuse; no pre-stat
fallback. The shared task path provider routes the new API. Symlinks explicitly
return ERROR_IS_SOFT_LINK. Native runtime proof is pending.

HOST ASan/UBSan exercises actual DOS helper and FAT open branches with mocked
storage/IPC: artifacts/w-con-native-open-info-host/result.json is HOST_PASS.
It does not qualify packet dispatch, real disk operations or the library vector.

The initial build session17772 ended with exit1: configure omitted --smp,
so four restricted park/wait symbols were undefined. The validated reference
config.status explicitly enables SMP. This was a configuration mistake, not
a new kernel diagnosis. The unused UP SDK was removed after lsof +D returned
exit1/no consumers; artifacts/w-con-file-info-build retains failure/cleanup
receipts. No source fix was made for this failure.

The replacement build session65707 finished with exit0: core and distribution
both pass at a58239cae6d. Frozen source ../Build/w-con-file-info-source is retained. The superseded SDK
../Build/wincompat-con-file-info-smp-candidate has been removed after native
sharing failed and the corrected SDK began building. No consumers were present;
configuration/build logs and cleanup receipt are preserved in
artifacts/w-con-file-info-smp-build/retired-sdk. The accepted context SDK and
all validated reference images remain untouched. Packaging result
artifacts/w-con-file-info-distribution/result.json is PACKAGED_NOT_EXECUTED.
The complete coherent memory regression finished: session87911 exit0,
artifacts/w-con-file-info-regression/result.json PASS_COHERENT_AROS;
retained_pages=0. No live build or regression process remains.

The first file/event debugger run (session39778, terminal exit1) is preserved in
artifacts/w-con-file-event-thread-debug. Native preflight failed at
WineProcess.c line174: !Open(path,MODE_OLDFILE) && IoErr()==ERROR_OBJECT_IN_USE.
Earlier assertions passed: created outcome, initial write, second destructive
open refusal and its OBJECT_IN_USE/zero outcome. The debugger never reached
NtCreateFile and timed out; file-event-thread-partial.json is empty. This is
NOT evidence of a Windows file/event success. Determine whether readonly Open
succeeded or returned a different error via a targeted independent debugger
capture before changing code. Do not rerun the same output directory. The next
run needs a fresh inspector targeting the native preflight call/return, rather
than the unreachable Windows entry. Preserve frozen SDK/source; do not merge
core a58239 until this defect is resolved and native semantics qualified.
The independent follow-up debugger (session63016, terminal exit1; debugger0)
actually captured readonly Open returning handle1084566832 while the exclusive
handle1084565856 was live. Evidence: artifacts/w-con-native-open-debug/
native-open-capture.json. FAT LockFile checked only requested exclusive mode;
it failed to check existing gl->access. Candidate93305c7a54e on the same task
branch fixes both conflict directions, with extracted real admission tests.
HOST receipt artifacts/w-con-fat-lock-host/result.json passes; prior-source
negative control artifacts/w-con-fat-lock-negative/result.json fails as expected.
Both exploratory runtime disks were removed under locks after lsof confirmed
no consumers. Captures and cleanup receipts are retained.

Fresh frozen source ../Build/w-con-fat-lock-source at93305c7a54e and SDK
../Build/wincompat-con-fat-lock-candidate are building in LIVE session54099.
Poll the same handle. Configuration includes --smp and succeeded. Script and
receipts: artifacts/w-con-fat-lock-build/build.py and build-result.json.
The gated continuation is already LIVE in session42694, running
python3 artifacts/w-con-fat-lock-build/continue.py. DO NOT launch qualification
or the debugger a second time. It waits (bounded30min) for build PASS, then runs
qualify.py for packaging/full memory regression; only on success it executes
file-event-thread-command.json. Output is fresh w-con-fat-lock-file-event-debug.
Poll session42694 and inspect continuation-result.json plus its stage logs.
The exploratory debugger may return1 by design; inspect debugger_exit and the
actual capture before claiming any Windows success. Core stage of54099 has
finished with exit0; distribution remains active.
The Windows inspector retains valid pinned DLL addresses; no native DOS address
assumption is needed for that run. Do not edit the frozen source. Do not merge
or publish core until native OpenWithInfo/share behavior is qualified.

src/aros/WineProcess.c has native overwrite_file/write_file providers and
DOS50.88 runtime guard. Its native preflight writes a separate disposable probe,
requires two sharing refusals to preserve its bytes, then checks actual
truncation and deletes the probe. This must pass before Windows entry; it is
separate native evidence, not Windows file-I/O acceptance. Its full
compile/link against the new SMP SDK passes (integration-build.json); execution
remains unverified. The active goal still requires actual
Windows read/write, stdout, two Windows threads and complete teardown.

## Event transport candidate

Wine source a13bf1491dcdbcdc74f8bf509cbbd6938ec6c7dd, patch0022,22-patch replay
treecb54d2a68920887b918258669f4429711c616c69. It adds protocol17 unnamed
NtCreateEvent and protocol1 NtSetEvent on top of retained event objects.
HOST object/transport/layout and ARM64/AROS compilation pass; native WineProcess
linkage passes. No wait coordinator or thread execution is implemented.
See docs/console/event-transport-evidence.json. The replay worktree is removed.

The selected read-only debugger is artifacts/inspect-file-event-thread.py.
It checks file create/write/position/read, unnamed event OPENIF attributes and
creation return, then captures NtCreateThreadEx registers, stack and the72-byte
attribute list. Partial observations are retained even if an assertion fails.
No native Windows success is claimed yet. Its command/output paths are in
artifacts/w-con-file-info-smp-build/file-event-thread-command.json.

## Thread consumer finding

See docs/console/THREAD-PLAN.md. Pinned kernelbase always creates threads with
THREAD_CREATE_FLAGS_CREATE_SUSPENDED, returns CLIENT_ID/TEB attributes, then
calls NtResumeThread even for Win32 flags0. GetExitCodeThread queries actual
ThreadBasicInformation.ExitStatus. Preserve the real child LdrInitializeThunk
TLS/FLS/DLL-attach path; do not run the worker directly. This is inspected
consumer evidence and a plan, not event/thread runtime implementation.
Also inspect ntdll critical-section address waits: they use
NtWaitForAlertByThreadId/NtAlertThreadByThreadId, distinct from user APCs.

## File I/O candidate prepared during the SDK build

Wine source ec232976c273405443515361100fa2c8143c97db, patch0020,20-patch replay
tree6c07bbccfb112709fabc2bb7ca310178cb59cb80. Six sanitized HOST suites pass;
actual backend/ARM64 transport compile. See docs/console/file-io-contract-evidence.json.
Protocol15 copies up to128 bytes per synchronous NtReadFile/NtWriteFile, rejects
asynchronous and longer requests, maintains current/explicit position and EOF.
Protocol16 handles FilePositionInformation Query/Set (class14,8 bytes).
Native DOS provider uses explicit Seek before Read/Write, with INT32_MAX bounds.

artifacts/w-con-file-info-smp-build/file-roundtrip-command.json selects the
read-only debugger artifacts/inspect-file-roundtrip.py: verify create return,
write IOSB/count, zero-position request/return, actual read bytes and the next
NtCreateEvent. Run only after coherent build/package/regression. Capture is
exploratory, not full W-CON acceptance. No debugger/QEMU session is live yet.
The20-patch replay worktree was removed. No Windows file operation has yet
been observed succeeding under this candidate.

## Qualified runtime: real console entry and NtCreateFile reached

Generic API30 restoration is qualified by the full coherent two-CPU W-MEM
regression:37 required markers, normal rc0 and retained_pages0.
Evidence: docs/memory/context-restore-evidence.json and
artifacts/w-con-context-regression/result.json (PASS_COHERENT_AROS).
Canonical aros-core/main and origin/main are11fb65d52c7. The qualified production
source is a45bc86104d;11fb changes only a HOST admission test, with identical
production. The integrated task worktree/branch were removed. Frozen source
../Build/w-con-context-source and SDK ../Build/wincompat-con-context-candidate
remain paired. Image: artifacts/w-con-context-distribution/Resources.
API29 references and all product locks remain intact.

Wine source8fe6a9b9947f4a7e1bcfeb728fc9cb95bd332619, patch0018,18-patch replay
tree1ff6f0ea95a63b5199e6ff8fec26f11c2ad09196. Protocol14 validates full context
and checks an explicit alert provider before generic SVC0xa550 restoration.
The initial process profile admits no user-APC producers; it checks that the
native service channel is live. Delivery/partial/debug contexts remain unsupported.
FULL preserves x18; X18 replacement is separately selected. Host admission/layout,
AROS object and native integration compilation checks pass.

Actual QEMU observations (all debugger_exit0, exploratory overallFAIL):
- artifacts/w-con-wine-context-debug: distinct GP/SIMD/FP/NZCV values restored
  through genuine NtContinue, all checked at RtlUserThreadStart. The debugger
  deliberately modifies this test's input; FULL ignores the requested new x18.
- artifacts/w-con-console-entry-debug: unmodified context reaches console entry
  0x204001000, x0 PEB0x201010000 and x18 TEB0x201000000. LR0x240036ee0 matches
  the return from kernel32 BaseThreadInitThunk's blr at0x240036edc.
- artifacts/w-con-console-create-debug: unmodified console instructions reach
  real NtCreateFile0x200065180 for \??\C:\w-con-roundtrip.txt, root0, access
  0xc0100080, normal attributes0x80, share0, disposition5 (OVERWRITE_IF), options
  0x60 (synchronous nonalert, nondirectory), allocationNULL and EA NULL/length0.
  Stack ULONG slots have nonzero unspecified upper halves: marshal low32 only.
Evidence/captures/input identities: docs/console/context-evidence.json.

Next: implement NtCreateFile0x55 and actual writable file/position/read services,
starting from captured arguments. Wine file.[ch] currently supports directory
and synchronous readonly open/read with retained section identity. Keep real
native DOS backing, typed handles, offsets, copied buffers and close ownership.
Then follow actual WriteFile/SetFilePointer/ReadFile calls with the debugger;
stdout and two Windows threads plus clean process teardown still remain.
Do not call W-CON complete at console entry or a file-only result.

Build41723, qualification43537 and debuggers54201/28214/99433 are terminal.
All three debugger runtime disks were removed under exclusive profile locks
and empty lsof checks; the ordinary regression removed its own runtime disk.
The replay worktree and integrated core task worktree/branch are gone.
No live process needs polling. Reproduction argv/scripts are retained under
artifacts/w-con-context-build; do not reuse output directories. No question
needs John. QEMU only; no changes to his M1/GPU work.

## Proposed iteration improvement (not applied)

The coherent context candidate builds the complete desktop distribution,
including network and GUI components unrelated to this kernel operation.
A maintained headless QEMU qualification profile (same frozen core/SDK, DOS,
Shell, pthread, storage, timer and SMP) could shorten kernel/Wine iteration.
Keep full desktop integration as a separate batch gate. This would need a
packaging change and explicit equivalent runtime checks, not component copying
or reusing mismatched binaries. No packaging policy or product pin was changed
for this candidate; finish its existing full-distribution qualification first.

## Previous: actual NLS data consumed by Wine locale_init

Wine sourcef04ad34e91f94edbd54d8eaa2ca646c48461ffe1, patch0017,17-patch replay.
NLS/profile dispatch shares protocol12 staged transfer; NtQueryDefaultLocale
uses13. Native data views are MEM_MAPPED/RO; writable/executable upgrades refused.
Pinned locale.nls,l_intl.nls,c_1252.nls,c_437.nls are injected using --wine-nls-dir
../Build/w-con-wine-source/nls. Profile en-US0x409 is explicit, not host-derived.
Actual QEMU inspector exit0 checks all four file samples and real zero tails,
then locale_init return, PEB0xa0/0xa8/0xb0 tables and NlsAnsiCodePage1252.
See docs/console/nls-evidence.json and artifacts/w-con-nls-loader-debug.
The following NtContinue boundary is described above. Native unmap/shutdown, other NLS types and UI
language calls remain unqualified; no console entry yet.
HOST NLS/view/protect/virtual checks pass. First heap/query regression remained
in UEFI; independent QMP capture PC0x7fdf74ac and identical ARM64 BOOTAA64 hashes
prove failure before AROS, cause unknown. Repeat with identical binaries passes PASS_COHERENT_AROS, rc0, retained_pages0;
see artifacts/w-con-nls-query-regression-ready/result.json.
Sessions36811/58681/55221 terminal, all disks removed. NLS debugger disk cleaned
under lock/no-consumer check; no question for John.

## Previous: kernel32 relocated, kernelbase mapped, NLS initialization next

Wine source5ecbf3db4acce8b8bdc37a8513ed1dd24de3c95a, patch0016. Views retain
section refs and native file leases; DOS SameLock compares actual file objects.
HOST file/view/section and directory tests pass;16-patch replay matches.
Actual debugger confirms24 protection returns and kernel32 DIR64 delta exactly.
A later run maps kernelbase0x2401d0000; follow-up debugger confirms three
NOT_SAME_DEVICE returns (two system-image cases, one actual DOS pair).
See docs/console/identity-evidence.json and artifacts/w-con-nls-boundary-debug.
Next NtInitializeNlsFiles0x9e at0x200065aa0 takes pointer outputx0, LCID*x1,
LARGE_INTEGER*x2. Pinned ntdll/unix/env.c:2232 maps real nls/locale.nls read-only;
ntdll/locale.c:368 caches pointer/LCID. NtGetNlsSectionPtr at0x200065a40 (0x9b)
will need actual case/codepage data. Reuse pinned nls/ files, record hashes and
licenses; no synthetic locale tables. Extend owned packaging beyond .dll inputs
and support actual non-image RO data mapping/metadata/lifetime as needed.
Before NLS, console.exe.manifest NtOpenFile options0x10 (synchronous alert)
returns NOT_SUPPORTED. This is an explicit unsupported shape, not NAME_NOT_FOUND;
loader proceeds. General file shapes still need work.
Native positive alias identity and view-unmap/full shutdown remain unqualified.
Sessions59486/73360/6334 terminal, runtime disks removed, no question for John.

## Previous: real kernel32.dll mapped; file identity comparison next

Wine source6b602317f3c241ebf4195f641d2b12a870adba92, patch0015 view.c/h,
protocol12, real unrelocated private image mapping in WineProcess.c.
Actual NtMapViewOfSection returns0, base0x240000000,size1900544. Inspector
compares complete headers, samples of12 sections; x18 preserved.
Then NtAreMappedFilesTheSame0x6c at0x200065460 compares ntdll0x200000000 with
kernel32 view0x240000000. See docs/console/view-evidence.json.
Next inspect/implement actual mapped-file identity semantics before loader
relocation; do not return canned equality. Pinned unix/virtual.c:6756 shows
invalid-address, private-allocation conflict, same-view success, system-view
inequality and server backing-identity comparison. Our initial bootstrap images
and DOS-backed sections have different provenance; design explicit identities.
Wine loader.c build_module performs DLL relocations after its duplicate check.
Native view unmap/rollback are only HOST tested; final teardown must exercise them.
Initial compile failed on b6f vs b6b and was fixed. First runtime inspector waited
for a later protect call and stopped on supervisor interruption; retain as FAIL.
Adjusted boundary inspector exit0. Heap/query regression PASS_COHERENT_AROS.
All sessions terminal and owned runtime disks removed; no question for John.

## Previous: real SEC_IMAGE object/query verified; mapping next

Wine source4080130695395fcde4c57de70c9ad17f96828940 implements section.c/h,
protocol11 NtCreateSection0x4a/NtQuerySection0x51. Snapshot validation callback
uses the existing MIT PE parser; objects retain native file backing.
HOST tests and14-patch replay pass. AROS debugger verifies create handle24,
query metadata from real DLL, file20 close, then NtMapViewOfSection0x28.
See docs/console/section-evidence.json and artifacts/w-con-section-loader-debug.
Map arguments: section24,currentprocess-1,base pointer initiallyNULL,ZeroBits0,
CommitSize0,SectionOffsetNULL,size pointer initially0,ViewShare1,allocation0,
protection0x20 (read stack arguments as32-bit values, not64-bit padding).
Next implement actual image mapping/publication and view ownership surviving
section-handle close; no fake imports. Wine loader.c build_module calls
perform_relocations, so mapping must use unrelocated copy_image, not materialize. Existing section snapshot getter is
borrowed only until handle close. Ensure map owns bytes or its own reference.
Legacy heap/query regression PASS_COHERENT_AROS with rc0 and retained_pages0.
Sessions31829/79563 terminal, disks removed; no question for John.

## Previous: actual kernel32.dll open verified; section implementation next

See docs/console/read-file-evidence.json and artifacts/w-con-read-file-loader-ready.
Debugger exit0 verifies NtOpenFile success/handle20/FILE_OPENED1, optional
FSCTL refusal, then NtCreateSection access0xf000d, protection0x20,
SEC_IMAGE0x1000000, size0, filehandle20. No section created or mapped yet.
Wine source ee33b7a has retained backing acquire/read/size/release APIs;
use them for section ownership surviving the original NtClose. Next implement
section create/query/map from actual PE bytes, with no synthetic imports.
The packaging issue is fixed in our driver; both disposable disks removed.
Native read callback is compiled but guest reads are not qualified yet.
No question for John. Full W-CON remains active; core/product pins unchanged.

## Previous: initial TEB fixed; real kernel32 file request observed

Integration782989c initializes TEB.ActivationContextStackPointer to embedded
TEB+0x290, circular FrameListCache at+0x298, and StaticUnicodeString with
Buffer=TEB+0x1268,MaximumLength522,Length0. Pinned layout assertions pass.
Wine patch queue unchanged: source06a0cf4, twelve patches. No OS/SDK changes.

Before fix: NtQueryVirtualMemory succeeds; ordinary run reports restricted
status-2,PC0x20002808c,FAR0. Independent debugger confirms x8=0 and TEB+0x2c8=0
immediately before Wine's activation-stack dereference. After fix: debugger
checks embedded state, Wine returns0xc0150008 (empty-context lookup), opens
KnownDlls-relative kernel32.dll as a section and receives0xc0000034, then calls
NtOpenFile for \??\C:\windows\system32\kernel32.dll.
Actual x1 access0x80100000 (GENERIC_READ|SYNCHRONIZE),x4 share5 (READ|DELETE),
x5 options0x60 (SYNCHRONOUS_IO_NONALERT|NON_DIRECTORY_FILE),RootDirectory0.

NEXT: extend real file provider beyond directory-only opens. Package pinned
kernel32/kernelbase binaries from Build/w-con-wine-tools/dlls/<name>/aarch64-windows
into the disposable VMWORK0:windows/system32 volume, hash every injected file.
Keep real handles/native read ownership; prepare section lifetime that survives
closing original file handle. Wine loader.c:open_dll_file subsequently asks
NtFsControlFile(FSCTL_GET_OBJECT_ID), NtCreateSection(SEC_IMAGE),NtQuerySection,
then maps the image. Report unsupported filesystem controls honestly, no fake
file identities or mapped sections. Preserve actual Wine imports/loader logic.

Sessions14738/17431/56923/83508 terminal. Baseline debug and ordinary failure
are retained; final debugger_exit0 and exploratory FAIL is intentional. All
profile disks removed; no batch process live. No dispatcher/kernel change, so
prior qualified heap regression retained rather than repeated. No questions.
Evidence docs/console/activation-evidence.json; script
artifacts/inspect-activation-initialized.py. QEMU only, W-CON still active.

## Earlier: actual Wine main-image relocation complete

Wine work/w-con clean at06a0cf4, patch0012. Protocol10 NtProtectVirtualMemory
uses native protect_memory, page rounding, ULONG old protection and updates the
private/image ledger. Rollback failures poison it. No WX/guard/cache support.
Integration6572b33 copies main PE without relocation via wcon_pe_copy_image;
ntdll remains pre-relocated. This fixes the double-relocation issue below.
HOST protection/allocation regressions and PE copy tests pass; twelve-patch
replay exact. Final capture artifacts/w-con-relocation-complete-debug/
relocation-capture.json: eight protect returns0, final RX/RO/RW/RO, and slot
0x204003000 changes0x140002028 ->0x204002028, exactly one delta. debugger_exit0,
intentional exploratory FAIL; no console entry or RX console-code execution yet.

Next: continue past observed NtQueryVirtualMemory (id0x23) at build_ntdll_module.
Existing implementation should answer it; then inspect actual KnownDlls section
lookup and file-based DLL loading. Actual kernel32/kernelbase PE binaries exist
in Build/w-con-wine-tools/dlls/<name>/aarch64-windows/. Add real native file and
section semantics with exact lifetime/mapping ownership, not synthetic imports.

Session85973 terminal: faulty inspector repeats hardware breakpoint, incomplete.
Session60554 terminal: partial good relocation/restoration capture, subsequent
memory read outside readable guest root fails. No OS fix inferred. Use inspector
artifacts/inspect-relocation-complete.py: remove entry breakpoint, run to caller
return, then reinsert it; select Hg from each stop response before register reads.
Session31092 terminal: complete targeted capture above. Session64705 terminal:
PASS_COHERENT_AROS heap/query regression,rc0,zero pages. All disposable disks
removed under lock/no-consumer checks, replay worktree and temporary binaries
removed. No live batch process. Evidence docs/console/protect-evidence.json.
No questions for John. W-CON active; QEMU only, core/SDK/product pins unchanged.

## Earlier: process image metadata consumed, next Wine relocation protection

Wine work/w-con clean atf73f1a4, patch0011: image_info.[ch] snapshots a validated
ARM64 PE plus actual mapped base and serves protocol9, ProcessImageInformation37.
Pinned64-byte layout, optional ULONG, exact-size and pointer/alias checks.
Integration067dd3c supplies immutable console bytes/base; no core/SDK changes.
HOST sanitizer/layout/AROS-object checks and eleven-patch replay pass.
Session52884 terminal: actual query success and debugger copied all64 bytes.
Every field is compared against the actual console.exe in
artifacts/w-con-image-info-loader-debug/pe-field-comparison.json.

Session68900 terminal: second debugger capture dereferences the next NT call.
NtProtectVirtualMemory syscall0x50 from Wine perform_relocations (caller
0x200047308, upstream DLL address0x180047308, loader.c:2200): current process-1,
*base=0x204001000, *size=0x400, newprotection4 (PAGE_READWRITE), oldprotection
output pointer0x220010e00. Existing x4 contents are uninitialized, not a result.
Both exploration verdicts FAIL by design, debugger_exit0, disks removed under
exclusive locks after no-consumer checks. No Windows console entry has run.

IMPORTANT next lot: implement NT protect with page rounding, old-protection
copyback and actual kernel permissions for registered images/private mappings.
Use the existing protect_memory API; audit failures/rollback and metadata
consistency, WX refusal and restored RX execution. No fake success.
Wine perform_relocations itself applies the main-image relocation delta:
bootstrap WineProcess currently calls wcon_pe_materialize with actual EXE base,
which already applies it. Introduce an explicit unrelocated image-copy path for
the main image and leave relocation to Wine; retain ntdll's required pre-relocation.
Do this together before letting Wine pass NtProtectVirtualMemory, then verify a
real relocation slot after Wine's return (not just successful service replies).
Session30873 terminal: PASS_COHERENT_AROS dispatcher heap/query regression,rc0,
zero retained pages; disk removed. All batch sessions terminal, replay worktree
and temporary HOST executable removed. No questions for John.
See docs/console/image-info-evidence.json. Full W-CON remains active.

## Earlier: KnownDlls opened, next main-image information

Wine work/w-con is clean at4aa1164; patch0010 implements a real process-owned
NT directory namespace, distinct from DOS/registry handles. Provisioned root and
empty KnownDlls have explicit rights. Protocol6 marshals NtOpenDirectoryObject
and NtOpenSection; absent section names fail lookup, no mapping is fabricated.
Integration6b0ab85 provisions that namespace and performs typed teardown.

HOST sanitizer, Windows DDK layout/constant and AROS object checks pass.
Ten-patch replay reproduces the editing tree; replay worktree removed.
Session67373 terminal: debugger_exit0 with intentional exploratory FAIL.
artifacts/w-con-namespace-loader-debug/namespace-capture.json records name
\KnownDlls, returnstatus0/handle16, then NtQueryInformationProcess at0x200064a00.
The debugger disk was removed under exclusive lock with no lsof consumer.

Next observed call: syscall0x19, x0=-1 (current process), x1=37
(ProcessImageInformation), x2=0x100042b70, x3=64, x4=NULL. Return actual
SECTION_IMAGE_INFORMATION from the loaded console PE, not constant placeholder
metadata. See Wine loader.c:build_main_module, unix/process.c case
ProcessImageInformation and unix/virtual.c:virtual_fill_image_information.
KnownDlls section miss is HOST-tested; the real loader has not reached that
NtOpenSection path yet. Full DLL loading/console acceptance remain incomplete.
Session74046 terminal: PASS_COHERENT_AROS heap/query regression,rc0,zero
retained pages; disposable disk removed. No batch process remains live.
HOST temporary executable removed. Evidence: docs/console/namespace-evidence.json.
No questions for John; no M1/GPU or product pins changed.

## Earlier: actual user token and HKCU opening

Wine work/w-con is clean at4e4476c (patch0009); integration a192d3f.
Native getuid binds the process identity; pinned Wine local_user_sid mapping is
S-1-5-21-0-0-0-1000. Protocol8 serializes TOKEN_USER with a guest-relative SID.
Protocol6 NtCreateKey opens only existing provisioned keys with per-key rights.
No impersonation, privileges, ACL enforcement, registry mutation/persistence claim.

HOST sanitizers, pinned Windows layouts, AROS object checks and nine-patch replay
pass. GDB captures Wine's constructed user path at actual NtCreateKey, then
status0/handle12 at its caller return, then NtOpenDirectoryObject at0x2000651e0.
Session89530 is terminal; exploratory verdict FAIL is intentional, debugger_exit0.
Capture: artifacts/w-con-token-loader-debug/user-key-capture.json.
Its disposable disk was removed under lock after lsof found no consumer.
Full W-CON is incomplete; user-key success is not console entry or process shutdown.

Next: implement actual NT object-directory semantics for \KnownDlls (loader.c
open_known_dll_ntdir), then main-image process information and real DLL file/
section loading. Distinguish NT object directories from filesystem directory
handles. Use existing shared handle namespace; do not fabricate successful
handles or patch out Wine loader behavior. Preserve API29 frozen SDK/image.
Session9641 terminal: PASS_COHERENT_AROS heap/query regression, rc0 and zero
retained pages; disk removed by harness. Replay worktree and temporary HOST
executables removed. No live batch process. No questions for John.
See docs/console/token-evidence.json for final batch results.

## Earlier: registry values consumed, next system information

The registry-component source is7067be8cab0617e95393b1382dca690e2a1d9dcb.
Patch0007 adds object.[ch] (shared typed handles), name.[ch] (owned name fragments),
and registry.[ch] (volatile read-only profile). The dispatcher frame is224 bytes;
registry names use protocol6 with128-byte chunks, up to65534 bytes,64 pending
channels. Directory protocol4 keeps its128-byte single-packet bound.
Integration source de0b81f provisions Session Manager DWORD1 values for
SafeProcessSearchMode and SafeDllSearchMode. Actual Wine reads both, closes key8,
and advances to NtQuerySystemInformation. Directory4 remains its current directory.
GDB after independent QMP stop verifies Wine path_safe_mode=1 (initially0) and
dll_safe_mode=1: actual reply consumption, not just native success statuses.
Evidence: docs/console/registry-evidence.json.

The metadata request observed in this stage is implemented by the later lot above.
Current-user/token and registry creation, known-DLL namespace, file/section loader
services and full console/thread acceptance remain.

Session53894 terminal: two HOST sanitized/layout/AROS-object suites pass, then
loader reaches metadata call (overall exploratory FAIL). Live debugger capture
artifacts/w-con-registry-loader/registry-consumed-capture.json succeeds after
QMP stop; corresponding script/log retained, no extra guest run. Session94317
terminal: seven-patch replay identical and extended-dispatcher heap/memory/query
regression PASS_COHERENT_AROS,rc0,zero resources. Both runtime disks removed.
Replay3ee3d2b923af34495a86d4d91c11ace925f0c6a7 matches tree
6e287f8406bf052f41bd6479491e0f0d2176529a; replay worktree removed.
HOST directory tests were updated to the shared handle API and pass with real
resources. Key closure is observed natively; complete process/native-file teardown
is not proved by the held loader. Core/SDK/image untouched. No question pending.

## Earlier: real directory services, next registry request

The directory-only Wine source is515cb57b0ab173a6d07429fddca2a3db448764ec.
Patch0006 adds file.[ch], directory handles, NtOpenFile protocol4, device-volume
query protocol5 and scalar NtClose. Native provider uses DOS Lock/Examine/UnLock
on actual VMWORK0: (C:). The real loader successfully opens the root directory
and queries its volume, then calls NtOpenKey. GDB captures the Session Manager
key and CurrentDirectory.Handle=4 in Wine's replacement process parameters.
Integration source5b79829. Evidence: docs/console/directory-evidence.json.

The key is `\Registry\Machine\System\CurrentControlSet\Control\Session Manager`:
132 UTF16 bytes, versus the directory packet's128-byte bound. The later protocol6
and registry implementation above handle this request. Ordinary file data,
sections, context continuation, Windows threads and console acceptance remain.

Session76105: HOST sanitizers/layout/cross object PASS followed by exploratory
loader run reaching the unsupported registry call (overall FAIL by design).
Session78662: late live debugger attachment was closed at supervisor timeout;
no useful capture claimed. Session7241: preinstalled NtOpenKey breakpoint succeeds,
registry-open-capture.json retained. Session97207: memory/heap/query dispatcher
regression PASS_COHERENT_AROS,62.3s,rc0,zero resources. All sessions terminal.
Six patches replay to tree0f51736f175c2b8dd982385a09fe3cbbca0eb44f,
replay2307c6bf202239a3bef0ee388bf924048384d809; replay worktree removed.
All isolated disks removed, including debugger-only disk under exclusive lock
and no lsof consumers. Core/SDK/image references unchanged. HOST proves native
provider resource closure; this held loader does not yet qualify AROS NtClose
or final Wine process teardown. No user question is pending.

## Earlier: actual loader reaches current-directory open

Source b7bf3ca integrates WineProcess.c/process-payload.S and --wine-process.
The actual LdrInitializeThunk executes under coherent API29 QEMU with the real
console image at0x204000000, tracked initial parameters at0x220000000 and
run_domain_stacks(256KiB). It performs three allocation NT calls and one release,
then reaches NtOpenFile for current directory. Independent GDB breakpoint at
0x200064d40 captures OBJECT_ATTRIBUTES, Unicode name `\??\C:\`, access0x100020,
share3 and options0x21. Evidence: docs/console/process-entry-evidence.json.
This earlier capture predates the directory backend; it proves no console entry,
complete loader or Windows thread execution.

Sessions23339 (first build error),78500 (external-stack refusal),95058 (entry
capture),20368 (firmware timeout),35133 (corrected stack reaches NtOpenFile),35176
(open-file debugger capture) are terminal. All run disks removed; debugger-only
disk cleanup checked lsof and exclusive profile locks. SDK/image/core unchanged.
The stack failure was inspected before correction: custom high SP was outside
native thread bounds. Use the existing managed stack API, not a parallel stack
mapping or weakened kernel validation. One corrected-stack run stalled before
AROS, PC0x7fdf74ac; identical binaries reached Wine on retry.

Directory open and volume query are implemented in the later lot above. The
remaining ordinary-file and loader work is listed with the latest registry capture.

## Process parameter preparation (HOST component)

The parameter-component source is ddafcb6427be56833fc1ab89e9e721ff7f6fa583.
Patch0005 provides process.[ch]: size and build functions serialize normalized
Windows ARM64 parameters with explicit guest pointers, UTF-16/environment and
caller-provided real handles. HOST sanitizers, actual Wine layout assertions
and API29 SDK AROS object compilation pass: artifacts/w-con-process-params/result.json.
Five-patch replay matches tree 7b204ffc2fbda2ee2746471dadd1f368e5cc3736;
replay cb33fc233c616020e22bea0f1d57292d14961769, temporary worktree removed.
The helper is wired into the separate WineProcess bootstrap described above.
The query component also passes with patch0006, as recorded above.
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

Private wine-aros carries patches0001–0008, replayed against Wine11.0
base db11d0fe6a169c457e23d007e20404643d067aa8. Wine source worktree
../Build/w-con-wine-source, branch work/w-con, clean at
20c76e92dad68435c517ff831bd9b898543a9f11. Historical four-patch replay tree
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
