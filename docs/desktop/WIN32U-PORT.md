<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Porting the Wine GUI implementation boundary

## Proven entry point

The [native capture](user-init-evidence.json) reaches real user32 process
initialization and NtUserInitializeClientPfnArrays, syscall0x147a. It verifies
17 ANSI and17 Unicode procedure slots,11 empty workers, the PEB callback table
and the ntdll Button/Edit forwarding functions. The initial inspector expected
raw user32 addresses and failed; ntdll/rtl.c explains the actual indirection.
The corrected capture and symbol checks establish the contract. This is not
window creation, and the syscall is not implemented by the current backend.

The [layout fixture](../../tests/w-gui/user-layout.c) checks the pinned table
sizes, offsets, control indexes and syscall ID in every GUI probe build.
The build receipt binds its header inputs. Adding the gate leaves the Windows
probe binary unchanged.

## Initialization is more than a procedure registry

Wine win32u/class.c copies the procedure table and runs init_user once. That
routine initializes startup information, shared session state, GDI, system
parameters, window station and the desktop class. Returning success after
copying procedure addresses would omit necessary semantics. Preserve the
initialization sequence and subsequent Windows window/message behavior.

## Implementation direction to prototype

Prototype reuse of Wine's win32u implementation within the isolated compatibility
address space, keeping Windows pointers and callback execution there. Native AROS
providers own window handles, input and presentation through copied or explicitly
shared buffers. Wine server state and cross-instance ownership require a separate
service boundary; native code must not dereference guest pointers.

This is a candidate implementation route, not a qualified architecture change.
Measure its build/runtime dependencies before replacing the console transport or
publishing a GUI success. A complete native win32u port would instead require
per-call pointer marshalling, TEB/PEB adaptation and callbacks throughout its code;
compiling a Unix module for AROS alone cannot resolve those address-space issues.

The source experiment demonstrates that ordinary Windows PE compile flags do
not build the host logic unchanged. Six representative files encounter the GDI
Unix-side guard. Enabling WINE_UNIX_LIB also activates incompatible CRT/header
paths, including an ARM64 setjmp/register-name collision with keyboard macros.
The experiment used a declaration-only pthread model to expose dependencies;
it provides no runtime implementation, object build or ABI evidence. Do not ship
that model or bypass header guards merely to obtain a passing compilation.

The next implementation batch must establish an explicit guest build profile:

- Port the selected Win32u host primitives to a Wine-private abstraction backed
  by NT services; do not create another generic AROS POSIX provider.
- Define the CRT, exception and callback ABI deliberately, then compile/link the
  genuine class/window/message/GDI code with resolved imports.
- Connect Wine server/session initialization and a native window provider with
  explicit object ownership, event delivery and cleanup.
- Qualify the existing window/edit probe before the document and concurrent
  instance acceptance. Preserve the complete W-CON regression as the baseline.

No success reply for0x147a, no GUI rendering and no x64 execution are claimed by
this source audit. The goal's W-GUI/W-APP/W-XLT requirements remain unchanged.
