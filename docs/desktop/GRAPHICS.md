<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Vulkan and Direct3D 12 on AROS

## Layers

| Layer | Runs in | Component |
|---|---|---|
| Direct3D 12 | Windows guest | vkd3d-proton `d3d12.dll`/`d3d12core.dll`, DXVK `dxgi.dll` |
| Vulkan for Windows | Windows guest | Wine's `vulkan-1.dll` and `winevulkan.dll`, with win32u's Vulkan driver (ARM64, or ARM64X for x64 programs) |
| Host Vulkan of win32u | Windows guest | Mesa's Venus driver as `venusvk.dll` (ARM64, or ARM64EC for x64 programs) |
| Command transport | Windows guest | avs calls (private syscall 0x1000) to the process controller |
| Command execution | Native AROS service | virglrenderer's Venus renderer (`vkr_renderer_*`) |
| Vulkan for AROS | Native AROS | `vulkan.hidd` loader, any registered driver |
| Driver | Native AROS | `lavapipe.hidd` (Mesa lavapipe over llvmpipe); later a GPU driver |
| Presentation | Wine's AROS user driver, then native AROS | The driver's Vulkan surface hands each frame to the controller, which writes the Intuition window of the HWND |

## Native Vulkan

`vulkan.hidd` uses upstream's OOP subclass interface, version 4. The loader
asks the default public screen's display driver for a `CLID_Hidd_Vulkan`
object through `CreateObject`. A missing object selects the software
`hidd.vulkan.lavapipe` fallback. The application's instance-create information
reaches the driver through the version-4 interface. Driver entry points are
resolved through `GetInstanceProcAddr` and `GetDeviceProcAddr`.

`lavapipe.hidd` supplies an OOP subclass backed by Mesa 26.2.5 lavapipe,
llvmpipe, gallivm and the target LLVM. It uses stdc/posixc allocation and EL0
executable JIT pages. `venus.hidd` supplies `hidd.vulkan.venus`; the virtio-gpu
display returns that object when available. This AROS Venus path uses a local
renderer over lavapipe. John's question to Nick concerns that local renderer's
fit with the display-driver model; the question has been sent.

The Wine controller is a headless consumer. It opens `lavapipe.hidd`, creates
`hidd.vulkan.lavapipe` directly with the interface-version tag and supplies its
instance entry point to `venusrenderer.library`. Driver selection for this
consumer can adopt upstream's compute registry when that interface is provided.
There is no callback registration table or `ENV:SYS/Vulkan.default` selection
in this model. The private AGX Vulkan driver requires its own interface-4 port
and native qualification after a native pin update.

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
a resident service. The transport can carry a GPU driver once native driver admission and selection
are implemented and qualified.

## LinuxHost device buffers on M1

An AROS producer can hand LinuxHost a mapped native DMA descriptor at startup
with `--dma-fd NATIVE:GUEST`. LinuxHost imports the backing on its controller
task and consumes the native descriptor after installing the Linux descriptor.
The Linux file description retains a fixed-size buffer. Descriptor transfer
uses the same Unix socket queue as memfd. Each live mapping retains the
import independently of the file description.

The physical M1 RAM diagnostic on core `bcb6944fb4` used an AGX export in both
polling mode and `--served --smp --native-io`. The Linux fixture checked
20,480 words, a 64 KiB file offset, access modes, preservation of page
protection across partial unmap and fork, and transfer through `SCM_RIGHTS`.
It observed the child's update after both Linux descriptors were closed.
The kernel's page, domain and shared object counts returned to zero. The
existing 4096-word memfd fixture also passed in served mode.
[Linux fixture](../../tests/linux/dma-buffer.c).

The Venus socket endpoint still needs to supply these file descriptions
during resource creation. A Linux Venus Vulkan workload and Wine's window
presentation are subsequent integration checks.

## Venus in a Windows process

A Windows program loads Wine's `vulkan-1.dll` and `winevulkan.dll`, the guest
build that holds both halves of winevulkan in one module
(`wine-aros/tools/build-guest-winevulkan.py`). Through win32u's Vulkan driver
they reach `venusvk.dll`, Mesa's Venus driver built with LLVM-MinGW
(`tools/build-gfx-windows.sh`, queue in `third_party/`), which win32u loads as
its host Vulkan. Its renderer interface
is the avs API of `../aros-core` (`venus/avs.h`); `src/guest/venus` implements
it in the guest. Every avs call is the private syscall 0x1000 through ntdll's
`__wine_syscall_dispatcher`; results come back in the TEB mailbox, and larger
data (capsets, command streams, wait lists) in a 4 MiB staging region shared
with the controller.

