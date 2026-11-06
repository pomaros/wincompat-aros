/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Diagnostic Windows x86 HTTPS request through Wine's WinHTTP/Schannel.
 * Uses normal certificate validation; no CRT or credential input. */
#include <windows.h>
#include <winhttp.h>

static void say(const char *s)
{
    DWORD n=0,written;
    while (s[n]) ++n;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),s,n,&written,NULL);
}
static void number(DWORD n)
{
    char buf[12]; unsigned i=sizeof(buf)-1;
    buf[i]=0;
    do { buf[--i]='0'+n%10; n/=10; } while (n);
    say(buf+i);
}
void mainCRTStartup(void)
{
    const char *stage="open";
    HINTERNET session=NULL,connection=NULL,request=NULL;
    DWORD status=0,size=sizeof(status),error=0,started=GetTickCount();
    session=WinHttpOpen(L"AROS HTTPS diagnostic",WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if (!session) goto fail;
    stage="timeouts";
    if (!WinHttpSetTimeouts(session,20000,20000,20000,20000)) goto fail;
    stage="connect";
    connection=WinHttpConnect(session,L"breaking-news.support.blizzard.com",443,0);
    if (!connection) goto fail;
    stage="request";
    request=WinHttpOpenRequest(connection,L"GET",L"/service/app/maintenance/us/en-us",
        NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    if (!request) goto fail;
    stage="send";
    if (!WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,NULL,0,0,0)) goto fail;
    stage="receive";
    if (!WinHttpReceiveResponse(request,NULL)) goto fail;
    stage="status";
    if (!WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)) goto fail;
    say("WINHTTPS HTTP "); number(status); say(" elapsed_ms=");
    number(GetTickCount()-started); say("\n");
    if (status!=200) error=1;
    goto done;
fail:
    error=GetLastError(); if (!error) error=1;
    say("WINHTTPS FAIL stage=");say(stage);say(" error=");number(error);
    say(" elapsed_ms=");number(GetTickCount()-started);say("\n");
done:
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    ExitProcess(error ? 1 : 0);
}
