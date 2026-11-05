/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#if !defined(__i386__)
#error This transport probe must run as Windows x86
#endif
typedef LONG (WINAPI *query_fn)(HANDLE,const void *,unsigned,void *,SIZE_T,SIZE_T *);
typedef LONG (WINAPI *unix_fn)(ULONGLONG,unsigned,void *);
struct root_params {void *buffer;DWORD size;DWORD *needed;};
static unsigned char buffer[65536];
static void fail(UINT code){ExitProcess(code);}
static char *text(char *p,const char *s){while(*s)*p++=*s++;return p;}
static char *number(char *p,DWORD n)
{
    char digits[16];unsigned i=0;do{digits[i++]=(char)('0'+n%10);n/=10;}while(n);
    while(i)*p++=digits[--i];return p;
}
void mainCRTStartup(void)
{
    HMODULE nt=GetModuleHandleW(L"ntdll.dll");if(!nt)fail(80);
    query_fn query=(query_fn)GetProcAddress(nt,"NtQueryVirtualMemory");
    unix_fn *slot=(unix_fn *)GetProcAddress(nt,"__wine_unix_call_dispatcher");
    if(!query || !slot || !*slot)fail(81);
    /* This fixture qualifies the private host-helper transport. It maps a real
     * crypt32 PE without resolving/executing it; public crypto APIs and DLL
     * initialization remain separate gates exercised by the actual installer. */
    HMODULE module=LoadLibraryExW(L"crypt32.dll",NULL,DONT_RESOLVE_DLL_REFERENCES);
    if(!module)fail(82);
    ULONGLONG handle=0x12345678;SIZE_T length=0;
    if((DWORD)query((HANDLE)-1,module,1000,&handle,7,&length)!=0xc0000004u ||
       length!=8 || handle!=0x12345678)fail(83);
    if(query((HANDLE)-1,module,1000,&handle,8,&length) || !handle || length!=8)fail(84);
    DWORD needed=0;struct root_params params={buffer,1,&needed};buffer[0]=0x5a;
    if((*slot)(handle,6,&params) || needed<=1 || buffer[0]!=0x5a)fail(85);
    if((DWORD)(*slot)(handle,2,(void *)1)!=0xc00000bbu)fail(86);
    HANDLE file=CreateFileW(L"C:\\w-unix-roots.der",GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)fail(87);
    DWORD count=0,bytes=0,crc=0xffffffffu;
    params.size=sizeof(buffer);
    for(;;) {
        LONG status=(*slot)(handle,6,&params);
        if((DWORD)status==0x8000001au)break;
        if(status || !needed || needed>sizeof(buffer) || count>=512 || bytes>2097152-needed)fail(88);
        DWORD written=0;if(!WriteFile(file,buffer,needed,&written,NULL) || written!=needed)fail(89);
        for(DWORD i=0;i<needed;++i) {
            crc^=buffer[i];for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);
        }
        ++count;bytes+=needed;
    }
    crc^=0xffffffffu;
    if(count!=EXPECTED_ROOTS || bytes!=EXPECTED_BYTES || crc!=EXPECTED_CRC)fail(90);
    if(!CloseHandle(file) || !FreeLibrary(module))fail(91);
    if((DWORD)(*slot)(handle,6,&params)!=0xc0000008u)fail(92);
    char line[128],*p=text(line,"[W-UNX] roots=");p=number(p,count);p=text(p," bytes=");p=number(p,bytes);
    p=text(p," crc32=");for(unsigned i=0;i<8;++i)*p++="0123456789abcdef"[(crc>>((7-i)*4))&15];
    p=text(p," PASS\n");DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),line,(DWORD)(p-line),&written,NULL) || written!=(DWORD)(p-line))fail(93);
    ExitProcess(0);
}
