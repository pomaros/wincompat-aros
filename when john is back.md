<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Objective and rules

Goal active: the real Windows Battle.net client must reach a usable login under
native AROS/M1, ready for John to enter his own credentials. QEMU first. No login,
browser, HTTPS, Diablo IV or native-M1 execution is qualified by this work.
Nothing is published, including own/private pushes, until discussed with John.
Do not modify FEX or submit anything upstream. No subagents or M1 probes.

Make routine decisions autonomously. Keep questions here. Generic OS code belongs
in shared aros-core; Apple sources stay private in pomaros-native. Use fresh
locked QEMU profiles and inspect failures with the independent debugger.

## Verified progress

Real Windows x86 and ARM64 GDI font probes pass under AROS/QEMU: actual Wine
system.ttf/tahoma.ttf, memory DC, Unicode metrics/extent, exact45-byte stdout,
exit0 and zero pending/retained pages. Real NT-directory probes pass for both
architectures: actual entries,64-bit metadata consistency, end/restart/close,
exact56-byte stdout, exit0 and clean resources. x86 uses unmodified FEX.

- [GDI evidence](docs/desktop/wow64-gdi-font-evidence.json).
- [Directory evidence](docs/desktop/directory-enumeration-evidence.json).
- Wine main `e37273a` carries queue167..171. Wincompat main `342c104` integrates
  both verified batches and the explicit prefix profile. All changes are local;
  completed owner task branches were merged and deleted.
- Wine source `../Build/w-bnet-directory-source`, is clean at
  `64e37b21` on `work/w-bnet-process-error-mode`. Full171-patch
  isolated-index replay matches its tree;
  this is not a claim of a new full git-am replay.
- HOST directory/file/read/create/write/output sanitizer regressions pass;
  file backend compiles for AROS. Owner tool `../wine-aros/tools/test-directory.py`.
- Native Win32u `artifacts/w-bnet-native-nls-candidate/win32u.dll` SHA256
  `66b602736288fb48b23cbe153218708f6dda64bff8fb534c39cd0c7f05e008b6`.

These are component-delta diagnostics, not coherent-distribution qualification.
The next coherent package must include demand-loaded dos64.library. The runtime
library was built from existing shared-core sources at
`../Build/w-bnet-night/dos64-component-full`; adding it as a boot resident was
correctly refused by the exact resident-count check. No core/boot guard changed.
Selected SDK is `../Build/w-gfx-main-sdk`, Resources and API35 kernel delta under
`../Build/w-gfx-main-review`. Validated references remain intact.

## Installer diagnosis and current live operation

Actual installer run `artifacts/w-bnet-installer-font-directory` got past the
Native NLS/font fault, with zero new Native faults captured after the first
timer. Its snapshot contains a directory-creation error message; the actual
frame shows a gray rectangle, not a usable dialogue or login. The observer was
intentionally stopped after preserving this new boundary.

[Focused independent capture](docs/desktop/bnet-directory-create-diagnosis.json)
records a real worker NtCreateFile call BEFORE transport: a corrupt path prefix,
FILE_CREATE2, options0x200021 and a non-NULL security descriptor. Directory creation
is additionally unsupported, but implementing mkdir alone is not established as
the fix. Do not create directories with the captured corrupt names.

A genuine public-API x86 probe `tests/w-con/shell-folders.c` checks ProgramData,
SHGetFolderPathW common/user/AppData/local folders and GetTempPathW. Built PE:
`artifacts/w-bnet-folders-x86-pe/probe.exe`. Negative control
`artifacts/w-bnet-folders-empty-environment` is terminalFAIL with genuine
ExitProcess251: ProgramData environment assertion fails. The existing installer
profile passes no --wine-env values; its Windows environment is empty.

**No VM is active.** The first owned-prefix installer run reached unsupported
NtSetInformationProcess0x1c/class12 before any directory-create call. Its focused
independent capture is `artifacts/w-bnet-installer-error-mode/call-stacks.json`:
current process, length4, actual ULONG value1. See
[diagnosis](docs/desktop/bnet-process-error-mode-diagnosis.json).

Source `../Build/w-bnet-directory-source` is clean at `64e37b21` on
`work/w-bnet-process-error-mode`. Candidate queue172 owns per-process mode query
and copied set separately from immutable PE metadata. Both genuine ARM64/x86
error-mode probes pass,61 exact stdout bytes, exit0 and zero pending/pages:
[class-independent evidence](docs/desktop/process-error-mode-evidence.json).
HOST state/isolation/refusal tests, AROS/assembly compilation, image-query
regression and full172-patch isolated-index replay pass. The owner/controller
changes are staged for local integration; no broad NtSetInformationProcess,
child inheritance or native AROS error-dialogue policy is claimed.

