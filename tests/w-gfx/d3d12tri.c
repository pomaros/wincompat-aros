/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 John Knipper */

/*
 * A Windows program on AROS renders one triangle through Direct3D 12:
 * vkd3d-proton translates it to Vulkan, which Mesa's Venus driver carries to
 * the native renderer. Every pixel is checked against the exact coverage of
 * AROS's VulkanTriangle, the fence must reach each signalled value, and the
 * device must be released completely; the cycle runs three times.
 *
 *     [W-GFX] d3d12 <arch> adapter=<name> pixels=4096 mismatches=0 sync=1 released=1 cycles=3 PASS
 *
 * Built with W_GFX_PRESENT, it renders into the back buffer of a DXGI swap
 * chain on a 64x64 popup window and presents it; the AROS controller reads
 * the AROS window back. The verdict then names the mode "window".
 */

#define COBJMACROS
#define WIDL_C_INLINE_WRAPPERS  /* struct returns, such as heap start handles */
#include <windows.h>
#include <initguid.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "d3d12tri_shaders.h"

#define SIZE 64
#define PIXELS (SIZE * SIZE)
/* Software rendering under QEMU TCG can take minutes; the harness bounds the run */
#define WAIT_MS 300000
#define ROW_PITCH (SIZE * 4)    /* already a multiple of 256 */

#if defined(__x86_64__)
#define ARCH "x64"
#else
#define ARCH "arm64"
#endif
#ifdef W_GFX_PRESENT
#define MODE " window"
#else
#define MODE ""
#endif

/* The coverage of VulkanTriangle: corners a quarter pixel off the grid, so
 * no pixel centre lies on an edge. D3D's NDC y points up, Vulkan's down. */
static ULONG expected(int x, int y)
{
    if (x >= 8 && y >= 8 && x + y <= 63)
        return 0xff0000ffUL;    /* R=255 G=0 B=0 A=255, little-endian RGBA */
    return 0xffff0000UL;        /* the clear colour R=0 G=0 B=255 A=255 */
}

#ifdef W_GFX_PRESENT
/* The window must show exactly that: the CRC-32 of its RGB bytes, row by row,
 * which the AROS controller compares with what it reads back. */
static ULONG window_crc(void)
{
    ULONG crc = 0xffffffffUL;
    int x, y, channel, bit;

    for (y = 0; y < SIZE; y++)
        for (x = 0; x < SIZE; x++)
            for (channel = 0; channel < 3; channel++)
            {
                crc ^= (expected(x, y) >> (8 * channel)) & 0xff;
                for (bit = 0; bit < 8; bit++)
                    crc = (crc >> 1) ^ (0xedb88320UL & -(crc & 1));
            }
    return ~crc;
}
#endif

struct vertex { float position[3]; float colour[4]; };

static const struct vertex vertices[3] =
{
    {{-0.7421875f,  0.7421875f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f}},
    {{ 0.7578125f,  0.7421875f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f}},
    {{-0.7421875f, -0.7578125f, 0.0f}, {1.0f, 0.0f, 0.0f, 1.0f}},
};

struct cycle
{
    char adapter[128];
    ULONG mismatches;
    BOOL sync, released;
};

