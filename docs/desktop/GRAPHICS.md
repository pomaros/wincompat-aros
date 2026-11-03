<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Vulkan and Direct3D 12 on AROS

## Layers

| Layer | Runs in | Component |
|---|---|---|
| Direct3D 12 | Windows guest | vkd3d-proton `d3d12.dll`/`d3d12core.dll`, DXVK `dxgi.dll` |
| Vulkan for Windows | Windows guest | Mesa's Venus driver as `vulkan-1.dll` (ARM64, or ARM64EC for x64 programs) |
| Command transport | Windows guest | avs calls (private syscall 0x1000) to the process controller |
| Command execution | Native AROS service | virglrenderer's Venus renderer (`vkr_renderer_*`) |
| Vulkan for AROS | Native AROS | `vulkan.hidd` loader, any registered driver |
| Driver | Native AROS | `lavapipe.hidd` (Mesa lavapipe over llvmpipe); later a GPU driver |
| Presentation | Native AROS | WSI surface bound to the Intuition window that owns the Windows HWND |

## Native Vulkan

`vulkan.hidd` opens the drivers named in `ENV:SYS/Vulkan.default`; each one
registers a GPU with its callbacks. Global functions are the loader's. Once an
instance or device exists, `vkGetInstanceProcAddr` and `vkGetDeviceProcAddr`
return the driver's own functions, as an ICD loader does, so an application
gets every Vulkan function with the driver's exact semantics.

`lavapipe.hidd` links Mesa lavapipe statically with llvmpipe, gallivm, the
Vulkan runtime and the target-side LLVM. It registers one software GPU and
resolves every callback through lavapipe's ICD entry point. The llvmpipe screen
uses the null software winsys: lavapipe owns its images and presentation copies
them out. Mesa allocates through stdc and posixc directly, with no allocator
override, and LLVM's JIT code lives in kernel pages that are executable at EL0.

`VulkanTriangle` is the native gate. It renders one triangle whose vertices sit
a quarter pixel off the grid, so no pixel centre lies on an edge and the exact
coverage is known without a fill rule. It checks all 4096 pixels, waits on a
fence and a timeline semaphore, shows the image in an Intuition window, reads the
window back and runs three cycles: the first two fill the driver's and the pixel
transfer's caches, the third must give back every byte it takes. The QEMU gate
is `tools/run-gfx-native.py`.

## Crossing the restricted-domain boundary

Win32u and the Unix half of `winevulkan` run inside the restricted domain.
Native code never dereferences a guest pointer, so a native driver cannot be
called function by function with guest structures. Vulkan also needs memory
both sides see: `vkMapMemory` returns a guest pointer to memory the driver
writes.

The transport is Venus, the protocol Mesa and virglrenderer use between virtual
machines and their hosts:

- The guest driver serialises Vulkan commands into rings and command streams in
  shared memory. A frame's commands cross the boundary as a few submissions,
  not one call each.
- The native renderer decodes them and calls the native Vulkan driver.
- Device memory a guest maps is backed by restricted-domain shared pages with a
  native alias; the native driver imports it with `VK_EXT_external_memory_host`.
- Fences and timeline values are renderer sync objects that the native service
  signals and the guest waits on through the domain's wait services.

The Venus renderer interface is small: submit and wait, shared memory create and
destroy, buffer objects from device memory, and sync objects. The AROS backend
implements it over restricted-domain services, as `vn_renderer_vtest.c` does
over a socket. The native side embeds virglrenderer's `vkr_renderer_*` API in
a resident service. The same transport later carries a GPU driver unchanged.

## Venus in a Windows process

A Windows program loads `vulkan-1.dll`, Mesa's Venus driver built with
LLVM-MinGW (`tools/build-gfx-windows.sh`, queue in `third_party/`). It
exports `vkGetInstanceProcAddr`, which is all vkd3d-proton, DXVK and plain
Vulkan programs ask for, besides the ICD entry points. Its renderer interface
is the avs API of `../aros-core` (`venus/avs.h`); `src/guest/venus` implements
it in the guest. Every avs call is the private syscall 0x1000 through ntdll's
`__wine_syscall_dispatcher`; results come back in the TEB mailbox, and larger
data (capsets, command streams, wait lists) in a 4 MiB staging region shared
with the controller.

The controller (`src/aros/venus_host.c`, built with `--venus-sdk`) opens
`vulkan.hidd`, finds lavapipe and hosts `venusrenderer.library` over it. Blob
memory and the staging region are restricted-domain shared objects: the guest
maps them, the controller holds a native view of each one (API35 `map_shared`)
for the renderer. Sync waits never block the controller: it defers them and
completes them from its poll loop (`avs_sync_ready`).

The AROS renderer has no sync files. A wait semaphore that Venus imports as
already signalled (WSI acquire) is signalled on the renderer by an empty batch
on the same queue just ahead of the waiting batch; with that, Venus keeps
`VK_KHR_synchronization2`, `VK_KHR_swapchain` and Vulkan 1.4, which DXVK and
vkd3d-proton require (1.3).

Wine needed six ntdll services for these programs (wine-aros patches
134-139): NtGetNextThread, guest NtDelayExecution, debug output through the
unix call stub, device information for files and output streams, unwound C++
exception contexts and NtWriteFile over 128 bytes. The controller adds
NtYieldExecution, PEB.ApiSetMap (the UCRT apisets, from `apisetschema.dll`),
stderr to the debug log and stdout echo for graphics runs.

## Direct3D 12

`tests/w-gfx/d3d12tri.c` renders the triangle of `VulkanTriangle` through
`D3D12CreateDevice`: vkd3d-proton finds the adapter through DXVK's DXGI, both
on Venus. It draws into a 64x64 render target, copies it to a readback buffer,
checks all 4096 pixels against the exact coverage, waits on a fence through an
event, releases the device to a zero reference count and repeats three times.
The ARM64 build passes on AROS/QEMU; its twelve vkd3d-proton worker threads are
joined before exit.

## Presentation

Wine's AROS user driver creates the host surface for a window in its
`vulkan_surface_create` callback. The surface names the native Intuition window
of the HWND; the native renderer creates a WSI surface on that window and
presents there. Win32u's client surface tracks moves and resizes.
