<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Roadmap

Status is tracked here; architecture lives in the [plan](PLAN.md).
All runtime milestones require exact source/SDK/binary identities and a bounded
machine-readable PASS/FAIL/BLOCKED result. HOST tests, cross-compilation,
VM/QEMU runs and native hardware runs are distinct evidence classes.
Milestone IDs are stable descriptive codes, not sequence numbers. Row order is
for reading; the dependency column determines execution order. Add or reorder
milestones without renaming existing IDs. Historical artifact directories and
recorded receipt text retain their original names and identities.

| ID | Outcome | Depends on | Acceptance | Status |
|---|---|---|---|---|
| W-STR | Private project setup | — | Plan and roadmap committed, private remotes verified, references cloned and pinned, ownership documented | PASS — bootstrap only; see journal |
| W-AUD | Host capability and Wine dependency audit | W-STR | Every required facility maps to an implementation, missing capability or tested refusal; core/SDK cohort selected; same-address and service-bridge experiment specified | PASS — bounded host audit and W-ISO specification; [evidence](w1/README.md) |
| W-SVC | Trusted AROS service path | W-AUD | Two native client tasks, actual coordinator and worker, exact replies, cancellation before/during work, stale-token refusal, continued heartbeat and drained/joined teardown in a supervised VM | PASS — 200 replies, four cancellations, four distinct tasks, parent-observed exit 0; [acceptance](w2/GOAL-ACCEPTANCE.md) |
| W-BUF | Owned buffer access boundary | W-SVC | Actual generic copy/admission code validates domain ownership, bounds, permissions and lifetime; valid copies and deterministic rejection/no-late-write cases pass sanitized HOST and real-MMU QEMU checks | PASS — nine HOST and seven real-MMU negative controls; [evidence](buffers/README.md) |
| W-ISO | Isolated execution and service bridge proof | W-BUF | Two processes map different bytes at the same VA; isolation, invalid-pointer rejection, callback/reentry, cleanup and native-process coexistence pass in generic AArch64 runtime | PASS — [coherent two-CPU AROS evidence](isolation/coherent-smp-evidence.json), [acceptance](isolation/ACCEPTANCE.md), [P0–P8 audit](isolation/EXPERIMENT-AUDIT.md); 33 semantic controls, no Wine execution |
| W-MEM | Memory, faults and thread substrate | W-ISO | Reserve/commit/decommit, private/shared mappings, guards, resumable faults, TLS/x18, thread contexts, waits and teardown pass with negative controls and SMP coverage | DONE — [final coherent API28 runtime](memory/final-runtime-evidence.json), [requirement audit](memory/ACCEPTANCE-AUDIT.md) and [W-CON contract](memory/W-CON-CONTRACT.md); two domains/four threads, complete context checks, executable rewrite/revisit and zero-resource close under held work; QEMU only, no Wine PE |
| W-CON | Minimal ARM64 Wine console | W-MEM | Pinned build loads an ARM64 PE, writes/reads a file, runs and joins two threads, returns checked output/exit status; Wine server exits without leaks | PASS — [coherent runtime](console/runtime-evidence.json) and [requirement audit](console/ACCEPTANCE-AUDIT.md): unchanged Windows ARM64 PE, file roundtrip, two joined workers with checked results/exits, independent stdout reread, exit0 and zero domain resources; QEMU only |
| W-TLS | Process TLS and GUI DLL lifecycle | W-CON | Ordinary/expansion TLS cleared in three real Windows threads; CPU state preserved; Win32u load/export/query/unload and W-CON pass with drained ownership | PASS — [coherent AROS/QEMU evidence](desktop/tls-evidence.json):73 clears, highest expansion index, scalar padding/SIMD/FP/NZCV checks and zero residual resources; queued lock/fault stress separate |
| W-USER | Shared Windows identities and foreign-window routing | W-SVC, W-TLS | Unique process/thread identities, canonical HWND generations, correct foreign metadata and copied message delivery/cancellation pass; cross-instance clipboard retains real ownership with zero residual resources | IN PROGRESS — [identity/routing contract](desktop/USER-IDENTITY.md); [distinct process PIDs, correct client USER metadata and pair/ARM64-TLS/x64 regressions pass](desktop/process-identity-evidence.json); [global TIDs and paired-editor regression pass](desktop/thread-identity-evidence.json); [canonical registry primitive](desktop/USER-IDENTITY.md#canonical-registry-primitive) passes HOST/AROS compilation; [resident service binding and zero-live Native QEMU gate pass](desktop/resident-user-evidence.json); [Wine allocation/publication and W-CON regression pass](desktop/shared-user-allocation-evidence.json); canonical paired HWNDs pass; [Native current-owner alias resolution](desktop/user-resolution-evidence.json) passes QEMU; [actual paired Windows foreign identity/stale refusal](desktop/foreign-user-query-evidence.json) pass; [Native copied-message broker](desktop/sent-message-evidence.json) passes HOST/AROS/QEMU; [copied scalar adapter, owned sent-queue ordering, full queue replay and live-provider W-CON/TLS regression](desktop/sent-adapter-evidence.json) pass their separate gates; actual paired Windows scalar send/full64 reply and stale-HWND refusal pass with survivor and zero sent resources; [trusted queue activity/responsive abort-if-hung](desktop/queue-activity-evidence.json) and [actual foreign EDIT clipboard transfer/owner notification](desktop/clipboard-owner-evidence.json) pass; blocked receiver, full foreign attributes and combined coherent acceptance pending |
| W-GUI | ARM64 desktop integration | W-TLS, W-CLP, W-USER | Native window, input/focus, resize, clipboard and clean close pass; targeted Wine tests have a recorded result inventory | QUALIFIED FIRST APPLICATION PROFILE — [requirement audit](desktop/FINAL-QUALIFICATION.md), [coherent GUI/console/Native profiles](desktop/coherent-runtime-evidence.json), [executed selected Wine assertions](desktop/wine-subset-evidence.json). Native topmost/sibling ordering and broader capture remain separate |
| W-SRF | Wine software window surfaces | W-TLS | Genuine GDI pixels copied into native windows; checked dirty updates, clipping, resize/exposure and zero-resource teardown | IN PROGRESS — [owned surfaces](desktop/SOFTWARE-SURFACES.md), [Windows transport/rundown](desktop/surface-evidence.json) and [real EDIT text with153600 matching pixels](desktop/editor-pixel-evidence.json); [dialogue uncover snapshot](desktop/dialogue-evidence.json) matches; [three keyboard-driven resize cases and sampled exposure](desktop/resize-evidence.json) pass; border dragging and broader overlap cases pending |
| W-INP | Native hardware input and focus | W-TLS | Real QEMU keyboard/mouse events wake Wine, target the correct window/control and update focus/capture/key state with clean event/port teardown | IN PROGRESS — [input ownership](desktop/INPUT-OWNERSHIP.md), [foreground source audit](desktop/foreground-source-audit.json), [foreground provider evidence](desktop/foreground-evidence.json), [keyboard state services](desktop/keyboard-state-evidence.json), [legacy hardware keyboard queue](desktop/hardware-keyboard-evidence.json); [focus/active server state qualified](desktop/focus-evidence.json); [real Intuition source/driver wake qualified](desktop/native-event-evidence.json); [first physical A reaches EDIT through genuine Wine messages](desktop/native-keyboard-consumer-evidence.json); [physical key plus clean GUI lifecycle](desktop/editor-lifecycle-evidence.json) pass in a component diagnostic; [mouse server ownership and W-CON regression](desktop/mouse-hardware-evidence.json) pass; [real Native mouse reaches EDIT with matching pixels and clean close](desktop/native-pointer-evidence.json); [Native focus loss/return](desktop/native-focus-evidence.json) passes including composite dialogue/document/clipboard; cross-instance focus/capture and broader interaction pending |
| W-CLP | Shared Windows clipboard | W-TLS, W-USER | Real EDIT Unicode copy/paste, shared contents across instances, Native integration, version/cache invalidation and owned lock/transfer cleanup pass | IN PROGRESS — [Native shared clipboard/device substrate](desktop/native-clipboard-evidence.json) passes with four independent clients; [Wine request/provider audit](desktop/clipboard-source-audit.json); [actual selected EDIT Ctrl+C reaches unsupported open_clipboard207](desktop/clipboard-boundary-evidence.json), [Native resident library shared state/lifetime](desktop/clipboard-service-evidence.json) passes QEMU; [Wine wire adapter against Native provider](desktop/clipboard-protocol-evidence.json) passes; [actual Windows EDIT copy/delete/paste and normal rundown pass](desktop/clipboard-copy-paste-evidence.json); [Native Unicode/legacy device conversion](desktop/clipboard-text-evidence.json) passes; [posted-read cancellation](desktop/clipboard-cancellation-evidence.json) passes an isolated generic-device gate; [asynchronous worker/two-reader cancellation](desktop/clipboard-worker-evidence.json) and [actual Windows-to-Native unit0 publication](desktop/clipboard-native-publication-evidence.json) pass; [conditional Native import and Wine origin guard](desktop/clipboard-import-evidence.json) pass component gates; [copied request inspection](desktop/clipboard-refresh-inspection-evidence.json) passes HOST/AROS compilation and105-patch replay; [asynchronous refresh coordinator](desktop/clipboard-refresh-evidence.json) passes actual EDIT/outbound and W-CON regressions; [independent Native-to-EDIT replacement](desktop/clipboard-inbound-evidence.json) passes actual Windows Ctrl+V, cache invalidation and clean teardown; concurrent Windows-instance arbitration pending ; [actual paired EDIT transfer, canonical new owner and old-owner notification pass](desktop/clipboard-owner-evidence.json); bidirectional paste after ownership transfer also passes; combined coherent acceptance remains separate |
| W-DOC | Windows document workflow | W-GUI, W-INP | Real file open, physical EDIT modification, save, clear/reload and independent Native byte reread after clean exit pass | PASS — [actual ARM64 document gate](desktop/document-evidence.json); fixed small UTF-16LE fixture, broader file UX separate |
| W-FOC | Native focus transitions | W-INP | Physical focus loss to a Native window clears Windows focus/active/foreground; return restores exact handles/text with clean teardown | PASS — [actual focus and composite dialogue/document/clipboard regression](desktop/native-focus-evidence.json); one Windows process, cross-instance focus/capture separate |
| W-PAIR | Concurrent Windows instances | W-DOC, W-INP, W-FOC | Two actual Windows instances, distinct documents, physical focus changes and continued editing after peer close pass with clean teardown | IN PROGRESS — [session-qualified launch/document paths](desktop/session-evidence.json) pass one-instance QEMU; [pair acceptance and focus boundaries](desktop/PAIR.md); [actual pair baseline fails at unscoped kernel work routing](desktop/pair-routing-evidence.json); API32 kernel passes actual W-CON; [two-editor observer, document independence and survivor checks pass](desktop/pair-evidence.json), strict supervisor DIAGNOSTIC_PASS (component delta); [cross-instance paste diagnostic fails](desktop/clipboard-pair-evidence.json), exact source readback passes; ownership/routing work remains |
| W-APP | Interactive ARM64 document application | W-GUI, W-SRF, W-INP, W-DOC, W-PAIR | Main window and secondary dialogue, overlap/repaint, edit/open/save/reread, clipboard and two independent concurrent instances pass with clean teardown | QUALIFIED SIMPLE EXECUTABLE — [combined requirement audit and replay](desktop/FINAL-QUALIFICATION.md); instrumented workload as clarified by John, not a general-purpose editor |
| W-XLT | First translated Windows x64 console | W-CON and translator audit | Pinned translator executes a genuine x64 PE through Wine on AROS/QEMU; checked output, file roundtrip and clean exit | ACCEPTED diagnostic — [actual pinned Windows x64 console](desktop/X64-ACCEPTANCE.md): exact66-byte stdout, independent Native32-byte file reread, two synchronized/joined workers, exit0 and zero residual resources; terminal supervisor PASS. Coherent distribution and full W-CPU remain separate |
| W-EXC | Windows exception delivery | W-CON | A hardware access violation and a breakpoint in a real Windows program reach its vectored handler through the genuine ntdll dispatcher and continue; kernel refusals, HOST mutations and the restricted regression pass | PASS ARM64 and x64 diagnostic — [evidence](desktop/exception-evidence.json): API33 kernel delivery, Wine patches 0121–0123 (dispatch, ARM64EC emulator re-entry, NtRaiseException), av=1 brk=1 consoles on ARM64 and x64/Box64EC, W-CON/TLS and W-XLT regressions on the same kernel; 123-patch queue replays to the development tree
| W-CPU | x64 CPU translation | W-XLT, W-EXC | Select and port translator; x64 PE exceptions, atomics, SIMD, JIT invalidation, callbacks and multithreaded execution pass | CORE PASS diagnostic — [evidence](desktop/cpu-evidence.json): one x64 program through patched Box64EC passes exceptions, four-thread atomics incl. 16-byte CAS, W^X JIT rewrite, ntdll callback, all 13 advertised SIMD/bit groups (0x1fff), 64-bit rotates, per-thread vector state, x87 under the default control word and 100000 TSO message-passing rounds with ten joined threads. Fixed on the way: Box64 LLP64 widths (box64-aros 0001), thread alert waits (Wine 0125), x87 control word after exceptions (Wine 0126), ARM64 processor features (Wine 0124), NtFlushInstructionCache. Dynarec, AVX-512, 80-bit x87 and further litmus shapes remain. JIT translator: unmodified FEX ARM64EC runs the x64 console and the full workload (mask 1fff, ten threads) to a clean exit with output identical to Box64EC on restricted API 34 ([FEX evidence](desktop/fex-evidence.json), [JIT evidence](desktop/jit-evidence.json)); QEMU only |
| W-UNX | Wine host helper services | W-CPU | Typed, bounded native-helper admission, real crypto/certificate operations and clean lifetime; unavailable services fail explicitly | IN PROGRESS: debugger captures MemoryWineUnixWow64Funcs requests from bcrypt/crypt32; typed [certificate transfer](desktop/CERTIFICATES.md) passes actual x86/QEMU with118 roots, exact independent disk reread, module revocation and unchanged-PE negative control; actual installer passes crypto/Winsock attachment and its [CRT startup defect is diagnosed and corrected](desktop/bnet-startup-diagnosis.json). Public crypto operations, other helpers and native hardware pending |
| W-NET | Windows networking and encrypted transport | W-UNX | Actual Winsock DNS/TCP and HTTPS with certificate/hostname checks and rejected invalid peers; asynchronous I/O and cleanup pass | IN PROGRESS: [native BSP-only AROSTCP/DHCP/DNS](desktop/network-native-evidence.json) passes on two-CPU QEMU using maintained probes. Actual [Windows x86 Winsock IPv4 resolver](desktop/winsock-dns-evidence.json) passes gethostname/getaddrinfo/gethostbyname/numeric lookup and cleanup; AFD sockets and Schannel encrypted transport require implementation; W-CON/TLS tests thread-local storage and supplies no HTTPS evidence |
| W-OBJ | Shared NT object identity and synchronization | W-SVC, W-TLS | Common typed namespace for events/mutants, cross-type collision, cross-process open/wake/close and retired identity checks pass through the native broker | IN PROGRESS: [controller-local Windows x86 named events](desktop/named-events-evidence.json) pass actual QEMU missing/open/create, fragmented names, Local alias, OPENIF, rights, reset, waits and clean rundown. Shared broker, cross-process identity and event/mutant cross-type coalescing pending |
| W-WOW | WoW64 and Battle.net prerequisites | W-CPU, W-OBJ | 32-bit probe and mixed-bitness process tree pass; launcher dependencies, TLS/certificates, fonts, DNS/HTTPS and child lifetime qualified | IN PROGRESS: [official installer dependency record](desktop/bnet-installer-evidence.json) confirms I386/PE32; [unmodified FEX WoW64 module builds](desktop/fex-wow64-build-evidence.json); [WoW64 groundwork](desktop/wow64-groundwork-evidence.json): PE32/metadata/VM/view HOST controls and full153-patch replay pass; a minimal genuine Windows x86 program completes through unmodified FEX under QEMU, with34 stdout bytes independently verified, exit0 and zero retained pages after debugger-led NLS/stack corrections. Public IPv4 resolver and named-event probes also pass; installer advances beyond a corrected CRT inheritance failure. [two real x86 workers now synchronize and join with clean file/output/resource checks](desktop/wow64-thread-evidence.json); mixed-bitness process trees, TCP/HTTPS, browser UI and native hardware require qualification |
| W-GFX | Vulkan / Direct3D integration | W-GUI, W-CPU | Required Vulkan features audited; DXVK and D3D12/vkd3d microtests render checked results, synchronize and tear down without leaks | IN PROGRESS — [design](desktop/GRAPHICS.md); [native AROS Vulkan](desktop/gfx-native-evidence.json): lavapipe behind vulkan.hidd renders an exact triangle, shows it in an Intuition window, synchronizes and returns every byte, QEMU; [Windows D3D12](desktop/gfx-windows-evidence.json), ARM64 and x64 under FEX: exact pixels, presented in an AROS window by Wine's Vulkan driver, leak-free close, ARM64, Box64EC and FEX regressions green in one lot, QEMU; [upstream-sync cohort](desktop/gfx-sync-evidence.json) passes at fed9e79be2, including native lavapipe/Venus, ARM64/FEX x64 windows and negative pixel control; [main integration](desktop/gfx-main-evidence.json) passes at be6ff43dc6 with 14 positive gates, exact ARM64/x64 framebuffer captures, DOS64 consumer checks and the failing negative control; core main is pushed. DXVK D3D11 microtest and hardware pending |
| W-BNET | Battle.net workflow | W-WOW, W-GFX, W-UNX, W-NET | Versioned self-contained profile provisions checked dependencies; user-authorized sign-in, installer/update/import, launch handoff and clean restart pass with redacted diagnostics | IN PROGRESS: official I386 installer starts through real Wine/FEX; DLL/helper and CRT startup boundaries are resolved in diagnostics, named events and [window/thread timers](desktop/window-timer-evidence.json) qualify in public x86 probes; the installer creates real workers and prepares a real WM_TIMER dispatch; [explicit32/64-bit ntdll diagnostic marshalling](desktop/wow64-debug-write-evidence.json) passes, revealing an earlier installer null-execute fault; its missing [WoW64 ANSI module-conversion scratch buffer](desktop/wow64-ansi-module-evidence.json) is corrected with an unchanged-PE negative control, while the actual installer rerun remains separate; [real-font GDI x86 probe](desktop/wow64-gdi-font-evidence.json) passes native directory/64-bit metadata transport and Unicode text metrics; [Windows folder profile](desktop/windows-folder-profile-evidence.json) and [NULL/empty registry classes](desktop/empty-registry-class-evidence.json) qualify separately; [process hard-error mode](desktop/process-error-mode-evidence.json) passes both architectures after independent installer input capture; [real directory creation](desktop/directory-create-evidence.json) passes both architectures and the actual installer creates its cache directories; ProgramData/Battle.net security descriptors and browser/HTTPS remain; [installed-client bypass](desktop/bnet-installed-client-diagnosis.json) reaches real application-directory discovery, and [public FindFirstFile](desktop/find-first-evidence.json) now passes under x86/FEX; a real launcher error dialog is captured beyond Wine’s expected Explorer fallback; the main versioned DLL opens successfully and its subsequent read/validation path is under investigation; no usable Battle.net client/login/HTTPS acceptance |
| W-DIA | Diablo IV playable target | W-BNET | Version-pinned gameplay and resource/performance criteria in the target card pass on native hardware | TODO |
| W-REL | Maintainable release | W-DIA for Diablo claim | Rebuild/install/remove, profile upgrade/rollback and clean-prefix regression pass; notices/source obligations met; limits and supported versions recorded | TODO |

## Buffer boundary: W-BUF

Implement a generic owned-buffer boundary used by the service coordinator.
Keep request tokens separate from validated domain handles and derive caller
identity from trusted state. Check every page's ownership, permission and
lifetime before copying; resident translation alone is insufficient.

Acceptance requires:

- Valid bounded copies between owned EL0 mappings and trusted staging storage.
- Deterministic rejection of overflow, guard/unmapped ranges, foreign ownership,
  writes to read-only pages and stale domain/request identities.
- Cancellation and close/unmap ordering that prevents a late response from
  writing into retired or reassigned backing; resources drain after workers.
- Sanitized HOST tests of the actual implementation and a supervised real-MMU
  QEMU run with two distinct EL0 domains, exact identities and semantic negative
  controls. Clearly distinguish the freestanding mechanism from an AROS boot.

W-BUF supplies the buffer mechanism for W-ISO. It does not itself qualify the
production scheduler, complete restricted-process isolation or a Wine PE.
W-ISO retains its full acceptance, including restricted service admission,
callback/reentry, native coexistence and SMP teardown.

The [W-MEM requirement audit](memory/ACCEPTANCE-AUDIT.md) distinguishes
the final coherent runtime, negative controls and explicit scope boundaries.

## Qualified work package: W-MEM

W-MEM extends W-ISO with managed memory, alternate fault stacks, threads,
full context preservation and synchronization. The final coherent two-CPU
regression passes with source-bound SDK/image and test-only probe identities.
See the completion audit and final receipt above.

W-CON qualifies the unchanged Windows ARM64 console against the native contract.
Its exact source/SDK/image, real Wine DLLs, output and cleanup are bound in the
runtime evidence. W-GUI and the translator assessment for W-CPU follow this
console baseline; neither desktop nor x86/x64 compatibility is established.

## Early parallel assessments (no extra agents required)

- Inspect FEX's ARM64EC build, Linux dependencies, memory model, thread/context
  hooks, atomics and required CPU instructions. Compare alternatives if host
  coupling dominates. Do not defer this risk discovery until W-CPU.
- Extract D4Mac's exact application profile, CrossOver patch dependencies and
  per-bitness runtime inventory; separate reusable setup from backend-specific
  workarounds. See [target card](DIABLO-IV.md).
- Audit required Vulkan extensions and memory budgets before committing to W-GFX.
  Graphics implementation can follow the substrate once interfaces stabilize.

## Upstream review opportunities

The [W-MEM review classification](memory/UPSTREAM-REVIEW.md) records the
source-group and changed-hunk/configuration review. W-MEM QEMU qualification
is complete; any upstream submission still needs separate review and approval. The
[W-CON consumer contract](memory/W-CON-CONTRACT.md) records the API boundary and
unsupported Windows semantics.

The [W-CON ownership/review classification](console/UPSTREAM-REVIEW.md) identifies
DOS/FAT correctness and API candidates separately from architectural extensions.
After each milestone, classify generic patches as PomAROS-maintained or private
integration, and list upstream defects we fixed in the owning queue's
docs/BUGS.md. A submission goes only to a project that accepts LLM-written code,
with John's go-ahead ([rule](SOURCES.md#our-patch-queues-and-upstream-contributions));
it is never a prerequisite for advancing this roadmap.

## Evidence and stop conditions

Every gate records workload/version, source and patch hashes, core/SDK identity,
architecture/bitness, environment, result, elapsed time, diagnostics and cleanup.
Tests must detect a known wrong result or failure mode; a boot marker or screenshot
alone is insufficient. Timing out is a classified failure, not a pass.

Pause dependent implementation for an unresolved address-space boundary,
incorrect exception resumption, unsafe ownership, or an unimplementable required
CPU/GPU capability. Reduce the milestone or record an alternative design;
do not report a successful build as successful execution.

Native target access follows pomaros-native's current holds and target-control
procedure. This roadmap is not authorization to release a target hold.
