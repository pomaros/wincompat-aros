<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

Goal active: genuine Windows Battle.net usable login on native AROS/M1, ready for
John's own credentials. QEMU first. No usable client/login/browser/HTTPS/native-M1
qualification. No credentials entered. No publication/push, upstream submission,
FEX changes, subagents or M1 probes this run. Generic OS only shared aros-core;
Apple stays private. Use isolated locked QEMU profiles, debugger before patches,
keep passing references and close batches locally. Report actual application
checkpoints, not counts of microtests. No reliable login ETA is established.

## Live continuation — 2026-11-05, CEF arena capacity

John requests QEMU only,4096MiB, fast execute/fix/iterate. No M1 probes or pushes.
Persistent profile `artifacts/w-bnet-live-profile`, same installed System.img.
Host control PID49123/session87087/socket `artifacts/w-bnet-live-control/control.sock`.
Current QEMU PID95621; lock-holding wrapper session36805. Command/owner:
`command-high-ready.json`, `owner-high-ready.json`; serial
`runtime/serial-high-ready.log`, QMP `qmp.sock`, GDB60453 unowned.
Do not host-write the active disk. Native agent reconnects after boot; wait for
`[WDEV] ready` before sending commands (last early command returned guest transport
closed against the preceding boot connection, not an application failure).

Current controller: `artifacts/w-bnet-live-build-mesa-final/WineBootstrap`,
SHAa08359f75ebd36050b8e3c1316f1fef033f9d444e881d5bf4f7d10e3fd80ad9d.
Hot delivered7.5MiB in2.318s, launch0.006s, same VM without reboot. Current launch
`Run Execute VMWORK0:System/C/LiveMesa.script` (Stack262144, unique stdout
VMWORK0:live-bnet-mesa.txt). Compile command/receipt
`../Build/w-bnet-night/live-build-mesa-final-command.json`,
`artifacts/w-bnet-live-build-mesa-final/result.json`. Use frozen baseline source
be6ff43dc6 and latest kernel delta high-control-ready, not older review receipt.
Compilation-only now excludes unrelated packaged-image recipe fingerprints;
normal runtime qualification retains every package check.

First high-stack run published the full167264256-byte CEF image, then failed
Wine opengl32 Unixlib attachmentc0000135. Actual initialization/login did not
complete. Independent registers show native unwind lookup looping through
RtlEnterCriticalSection(dynamic_unwind_section); lock itself was free, so do not
call this a diagnosed held-lock deadlock. Debugger-directed NtTerminateProcess
c0000142 stopped that instance (`forced-opengl-stop.json`). Native cleanup hit
fixture-only global atom count23 before all resource drain; next controller
latches this strict criterion, drains, then rejects at the end, preserving tests.
Current client has not been declared exited/clean from this forced stop.

Mesa-dist-win24.3.4 MSVC x86 opengl32/libglapi/libgallium_wgl/pipe_swrast are
installed in VMWORK0:apps/bnet with actual CRC32 reread receipts38–41. Source,
archive and DLL SHA identities and current serial_start_offset in `mesa-run.json`.
Read serial ONLY AFTER that offset for current results. Environment explicitly
GALLIUM_DRIVER=llvmpipe and LIBGL_ALWAYS_SOFTWARE=1; genuine D4Mac args
--in-process-gpu --use-gl=swiftshader. Mesa attempt in progress, not GL acceptance.
Archive/DLLs/license page retained in ../Build/w-bnet-mesa-win. Raw Windows DLLs
are not Apple GPTK binaries. No FEX change. Last quota14:04:28UTC92%, next14:34.

Initial core correction70c93d82ff: private DATA/stack alias preparation fixed4096MiB
startup. Actual client progressed through real atom names/protocol35, Qt and
OpenGL imports to CEF, then real launcher DLL error. Serial `serial-alias.log`
proves `[MM] code page arena ... used=63251 capacity=63251`: about247MiB arena
exhaustion while native free memory was3.46GB. Screenshot `current.png` is this
error, not a login. Previous diagnostic receipt `private-alias-progress.json`.

