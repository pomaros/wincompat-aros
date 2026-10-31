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
