/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 */
#include <windows.h>

typedef void *(WINAPI *allocate_pool_fn)(ULONGLONG, SIZE_T, ULONG);
typedef void *(WINAPI *allocate_legacy_fn)(ULONG, SIZE_T, ULONG);
typedef void (WINAPI *release_pool_fn)(void *, ULONG);

static const ULONG tag = 0x74736554;
enum { nonpaged = 0x40, executable = 0x80, paged = 0x100, legacy_nx = 512 };

static BOOL check_data(void *block, SIZE_T size)
{
    BYTE *bytes = block;
    MEMORY_BASIC_INFORMATION info;
    SIZE_T offset = (ULONG_PTR)block & 4095;
    SIZE_T i;

    if (!block || !VirtualQuery(block, &info, sizeof(info)) || info.Protect != PAGE_READWRITE)
        return FALSE;
    if (size >= 4096 ? offset != 0 : offset + size > 4096) return FALSE;
    for (i = 0; i < size; ++i)
        if (bytes[i]) return FALSE;
    bytes[size - 1] = 123;
    return bytes[size - 1] == 123;
}

void entry(void)
{
    static const SIZE_T sizes[] = {3073, 37, 8193};
    DWORD written;
    HMODULE module = LoadLibraryA("ntoskrnl.exe");
    allocate_pool_fn allocate;
    allocate_legacy_fn legacy;
    release_pool_fn release;
    MEMORY_BASIC_INFORMATION info;
    HANDLE heap;
    BOOL can_execute;
    unsigned int i;
    void *block;

    if (!module) ExitProcess(2);
    allocate = (allocate_pool_fn)GetProcAddress(module, "ExAllocatePool2");
    legacy = (allocate_legacy_fn)GetProcAddress(module, "ExAllocatePoolWithTag");
    release = (release_pool_fn)GetProcAddress(module, "ExFreePoolWithTag");
    if (!allocate || !legacy || !release) ExitProcess(3);
    for (i = 0; i < 150; ++i)
    {
        SIZE_T size = sizes[i % 3];
        block = allocate(i % 2 ? nonpaged : paged, size, tag);
        if (!check_data(block, size)) ExitProcess(4);
        release(block, tag);
    }
    block = legacy(legacy_nx, 60, tag);
    if (!block || !VirtualQuery(block, &info, sizeof(info)) || info.Protect != PAGE_READWRITE)
        ExitProcess(5);
    release(block, tag);
    heap = HeapCreate(HEAP_CREATE_ENABLE_EXECUTE, 0, 0);
    can_execute = heap != NULL;
    if (heap) HeapDestroy(heap);
    for (i = 0; i < 2; ++i)
    {
        block = i ? legacy(0, 64, tag) : allocate(executable, 64, tag);
        if ((block != NULL) != can_execute) ExitProcess(6);
        if (!block) continue;
        if (!VirtualQuery(block, &info, sizeof(info)) || info.Protect != PAGE_EXECUTE_READWRITE)
            ExitProcess(7);
        release(block, tag);
    }
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), "DRIVER_POOL_PASS\n", sizeof("DRIVER_POOL_PASS\n") - 1, &written, NULL);
    ExitProcess(0);
}