Candidate core worktree `../Build/w-bnet-core-low-address`, branch
`work/wine-low-identity`,656ffb9f1c: VM arena capacity1GiB, private control/thread
window moved to128..132GiB above the64..128GiB public high window. This avoids
DATA4GiB overlapping the loader's retained EL1 stack allocation when its
reservation grows to2GiB. Mapping arena includes the new private slots;
public RegionReserve range admission unchanged. Core main locally fast-forwarded to656ffb9f1c; private high-stack launch passes.
Current kernel build
`../Build/w-bnet-kernel-high-control-ready/result.json` passes baseline ELF
comparison/relink, not application acceptance. Actual client loader runs with high stacks; CEF qualification pending.
Stage2-only delta `../Build/w-bnet-large-arena-stage2/receipt.json` recompiles
stage2_loader and retains selected SDK objects. EFI loader delta
`../Build/w-bnet-large-arena-efi/BOOTAA64.EFI`. VM main localecf6f88 (codefef59c9) raises
component reservation limit2GiB (schema and generated header); actual VM still4GiB.
Current bundle `high-ready.BND`;2GiB loader reservation; expected arena~1GiB.
No product CORE/TOOLS pins or validated reference changes.

Frozen sparse baseline `../Build/w-bnet-baseline-core` atbe6ff43dc6 matches SDK.
Use it for component builder now canonical main has moved. Run sparse-checkout
init --cone --sparse-index BEFORE set/read-tree; full initial checkout exhausted
host disk and was removed. Retired four superseded own boot bundles with hashes
in `retired-boot-bundles.json`; current/preceding bundles retained. Host disk has
little free space; do not recreate SDKs/full checkouts. Restart helper
`../Build/w-bnet-night/restart-component.py` keeps installed disk, locks/excludes
live consumers, replaces only kernel component, updates generation, starts4GiB VM.

Wine queue main local9b89328 includes175–177; source worktreef648ba3ff877.
Wincompat main088514b integrated the original batch; subsequent Mesa iteration
changes are pending local commit. Original batch (native
fast transport, build-only/debug flags, image buffer release, low-pool image
placement, real atom names, strict cleanup before result assertions). No pushes.
Goal ACTIVE; no usable launcher/login/browser/HTTPS acceptance.

Actual hot delivery and independent guest file readback pass: 7.5MiB controller
first17.309s, next2.657s; small wrapper0.085s; command accepted0.006s. Receipts
`artifacts/w-bnet-live-control/operation-*.json`. Native agent build
`../Build/w-bnet-dev-agent-ready/result.json`. No tests/matrices replacing client.

Current actual client uses `artifacts/w-bnet-live-build-low/WineBootstrap`
(SHA818361414623f5776bba79c6dd98dba1ff67069e571c805083df2b4bad55bc23),
delivered into VMWORK0:System/C/WineBootstrap. Started via
`Run Execute VMWORK0:System/C/LiveBnet.script`; script source
`../Build/w-bnet-night/live-bnet-low.script` sets Stack262144 and launches the
controller directly with unique stdout `VMWORK0:live-bnet-low.txt`. This avoids
WineRun's fixture-only captured stdout, which remained locked after its earlier
failure. Do not run simultaneous Battle.net instances or overwrite in-use DLLs.
Observe the serial suffix after the last corresponding WDEV command marker.

Real loader trace fixed missing apisetschema.dll (map1010000,83024bytes). The
next actual failures exposed112MiB dedicated x86 DLL window and64MiB image cap.
Wine source cleanf7a99e2a on work/bnet-large-images admits512MiB PE images and
allows controller images to share free gaps in the VM low allocation window;
private allocations exclude these views. Dedicated window31000000..38000000
remains preferred. HOST existing virtual-ledger regression passes in0.85s.
Source a51a7528 is its previous image-size-only commit. Owner wine-aros has
uncommitted queue175/176 and series entries. No source/kernel/FEX rebuild.

The rejected experiment with image window40000000..78000000 failed because
QEMU's privileged physical identity mappings occupy that VA range. 2GiB VM
also fails KUSER commit before Wine entry; restore validated1GiB physical RAM.
Current persistent VM is1024MiB. Do not raise RAM or use identity-mapped guest
VAs blindly. A prior failed controller may have retained a domain: its CHECK
aborted before teardown. The latest controller defers execution-status/stdout
assertions until after teardown, but other fixture assertions may still require
application-mode cleanup. Avoid interpreting its PASS/FAIL fixture verdict as
Battle.net acceptance. No usable login yet; inspect actual framebuffer.

Wincompat main9ccd6bc; current work/bnet-loader-trace is dirty with fast-loop,
image-placement and cleanup changes. Wine owner mainf3160d4, VM main5c06b9b.
Native source/backend snapshots and binaries for current run are frozen in its
build artifact; future edits compile into fresh build-only output directories.
`--wine-build-only --wine-debug-loader` compiles the two native programs without
creating a disk/VM and enables the genuine Wine debug-options page. Last source
command `../Build/w-bnet-night/live-build-low-command.json`. Upload modified files
through control tool, then launch an owned unique-output script in this VM.