The controller (`src/aros/venus_host.c`, built with `--venus-sdk`) opens
`lavapipe.hidd`, creates its OOP object and hosts `venusrenderer.library` over it. Blob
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

The AROS user driver in the guest win32u implements Wine's Vulkan driver
interface (`pVulkanInit`). Venus has no presentation protocol: its WSI lives in
the process and swapchain images are CPU-mapped device memory. So the driver's
`vulkan_surface_create` creates a Win32 surface on Venus with a private
structure in its `pNext`, a present hook. Mesa's WSI refuses a surface without
one; its GDI path is gone, and `venusvk.dll` imports no `gdi32`.

`vkQueuePresentKHR` goes through win32u and Venus's WSI. Once the frame's fence
has signalled, the hook sends the frame's guest address, pitch, size and the
client area's offset as packet 14. It may come from any thread of the process,
as Venus presents from its own thread. The controller accepts a range only
inside one mapped Venus region, reads it through its own alias, never through a
guest pointer, and copies it to the window with `WritePixelArray`. The packet is
synchronous, so the image goes idle only after the copy.

The last frame stays with the native window. It replaces the window's DIB when
the window opens, moves or repaints. Win32u's client surface recomputes the
client offset before each present.

The controller reads every Vulkan frame back from the window and compares each
pixel with the exact image in `tests/w-gfx/d3d12tri_reference.h`, the same
reference the test checks its readback against. Any differing pixel fails the
rundown, and `--wine-window-reference` requires three frames of 4096 pixels each,
all from `source=vulkan`.
A controller built with the reference off by one diagonal counts the 48 pixels
of that diagonal in each frame and fails, with the program unchanged.

## The desktop session window

The kernel's desktop hold ends the guest's session: when it expires it stops
every CPU. The hold loop runs at priority -5, so a busy guest starves it past its
deadline and it fires at the first idle moment, which looks like a hang in
whatever was about to block. The base image's window is 120 s. Venus runs ask
for a longer one (`qemu-product-check --session`).

## Reservations

FEX reserves 512 MiB at a time, a dozen times in a Direct3D 12 process. The
kernel keeps no per-page record for a reservation: records and the backing ledger
are chunks of 512 pages attached at the first commit, and the alias index is one
table of the service, sized by the page arena.

## The lot

The gate family in `tools/gfx-lot/` exercises one kernel cohort and one
Windows stack: native Vulkan, the Windows ARM64 Vulkan triangle, D3D12 ARM64
offscreen and in a window, the same program in x64 under FEX, then the ARM64,
Box64EC and FEX regressions. `build-stack.sh` builds its inputs. Evidence:
[gfx-windows-evidence.json](gfx-windows-evidence.json).

EDK2 occasionally never leaves its logo, polling a delay loop before its boot
manager. `qemu-product-check --boot-stall` ends such a run; the lot relaunches it
once and logs it. It is a stall before AROS exists, not a verdict on the stack.


## Qualification cohorts

[Sync-branch evidence](gfx-sync-evidence.json) binds native lavapipe, Venus,
ARM64 Vulkan/D3D12, displayed D3D12, FEX x64, CPU/exception regressions and the
negative pixel control to core `fed9e79be2`. These are QEMU results.
[Main integration evidence](gfx-main-evidence.json) binds the fresh SDK to
`be6ff43dc6`, including upstream `6fabae71cb` and both local policy commits.
Fourteen positive QEMU gates pass. Read-only framebuffer captures match all
4096 displayed pixels for ARM64 and FEX x64; the changed-diagonal reference
fails with exactly 144 mismatches. One FEX CPU attempt stopped in EDK2 before
AROS and its single fresh-profile retry passed. Windows verdicts remain
component diagnostics with an equivalence-checked kernel override. Historical
receipt identities retain their original commits.
DXVK D3D11 and the physical M1 require their own gates.
