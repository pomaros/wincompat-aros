<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Vulkan and Direct3D 12 on AROS

## Layers

| Layer | Runs in | Component |
|---|---|---|
| Direct3D 12 | Windows guest | vkd3d-proton `d3d12.dll`, x64 under FEX or native ARM64 |
| Vulkan for Windows | Windows guest | Wine `winevulkan` PE side, then Win32u's Vulkan implementation |
| Command transport | Windows guest | Mesa's Venus driver, AROS restricted-domain renderer |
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

## Presentation

Wine's AROS user driver creates the host surface for a window in its
`vulkan_surface_create` callback. The surface names the native Intuition window
of the HWND; the native renderer creates a WSI surface on that window and
presents there. Win32u's client surface tracks moves and resizes.
