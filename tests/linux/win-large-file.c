/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Sequential disposable 3GiB+1MiB write, flush, close and selected readback. */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define BLOCK (1024u*1024u)
#define BLOCKS 3073u
static unsigned char bytes[BLOCK];
int main(void)
{
    WCHAR path[128];HANDLE file=INVALID_HANDLE_VALUE;int result=1;
    DWORD error=0,count=0;const char *stage="create";unsigned index=0;BOOL created=FALSE;
    swprintf(path,128,L"C:\\cef-probe\\large-file-%lu.tmp",GetCurrentProcessId());
    for (unsigned i=0;i<BLOCK;++i) bytes[i]=(unsigned char)(i*37u+11u);
    printf("LARGE_FILE BEGIN path=%ls bytes=%llu\n",path,(unsigned long long)BLOCK*BLOCKS);fflush(stdout);
    file=CreateFileW(path,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_DELETE,
        NULL,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,NULL);
    if (file==INVALID_HANDLE_VALUE) {error=GetLastError();goto done;}
    created=TRUE;
    stage="write";
    for (index=0;index<BLOCKS;++index) {
        uint32_t header[2]={index,~index};memcpy(bytes,header,sizeof(header));
        if (!WriteFile(file,bytes,BLOCK,&count,NULL) || count!=BLOCK) {error=GetLastError();goto done;}
        if (!(index%256)) {printf("LARGE_FILE WRITE blocks=%u\n",index+1);fflush(stdout);}
    }
    stage="flush";if (!FlushFileBuffers(file)) {error=GetLastError();goto done;}
    stage="close";if (!CloseHandle(file)) {error=GetLastError();goto done;}
    file=INVALID_HANDLE_VALUE;
    stage="reopen";file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) {error=GetLastError();goto done;}
    stage="size";LARGE_INTEGER size;
    if (!GetFileSizeEx(file,&size) || size.QuadPart!=(LONGLONG)BLOCK*BLOCKS) {error=GetLastError();goto done;}
    const unsigned selected[]={0,1,1023,2047,2048,2049,3071,3072};
    for (unsigned j=0;j<sizeof(selected)/sizeof(*selected);++j) {
        index=selected[j];LARGE_INTEGER offset;offset.QuadPart=(LONGLONG)index*BLOCK;
        stage="seek";if (!SetFilePointerEx(file,offset,NULL,FILE_BEGIN)) {error=GetLastError();goto done;}
        stage="read";if (!ReadFile(file,bytes,BLOCK,&count,NULL) || count!=BLOCK) {error=GetLastError();goto done;}
        stage="verify";
        uint32_t header[2];memcpy(header,bytes,sizeof(header));
        if (header[0]!=index || header[1]!=~index) goto done;
        for (unsigned i=8;i<BLOCK;++i) if (bytes[i]!=(unsigned char)(i*37u+11u)) goto done;
    }
    stage="complete";result=0;
done:
    if (file!=INVALID_HANDLE_VALUE && !CloseHandle(file)) {result=1;error=GetLastError();stage="cleanup-close";}
    BOOL removed=created && DeleteFileW(path);
    if (!removed) {result=1;error=GetLastError();stage="cleanup-delete";}
    printf("LARGE_FILE %s stage=%s block=%u error=%lu removed=%d bytes=%llu\n",
        result?"FAIL":"PASS",stage,index,error,removed,(unsigned long long)BLOCK*BLOCKS);fflush(stdout);
    return result;
}
