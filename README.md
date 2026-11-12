<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows compatibility for AROS

Private PomAROS architecture, integration and independent runtime project for
running Windows applications on AArch64 AROS. Delivery uses PomAROS-maintained
OS facilities and does not depend on AROS upstream accepting our POSIX work.

Start with the [plan](docs/PLAN.md), then the [roadmap](docs/ROADMAP.md).
The demanding end-to-end target is [Diablo IV through Battle.net](docs/DIABLO-IV.md).
**W-CON is qualified on AROS/QEMU:** an unchanged Windows ARM64 console runs
through genuine Wine11.0, verifies file I/O and two synchronized/joined workers,
writes independently checked stdout and exits0 with zero domain resources.
See the [runtime evidence](docs/console/runtime-evidence.json) and
[requirement audit](docs/console/ACCEPTANCE-AUDIT.md).
**The first Windows x64 console also passes under AROS/QEMU through pinned
Box64EC and Wine:** checked stdout/file, two joined workers and clean exit.
[W-XLT acceptance](docs/desktop/X64-ACCEPTANCE.md) includes the original diagnostic
and its coherent-distribution regression. The [combined application audit](docs/desktop/FINAL-QUALIFICATION.md)
qualifies the simple ARM64 executable and first x64 milestone; broader CPU
compatibility and games have separate acceptance gates.

## Repository ownership

