/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Windows-visible protection after a copy-on-write page is modified. */
#include <windows.h>
#include <stdio.h>

static volatile unsigned char image_page[4096] __attribute__((aligned(4096)))={1};
static int failures;

static void expect_protection(const char *name,const void *p,DWORD expected)
{
    MEMORY_BASIC_INFORMATION info={0};
    if (!VirtualQuery(p,&info,sizeof(info)) || info.Protect!=expected) {
        printf("%s protection=%lx expected=%lx\n",name,info.Protect,expected);++failures;
    }
}

static void rearm_copy(volatile unsigned char *p,DWORD copy,DWORD writable)
{
    DWORD old=0;
    if (!VirtualProtect((void *)p,4096,copy,&old)) {++failures;return;}
    /* Touch first, then test preservation of private-page history through readonly protection. */
    p[0]^=1;
    expect_protection("REARM_AFTER",(void *)p,writable);
    if (!VirtualProtect((void *)p,4096,PAGE_READONLY,&old)) {++failures;return;}
    expect_protection("DIRTY_READONLY",(void *)p,PAGE_READONLY);
    if (!VirtualProtect((void *)p,4096,copy,&old)) {++failures;return;}
    expect_protection("DIRTY_COPY_RESTORE",(void *)p,writable);
    p[1]^=1;
    expect_protection("REPEATED_WRITE",(void *)p,writable);
}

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
    if (ok && !VirtualProtect((void *)p,4096,before.Protect,&restore)) {
        printf("%s RESTORE_FAILED %lu\n",name,GetLastError());++failures;
    }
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
        SetFilePointer(file,8192,NULL,FILE_BEGIN)==INVALID_SET_FILE_POINTER || !SetEndOfFile(file)) return 13;
    HANDLE map=CreateFileMappingW(file,NULL,PAGE_EXECUTE_READWRITE,0,8192,NULL);
    if (!map) return 14;
    unsigned char *copy=MapViewOfFile(map,FILE_MAP_COPY,0,0,8192);
    const unsigned char *read=MapViewOfFile(map,FILE_MAP_READ,0,0,8192);
    if (!copy || !read) return 15;
    expect_protection("COPY_INITIAL",copy,PAGE_WRITECOPY);
    writable_after_touch("FILE_COPY",copy);
    expect_protection("COPY_NEIGHBOR",copy+4096,PAGE_WRITECOPY);
    printf("FILE_BYTES copy=%x readonly=%x expected=%x/%x\n",copy[0],read[0],initial^1,initial);
    if (copy[0]!=(initial^1) || read[0]!=initial) ++failures;
    rearm_copy(copy,PAGE_WRITECOPY,PAGE_READWRITE);
    expect_protection("COPY_NEIGHBOR_REARM",copy+4096,PAGE_WRITECOPY);
    unsigned char *exec=MapViewOfFile(map,FILE_MAP_COPY|FILE_MAP_EXECUTE,0,0,8192);
    if (!exec) ++failures;
    else {
        expect_protection("EXEC_COPY_INITIAL",exec,PAGE_EXECUTE_WRITECOPY);
        rearm_copy(exec,PAGE_EXECUTE_WRITECOPY,PAGE_EXECUTE_READWRITE);
        expect_protection("EXEC_COPY_NEIGHBOR",exec+4096,PAGE_EXECUTE_WRITECOPY);
        if (exec[0]!=(initial^1) || read[0]!=initial || read[1]!=0) ++failures;
        UnmapViewOfFile(exec);
    }
    UnmapViewOfFile(copy);UnmapViewOfFile(read);CloseHandle(map);CloseHandle(file);
    if (!DeleteFileW(L"C:\\cef-probe\\cow-probe.dat")) {
        printf("DELETE_FAILED %lu\n",GetLastError());++failures;
    }
    printf("MEMORY-COW %s failures=%d\n",failures ? "FAIL" : "PASS",failures);
    return failures;
}
