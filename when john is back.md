<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Goal and operating rules

Goal active: genuine Windows Battle.net usable login under native AROS/M1,
ready for John to enter his own credentials. QEMU first. No usable client UI,
browser, HTTPS, login, restart or M1 execution is qualified. John reported that
hours of microtests had not delivered the goal: return to the actual client
after each necessary correction and report an application checkpoint every30min.
Do not treat mechanism gates as application acceptance or promise an overnight
login without evidence. Questions belong here; routine decisions are autonomous.

No publication or push this run. No attribution, FEX edits, upstream submissions
or subagents. Generic OS belongs in shared aros-core; Apple sources stay private.
Use fresh locked QEMU profiles, preserve passing references, debugger before
speculation. No M1 probes without current native availability/target procedure.

## Application evidence — 2026-11-05 10:48 UTC

The actual installer now creates its Microsoft/Windows/INetCache, History and
INetCookies directory hierarchy through native DOS CreateDir. It then requests
ProgramData/Battle.net with a non-NULL security descriptor (absolute revision1,
control4, three inheritable GENERIC_ALL allow ACEs: Users, Administrators,
Creator Owner), rejected as NOT_SUPPORTED. Capture:
artifacts/w-bnet-installer-directory-progress/directory-create.json.
The earlier corrupted-path cause is fixed by the Windows profile/WINEUSERNAME.
Do not silently claim ACL preservation.

John confirmed no installed D4Mac prefix is available and directed us to
https://github.com/MichaelLod/D4Mac . Read-only reference:
../references/d4mac-michaellod at d5ee259b3e8fe35dc6203ec1169f04b2f9212e6e.
Public release v0.4.4 downloaded, hash verified, Wine11.0 started, isolated macOS
prefix initialized, x86 VC++ installed, actual Battle.net17986 client installed.
Installer exits0 and records client handoff. No credentials entered; home/root
links were removed before running the installer. Prefix-specific wineserver was
stopped. This is macOS acquisition only. Evidence and364 public payload hashes
(803046110bytes): ../Build/w-bnet-d4mac-host/client-acquisition.json and
client-files.json. Public client, agent, logs and recipes survive. Duplicate ZIP
and temporary host runtime were retired with per-file hash receipts; extracted
Wine and prefix/windows are deliberately absent, so host-run.py needs reacquisition
before reuse. Do not look for a working M5 prefix again.

The actual installed launcher runs under Wine/FEX in QEMU with image identity
C:\apps\bnet\Battle.net.exe, real files beside it and matching current directory.
Native DOS opens this application directory. Independent NtQueryDirectoryFile
captures show class63/FileIdExtdBothDirectoryInformation,8192-byte buffer and
actual counted mask `*`. Pinned Wine FindFirstFileExW has no class1/3 fallback.
Our marshaller rejects non-NULL masks; backend serializes only classes1/3.
These are the next real client boundaries, not a diagnosed browser failure.

- docs/desktop/bnet-installed-client-diagnosis.json
- artifacts/w-bnet-installed-client-2g/call-stacks.json
- artifacts/w-bnet-client-directory-mask/call-stacks.json

Both runs are terminal exploratory FAIL, with no acceptance claim. Sessions80815
and61533 terminal. No QEMU or host Wine operation remains active from these runs.
The first1GiB profile failed during staging, before boot; its receipt is preserved.

Next: admit a genuine single-star all-files mask, add class63 record layout over
real native enumeration, verify public Windows FindFirstFile/FindNextFile and
rerun the unchanged installed launcher. Broader wildcard filtering, child process
creation/mixed bitness, browser and HTTPS remain separate requirements. No
application-name exceptions or synthesized entries. Stable file-ID availability
must be stated separately from FindFirstFile metadata.

## Sources and integrated components

- Shared core be6ff43dc6671bb30d9e53d7b672fd83663c0281 unchanged.
- SDK ../Build/w-gfx-main-sdk; Resources/API35 kernel delta:
  ../Build/w-gfx-main-review. Demand-loaded DOS64:
  ../Build/w-bnet-night/dos64-component-full/dos64.library. Boot guards unchanged.
- Native Win32u artifacts/w-bnet-native-nls-candidate/win32u.dll SHA256
  66b602736288fb48b23cbe153218708f6dda64bff8fb534c39cd0c7f05e008b6.
- Wine owner main08b8e94 integrates queue173 native directory creation. Owner task
  branch deleted. Full173-patch isolated-index replay matches source93d6bdb0;
  this is not a new git-am history replay. Receipt:
  ../Build/w-bnet-night/directory-create-queue-replay/result.json.
- Wine source ../Build/w-bnet-directory-source clean at93d6bdb0 on
  work/w-bnet-create-directory; no live consumer. Preserve pinned evidence.
- Both ARM64/x86 directory-create runtime gates pass,73 exact stdout bytes,
  collision/parent/file preservation, child enumeration, closed handles,
  exit0 and no pending/pages. docs/desktop/directory-create-evidence.json.
- Wincompat work/bnet-directory-create closes provider, application staging/real
  image identity, debug mask capture and documentation changes before next batch.
  Check actual Git state; local main before integration is d06a8b2.
- VM main5c06b9b integrates256..2048MiB WORK through distribution/core packaging,
  disk creation and runner. FAT16 above1GiB uses32KiB clusters. Real2GiB geometry
  and file roundtrip, reproducibility/negative controls and four distribution
  closure checks pass. No push. The task branch was deleted.

## Reproduction and capacity

../Build/w-bnet-client-2g-package/Resources is a fresh maintained package:
--smp --loader-reservation512 --work-size2048 (space-separate flags/values).
It regenerates both FAT and WORK.mount bounds; image resizing alone is insufficient.
Source OS payloads stay pinned; runtime Wine/kernel diagnostics are component
deltas, not a newly qualified coherent distribution or M1 result.

Commands: ../Build/w-bnet-night/installed-client-2g-command.json and
client-directory-mask-command.json. Use a fresh output directory. Actual public
client source tree: ../Build/w-bnet-d4mac-host/prefix/drive_c/Program Files (x86)/Battle.net.
Selected runtime fonts remain genuine Wine system.ttf/tahoma.ttf with their
source/licenses, unmodified FEX WoW64 and the explicit Windows local profile.

## Quota and cleanup

Watcher PID4155 verified live. ~/.local/share/codex-quota/aros-watch.json:
last10:34UTC94%, next11:04UTC, every30min. Below20% close operations promptly,
write exact handover, pause the goal and stop. Missing/error is unknown quota.

Free disk space was1.7GiB with the last2GiB exploratory image present. Before
another run, retire only our terminal FAIL runtime/System.img under profile.lock,
verify no lsof consumer and retain its hash receipt. Captures/source/profile
metadata and passing references survive. Older failed-runtime cleanup receipt:
artifacts/bnet-failed-runtime-retention-20261105.json. First1GiB candidate and
terminal2GiB runtime images have their own retirement receipts. Never clean
another agent's work. Do not recreate retired SDK/source trees.

## Questions and later follow-ups

No question blocks the captured all-files/class63 correction. Native M1 access
needs a fresh hold/procedure check when QEMU application prerequisites are ready.

Native/TEB32 last-error propagation remains a scoped follow-up: Native Win32u
failure can leave stale x86 last-error. Preserve Wine's intended contract and do
not modify FEX or copy every error blindly. Cross-process shared object and
mixed-bitness child lifetime remain unqualified. No login ETA is established.