| Repository | Owns |
|---|---|
| [wincompat-aros](https://github.com/pomaros/wincompat-aros) (private) | Plan, roadmap, independent compatibility libraries, integration, acceptance specifications and source inventory |
| [wine-aros](https://github.com/pomaros/wine-aros) (private) | Ordered AROS patches against pinned Wine, Wine-specific backends and build recipes |
| cef-aros (private local queue) | Pinned Windows CEF application compatibility source patches and exact-vendor diagnostics for Wine |
| [aros-core](https://github.com/pomaros/aros-core) | Canonical generic kernel, Exec and shared CRT/POSIX sources, after review; no second OS tree |
| [pomaros-native](https://github.com/pomaros/pomaros-native) (private) | Apple platform sources, packaging and physical-hardware qualification |
| Existing VM/QEMU products | Generic AArch64 runtime qualification |

Wine is managed as a downstream patch queue rather than a duplicate source
snapshot. Upstream checkouts live outside these repositories. An emulator
patch repository is created when the translator assessment selects a component
and a concrete downstream change is needed. Graphics repositories follow the
same rule. This keeps each change in one authoritative home.

## Documentation

- [Windows diagnostic process-tree retirement](tests/linux/WIN-JOB-RUNDOWN.md):
  nested-job descendant cleanup and survival of an unrelated process.

- [Local RPC marshalling](tests/linux/rpc-probe/README.md): an NDR array/checksum
  call between two Windows processes and normal server closure.

- [Windows named pipes](tests/linux/WIN-NAMED-PIPE.md): pending message reads,
  fragmented request/reply payloads and a separate client process.

- [Windows asynchronous sockets](tests/linux/WIN-SOCKET-IOCP.md): overlapped
  AcceptEx, IOCP payload delivery and peer-close completion on ARM64 and i386.

- [Service wakes](tests/linux/SERVICE-WAKE.md): generation-checked parking,
  completion races, syscall transport timing and Linux process/signal/deadline
  controls.

- [Pending signals](tests/linux/SIGNAL-PENDING.md): masked delivery, ordinary
  signal coalescing and private-fork controls in the musl transport.

- [Windows thread context](tests/linux/THREAD-CONTEXT.md): suspend/query/resume
  controls for ARM64 and translated i386 workers.
- [Windows critical-section owner reader](tests/linux/win-lock-owner.c): read an
  identified i386 ntdll lock with `PID RVA`, bound to the matching DLL symbols.
  [Thread sampler](tests/linux/win-thread-sample.c) resumes before formatting,
  bounds stack reads by committed memory and reports available EBP frame chains;
  untyped stack words alone are not an unwind or a wait-owner proof.
- [Windows file-read sampler](tests/linux/win-file-hot.c): sample a verified
  i386 NtReadFile return context and identify its duplicated handle after
  resuming the thread; retains file names and lengths, never file contents.

- [Reserved-page alignment](tests/linux/RESERVED-DEVICE-ALIGNMENT.md): first-touch
  repair over privileged Device aliases and resident/protection controls.

- [Disk namespace cache](tests/linux/PATH-CACHE.md): selective invalidation,
  open-handle identity and Native mutation/lookup checks.
- [Native open-log snapshots](tests/linux/NATIVE-LOG-COPY.md): SDK-bound reader,
  descriptor retirement guard and verified cursor restoration.

- [Anonymous memory residency](tests/linux/ANON-DEMAND.md): demand-zero backing,
  explicit population, bootstrap pages and separate application qualification.

- [Controller-backed clock reads](tests/linux/CLOCK-COUNTER.md): Native time bounds,
  signals, dynamic TLS and separate Wine/application qualification.

- [Qt posted-event timer diagnostic](tests/linux/QT-POSTED-TIMER.md): precise
  event delivery during slow Win32 message draining with the installed DLL.

- [Windows multimedia timer diagnostic](tests/linux/WIN-MM-TIMER.md): periodic
  callbacks, bounded event wait and synchronous cancellation without Qt.

- [Private memory-file diagnostic](tests/linux/MEMFD-PRIVATE.md): shared/private
  isolation, protection changes, controller copies, fork and concurrent writes.
  The anonymous-overlay fixture also checks retained bytes around fixed file mappings.

- [DirectWrite family/metrics diagnostic](tests/linux/DWRITE-FONT.md): system
  font discovery, glyph advances and GDI interop without starting Chromium.

- [Small process relay diagnostic](tests/linux/SPAWN-RELAY.md): detached child
  arguments, descriptors, environment, current directory and session checks.

- [Installed Qt Quick diagnostic](tests/linux/QT-QUICK-INPUT.md): local scene,
  mouse/keyboard input and software rendering with the client's Qt DLLs.

- [Linux fork copy/protection diagnostic](tests/linux/FORK-PROTECTION.md): full
  byte patterns, private isolation, protected data/code and bounded A/B timing.

- [Agent-style Windows IPC diagnostic](tests/linux/WIN-AGENT-IPC.md): process
  startup timing, dynamic port discovery and verified loopback HTTP, with a
  separate actual Agent startup-order experiment.

- [Local Blizzard download cache](docs/HTTP-CACHE.md): host prefetch, verified
  immutable objects and the explicit LinuxHost HTTP forwarding route for
  repeated installer diagnostics.

- [Actual installed Battle.net diagnosis](docs/desktop/bnet-installed-client-diagnosis.json): genuine Windows launcher error dialog under AROS/QEMU; versioned DLL opens successfully, subsequent validation/loading remains under investigation.

- [Public Windows FindFirstFile](docs/desktop/find-first-evidence.json): actual x86 all-files enumeration, metadata, restart, EOF, close and strict resource cleanup under Wine/FEX/QEMU.

- [Real Windows directory creation](docs/desktop/directory-create-evidence.json): ARM64/x86 creation, collisions, missing parents, preserved file contents, actual enumeration and clean exit; installer cache creation observed separately.

- [Windows process error mode](docs/desktop/process-error-mode-evidence.json): real ARM64/x86 get/set/previous values, invalid-update preservation and restoration; [installer input diagnosis](docs/desktop/bnet-process-error-mode-diagnosis.json).

- [Windows folder profile](docs/desktop/windows-folder-profile-evidence.json): same-PE controls, real Shell folder resolution, Wine username initialization and complete resource cleanup.

- [Real Windows x86 directory enumeration](docs/desktop/directory-enumeration-evidence.json): metadata consistency, copied records, end/restart and clean shutdown through unmodified FEX.

- [Real-font GDI x86 execution](docs/desktop/wow64-gdi-font-evidence.json): native NLS, DOS64 directory/metadata, text metrics, Unicode extent and clean exit under QEMU; separate from application/native-hardware acceptance.

- [Native WoW64 font-case fault](docs/desktop/bnet-native-nls-diagnosis.json) and [real font-directory request](docs/desktop/font-directory-boundary.json): exact debugger diagnosis, native NLS binding and explicit unimplemented directory-enumeration boundary; no font/login acceptance.

- [Windows x86 ANSI module lookup and dynamic critical-section forwarder](docs/desktop/wow64-ansi-module-evidence.json): unchanged-PE A/W negative control and real recursive entry; [installer null-call diagnosis](docs/desktop/bnet-null-dynamic-call-diagnosis.json).

- [Native/Windows32 debug-output boundary](docs/desktop/wow64-debug-write-evidence.json): actual x86 and ARM64 debug text, independent stdout and clean rundown; [original installer null-execute diagnosis](docs/desktop/wow64-debug-write-diagnosis.json) remains separate.

- [Public Windows x86 named events](docs/desktop/named-events-evidence.json): fragmented names, Local alias, open/create/rights/reset/wait/close and clean rundown; controller-local only, shared object identity belongs to W-OBJ.

- [Public Windows x86 Winsock IPv4 resolver](docs/desktop/winsock-dns-evidence.json), [reproducible PE builder](tools/build-winsock-dns-probe.py) and [HOST serialization checks](tools/test-dns-wire.py): actual QEMU DNS and clean rundown; CPU0-only diagnostic, no TCP/HTTPS or M1 acceptance.
- [Battle.net CRT startup diagnosis](docs/desktop/bnet-startup-diagnosis.json): independent x86 register/stack capture and corrected absent process parameters; actual client UI remains separate.

- [Certificate data boundary](docs/desktop/CERTIFICATES.md) and [HOST checks](tools/test-certs.py): atomic bounded public-root decoding; crypto/trust and HTTPS qualification are separate.

- [Battle.net installer audit](docs/desktop/bnet-installer-evidence.json) and [FEX WoW64 build](docs/desktop/fex-wow64-build-evidence.json): the official launcher entry is PE32; compilation and HOST admission are separate from runtime acceptance.
- [PE32 loader checks](tests/pe/pe32-run.py): HIGHLOW fixups, four-byte named/ordinal imports, bounds/refusals and actual application images under HOST sanitizers.

- [Graphics integration design](docs/desktop/GRAPHICS.md) and [sync cohort](docs/desktop/gfx-sync-evidence.json): OOP Vulkan admission, ARM64/FEX D3D12 and explicit remaining native/D3D11 gates.
- [Framebuffer capture observer](tools/capture-gfx-triangle.py): captures a real presented triangle through QMP and compares4096 visible pixels.
- [Battle.net loading display observer](tools/observe-bnet-display.py): correlates passive framebuffer changes with Native frame arrival, drawing and handler admission; [procedure](docs/DIABLO-IV.md).
- [Battle.net auth routing observer](tools/trace-bnet-auth.py): bounded metadata at the native-service and event-emitter boundaries, with an optional recorded product reload; [procedure](docs/DIABLO-IV.md).
- [DOS64 consumer check](tools/test-dos64-consumers.py): source-body packet cases, sparse host IO and unported negative controls; HOST evidence has separate scope from guest execution.

- [Complete source-built technical cohort](docs/desktop/coherent-runtime-evidence.json): genuine paired ARM64 editors, dialogues/resize/redraw, bidirectional and Native clipboard, Native focus, W-CON/TLS and pinned translated x64 console pass coherent QEMU qualification. [Executable and replay command](docs/desktop/FINAL-QUALIFICATION.md#executable-delivery) deliver the simple instrumented Windows demonstration requested by John.

- [Actual clipboard transfer between Windows editors](docs/desktop/clipboard-owner-evidence.json): physical copy/paste, canonical new EDIT owner, real notification to the old owner and clean paired shutdown pass QEMU.

- [Native copied-message broker](docs/desktop/SENT-MESSAGES.md): [resident AROS task exchange and cleanup](docs/desktop/sent-message-evidence.json) pass QEMU; Windows message dispatch remains a separate integration gate.

- [Actual foreign Windows identity lookup](docs/desktop/foreign-user-query-evidence.json): beta reads alpha’s real PID/TID and rejects the same HWND after alpha exits; clipboard messages remain separate.

- [Resident canonical USER service](docs/desktop/resident-user-evidence.json): Native QEMU ownership, generation, client-detach and zero-live gates; [Wine allocation/publication](docs/desktop/shared-user-allocation-evidence.json) has its own runtime gates; foreign-window routing remains separate.

- [Shared Windows identities and clipboard-owner routing](docs/desktop/USER-IDENTITY.md): [distinct process PIDs and paired-editor regressions](docs/desktop/process-identity-evidence.json) pass; [global thread identities](docs/desktop/thread-identity-evidence.json) also pass the paired-editor gate; global HWND/lifetime and foreign-message routing have separate gates.

- [Actual Native/Windows focus transitions](docs/desktop/native-focus-evidence.json): physical loss clears Windows focus/active/foreground; return restores exact handles and text, including a dialogue/document/clipboard regression.

- [Two actual Windows editors and survivor](docs/desktop/pair-evidence.json): independent process mappings, physical focus, distinct document cycles and continued editing after peer exit; strict supervisor DIAGNOSTIC_PASS in a component diagnostic.

- [Actual Windows document open/edit/save/reload](docs/desktop/document-evidence.json): physical F4/F5/F6, real Wine file APIs, empty EDIT before reload and independent Native byte verification after exit.

- [Actual Native-to-Windows EDIT paste](docs/desktop/clipboard-inbound-evidence.json): independent Native publication changes the real Windows editor through physical Ctrl+V, with cache invalidation, no export feedback and clean worker/process teardown.

- [Transactional Native import and origin guard](docs/desktop/clipboard-import-evidence.json): real Native data reach the shared service, stale deliveries are refused and the Wine adapter suppresses feedback; [actual editor refresh passes](docs/desktop/clipboard-inbound-evidence.json); simultaneous Windows-instance arbitration remains separate.

- [Actual Windows-to-Native clipboard](docs/desktop/clipboard-native-publication-evidence.json): real EDIT copy is published asynchronously and independently read from Native unit0 after Windows exits; W-CON passes with the worker enabled. [Worker lifetime and two-reader gate](docs/desktop/clipboard-worker-evidence.json).

- [Native clipboard posted-read cancellation](docs/desktop/clipboard-cancellation-evidence.json): debugger-observed baseline cannot abort; corrected generic device cancels and passes text regression; the [worker and outbound integration](docs/desktop/clipboard-native-publication-evidence.json) have separate gates.

- [Native clipboard Unicode conversion](docs/desktop/clipboard-text-evidence.json): UTF8/legacy framing, exact Unicode and independent native text import pass on clipboard.device; [outbound publication passes](docs/desktop/clipboard-native-publication-evidence.json); [actual inbound EDIT synchronization passes](docs/desktop/clipboard-inbound-evidence.json).

- [Actual Windows EDIT copy/paste](docs/desktop/clipboard-copy-paste-evidence.json): physical Ctrl+C/Delete/Ctrl+V restores exact text with clean rundown; cross-instance and Native device exchange remain separate.

- [Resident clipboard service runtime](docs/desktop/clipboard-service-evidence.json): Native client contention, persistent copied contents and explicit retirement pass QEMU; [Wine protocol adapter runs against the Native service](docs/desktop/clipboard-protocol-evidence.json); [Windows EDIT copy/delete/paste passes](docs/desktop/clipboard-copy-paste-evidence.json); [Native-to-Windows EDIT integration passes](docs/desktop/clipboard-inbound-evidence.json); cross-instance integration remains pending.

- [Real EDIT clipboard boundary](docs/desktop/clipboard-boundary-evidence.json): historical selected-text Ctrl+C failure at open_clipboard207, preceding the qualified provider and actual copy/paste gates.

- [Shared clipboard design](docs/desktop/CLIPBOARD.md), [source audit](docs/desktop/clipboard-source-audit.json) and [Native device evidence](docs/desktop/native-clipboard-evidence.json): four independent Native readers establish the device substrate; actual Windows copy/paste and outbound publication use their separate gates. [Probe builder](tools/build-native-clipboard-probe.py) and [Native workload](tests/native/clipboard-roundtrip.c).

- [Keyboard-driven resize and exposure](docs/desktop/resize-evidence.json): three actual Windows resize/control/text cases,496000 matching visible pixels and sampled desktop restoration; Native border dragging remains separate.

- [Real modeless Windows dialogue](docs/desktop/dialogue-evidence.json): physical F2/open/button-close, exact editor uncover pixels and accounted hardware retirement with zero-resource process shutdown.

- [Real Native mouse delivered to Windows EDIT](docs/desktop/native-pointer-evidence.json): QEMU USB movement/clicks, focus snapshot, keyboard, exact pixels and zero-resource system-close pass in a component diagnostic.

- [Mouse hardware ownership](docs/desktop/mouse-hardware-evidence.json): server movement/button state, acceptance and target-destruction checks; W-CON runtime regression passes, physical mouse proof pending.

- [Owned cursor producer](docs/desktop/mouse-cursor-evidence.json): sanitized HOST/pinned layout/AROS object and replay checks; mouse execution pending.

- [Mouse delivery source audit](docs/desktop/mouse-path-audit.json): Native source, missing Wine driver/server semantics and compiled real-message/focus workload; mouse execution pending.

- [Typed editor lifecycle](docs/desktop/editor-lifecycle-evidence.json): actual Windows ARM64 typing/system-close, independently reread stdout and zero domain resources in a component diagnostic.

- [FAT cache exhaustion diagnosis](docs/desktop/fat-cache-diagnosis.json): all sixteen ranges pinned despite successful allocations; generic core fix integrated, Native before/after and W-CON component diagnostic passed; full GUI teardown pending.

- [Isolated FAT component builder](tools/build-fat-cache-candidate.py): verifies baseline executable sections and relocations before linking the changed handler; [procedure](docs/DEVELOPMENT.md#isolated-filesystem-component-diagnostic).

- [Native file allocation diagnosis](docs/desktop/native-file-allocation-diagnosis.json): independent provider entry/return and Exec memory sample; [read-only observer](tools/native_file_inspection.py) binds the loaded ELF dynamically.

- [Windows path metadata](docs/desktop/file-attributes-evidence.json): actual DOS and Windows directory/file/missing-path checks, W-CON regression; GUI allocation failure separate.

- [First physical key delivered through Wine to EDIT](docs/desktop/native-keyboard-consumer-evidence.json): exploratory AROS/QEMU proof; [frontend locator](tools/locate-wgui-frontend.py) and [read-only Native inspection helper](tools/native_input_inspection.py) bind debugger observations to actual binaries. Full interactive lifecycle remains separate.

- [Legacy keyboard hardware queue](docs/desktop/hardware-keyboard-evidence.json): actual Windows hardware payload/peek/acceptance and input-state lifetime; physical Native event delivery remains separate.

- [Keyboard state services](docs/desktop/keyboard-state-evidence.json): genuine Windows state requests and Wine NtUserSetKeyboardState; physical event translation remains separate.

- [Desktop foreground input](docs/desktop/foreground-evidence.json): actual Windows server selection/shared state and HOST cross-thread/desktop lifetime checks; hardware delivery remains separate.

- [Real native event source and Wine driver wake](docs/desktop/native-event-evidence.json), [ownership/handshake](docs/desktop/NATIVE-EVENTS.md), and [FIFO tests](tools/test-input-events.py): actual QEMU USB events and cleanup; Win32 hardware-message translation pending.

- [Focus/active input ownership](docs/desktop/INPUT-OWNERSHIP.md) and [Windows evidence](docs/desktop/focus-evidence.json): server state and popup history; native events remain separate.

- [Real EDIT text and exact pixel comparison](docs/desktop/editor-pixel-evidence.json):153600 matching source/display pixels; [independent inspection procedure](docs/desktop/PIXEL-INSPECTION.md).
- [Pixel observer](tools/inspect-wgui-surfaces.py) and [comparison tool](tools/compare-wgui-pixels.py): bounded RSP/QMP capture and read-only source/display checks.

- [First visible editor GDI frame](docs/desktop/surface-evidence.json) and [owned software surfaces](docs/desktop/SOFTWARE-SURFACES.md): actual Windows pixel transport/cleanup qualified; EDIT content and interaction pending.
- [Surface storage test tool](tools/test-surface-store.py): HOST transactional pixel/failure/rundown checks and AROS compilation.

- [Native performance counter](docs/desktop/performance-evidence.json): actual Windows10MHz monotonic queries and W-CON regression.

- [Caret ownership](docs/desktop/caret-evidence.json): actual Windows input state and retirement; caret rasterization/blink pending.
- [Software surface plan](docs/desktop/SOFTWARE-SURFACES.md): audited Wine flush boundary and native pixel delivery acceptance.

- [Live Windows shared clocks](docs/desktop/kuser-evidence.json): direct Windows reads, owned readonly mapping and clean teardown; native pixels/input pending.

- [Update regions and paint messages](docs/desktop/update-region-evidence.json): real Windows region/validation/WM_PAINT ownership.
- [Shared tick-data diagnosis](docs/desktop/tick-data-diagnosis.json): independently inspected next editor fault in NtGetTickCount.

- [Layered attributes and first redraw](docs/desktop/layered-evidence.json): actual Windows metadata/paint ownership; alpha/color-key composition unqualified.

- [Posted-message evidence](docs/desktop/posted-message-evidence.json): actual Windows FIFO/peek/remove/filter/quit and purge under AROS/QEMU; complete user32 loop pending.

- [Native window ownership](docs/desktop/NATIVE-WINDOWS.md) and [evidence](docs/desktop/native-window-evidence.json): real Intuition window lifetime through the copied Windows bridge; pixels/input pending.

- [Native redraw regions and paint ownership](docs/desktop/redraw-evidence.json): actual Windows invalidate/validate and constant-count QS_PAINT reassertion.

- [Plan](docs/PLAN.md): architecture, boundaries and decisions requiring proof.
- [Roadmap](docs/ROADMAP.md): dependency order, acceptance criteria and status.
- [Win32u port boundary](docs/desktop/WIN32U-PORT.md) and [native user32 initialization tables](docs/desktop/user-init-evidence.json).
- [Self-contained editor font initialization](docs/desktop/editor-font-evidence.json): actual editor advances to redraw request165; no GUI acceptance.
- [Actual GDI font metrics and glyph pixels](docs/desktop/font-glyph-evidence.json): Wine Tahoma under AROS/QEMU, extracted bitmap and clean process rundown.
- [Glyph extractor](tools/extract-font-glyph.py): read-only extraction from a stopped qualified disk.
- [Readonly file data views](docs/desktop/readonly-file-evidence.json): actual Windows binary mapping, protection and handle lifetime.
- [Static FreeType backend](docs/desktop/font-backend-evidence.json): ARM64 DLL linked/loaded, font startup observed; file-backed metrics and glyphs pending.
- [Font measurement diagnosis](docs/desktop/font-diagnosis.json): actual EDIT fault in the earlier fontless profile.
- [Input cursor state](docs/desktop/cursor-evidence.json): actual Windows handle/count and RO input publication; position/clip unsupported.
- [Window reparent and orphan lifecycle](docs/desktop/window-parent-evidence.json): actual Windows hierarchy mutation and irreversible detach.
- [Owned Unicode window text](docs/desktop/window-text-evidence.json): actual Windows fragmented UTF16 storage, reads and rundown.
- [Hierarchy and point queries](docs/desktop/hierarchy-evidence.json): actual Windows parents/tree/list/class queries and DPI hit candidates.
- [Nonzero placement and paint ownership](docs/desktop/placement-evidence.json): actual Windows geometry and shared QS_PAINT under AROS/QEMU.
- [Region query integration](docs/desktop/clipping-evidence.json): AROS algebra and actual Windows initial-state queries; nonzero clipping checked on HOST.
- [Region algebra foundation](docs/desktop/region-algebra-evidence.json): HOST differential/failure tests and AROS compilation; no Wine runtime claim.
- [Window rectangle queries](docs/desktop/window-rects-evidence.json): actual initial-state reads and HOST coordinate/DPI semantics.
- [Window metadata](docs/desktop/window-info-evidence.json): genuine Windows styles, private data and partial extra-byte accesses.
- [Ordinary window lifecycle](docs/desktop/window-lifecycle-evidence.json): actual Windows parent/owner ownership and application main HWND allocation.
- [Client USER identities](docs/desktop/client-user-evidence.json): real Windows allocation/free, shared identities and process rundown.
- [Monitor topology](docs/desktop/monitor-topology-evidence.json): station-owned Wine data and actual desktop shared serials.
- [Registry value deletion](docs/desktop/value-delete-evidence.json): actual Windows mutations and retained query snapshots.
- [Owned registry links](docs/desktop/registry-links-evidence.json): real Windows creation, traversal and retargeted-handle semantics.
- [Shared native LUID allocation](docs/desktop/luid-evidence.json): utility51, two native CPUs and genuine Windows thread checks.
- [Native display UUID entropy](docs/desktop/system-entropy-evidence.json): real AROS provider through the Wine system-information call.
- [Registry value enumeration](docs/desktop/value-enumeration-evidence.json): genuine Windows full/partial/basic results and immutable snapshots.
- [Registry key metadata](docs/desktop/key-metadata-evidence.json): actual names, modification times, child statistics and fragmented enumeration.
- [Native mutants](docs/desktop/mutant-evidence.json): real Windows ownership, recursion and abandoned-worker handoff; GUI display mutex acquired.
- [NT atom information](docs/desktop/atom-query-evidence.json): genuine long-name queries and immutable snapshots; GUI display-registry permission diagnosis.
- [Window properties](docs/desktop/properties-evidence.json): actual root HWND storage, Unicode names and global-atom lifetime.
- [Thread queues and input](docs/desktop/queue-evidence.json): native shared state and typed wait handles; actual GUI advances to window properties.
- [Desktop/Message roots](docs/desktop/root-windows-evidence.json): actual Wine HWNDs and RO metadata; the next boundary is the message queue.
- [Class window references](docs/desktop/class-window-evidence.json): retained metadata and busy removal; HOST checks plus QEMU regression.
- [USER handle mechanism](docs/desktop/user-handles-evidence.json): pinned header publication and identity; HOST evidence only.
- [Desktop ownership](docs/desktop/desktop-evidence.json): real shared metadata, thread/default bindings and guarded close.
- [Shared-object ownership](docs/desktop/shared-objects-evidence.json): one allocator and publication owner for class/desktop integration.
- [Window-station lifecycle](docs/desktop/winstation-evidence.json): genuine WinSta0 creation/assignment and native handle ownership.
- [Typed registry values](docs/desktop/registry-values-evidence.json):64KiB Windows roundtrip and immutable query snapshots.
- [Registry key creation](docs/desktop/create-key-evidence.json): Wine creates its font-key hierarchy in native process state.
- [Extended registry opens](docs/desktop/open-key-ex-evidence.json): genuine NtOpenKeyEx and maximum profile rights.
- [Native system basic information](docs/desktop/system-basic-evidence.json): memory, CPU mask and PEB consistency.
- [Process TLS and DLL lifecycle](docs/desktop/tls-evidence.json): complete Win32u load/unload; [direct init_user capture](docs/desktop/direct-init-evidence.json).
- [Shared class objects](docs/desktop/class-evidence.json): genuine Wine class requests and native metadata publication.
- [Shared session views](docs/desktop/shared-view-evidence.json): genuine Wine mappings, partial ranges and retained lifetime.
- [Wine realtime call evidence](docs/desktop/realtime-evidence.json): actual NT time query through the native clock.
- [GUI CRT ASCII dependency diagnosis](docs/desktop/ascii-evidence.json).
- [GUI/translator source boundaries](docs/desktop/BOUNDARIES.md) and [GUI PE build evidence](docs/desktop/build-evidence.json).
- [Global atom fixture builder](tools/build-wgui-server-atoms.py): native Unicode atom operations and replies; [global evidence](docs/desktop/server-atoms-evidence.json), [user namespace](docs/desktop/user-atoms-evidence.json).
- [Wine server-call fixture builder](tools/build-wgui-server-client.py): real Wine request structures and native refusal; [evidence](docs/desktop/server-client-evidence.json).
- [Server transport fixture builder](tools/build-wgui-server-transport.py): fragmented native exchange and explicit missing-provider refusal; [evidence](docs/desktop/server-channel-evidence.json).
- [Nested callback fixture builder](tools/build-wgui-callbacks.py): genuine ntdll callback dispatcher; [evidence](docs/desktop/callback-evidence.json).
- [Guest lock fixture builder](tools/build-wgui-locks.py): actual NT primitives, followed by the console workload; [evidence](docs/desktop/guest-profile-evidence.json).
- [GUI diagnostic PE builder](tools/build-wgui-probe.py): genuine Windows window/edit/message-loop fixture; optional checked lifecycle stdout after physical typing/system-close; [profile procedure](docs/DEVELOPMENT.md#editor-lifecycle-profile). Compilation is not runtime acceptance.
- [Complete x64 console graph](docs/desktop/complete-ec-graph-evidence.json): five real images and 1441 imports bound on HOST; [EC bitmap construction runs under AROS/QEMU](docs/desktop/ec-bitmap-evidence.json). Process publication and x64 execution remain pending.

- [Actual Box64EC/Wine import graph](docs/desktop/ec-import-evidence.json): 72 imports and 11 native entry lookups verified under AROS/QEMU with auxiliary IAT preserved; no Windows code entered.

- [Hybrid PE image projection](docs/desktop/hybrid-projection-evidence.json): real ARM64X/ARM64EC files, bounded dynamic fixups and independently matched alternate exports on HOST; [886 base relocations verified under AROS/QEMU](docs/desktop/hybrid-relocation-evidence.json); [build/test procedure](docs/desktop/BOX64EC-BUILD.md). Windows x64 execution remains pending.

- [Active desktop and x64 goal](docs/desktop/GOAL.md): W-GUI, W-APP and W-XLT acceptance.
- [W-AUD capability audit](docs/w1/README.md) and [W-ISO experiment](docs/w1/ISOLATION-EXPERIMENT.md).
- [W-ISO entry and dispatch audit](docs/isolation/ENTRY-AUDIT.md).
- [W-ISO integrated acceptance](docs/isolation/ACCEPTANCE.md).
- [W-ISO P0–P8 experiment audit](docs/isolation/EXPERIMENT-AUDIT.md) and [independent layout inspector](tools/restricted-layout-debugger.py).
- [W-MEM implementation and acceptance](docs/memory/README.md), with the [requirement audit](docs/memory/ACCEPTANCE-AUDIT.md).
- [W-CON implementation and acceptance workload](docs/console/README.md).
- [W-CON final requirement audit](docs/console/ACCEPTANCE-AUDIT.md) and [generic upstream review candidates](docs/console/UPSTREAM-REVIEW.md).
- [Actual Wine context restoration and console entry](docs/console/context-evidence.json).
- [API30 context restoration and full memory regression](docs/memory/context-restore-evidence.json).
- [W-CON native backend contract](docs/memory/W-CON-CONTRACT.md): ownership, operations and unsupported Windows semantics.
- [W-BUF owned-buffer boundary](docs/buffers/README.md) and [acceptance](docs/buffers/ACCEPTANCE.md).
- [W-ISO mechanism evidence](docs/w2/README.md) and [continuation / questions](when%20john%20is%20back.md).
- [Diablo IV target](docs/DIABLO-IV.md): launcher/game qualification ladder.
- [Source inventory](docs/SOURCES.md) and [source lock](sources.lock.json).
- [Development procedure](docs/DEVELOPMENT.md).
- [Coherent candidate disk packager](tools/package-restricted-candidate.py): build a source-bound QEMU disk and record packaging separately from execution.
- [Copied directory/metadata HOST checks](../wine-aros/tools/test-directory.py): sanitizer-backed stream, lifetime and 64-bit metadata tests plus ARM64 assembly compilation; separate from AROS runtime acceptance.
- [Windows prefix manifest](profiles/windows-local.json) and [provisioning contract](docs/DEVELOPMENT.md#isolated-windows-prefix-profile): explicit environment, real directories and owned Software registry metadata.
- [Process error-mode observer](tools/inspect-process-error-mode.py): independent Native input capture at the actual installer call.
- [Shell-folder debugger observer](tools/inspect-shell-folders.py): captures the real Windows folder API status and UTF16 result at process exit; diagnosis only.
- [Directory-create debugger observer](tools/inspect-directory-create.py): captures actual Native NtCreateFile paths, scalar/stack options and security metadata before transport.
- [Restricted-task diagnostic driver](tools/restricted-vm-diagnostic.py): explicit coherent or mixed SDK/image identities, bounded debugger scripts, locked profile and supervised execution; `--remote-retire-proof` selects the native two-CPU retirement prerequisite.
- [Candidate boot regression driver](tools/candidate-boot.py): package a coherent SDK and run supervised native timer/IRQ/platform checks.
- [Isolation control audit](tools/audit-isolation-controls.py): bind 33 semantic negative controls to candidate sources; [scope and reproduction](docs/isolation/CONTROLS.md).
- [Service VM proof driver](tools/service-vm-proof.py) and [goal acceptance](docs/w2/GOAL-ACCEPTANCE.md).
- [Journal](NOTES.md).

## License

Original standalone code and documentation use [MIT](LICENSE).
Changes to AROS and third-party projects retain their applicable licenses.
The root license does not relicense patches, dependencies or proprietary games.