Quota watcher4155 remains live: last13:04UTC93%, next13:34UTC. Keep monitoring;
below20% close operations, preserve handover, pause goal and stop. No publication.

## Current application checkpoint — 2026-11-05 12:16UTC

Real unchanged Battle.net17986 previously rendered its required-DLL launch-error
modal under AROS/QEMU. Captures:
`artifacts/w-bnet-client-sustained/application-2.png` and
`artifacts/w-bnet-client-sip-progress/application-3.png`. No usable login yet.

The versioned main DLL opens successfully and its real signature block is read.
With ten standard Wine PE SIP factory values, public CryptSIPLoad succeeds, but
CryptQueryObject fails0x80092009. Adding the genuine Wine rsaenh.dll and its
standard Microsoft Enhanced RSA/AES provider Type24 / Image Path metadata makes
the SAME x86 diagnostic and unchanged signed DLL succeed through CryptQueryObject,
CryptMsgGetParam, CertFindCertificateInStore and CertGetNameStringA. It reports
"Blizzard Entertainment, Inc.". Runtime result DIAGNOSTIC_PASS, exact30-byte
stdout, exit0, zero pending/pages: `artifacts/w-bnet-crypt-query-x86-rsa`.
This proves embedded-message parsing and signer extraction, not signature trust,
HTTPS, login or M1 acceptance. The original diagnostic without --wine-prefix-profile
is a missing-profile control, not a failure of the configured SIP provider.

The RSA client observation is terminal (owned driver68686 deliberately stopped
after application-current.png captured the same modal). Its real serial log
shows the main DLL, Qt and CEF loading. No login was reached.

Current full-client rerun ACTIVE: driver85623, exec session42700,
`artifacts/w-bnet-client-imports-progress`. Command and explicit observer environment:
`../Build/w-bnet-night/client-imports-progress-{command,environment}.json`;
log `client-imports-progress.log`. It packages the17 absent normal-import Wine
DLLs, including MSWSOCK, D3D11/DXGI, WineD3D/OpenGL, DirectWrite and theme libraries.
Recursive static normal imports now have no unresolved library names; this does
not prove DLL initialization, dynamic imports or application behavior. The audit
script and evidence are `../Build/w-bnet-night/audit-client-imports.py` and
`client-static-normal-imports-ready.json`. Observe this run before restarting.
OpenGL32 requires its Unix side at process attach; our current host helper only
supports crypt32/ws2_32. Confirm the actual failure before designing its bridge
or selecting a real software-rendering provider. No fake attach success.

Current prefix-values batch provisions12 typed defaults. Runtime uses the exact
tracked profile; all source inputs stay frozen until terminal. The schema2/SIP
and RSA public-API evidence are in docs/desktop/pe-sip-profile-evidence.json.
Sparse Wine backend checkout clean929ed914; unavailable crypt32 files can be
inspected with git show. Existing I386 DLL build's actual srcdir is the clean
`../Build/w-gui-win32u-source` e476e630, not w-bnet-wine-source. Its configured
Makefile emits literal bison commands: prepend /opt/homebrew/opt/bison/bin and
LLVM-mingw/bin to PATH when building the missing DLLs. No crypto code changed.

Quota watcher4155 is live; last12:04UTC93%, next12:34UTC. Two owned terminal FAIL
320MiB installer images and the owned terminal RSA modal-observation image retired under profile lock with lsof/hash receipts to
relieve disk pressure; PASS references retained. No publication or M1 probe.
Native target availability document currently says AVAILABLE, but re-read it and
the target-control procedure before access; this batch remains QEMU only.

## Verified and integrated

- Wine owner main f3160d4 integrates queue174. Source
  ../Build/w-bnet-directory-source clean929ed914 on work/w-bnet-findfirst.
  Full174-patch isolated-index replay matches its tree; not a git-am history replay.
- Genuine public x86 FindFirstFile/Ex, FindNextFile/FindClose pass under Wine/FEX:
  metadata, restart, EOF, missing parent, unsupported non-star filter,59 exact
  independently verified stdout bytes, exit0 and zero pending/pages.
  docs/desktop/find-first-evidence.json. Supports NULL or single-star masks and
  class63; other filters and stable file IDs remain unavailable. No synthetic entries.
