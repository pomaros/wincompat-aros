<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-CON: first Windows ARM64 execution

Status: implementation in progress. The genuine Windows ARM64 acceptance PE
passes through Wine's loader and NtContinue, writes34 bytes to its actual AROS
file, resets its position, reads identical bytes, closes the file and creates
its unnamed manual-reset event. The independent debugger then stops at the
first NtCreateThreadEx call. A subsequent [thread-start capture](thread-start-evidence.json)
observes successful suspended creation, native resume, child LdrInitializeThunk/
NtContinue and actual worker entry followed by its event wait. [File/event runtime evidence](file-runtime-evidence.json)
records actual return statuses and output bytes; it is exploratory evidence,
not full application acceptance. A subsequent [event-wait capture](wait-runtime-evidence.json) records both
workers created/resumed and one successful wait/worker return0, stopping at
ThreadAmILastThread. Both worker exits/join, stdout and shutdown are incomplete.

The coherent DOS50.88/FAT correction passes the complete memory regression and
native create/truncate/sharing/preservation checks. The file data transport is
limited to128 bytes per call. [Create contract](create-contract-evidence.json),
[file I/O contract](file-io-contract-evidence.json) and
[event transport](event-transport-evidence.json) retain separate component evidence.

The acceptance image's ARM64 machine, console subsystem and thirteen kernel32
imports are verified. Wine11.0 is pinned at
db11d0fe6a169c457e23d007e20404643d067aa8; host tools are macOS build tools.
The actual ARM64 ntdll/kernel32/kernelbase DLLs are built from that source;
[DLL build evidence](pe-dll-evidence.json) is separate from guest execution.
Earlier [bootstrap](bootstrap-evidence.json) and
[initial loader exploration](process-entry-evidence.json) describe the narrower
steps preceding the actual console transition.

The [thread and wait plan](THREAD-PLAN.md) records pinned Wine consumer
requirements and the remaining native lifecycle work; it is not qualification.

## Acceptance workload

[console.c](../../tests/w-con/console.c) is a freestanding Windows console
program using ordinary Win32 APIs, not AROS entry points. It writes and reads
back exact file bytes, creates a manual-reset event and two Windows threads,
releases both workers through the event, waits for both, checks their return
codes and independent results, closes handles, writes the unique PASS line and
calls ExitProcess(0). Every failure has a distinct nonzero exit code.

The absence of a C runtime dependency narrows initial DLL dependencies; it does
not replace Wine's kernel32/kernelbase/ntdll implementations with test stubs.
The [import definition](../../tests/w-con/kernel32.def) builds an import library
only. It supplies no implementation of any Windows function.

Build with:

```sh
python3 tools/build-wcon-probe.py --wine ../references/wine-wincompat --out artifacts/w-con-pe-build-fresh
```

The tool binds pinned clean Wine headers, compiler/linker hashes and dependency
hashes to a PE_BUILD_PASS_NOT_EXECUTED receipt. Its timestamp is deterministic.
Actual runtime acceptance also needs the unique guest output, native process
exit, file bytes, joined Windows threads, service shutdown and zero ownership
counters under the source-bound QEMU supervisor.

## Implementation order

1. Build the genuine upstream Wine ARM64 PE DLLs and host tools from the pin;
   inventory dependencies/imports and their platform bridge before patching.
2. Design the AROS loader/ntdll boundary against W-MEM. Reuse Wine PE loading
   and Windows library behavior, while providing real AROS mappings, native
   services and Wine-specific thread/process initialization.
3. Implement the initial host backend and the NT services required by those
   DLLs, including file/handle and synchronization behavior. Unsupported calls
   must fail explicitly, never fake successful state changes.
4. Run the acceptance PE through that Wine backend in coherent AROS/QEMU,
   inspect failures with the independent debugger and preserve a targeted
   W-MEM regression. Integrate only qualified production changes.

## Concrete adapter issues identified

- W-MEM's entry x18 points to a private TLS page, not a Wine Windows TEB.
  Wine ARM64 thread startup installs its TEB in x18 and uses TEB-private syscall
  data. Actual structure size, stack setup and dispatcher transitions must be
  accommodated explicitly; do not equate the existing TLS page with a TEB.
