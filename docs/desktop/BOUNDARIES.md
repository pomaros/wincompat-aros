<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Wine GUI and translation boundaries

## GUI source findings

Inspection uses the Wine baseline and backend commit recorded in
[build evidence](build-evidence.json). These are source/build findings,
not working desktop behavior.

| Boundary | Pinned source | Consequence |
|---|---|---|
| GUI syscall table | dlls/win32u/main.c and syscall.c | The PE module gets ntdll's dispatcher. Host init registers service table 1 through KeAddSystemServiceTable. The current console NT transport needs a distinct GUI dispatch implementation. |
| Unix initialization | win32u DllMain | __wine_init_unix_call and WINE_UNIX_CALL invoke the host half; merely installing win32u.dll supplies no window provider. |
| Windows callbacks | user32/user_main.c; win32u/message.c | user32 installs PEB.KernelCallbackTable; win32u invokes KeUserModeCallback for window procedures. Calls must return into the correct isolated Windows thread with bounded marshalling and nested-call lifetime. |
| Window/message ownership | win32u/window.c and message.c | Wine server requests own state beyond a native AROS Window. Preserve that Windows state and ordering instead of substituting a native test window. |
| Loader dependencies | Actual PE import inventories | user32/GDI introduce CRT, advapi32/sechost and further delayed imports. Distinguish immediate import closure from optional paths; a missing runtime dependency is not a rendering failure. |

The implementation decision must resolve where the Wine host-side GUI code runs,
how its guest pointers are represented, and which Wine server semantics are
provided. Native code cannot dereference private Windows addresses. Keeping
Windows window procedures and controls in the genuine PE modules is required.
The [first runtime exploration](loader-evidence.json) observes loader progress
and additional image mappings. Its 35-second observation ends during loading,
without an unsupported-service stop. Extend bounded inspection to initialization
before choosing backend changes. The diagnostic PE creates a real EDIT child and dispatches
messages, but does not implement the complete document/multi-instance acceptance.

## FEX ARM64EC source findings

The existing inspection clone is pinned at
`d321f49fb5551b7e7ad0e09eee73940bf236e370` in sources.lock.json. It is not a
complete configured translator build and is not selected merely by this audit.

- Source/Windows/ARM64EC/CMakeLists.txt builds arm64ecfex using FEXCore objects,
  CommonWindowsRuntime, ntdll_ex, C++ runtime and unwind support.
- ARM64EC/BTInterface.h declares process/thread initialization, context recovery,
  memory allocation/protection/map notifications and code-cache invalidation.
- ARM64EC/Module.cpp reads ARM64EC load-config/CHPE redirection metadata from
  ntdll, discovers Wine syscall numbers and invokes native NtContinue,
  NtAllocateVirtualMemory, NtProtectVirtualMemory and NtRaiseException.

Consequently, the qualified plain ARM64 ntdll is not evidence that this path is
ready. An ARM64EC DLL/toolchain cohort, context/exception boundary and executable
memory model must be accounted for. Compare a direct FEXCore host integration
and other translator candidates before selecting an approach. Neither the GUI
build nor these findings establish x64 execution. W-XLT still requires a real
translated Windows PE using Wine services under AROS/QEMU.

## CRT initialization dependency

The extended loader exploration reaches actual DLL initialization and exits with
STATUS_DLL_INIT_FAILED. The observed SystemBasicInformation refusal is not by
itself a diagnosis: kernel32/kernel_main.c process_attach ignores that return.
The final NLS request before failure is type11/codepage20127. Wine's
msvcrt/mbcs.c create_mbcinfo selects ASCII for the C locale and fails if GetCPInfo
cannot load it; msvcrt/main.c rejects process attachment when locale setup fails.
The maintained integration stages 1252 and437 but not the pinned c_20127.nls.
The [entry/return capture](ascii-evidence.json) confirms STATUS_OBJECT_NAME_NOT_FOUND
for ASCII after successful case/1252/437 queries. The integration exposes
--wine-nls-codepage 20127 to stage the genuine pinned file. This corrects the
missing data without manufacturing a codepage or changing kernel behavior;
a fresh AROS debugger capture verifies all66082 bytes, page padding and success.
Subsequent GUI initialization must be observed separately.

