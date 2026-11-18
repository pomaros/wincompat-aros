<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Upstream defects fixed in our third-party queues

The W-GFX Windows stack carries two small queues in this directory:
`mesa-26.0.0-venus-windows.diff` (Mesa's Venus driver as the Vulkan library
of a Windows process on AROS) and `dxvk-2.7.1-llvm-mingw.diff`.
`tools/build-gfx-windows.sh` applies them. Most of the Mesa queue is our own
design (the avs transport, the `venusvk.dll` name, the present hook of the Wine
user driver in place of GDI, semaphores signalled by an empty batch); the entries below are defects in upstream code, each with the
release at which it was last seen. Recheck them when a pin moves. Nothing is
submitted upstream without John's go-ahead and a contribution policy that
accepts LLM-written code ([SOURCES](../docs/SOURCES.md#our-patch-queues-and-upstream-contributions)).

| Project | Last seen | Defect | Our fix |
|---|---|---|---|
| Mesa | 26.0.0 | `src/util/detect_arch.h` excludes ARM64EC only through `_M_ARM64EC`; LLVM-MinGW's ARM64EC compiler defines `__arm64ec__`, `__x86_64__` and `__x86_64` instead, so Mesa compiles SSE paths and fails in `mmintrin.h`. | Treat `__arm64ec__` as AArch64/ARM64EC and never as x86-64. |
| Mesa | 26.0.0 | Venus builds its WSI for Windows but its instance extension table has no `VK_KHR_win32_surface`, so DXVK's instance creation fails. | Advertise `VK_KHR_win32_surface` when `VK_USE_PLATFORM_WIN32_KHR`. |
| DXVK | 2.7.1 | `src/util/config/config.cpp` uses `std::transform` without `<algorithm>`; LLVM-MinGW's libc++ does not provide it transitively. | Include `<algorithm>`. |
| DXVK | 2.7.1 | `DxvkPipelineManager::createNullFsPipelineLibrary` emplaces with an empty key tuple; libc++'s key extraction instantiates `tuple_element<0, tuple<>>` and fails to compile. | Pass the (default) key in the key tuple. |
| Mesa | 26.0.0 | Venus's async present thread submits `vkQueueSubmit(0, NULL, fence)` on the application's queue while the application may be inside `vkQueueSubmit2` on the same queue (`vn_wsi_flush` only waits for the queue mutex to be free, it does not hold it), and both share `queue->storage`; the second submission encodes a `VkSubmitInfo` as a `VkSubmitInfo2` and the renderer's decoder turns fatal. | A per-queue `submit_mutex` around `vn_queue_submit`. |
| Mesa | 26.0.0 | With clang targeting ARM64EC (LLVM-MinGW), the generated entrypoint tables reference each driver function by its plain name as a weak symbol with a 0 default; the implementation is named `#name` and the plain name is only an anti-dependency alias, so every table entry resolves to NULL and the linker drops the driver (66 KiB of code instead of 791 KiB). The MSVC path uses `/alternatename`, which the MinGW linker driver ignores. | In `vk_entrypoints_gen.py`, the table file references the mangled name through an asm label (`VK_ENTRY_ASM`), which resolves to the implementation or to NULL. |
| Mesa | 26.2.5 | Venus vtest spins at EOF while waiting for a renderer reply. `read()` returns zero without reducing the remaining byte count. | Retry interrupted reads and use the existing connection-failure path on EOF. Carried in `mesa-26.2.5-venus-linux-present.diff`. |

## Wine unix side (Linux personality)

`wine/` holds the queue for the Wine 11.0 that runs as a Linux program under
LinuxHost (`references/wine-wincompat`, built into `Build/w-unix-wine`; with
`0002-win32u-aros-user-driver.patch`, our AROS user driver over
`/dev/aros-display`, into `Build/w-unix-wine-aros`). 0002 is our own design,
not an upstream defect.

| Project | Last seen | Defect | Our fix |
|---|---|---|---|
| Wine | 11.0 | `map_free_area` (used for every allocation with a low or high limit, such as WoW64's allocations above 4 GiB, and for top-down thread stacks) probes the address space one alignment step at a time through memory it has no view for: host libraries and, under LinuxHost, the 1 GiB the AROS kernel keeps. Each failed step is one mmap round trip, so one allocation could take minutes. Wine also rewrites `WINEPRELOADRESERVE` for every child process, so that variable cannot carry the host range. | `0001-ntdll-skip-host-mappings-in-map_free_area.patch`: on `EEXIST`, `try_map_free_area` reads `/proc/self/maps` and jumps past the mapping in the way (LinuxHost lists the kernel range there). |