- The probe's PE preferred image base is0x140000000, outside W-MEM's dynamic
  reservation window. The loader needs valid relocation/address placement or
  an appropriate generic mapping extension; a successful reserve cannot be
  fabricated. The PE import table also needs real module resolution.
- W-MEM native services copy at most256 bytes per request and memory admission
  is controller-owned. Loader population, larger file/server messages and
  thread creation require an explicit owned transport and lifetime protocol.
- Wine's Unix host implementation depends on process, signal and server
  semantics that AROS does not currently provide identically. Original
  independent adapters belong here; Wine-derived backend changes belong in
  the private wine-aros patch queue, not in APL core files.

The qualified W-MEM production cohort is ab1924adc2e with final probeb6cdf4c32eb;
see [its contract](../memory/W-CON-CONTRACT.md) and
[final receipt](../memory/final-runtime-evidence.json). Keep its frozen SDK,
image and product pins unchanged during initial development. Translation,
graphics, Battle.net and Diablo IV are later milestones.

## Bootstrap image loader

Original independent code in src/pe/image.c validates PE32+ ARM64 inputs,
materializes sections with zero-filled virtual tails, applies DIR64 base
relocations and resolves named exports while identifying forwarders. It only
prepares bytes; it neither executes instructions nor implements Windows APIs.
Mapped storage stays private/writable until all fixups and final permissions
succeed. The source image stays immutable; relocation metadata is read from it
so a fixup cannot overwrite later relocation instructions.

The HOST sanitizer fixture covers malformed images and the actual four PE
inputs. The same loader compiles to an AROS AArch64 object using the retained
SDK. [Evidence](loader-evidence.json) is explicitly component/compile-only.
Wine's DLLs use64KiB file/section alignment; the executable uses4KiB sections.
The acceptance executable carries a real relocated data pointer, so ignoring
its relocation table cannot silently satisfy the eventual file-content test.

Named export lookup finds ntdll's dispatcher pointers and initialization
entries. Wine's CreateFileW is an import thunk, while CtrlRoutine is a forwarded
export; these are different cases. Eager imports and forwarded-name recursion are implemented with an unpublished
fixup plan; the entire graph must resolve before any IAT byte is written.
[Import evidence](import-evidence.json) records1,362 bindings across the actual
four-module graph, plus ordinal/forwarder-cycle and no-partial-write controls.
Delay imports need runtime support separately.

The source audit confirms that Wine's ARM64 NT thunk passes the syscall number
in x8 and the original return address in x9 to its indirect dispatcher. AROS
must supply a restricted dispatcher, not jump to Wine's Unix native code under
the isolated root. The original Wine loader_init initializes heaps, process
parameters, DLL dependencies and thread entry; bypassing that initialization
would not establish W-CON.

## Guest bootstrap qualification

[The ntdll runtime receipt](ntdll-runtime-evidence.json) qualifies actual Wine
PE code execution in coherent AROS/QEMU: source/SDK/image ab1924adc2e, two guest
CPUs, supervisor PASS/no failures in62.3 seconds, native rc=0 and zero retained
pages. The native controller loads the PE at0x200000000, transfers it through
13,568 copied256-byte requests, publishes section permissions and sends the
relocated RtlCompareMemory export address in one final reply. The isolated
payload calls that DLL function twice and checks results16 and7. It exits;
the controller joins it and closes the domain with every ownership counter zero.

The first runtime failed a native assertion requesting a bulk snapshot from
an open managed domain. An independent debugger captured status0, value16,
13,569 completed replies, drained1 and snapshot_valid0. The corrected test
uses the ordinary return status/value and exact reply count. Production OS
code was unchanged. An intervening firmware watchdog reset occurred before
AROS during a debugger attempt; it is retained separately and not claimed fixed.

This is a DLL diagnostic, not Windows process initialization or completion of
W-CON. No console EXE entry, file API or Windows thread has executed. Next wire
ntdll's real initialization path to the AROS NT backend: TEB/PEB and process
parameters, guest dispatcher, owned native services, module admission and
synchronization. Wine's shared-user-data address0x7ffe0000 is also outside the
current W-MEM dynamic window and requires explicit mapping support. Do not
fake reserve success or replace the acceptance workload with the DLL test.

## NT dispatcher transport