- Earlier ARM64/x86 real directory-create gates pass73 stdout bytes/exit0/zero
  resources. Actual installer creates its cache directories, then requests a
  non-NULL SD for ProgramData/Battle.net, still unsupported. The direct installed
  client bypass avoids that bootstrapper; no ACL preservation claimed.
- Wincompat closes work/bnet-findfirst into main before the registry-data batch.
  Main isb612354 before the current prefix-values batch; check actual Git state.
- VM main5c06b9b integrates256..2048MiB WORK in64MiB steps, explicit FAT16
  clusters above1GiB, packaging/mount/runner propagation. Reproducibility,
  real2GiB boundary/file roundtrip and four distribution closure checks pass.
- Core be6ff43dc6671bb30d9e53d7b672fd83663c0281 unchanged; SDK
  ../Build/w-gfx-main-sdk and API35 delta ../Build/w-gfx-main-review.
  Demand-loaded ../Build/w-bnet-night/dos64-component-full/dos64.library.
  Native Win32u artifacts/w-bnet-native-nls-candidate/win32u.dll SHA256
  66b602736288fb48b23cbe153218708f6dda64bff8fb534c39cd0c7f05e008b6.
  FEX source/binary unmodified; no kernel or native source changes this batch.

## Important diagnosis corrections

NtCreateUserProcess captured explorer.exe /desktop, not a demonstrated Battle.net
child. Pinned Wine win32u/winstation.c explicitly permits that failure and retries
native get_desktop_window force1, already implemented. No Explorer/desktop or fake
process workaround is warranted. Genuine mixed-bitness children remain unqualified.

Two discarded FindFirst probe failures survive: misescaped C paths (deliberately
aborted), then an extra newline in --wine-console-text (driver appends one).
Final SAME clean PE with corrected invocation is strict PASS. Do not rebuild or
weaken assertions because of those fixture errors. Periodic module32 snapshots
can fail when stopped in Native kernel context; module32 walk succeeds at real
file-call entry and is retained in the read capture.

## D4Mac acquisition and reproduction

John confirmed no installed M5 prefix is available. Read-only source
../references/d4mac-michaellod and release tag v0.4.4 both resolve to
 d5ee259b3e8fe35dc6203ec1169f04b2f9212e6e. Public ZIP downloaded/hash-verified;
Wine11 initialized an isolated macOS prefix and the official installer installed
Battle.net17986. No credentials; home/root links removed. Prefix-specific server
stopped. This is macOS acquisition only, never AROS qualification.

../Build/w-bnet-d4mac-host/client-acquisition.json and client-files.json retain
provenance and364 public payload hashes (803046110bytes). Public client/agent,
registry data and logs remain; duplicate ZIP and temporary host Wine/windows
runtime were retired with hashes, so host-run.py needs reacquisition before reuse.
Actual app tree: ../Build/w-bnet-d4mac-host/prefix/drive_c/Program Files (x86)/Battle.net.

2GiB actual-client Resources: ../Build/w-bnet-client-2g-package/Resources.
Small console Resources: ../Build/w-bnet-findfirst-package/Resources.
Both use maintained packaging with matching WORK.mount bounds, SMP and512MiB
loader reservation. Diagnostic kernel/Wine components are separate from coherent
or M1 acceptance. Full commands/logs: ../Build/w-bnet-night/client-*-command.json;
latest read command is client-dll-read-command.json. Always choose fresh outputs.

## Quota, cleanup and follow-ups

Watcher PID4155; ~/.local/share/codex-quota/aros-watch.json. Latest11:34UTC93%,
next12:04UTC, every30min. Below20%: close operations, record precise handover,
pause goal and stop. Missing/error is unknown quota.

Only our terminal failed/exploratory runtime image copies and temporary host
acquisition runtime were retired under locks/no-open-consumer checks, with hash
receipts. All passing evidence, source/SDK/reference images and actual captures
survive. Free space must be checked before another2GiB run. Retire only terminal
runtime/System.img when needed; never another agent's work. Older central receipt:
artifacts/bnet-failed-runtime-retention-20261105.json. Do not revive retired SDKs.

No question blocks the next factory-prefix correction. Native/TEB32 last-error
propagation remains a scoped later follow-up. Native target access needs a fresh
hold/procedure check when QEMU application prerequisites are ready; John owns GPU
hardware work. Registry state is currently controller-local/volatile; durable
prefix and cross-process state remain requirements, not qualifications.
