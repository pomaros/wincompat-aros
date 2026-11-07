/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Windows-visible protection after a copy-on-write page is modified. */
#include <windows.h>
#include <stdio.h>

static volatile unsigned char image_page[4096] __attribute__((aligned(4096)))={1};
static int failures;

static void writable_after_touch(const char *name,volatile unsigned char *p)
{
    MEMORY_BASIC_INFORMATION before={0},after={0};DWORD old=0,restore=0;
    if (!VirtualQuery((void *)p,&before,sizeof(before))) {
        printf("%s QUERY_FAILED %lu\n",name,GetLastError());++failures;return;
    }
    p[0]^=1;
    if (!VirtualQuery((void *)p,&after,sizeof(after))) {
        printf("%s QUERY_AFTER_FAILED %lu\n",name,GetLastError());++failures;return;
    }
    BOOL ok=VirtualProtect((void *)p,4096,PAGE_READONLY,&old);
    printf("%s before=%lx after_write=%lx readonly_ok=%d old=%lx type=%lx\n",
        name,before.Protect,after.Protect,ok,old,after.Type);
    if (!ok || after.Protect!=PAGE_READWRITE || old!=PAGE_READWRITE) ++failures;
    if (ok && !VirtualProtect((void *)p,4096,old,&restore)) ++failures;
}

int main(void)
{
    CreateDirectoryW(L"C:\\cef-probe",NULL);
    unsigned char *private=VirtualAlloc(NULL,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if (!private) return 10;
    writable_after_touch("PRIVATE",private);
    if (!VirtualFree(private,0,MEM_RELEASE)) return 11;
    writable_after_touch("IMAGE",image_page);

    HANDLE file=CreateFileW(L"C:\\cef-probe\\cow-probe.dat",GENERIC_READ|GENERIC_WRITE,
        FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) return 12;
    DWORD wrote;unsigned char initial=0x4a;
    if (!WriteFile(file,&initial,1,&wrote,NULL) || wrote!=1 ||
        SetFilePointer(file,4096,NULL,FILE_BEGIN)==INVALID_SET_FILE_POINTER || !SetEndOfFile(file)) return 13;
    HANDLE map=CreateFileMappingW(file,NULL,PAGE_READWRITE,0,4096,NULL);
    if (!map) return 14;
    unsigned char *copy=MapViewOfFile(map,FILE_MAP_COPY,0,0,4096);
    const unsigned char *read=MapViewOfFile(map,FILE_MAP_READ,0,0,4096);
    if (!copy || !read) return 15;
    writable_after_touch("FILE_COPY",copy);
    if (copy[0]!=(initial^1) || read[0]!=initial) ++failures;
    UnmapViewOfFile(copy);UnmapViewOfFile(read);CloseHandle(map);CloseHandle(file);
    if (!DeleteFileW(L"C:\\cef-probe\\cow-probe.dat")) ++failures;
    printf("MEMORY-COW %s failures=%d\n",failures ? "FAIL" : "PASS",failures);
    return failures;
}