[Dispatcher evidence](dispatch-runtime-evidence.json) qualifies sixteen calls
through the real Wine NtYieldExecution PE thunk into the AROS service controller,
which yields via KrnSwitch. A diagnostic unknown-number thunk receives
STATUS_INVALID_SYSTEM_SERVICE. The caller checks SP, x18 and the two-return-address
convention; the native controller checks17 NT replies, joins the caller, closes
the domain and requires zero retained resources. The existing pure-function
checks also execute. The `abi=1` marker is not an exhaustive register audit.

The LGPL Wine patch lives in wine-aros, exported from commit2ae00e74b5f. Clean
replay yields the same source tree and compiles as AROS assembly. The integration
flag is --wine-dispatcher pointing to dlls/ntdll/aros/dispatch_arm64.S in the
patched worktree. The driver hashes that input alongside the immutable PE DLL.

The first attempt sent a packet from the fixed thread stack. Independent
inspection captured a rejected submission and normal failure return; those
stacks are outside the owned service-buffer regions. The dispatcher instead
uses a per-thread dynamic mailbox referenced by Wine's private TEB frame pointer
at0x378. The diagnostic commits four zeroed TEB pages and a mailbox page, but
initializes only that private field. This is not complete Windows thread setup.
The controller detects premature caller exit instead of spinning indefinitely.

No production core change was required. Full process initialization, pointers
and stack-argument marshaling, virtual memory, files, handles, Windows threads
and waits remain necessary for the acceptance console. The original W-CON
criteria are unchanged.


## Low-address prerequisite

Wine's SharedUserData mapping requires a fixed low address. The generic core
candidate adds [64KiB,4GiB) beside [8GiB,16GiB), with reservations confined to
one window. Null addresses, the entire bootstrap/thread region and the code
window remain excluded. Channel data uses an exact reservation rather than
first-fit in the expanded arena. API29 identifies the additional capability.
[Qualified evidence](low-address-evidence.json) covers two isolated domains at
0x7ffe0000, zero/recommit, guard handling, foreign refusals, kernel code/data
exclusions and the complete W-MEM regression. Private roots remove inherited
privileged leaves only outside the retained transition ranges; the trusted root
is unchanged. The kernel image and retained boot stack allocation remain
excluded, and unsupported block descriptors are not split. The same coherent
SDK also passes the real Wine heap diagnostic. The earlier failing cohort and
its independent debugger finding are retained in that evidence record.
This adds mapping capability; populating KUSER_SHARED_DATA and initializing the
Wine process remain separate backend work.