## Box64 alternative: inspect implementation, not the option label

The comparison clone is pinned in sources.lock.json and has a fetch-only remote.
The top-level README describes Linux userspace emulation, but the actual
wine/box64ec/CMakeLists.txt defines a distinct PE DLL plus a C interpreter target,
with Wine OS adapters instead of the default ELF/Linux frontend. It links an
ntdll import library and compiler runtime, and disables SVE state for ARM64EC.
box64ec_dispatch.c contains guest-context construction and exception delivery
through NtRaiseException; box64ec_transition.c handles hybrid code transitions.

The top-level ARM64EC option still says “no emulation yet” and docs/WINE.md calls
it future work; those labels are insufficient to reject the implementation or
claim it works. Treat it as a second concrete source candidate requiring build
and runtime evidence. Its C interpreter path may reduce the initial integration
surface, but exception/context metadata and NT memory semantics are still required.
This comparison does not select an emulator or count as x64 execution. Preserve
both candidates until their toolchain and minimum NT dependencies are measured.

## Realtime initialization service

After ASCII data is present, startup reaches NtQuerySystemTime0x5a. The native
controller originally held it for debugger inspection. Patch0031 and integration
99db4af supply a copied protocol20 request backed by shared AROS CLOCK_REALTIME.
[Native evidence](realtime-evidence.json) verifies actual Wine return status and
Windows epoch output. Keep system wall time distinct from the counter epoch
used for waits; this change does not implement arbitrary system-information classes.

## Actual GUI entry

The [user32 initialization capture](user-init-evidence.json) verifies real
control forwarding tables and the PEB callback table at syscall0x147a.
[Win32u port requirements](WIN32U-PORT.md) describe the complete initialization
side effects and the guest/native implementation boundary to prototype. The
host code is not made portable by merely compiling its PE syscall wrappers.

## Measured ARM64EC toolchain and runtime gaps

The installed LLVM22 compiler accepts `--target=arm64ec-w64-windows-gnu` and
produces `IMAGE_FILE_MACHINE_ARM64EC` for a freestanding exported C function.
The commands, object inspection and tool hashes are retained in
`artifacts/w-xlt-arm64ec-toolchain/result.json`. This is an object-format probe,
not a translator build. The `arm64ec-w64-mingw32-clang` driver required by the
pinned Box64 toolchain file is absent from the global PATH. The isolated
[LLVM-MinGW20261020 archive](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261020)
supplies the driver, headers and runtime libraries without changing existing
toolchains. Its release digest was verified before extraction; provenance is
recorded in `../Build/w-xlt-toolchain/provenance.json`. The unmodified pinned Box64EC source builds with this toolchain;
[DLL evidence](box64ec-build-evidence.json) verifies ARM64EC machine type, CHPE
metadata, ten interface exports and72 imports from ntdll alone. All imported
names exist in the console ntdll, which does not establish ABI or service
compatibility. Runtime qualification remains separate. Compiler target support alone
does not supply mingwex, builtins or the MinGW headers.

Source inspection of Box64's pinned `wine/box64ec/box64ec_thread.c` shows that
ThreadInit requires a CHPE_V2_CPU_AREA_INFO, emulator stack bounds, AMD64 context
and per-thread emulator state. `module.S` consults PEB.EcCodeBitMap on hybrid
transitions. `box64ec_syscalls.c` discovers the Wine syscall dispatcher and
NtContinue ID; `module.S` resumes a full ARM64 context through that dispatcher,
with a Windows SVC fallback. The fallback is not an AROS service path.
The plain ARM64 console cohort does not establish these hybrid loader, bitmap,
thread-area or context contracts. An ARM64EC-aware Wine cohort and explicit
native context boundary are prerequisites for selecting this integration path.

Box64EC's C interpreter is the first integration prototype because its unmodified
PE DLL links with a measured ntdll-only import boundary and an available pinned
cross-toolchain. FEX remains an alternative; no performance or compatibility
comparison is claimed. [Reproduction](BOX64EC-BUILD.md) and the evidence receipt
bind this prototype. Wine's ARM64EC loader/runtime and the real x64 fixture must
work under AROS before W-XLT can pass.
