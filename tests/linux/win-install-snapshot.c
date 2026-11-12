/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * One bounded snapshot through Windows file-sharing semantics. No game writes. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static WCHAR newest[MAX_PATH];
static FILETIME newest_time;
static unsigned visited;
static void find_log(const WCHAR *directory, unsigned depth)
{
    WCHAR pattern[MAX_PATH], path[MAX_PATH]; WIN32_FIND_DATAW entry;
    if (depth>3 || visited++>=256 || wcslen(directory)+3>=MAX_PATH) return;
    swprintf(pattern,MAX_PATH,L"%ls\\*",directory);
    HANDLE search=FindFirstFileW(pattern,&entry);
    if (search==INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(entry.cFileName,L".") || !wcscmp(entry.cFileName,L"..")) continue;
        if (wcslen(directory)+wcslen(entry.cFileName)+2>=MAX_PATH) continue;
        swprintf(path,MAX_PATH,L"%ls\\%ls",directory,entry.cFileName);
        if (entry.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if (entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) find_log(path,depth+1);
        else if (!wcsncmp(entry.cFileName,L"Agent-",6) &&
                 wcslen(entry.cFileName)>4 &&
                 !wcscmp(entry.cFileName+wcslen(entry.cFileName)-4,L".log") &&
                 (!*newest || CompareFileTime(&entry.ftLastWriteTime,&newest_time)>0)) {
            wcscpy(newest,path);newest_time=entry.ftLastWriteTime;
        }
    } while (FindNextFileW(search,&entry));
    FindClose(search);
}

int main(int argc,char **argv)
{
    if (argc!=2 || strlen(argv[1])>200) return 2;
    char output[256];snprintf(output,sizeof(output),"%s.txt",argv[1]);
    FILE *report=fopen(output,"w");if (!report) return 3;
    ULARGE_INTEGER available={0},total={0},free_bytes={0};
    BOOL space=GetDiskFreeSpaceExW(L"C:\\",&available,&total,&free_bytes);
    fprintf(report,"tick_ms=%llu space_ok=%d available=%llu total=%llu free=%llu\n",
        (unsigned long long)GetTickCount64(),space,
        (unsigned long long)available.QuadPart,(unsigned long long)total.QuadPart,
        (unsigned long long)free_bytes.QuadPart);
    find_log(L"C:\\ProgramData\\Battle.net\\Agent",0);
    HANDLE input=*newest ? CreateFileW(newest,GENERIC_READ,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,NULL) : INVALID_HANDLE_VALUE;
    DWORD error=input==INVALID_HANDLE_VALUE ? (*newest?GetLastError():ERROR_FILE_NOT_FOUND):0;
    int result=4;
    if (input!=INVALID_HANDLE_VALUE) {
        static unsigned char tail[256*1024];LARGE_INTEGER size={0},offset;
        BOOL sized=GetFileSizeEx(input,&size);offset.QuadPart=sized && size.QuadPart>sizeof(tail) ? size.QuadPart-sizeof(tail):0;
        DWORD count=0;BOOL okay=sized && SetFilePointerEx(input,offset,NULL,FILE_BEGIN) && ReadFile(input,tail,sizeof(tail),&count,NULL);
        error=okay?0:GetLastError();CloseHandle(input);
        if (okay) {
            snprintf(output,sizeof(output),"%s.agent.log",argv[1]);
            FILE *copy=fopen(output,"wb");
            if (copy) {
                BOOL wrote=fwrite(tail,1,count,copy)==count;
                int closed=fclose(copy);
                if (wrote && !closed) result=0;
            }
        }
        fprintf(report,"agent_size=%lld tail_offset=%lld tail_bytes=%lu\n",size.QuadPart,offset.QuadPart,count);
    }
    fprintf(report,"agent_path=%ls agent_error=%lu result=%d\n",newest,error,result);
    if (fclose(report)) return 5;
    return result;
}
