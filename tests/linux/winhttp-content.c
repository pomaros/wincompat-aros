/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Bounded Windows x86 download of the public Battle.net UI chunk that CEF uses. */
#include <windows.h>
#include <winhttp.h>

static char buffer[16384];

static void say(const char *s)
{
    DWORD n = 0, written;
    while (s[n]) ++n;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, n, &written, NULL);
}

static void number(DWORD n)
{
    char buf[12];
    unsigned i = sizeof(buf) - 1;
    buf[i] = 0;
    do { buf[--i] = '0' + n % 10; n /= 10; } while (n);
    say(buf + i);
}

void mainCRTStartup(void)
{
    const char *stage = "open";
    HINTERNET session = NULL, connection = NULL, request = NULL;
    DWORD status = 0, status_size = sizeof(status), error = 0;
    DWORD available = 0, received = 0, total = 0;
    DWORD started = GetTickCount();
    session = WinHttpOpen(L"AROS Battle.net content diagnostic",
        WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) goto fail;
    stage = "timeouts";
    if (!WinHttpSetTimeouts(session, 30000, 30000, 120000, 120000)) goto fail;
    stage = "connect";
    connection = WinHttpConnect(session, L"content-ui.battle.net", 443, 0);
    if (!connection) goto fail;
    stage = "request";
    request = WinHttpOpenRequest(connection, L"GET",
        L"/v2/_next/static/chunks/9422-68d5043db7730196.js?dpl=fdf552b",
        NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);
    if (!request) goto fail;
    stage = "send";
    if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
            NULL, 0, 0, 0)) goto fail;
    stage = "receive";
    if (!WinHttpReceiveResponse(request, NULL)) goto fail;
    stage = "status";
    if (!WinHttpQueryHeaders(request,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
            WINHTTP_NO_HEADER_INDEX)) goto fail;
    stage = "body";
    for (;;) {
        if (!WinHttpQueryDataAvailable(request, &available)) goto fail;
        if (!available) break;
        while (available) {
            DWORD wanted = available < sizeof(buffer) ? available : sizeof(buffer);
            if (!WinHttpReadData(request, buffer, wanted, &received)) goto fail;
            if (!received) goto fail;
            total += received;
            available -= received;
        }
    }
    say("WINHTTP_CONTENT HTTP "); number(status);
    say(" bytes="); number(total);
    say(" elapsed_ms="); number(GetTickCount() - started); say("\n");
    if (status != 200 || !total) error = 1;
    goto done;
fail:
    error = GetLastError();
    if (!error) error = 1;
    say("WINHTTP_CONTENT FAIL stage="); say(stage);
    say(" error="); number(error);
    say(" bytes="); number(total);
    say(" elapsed_ms="); number(GetTickCount() - started); say("\n");
done:
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    ExitProcess(error ? 1 : 0);
}