The Wine-specific reservation ledger is prepared in patch0002 of wine-aros:
[native VM design](https://github.com/pomaros/wine-aros/blob/main/docs/AROS-VIRTUAL.md).
Its HOST fixture and AROS object compile cover bookkeeping/failure ownership,
not guest mappings or NT calls. Protocol2 pointer marshaling and native controller binding are qualified by
the separate [NT VM runtime evidence](virtual-runtime-evidence.json): four
actual DLL calls allocate8192 bytes, decommit, recommit with checked zeros on
both pages, and release, using base/size parameters on the guest stack. Sixteen
NT yields, unknown-service refusal and zero-resource teardown also pass. The [Wine heap diagnostic](heap-runtime-evidence.json) additionally executes
RtlCreateHeap, a zeroed512-byte RtlAllocateHeap allocation, writes that allocation
and frees it with RtlFreeHeap. Three further NT allocations provide the process
heap and bins; controller cleanup releases those reservations after join.
Minimal TEB/PEB fields and a disabled-debug-options terminator are initialized,
with offsets checked against pinned Wine headers. Full process startup is not
executed. Arbitrary invalid guest
pointer exceptions are not converted to NTSTATUS by this dispatcher.

## Loader memory information

The [query runtime](query-runtime-evidence.json) executes NtQueryVirtualMemory
from the actual ntdll PE. It checks the registered ntdll image's allocation base,
MEM_IMAGE type and executable section protection, then the heap's allocation
base, MEM_PRIVATE type and writable protection. Results are copied into a guest
stack buffer; the optional result length is exercised both present and null.
The same run retains heap creation/free, seven NT memory calls and complete
teardown. It does not initialize Wine's full loader or run the console PE.

## Process-loader exploration

`--wine-process artifacts/w-con-pe-relocatable/console.exe` selects a separate
bootstrap using WineProcess.c and process-payload.S. Supply the coherent API29
cohort, ntdll, dispatcher, virtual backend and `--wine-heap` for pinned structure
checks. This mode excludes `--wine-query`; it does not execute the heap diagnostic
sequence. Wine owns heap creation through its actual LdrInitializeThunk.

The controller streams pre-relocated ntdll, the unrelocated console PE and initial parameters
through copied256-byte service replies. It publishes both images, registers
memory-query metadata, and starts Wine with a TEB/PEB and ARM64 CONTEXT matching
the pinned headers. Parameters are owned by the NT VM ledger so Wine can release
the initial block. The initial thread uses run_domain_stacks with256KiB;
arbitrary replacement SP values are outside the native registered stack contract.

Only implemented allocation/free/query, directory/close and registry-profile
and Wine metadata services are dispatched. An unsupported
NT call is held for debugger inspection, within the external supervisor deadline.
The expected acceptance marker is intentionally unavailable: exploratory startup
must not receive PASS_COHERENT_AROS from an intermediate loader call. Debugger
captures and failed harness receipts establish observations, not full acceptance.
Standard-stream handles, Windows stdout, shared user data/time, ordinary file
data/section services,
NtContinue, thread synchronization and complete loader startup need integration.

The [directory backend exploration](directory-evidence.json) extends this path
through real AROS directory open and volume query. The provider uses the existing
DOS implementation; NT names and handles live in the Wine backend. A debugger
capture confirms the current-directory handle in Wine's copied parameters and
its next NtOpenKey request. Registry, ordinary file data/sections and complete
loader/thread/console acceptance are not supplied by directory support.

The [registry profile exploration](registry-evidence.json) consumes the complete
Session Manager name across copied fragments, reads its actual configured DWORD
values and closes the key through the common handle table. The debugger verifies
Wine's path-search mode after the read. This advances to system-information
initialization; it does not supply a full persistent registry or Windows console
acceptance. Names are copied under admitted service-channel ownership.

The [system metadata exploration](system-evidence.json) supplies the actual
Wine/backend version and AROS uname identity through the NT output boundary.
The debugger reads the four strings in Wine's own buffer and observes its next
TokenUser query. The [user identity exploration](token-evidence.json) verifies that Wine builds
the expected SID path, opens the provisioned user key successfully (handle12),
and reaches NtOpenDirectoryObject. Absent-key creation, later loader services
and console acceptance are separate work.

The [NT namespace exploration](namespace-evidence.json) provisions a real empty
KnownDlls object directory, distinct from DOS directory handles. GDB verifies
its name, successful return and handle16 in Wine, followed by the actual
ProcessImageInformation query. Named sections and file-based DLL loading remain
separate work; the empty namespace does not imply that DLLs are loaded.

The [process image information exploration](image-info-evidence.json) returns
64-byte metadata from the actual PE. GDB verifies successful copyback and every
field is compared with the source file. Wine then enters perform_relocations.

The [protection/relocation backend](protect-evidence.json) delegates real page
changes to the native domain and copies rounded base/size plus old protection.
Wine makes four console sections writable, applies their relocation delta and
restores original permissions. The bootstrap uses explicit unrelocated image
copying for the main PE; ntdll retains bootstrap relocation. The relocation
pointer is checked before and after Wine's operations, preventing a double delta
from being mistaken for successful loading. This does not yet execute the
console entry or load its kernel32 imports.

## Initial-thread activation state

The process bootstrap initializes the TEB's embedded activation-context stack,
its pointer and circular empty frame cache before entering Wine. The embedded
Unicode scratch descriptor points to its own522-byte buffer with zero length.
All offsets/sizes are compile-checked against pinned Wine headers; no native
pointer is exposed to the guest. This supplies required thread state without
replacing Wine's activation lookup or inventing a redirection result.

[Debugger evidence](activation-evidence.json) shows the earlier null-pointer
fault at Wine RtlFindActivationContextSectionString, then correct embedded state
and the function's own STATUS_SXS_KEY_NOT_FOUND result. Wine proceeds through
KnownDlls section lookup (actual absent-name result) to NtOpenFile for
C:\windows\system32\kernel32.dll. Opening/mapping that file, full manifest
handling and Windows thread creation remain separate work.

## Read-only DLL backing

The native file provider opens existing DLLs on the isolated VMWORK0: volume.
Wine file objects retain native backing independently of the public handle,
so section ownership can outlive NtClose. The provider bounds DOS reads to
signed 32-bit offsets and refuses unsupported shapes. File object-ID requests
return NOT_SUPPORTED; Wine proceeds to its section creation path.
[Read-file evidence](read-file-evidence.json) confirms the actual kernel32.dll
open and subsequent NtCreateSection request, not DLL mapping or file reads in
the guest. HOST tests cover data reads and retained-reference lifetime.

## Image section objects

The process provider validates the actual file snapshot with the PE parser.
Wine section objects own that snapshot and a retained file reference; section
metadata is derived from those bytes. Creation admits anonymous read-only
SEC_IMAGE sections up to64 MiB; unsupported shapes fail explicitly. Protocol11
copies MaximumSize in the guest and returns a typed section handle. Query copies
SECTION_IMAGE_INFORMATION and an optional64-bit SIZE_T return length.
[Section evidence](section-evidence.json) verifies successful creation/query,
metadata against the raw DLL, original file-handle close and Wine's subsequent
NtMapViewOfSection call. This does not establish a mapped DLL or console entry.

## Private DLL image mapping

The native provider prepares an independent unrelocated PE image with its page
permissions in a dedicated region starting at0x240000000. Each image is bounded
to64 MiB; addresses increase without recycling below0x300000000. Protocol12
transfers consecutive224-byte chunks inside the guest root and publishes final
permissions before NtMapViewOfSection returns. MEM_IMAGE metadata belongs to
the VM ledger. View storage survives section-handle close; release retires native
mapping and metadata. Failed release retains ownership for retry.

[View evidence](view-evidence.json) verifies the actual kernel32 map return,
full copied headers, samples of all twelve sections, preserved x18. Wine next requests NtAreMappedFilesTheSame before relocating
this DLL. The native unmap and failure paths have HOST-provider tests only;
this observation does not establish DLL initialization or console entry.

## Image identity and DLL relocation

The mapped-file comparison uses VM metadata to distinguish missing addresses,
private allocations, a single view, bootstrap system images and native file
backing. Views retain section/file references until native mapping retirement.
The native file provider compares DOS locks, not names or file contents.
Wine's own loader applies DLL relocations through NtProtectVirtualMemory after
its duplicate-image checks. System-image comparison evidence does not qualify
DOS-to-DOS identity, nor does successful relocation prove DLL initialization.

[Identity evidence](identity-evidence.json) confirms system-image inequality,
24 successful kernel32 protection calls and one exact DIR64 relocation, then
actual DOS inequality against mapped kernelbase and entry into NLS initialization.
Positive native alias identity and complete process acceptance remain separate.

## NLS initialization

The initial process profile uses system/user LCID0x0409 (en-US). The native
provider reads pinned locale.nls, l_intl.nls, c_1252.nls and c_437.nls from the
isolated volume. Staged transfer publishes read-only MEM_MAPPED views; the VM
ledger refuses executable or writable upgrades. Wine locale_init consumes the
actual tables and fills its PEB pointers and codepage state. Other NLS section
types and broader locale/UI-language configuration are separate work.

[NLS evidence](nls-evidence.json) verifies the four actual file mappings, samples
at beginning/middle/end, page padding, LCID and Wine-installed PEB table pointers
after locale_init returns, plus its NlsAnsiCodePage1252 value. This is actual Wine
consumption, not complete process initialization or console acceptance.

The [thread-exit query capture](thread-query-evidence.json) observes a successful
last-thread query and arrival at real NtTerminateThread. Actual termination,
join and process cleanup are separate, incomplete acceptance requirements.

The [native thread-exit capture](thread-exit-evidence.json) observes both worker
self-termination calls and successful parent WaitAll with values100/101. Registry
readiness follows native join. Windows exit-code queries, stdout and process
shutdown remain separate, incomplete acceptance requirements.

The [basic-thread capture](thread-basic-evidence.json) verifies both exit codes0
and arrival at the exact68-byte PASS write request. Stdout is not yet bound;
message delivery and process cleanup are not claimed.

The [stdout capture](output-evidence.json) observes a real inherited output
handle, successful68-byte write and arrival at process shutdown. The launcher
independently rereads redirected stdout after return; that step and domain
cleanup are not yet runtime-qualified.
