<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows write-copy protection diagnostic

Build `win-memory-cow.c` as a PE32 console with the pinned llvm-mingw i686
compiler (`-std=gnu11 -Wall -Wextra -Werror -O2 -static`). Run it through the
maintained LinuxHost/Wine prefix. It creates and removes its own8KiB temporary
file in `C:\cef-probe`; no Battle.net process or CEF DLL is needed.

Three cases query page protection, modify a byte and call VirtualProtect to make
the page readonly. The private allocation is a control. The executable's writable
image page and FILE_MAP_COPY view exercise Windows copy-on-write metadata.
After writing, both VirtualQuery.Protect and VirtualProtect's old-protection
result must report PAGE_READWRITE(4). The file-backed case also checks that an
independent readonly view retains its original byte. A second page must retain
its initial copy protection. Executable copy views must become
PAGE_EXECUTE_READWRITE, retaining execution permission. Repeated writes and a
write after restoring copy protection must remain valid.

The restore requests the original protection returned by the initial query,
not the post-write PAGE_READWRITE value: Windows rejects requesting READWRITE
on a FILE_MAP_COPY view (Wine's is_compatible_protection tests cover this).
The test does not qualify persistent dirty-page history immediately after a
protection change; that is a separate TODO in upstream Wine's tests.

The pinned Wine11.0 kernel32 virtual-memory tests document this expectation in
`test_mapping_protection` (`prot_after_write` and corresponding `todo_wine_if`
checks). This probe uses an independent small fixture and reports each case.
It checks Windows protection semantics, not Linux fork copy-on-write support.

On the api36s baseline, PRIVATE reports4/4, while IMAGE and FILE_COPY both retain
8/8 (PAGE_WRITECOPY), giving exactly two failed cases. Source and guest log:
`Build/w-linux-launch/memory-cow1-current.log`. This is a reproduced defect,
not a passing acceptance result.
