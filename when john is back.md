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