Queue171 normalizes empty class descriptors; genuine Windows ARM64 and x86
class probes pass, including nonempty refusal without key creation, all public
handles closed, exact62-byte stdout, exit0 and zero pending/retained pages.
See [class evidence](docs/desktop/empty-registry-class-evidence.json).
Full171-patch isolated-index replay matches the candidate tree.

[Windows folder profile](docs/desktop/windows-folder-profile-evidence.json)
passes the IDENTICAL original x86 PE across the causal controls: missing env251;
env only252/NOT_SUPPORTED; normalized class252/access denied; owned ProfileList
253/missing Wine username; WINEUSERNAME makes every API assertion pass. Final
`artifacts/w-bnet-folders-profile-cleanup` is strict DIAGNOSTIC_PASS:53-byte stdout,
exit0 and zero resources. It observes2classes/2slots before normal destruction;
both full-cache and absent-cache fixture assumptions were inappropriate. The
custom observe mode requires exact stdout and preserves all final zero checks;
standard W-CON keeps its full-cache assertion.

The versioned profile `profiles/windows-local.json` supplies Windows base folders,
environment including WINEUSERNAME, and owns only Software ProfileList metadata.
Wine writes its profile registry values through normal calls. No Battle.net
folder is precreated. Other machine rights remain unchanged. Standard paths
resolve; native directory creation/security descriptors and NtDeleteKey0x8e
remain separate capabilities. GetUserNameW in pinned Wine reads WINEUSERNAME;
Shell32 USERPROFILE expansion uses its result unchecked on failure, explaining
the corruption mechanism. Actual installer valid-path rerun remains required.

Observed folder-debug probe/source/builder snapshots are retained with verified
hashes. The maintained folder source was restored to the original and rebuilt:
`artifacts/w-bnet-folders-current-x86-pe` is byte-identical to every original
negative/positive control PE. The instrumentation was diagnostic only.

Next: locally integrate queue172 and controller, then run the real installer
with the owned prefix and file-create observer (AROS_CREATE_KIND=create,
AROS_DIRECTORY_CREATE_LIMIT=1). It captures the first non-FILE_OPEN request,
including temp-file creation, and its actual SD/DACL. Implement only real
request semantics after that capture; no malformed-path directories or fake
successes. No browser/HTTPS/login/native-M1 acceptance.


## Quota and cleanup

Watcher PID4155, original session30474:
`python3 ~/.local/share/codex-quota/aros-watch.py`. State:
`~/.local/share/codex-quota/aros-watch.json`. Last09:04UTC94%, next09:34UTC,
interval30minutes. Below20%: close active operations, update this document, pause
the goal and stop. An absent/error reading is unknown, not unlimited quota.

All earlier runtime/build handles are terminal. Four owned terminal FAILED
profile disks/bundles were retired under locks after no-open-file checks; each
has a `retired-runtime-files.json` with hashes. Captures, serial, frames, source
identities, passing receipts, SDKs and reference images are preserved. Owner
integration task branches were merged locally/deleted; active source worktrees
remain for frozen binaries/diagnosis. Never clean another agent's resources.

Earlier broad build cleanup is recorded in `artifacts/build-cleanup-20261101/`
and `../Build/README.md`; xSysInfo's retained material has its own RETENTION.md.
Historical details live in Git/NOTES.md rather than stale live-operation entries.

## Questions and follow-ups

Where is the working D4Mac prefix on John's M5? Standard locations on the workspace
Mac did not contain it. Its installed public client binaries could help dependency
comparison, without copying login tokens or credentials. This does not block work.

Native GUI last-error propagation needs a scoped follow-up: PE Win32u failure
set Native50 while x86 retained stale126. Unix Wine updates both TEBs; PE
ntdll/error.c updates Native only. Preserve the intended contract locally;
do not blindly copy every error or modify FEX. Earlier STATIC/class failures
were incomplete GUI profiles, not proof of class/module defects.

Current NT-directory support is synchronous, NULL search expression only, with
classes1/3 and owned controller-local cursors. Cross-process sharing, wildcard
search and asynchronous semantics are separate work. Custom console receipts do
not inherit standard W-CON fixture file/thread claims. Keep compilation, HOST,
component integration, coherent qualification and real application operation
separate in every result.

John owns physical GPU/M1 work. Before any future target access reread native
milestones/hold and target-control procedure; a running proxy is not a hardware
lease. No physical access is needed for this current diagnosis.
