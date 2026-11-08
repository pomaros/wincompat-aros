/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Read an application's live log through the Windows file-sharing API. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#ifdef WIN_LOG_TAIL_QUIET
#define report(...) ((void)0)
#else
#define report(...) printf(__VA_ARGS__)
#endif

int wmain(int argc, wchar_t **argv)
{
    if (argc!=2) {fputs("usage: win-log-tail PATH-OR-GLOB\n",stderr);return 2;}
    WIN32_FIND_DATAW entry;HANDLE search=FindFirstFileW(argv[1],&entry);
    if (search==INVALID_HANDLE_VALUE) {report("FIND_FAILED error=%lu\n",GetLastError());return 3;}
    wchar_t name[MAX_PATH]={0};FILETIME newest={0};
    do {
        if (!(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) &&
            (!name[0] || CompareFileTime(&entry.ftLastWriteTime,&newest)>=0)) {
            wcscpy(name,entry.cFileName);newest=entry.ftLastWriteTime;
        }
    } while (FindNextFileW(search,&entry));
    DWORD error=GetLastError();FindClose(search);
    if (error!=ERROR_NO_MORE_FILES || !name[0]) return 4;
    const wchar_t *slash=wcsrchr(argv[1],L'\\'),*forward=wcsrchr(argv[1],L'/');
    if (!slash || (forward && forward>slash)) slash=forward;
    size_t prefix=slash ? (size_t)(slash-argv[1])+1 : 0;
    wchar_t path[2048];
    if (prefix+wcslen(name)>=sizeof(path)/sizeof(*path)) return 2;
    memcpy(path,argv[1],prefix*sizeof(*path));wcscpy(path+prefix,name);
    HANDLE input=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (input==INVALID_HANDLE_VALUE) {report("OPEN_FAILED error=%lu\n",GetLastError());return 5;}
    LARGE_INTEGER size,offset;
    if (!GetFileSizeEx(input,&size)) {CloseHandle(input);return 6;}
    offset.QuadPart=size.QuadPart>65536 ? size.QuadPart-65536 : 0;
    if (!SetFilePointerEx(input,offset,NULL,FILE_BEGIN)) {CloseHandle(input);return 6;}
    char bytes[65536];DWORD got;
    DWORD wanted=(DWORD)(size.QuadPart-offset.QuadPart);
    BOOL okay=ReadFile(input,bytes,wanted,&got,NULL);CloseHandle(input);
    if (!okay) return 7;
    HANDLE output=CreateFileW(L"C:\\cef-probe\\log-snapshot.txt",GENERIC_WRITE,FILE_SHARE_READ,
        NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (output==INVALID_HANDLE_VALUE) return 8;
    DWORD wrote;okay=WriteFile(output,bytes,got,&wrote,NULL) && wrote==got;
    if (!CloseHandle(output)) okay=FALSE;
    report("LOG_SNAPSHOT bytes=%lu source=%ls offset=%llu okay=%d\n",got,path,
        (unsigned long long)offset.QuadPart,okay);
    return okay ? 0 : 9;
}