#define CHECK_HR(call) do { HRESULT hr_ = (call); if (FAILED(hr_)) { \
    printf("[W-GFX] %s failed: %#lx\n", #call, (unsigned long)hr_); goto out; } } while (0)

static ID3D12Resource *create_buffer(ID3D12Device *device, D3D12_HEAP_TYPE type, UINT64 size,
                                     D3D12_RESOURCE_STATES state)
{
    D3D12_HEAP_PROPERTIES heap = { .Type = type };
    D3D12_RESOURCE_DESC desc =
    {
        .Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, .Width = size, .Height = 1,
        .DepthOrArraySize = 1, .MipLevels = 1, .SampleDesc.Count = 1,
        .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
    };
    ID3D12Resource *resource = NULL;

    if (FAILED(ID3D12Device_CreateCommittedResource(device, &heap, D3D12_HEAP_FLAG_NONE, &desc, state,
                                                    NULL, &IID_ID3D12Resource, (void **)&resource)))
        return NULL;
    return resource;
}

static BOOL run_cycle(struct cycle *c)
{
    ID3D12Device *device = NULL;
    ID3D12CommandQueue *queue = NULL;
    ID3D12CommandAllocator *allocator = NULL;
    ID3D12GraphicsCommandList *list = NULL;
    ID3D12RootSignature *root = NULL;
    ID3D12PipelineState *pso = NULL;
    ID3D12DescriptorHeap *rtv_heap = NULL;
    ID3D12Resource *target = NULL, *vb = NULL, *readback = NULL;
    ID3D12Fence *fence = NULL;
    ID3DBlob *blob = NULL;
    HANDLE event = NULL;
    BOOL ok = FALSE;
#ifdef W_GFX_PRESENT
    IDXGISwapChain3 *swapchain = NULL;
    HWND window = NULL;
#endif

    CHECK_HR(D3D12CreateDevice(NULL, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&device));

    {
        IDXGIFactory4 *factory;
        IDXGIAdapter1 *adapter;
        DXGI_ADAPTER_DESC1 desc;

        snprintf(c->adapter, sizeof(c->adapter), "unknown");
        if (SUCCEEDED(CreateDXGIFactory1(&IID_IDXGIFactory4, (void **)&factory)))
        {
            if (SUCCEEDED(IDXGIFactory4_EnumAdapters1(factory, 0, &adapter)))
            {
                if (SUCCEEDED(IDXGIAdapter1_GetDesc1(adapter, &desc)))
                    snprintf(c->adapter, sizeof(c->adapter), "%ls", desc.Description);
                IDXGIAdapter1_Release(adapter);
            }
            IDXGIFactory4_Release(factory);
        }
    }

    {
        D3D12_COMMAND_QUEUE_DESC desc = { .Type = D3D12_COMMAND_LIST_TYPE_DIRECT };
        CHECK_HR(ID3D12Device_CreateCommandQueue(device, &desc, &IID_ID3D12CommandQueue, (void **)&queue));
    }
#ifdef W_GFX_PRESENT
    {
        DXGI_SWAP_CHAIN_DESC1 desc =
        {
            .Width = SIZE, .Height = SIZE, .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc.Count = 1,
            .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT, .BufferCount = 2,
            .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
        };
        IDXGIFactory2 *factory;
        IDXGISwapChain1 *chain;
        HRESULT hr;

        if (!(window = CreateWindowExA(0, "W-GFX", "W-GFX", WS_POPUP | WS_VISIBLE, 32, 32, SIZE, SIZE,
                                       NULL, NULL, GetModuleHandleA(NULL), NULL)))
        {
            printf("[W-GFX] window creation failed: %lu\n", (unsigned long)GetLastError());
            goto out;
        }
        CHECK_HR(CreateDXGIFactory1(&IID_IDXGIFactory2, (void **)&factory));
        hr = IDXGIFactory2_CreateSwapChainForHwnd(factory, (IUnknown *)queue, window, &desc, NULL, NULL, &chain);
        IDXGIFactory2_Release(factory);
        CHECK_HR(hr);
        hr = IDXGISwapChain1_QueryInterface(chain, &IID_IDXGISwapChain3, (void **)&swapchain);
        IDXGISwapChain1_Release(chain);
        CHECK_HR(hr);
    }
#endif
    CHECK_HR(ID3D12Device_CreateCommandAllocator(device, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                 &IID_ID3D12CommandAllocator, (void **)&allocator));

    {
        D3D12_ROOT_SIGNATURE_DESC desc = { .Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
        CHECK_HR(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, NULL));
        CHECK_HR(ID3D12Device_CreateRootSignature(device, 0, ID3D10Blob_GetBufferPointer(blob),
                 ID3D10Blob_GetBufferSize(blob), &IID_ID3D12RootSignature, (void **)&root));
    }

    {
        static const D3D12_INPUT_ELEMENT_DESC layout[] =
        {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        };
        D3D12_GRAPHICS_PIPELINE_STATE_DESC desc =
        {
            .pRootSignature = root,
            .VS = { g_vs_main, sizeof(g_vs_main) },
            .PS = { g_ps_main, sizeof(g_ps_main) },
            .BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL,
            .SampleMask = UINT_MAX,
            .RasterizerState = { .FillMode = D3D12_FILL_MODE_SOLID, .CullMode = D3D12_CULL_MODE_NONE,
                                 .DepthClipEnable = TRUE },
            .InputLayout = { layout, 2 },
            .PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE,
            .NumRenderTargets = 1,
            .RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM,
            .SampleDesc.Count = 1,
        };
        CHECK_HR(ID3D12Device_CreateGraphicsPipelineState(device, &desc, &IID_ID3D12PipelineState, (void **)&pso));
    }

    {
        D3D12_HEAP_PROPERTIES heap = { .Type = D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC desc =
        {
            .Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D, .Width = SIZE, .Height = SIZE,
            .DepthOrArraySize = 1, .MipLevels = 1, .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
            .SampleDesc.Count = 1, .Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
        };
        D3D12_DESCRIPTOR_HEAP_DESC heap_desc = { .Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV, .NumDescriptors = 1 };
        D3D12_CPU_DESCRIPTOR_HANDLE rtv;

#ifdef W_GFX_PRESENT
        (void)heap;(void)desc;
        CHECK_HR(IDXGISwapChain3_GetBuffer(swapchain, IDXGISwapChain3_GetCurrentBackBufferIndex(swapchain),
                                           &IID_ID3D12Resource, (void **)&target));
#else
        CHECK_HR(ID3D12Device_CreateCommittedResource(device, &heap, D3D12_HEAP_FLAG_NONE, &desc,
                 D3D12_RESOURCE_STATE_RENDER_TARGET, NULL, &IID_ID3D12Resource, (void **)&target));
#endif
        CHECK_HR(ID3D12Device_CreateDescriptorHeap(device, &heap_desc, &IID_ID3D12DescriptorHeap, (void **)&rtv_heap));
        rtv = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(rtv_heap);
        ID3D12Device_CreateRenderTargetView(device, target, NULL, rtv);
    }

    if (!(vb = create_buffer(device, D3D12_HEAP_TYPE_UPLOAD, sizeof(vertices), D3D12_RESOURCE_STATE_GENERIC_READ)) ||
        !(readback = create_buffer(device, D3D12_HEAP_TYPE_READBACK, ROW_PITCH * SIZE, D3D12_RESOURCE_STATE_COPY_DEST)))
    {
        printf("[W-GFX] buffer creation failed\n");
        goto out;
    }
    {
        D3D12_RANGE none = { 0, 0 };
        void *data;

        CHECK_HR(ID3D12Resource_Map(vb, 0, &none, &data));
        memcpy(data, vertices, sizeof(vertices));
        ID3D12Resource_Unmap(vb, 0, NULL);
    }

    CHECK_HR(ID3D12Device_CreateCommandList(device, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator, pso,
                                            &IID_ID3D12GraphicsCommandList, (void **)&list));
    {
        static const float blue[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        D3D12_CPU_DESCRIPTOR_HANDLE rtv = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(rtv_heap);
        D3D12_VIEWPORT viewport = { 0.0f, 0.0f, SIZE, SIZE, 0.0f, 1.0f };
        D3D12_RECT scissor = { 0, 0, SIZE, SIZE };
        D3D12_VERTEX_BUFFER_VIEW vbv =
        {
            ID3D12Resource_GetGPUVirtualAddress(vb), sizeof(vertices), sizeof(*vertices)
        };
        D3D12_RESOURCE_BARRIER barrier =
        {
            .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
            .Transition = { target, 0, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE },
        };
        D3D12_TEXTURE_COPY_LOCATION src = { .pResource = target, .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
        D3D12_TEXTURE_COPY_LOCATION dst =
        {
            .pResource = readback, .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
            .PlacedFootprint.Footprint = { DXGI_FORMAT_R8G8B8A8_UNORM, SIZE, SIZE, 1, ROW_PITCH },
        };

#ifdef W_GFX_PRESENT
        D3D12_RESOURCE_BARRIER to_target =
        {
            .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
            .Transition = { target, 0, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET },
        };
        D3D12_RESOURCE_BARRIER to_present =
        {
            .Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
            .Transition = { target, 0, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT },
        };
        ID3D12GraphicsCommandList_ResourceBarrier(list, 1, &to_target);
#endif
        ID3D12GraphicsCommandList_ClearRenderTargetView(list, rtv, blue, 0, NULL);
        ID3D12GraphicsCommandList_OMSetRenderTargets(list, 1, &rtv, FALSE, NULL);
        ID3D12GraphicsCommandList_SetGraphicsRootSignature(list, root);
        ID3D12GraphicsCommandList_RSSetViewports(list, 1, &viewport);
        ID3D12GraphicsCommandList_RSSetScissorRects(list, 1, &scissor);
        ID3D12GraphicsCommandList_IASetPrimitiveTopology(list, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ID3D12GraphicsCommandList_IASetVertexBuffers(list, 0, 1, &vbv);
        ID3D12GraphicsCommandList_DrawInstanced(list, 3, 1, 0, 0);
        ID3D12GraphicsCommandList_ResourceBarrier(list, 1, &barrier);
        ID3D12GraphicsCommandList_CopyTextureRegion(list, &dst, 0, 0, 0, &src, NULL);
#ifdef W_GFX_PRESENT
        ID3D12GraphicsCommandList_ResourceBarrier(list, 1, &to_present);
#endif
        CHECK_HR(ID3D12GraphicsCommandList_Close(list));
    }

    /* Submit, signal 7 and wait for it through an event */
    CHECK_HR(ID3D12Device_CreateFence(device, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&fence));
    if (!(event = CreateEventA(NULL, FALSE, FALSE, NULL)))
        goto out;
    ID3D12CommandQueue_ExecuteCommandLists(queue, 1, (ID3D12CommandList **)&list);
#ifdef W_GFX_PRESENT
    CHECK_HR(IDXGISwapChain3_Present(swapchain, 0, 0));
#endif
    CHECK_HR(ID3D12CommandQueue_Signal(queue, fence, 7));
    CHECK_HR(ID3D12Fence_SetEventOnCompletion(fence, 7, event));
    c->sync = WaitForSingleObject(event, WAIT_MS) == WAIT_OBJECT_0 && ID3D12Fence_GetCompletedValue(fence) == 7;

    {
        D3D12_RANGE all = { 0, ROW_PITCH * SIZE };
        const ULONG *pixels;
        int x, y;

        CHECK_HR(ID3D12Resource_Map(readback, 0, &all, (void **)&pixels));
        for (y = 0; y < SIZE; y++)
            for (x = 0; x < SIZE; x++)
                if (pixels[y * SIZE + x] != expected(x, y))
                {
                    if (!c->mismatches)
                        printf("[W-GFX] pixel %d,%d = %08lx, expected %08lx\n", x, y,
                               (unsigned long)pixels[y * SIZE + x], (unsigned long)expected(x, y));
                    c->mismatches++;
                }
        ID3D12Resource_Unmap(readback, 0, NULL);
    }
#ifdef W_GFX_PRESENT
    {
        /* Keep the window up while the presentation reaches it */
        MSG msg;
        int i;

        for (i = 0; i < 100; i++)
        {
            while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE))
                DispatchMessageA(&msg);
            Sleep(20);
        }
    }
#endif
    ok = TRUE;

out:
#ifdef W_GFX_PRESENT
    if (target) ID3D12Resource_Release(target);
    target = NULL;
    if (swapchain) IDXGISwapChain3_Release(swapchain);
    if (window) DestroyWindow(window);
#endif
    if (event) CloseHandle(event);
    if (fence) ID3D12Fence_Release(fence);
    if (list) ID3D12GraphicsCommandList_Release(list);
    if (readback) ID3D12Resource_Release(readback);
    if (vb) ID3D12Resource_Release(vb);
    if (target) ID3D12Resource_Release(target);
    if (rtv_heap) ID3D12DescriptorHeap_Release(rtv_heap);
    if (pso) ID3D12PipelineState_Release(pso);
    if (root) ID3D12RootSignature_Release(root);
    if (blob) ID3D10Blob_Release(blob);
    if (allocator) ID3D12CommandAllocator_Release(allocator);
    if (queue) ID3D12CommandQueue_Release(queue);
    if (device)
        c->released = ID3D12Device_Release(device) == 0;
    return ok;
}

/* The verdict line is compared byte for byte: written as is, without the
 * C runtime's text translation */
static void verdict(const char *format, ...)
{
    char line[512];
    va_list args;
    DWORD written;
    int length;

    va_start(args, format);
    length = vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (length > 0 && length < (int)sizeof(line))
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, (DWORD)length, &written, NULL);
}

int main(void)
{
    struct cycle cycles[3] = { { { 0 } } };
    ULONG mismatches = 0;
    BOOL sync = TRUE, released = TRUE, pass;
    int i;
#ifdef W_GFX_PRESENT
    WNDCLASSA class = { .lpfnWndProc = DefWindowProcA, .hInstance = GetModuleHandleA(NULL), .lpszClassName = "W-GFX" };

    if (!RegisterClassA(&class))
    {
        verdict("[W-GFX] d3d12 window class FAIL\n");
        return 1;
    }
#endif

    for (i = 0; i < 3; i++)
    {
        if (!run_cycle(&cycles[i]))
        {
            verdict("[W-GFX] d3d12 cycle %d FAIL\n", i + 1);
            return 1;
        }
        mismatches += cycles[i].mismatches;
        sync = sync && cycles[i].sync;
        released = released && cycles[i].released;
    }
    pass = mismatches == 0 && sync && released;
#ifdef W_GFX_PRESENT
    verdict("[W-GFX] d3d12 %s%s adapter=%s pixels=%d mismatches=%lu sync=%d released=%d cycles=3 window_crc=%08lx %s\n",
           ARCH, MODE, cycles[2].adapter, PIXELS, (unsigned long)mismatches, sync, released, window_crc(), pass ? "PASS" : "FAIL");
#else
    verdict("[W-GFX] d3d12 %s%s adapter=%s pixels=%d mismatches=%lu sync=%d released=%d cycles=3 %s\n",
           ARCH, MODE, cycles[2].adapter, PIXELS, (unsigned long)mismatches, sync, released, pass ? "PASS" : "FAIL");
#endif
    return pass ? 0 : 1;
}
