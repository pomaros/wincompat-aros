/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static HANDLE log_file, server, server_ready, client_ready;
static void report(const char *format, ...)
{
    char text[256];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(text, sizeof(text) - 2, format, args);
    va_end(args);
    if (n < 0 || n >= (int)sizeof(text) - 2) ExitProcess(21);
    text[n++] = '\r'; text[n++] = '\n';
    DWORD wrote;
    if (!WriteFile(log_file, text, n, &wrote, NULL) || wrote != (DWORD)n) ExitProcess(22);
    FlushFileBuffers(log_file);
}
static void require(BOOL condition, const char *phase)
{
    if (!condition) {
        DWORD error = GetLastError();
        report("NPIPE FAIL phase=%s error=%lu", phase, error);
        ExitProcess(20);
    }
}
static void transfer(HANDLE pipe, void *bytes, DWORD size, BOOL reading,
                     BOOL overflow, HANDLE pending_ready)
{
    OVERLAPPED ov = {0};
    ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    require(ov.hEvent != NULL, "event");
    DWORD count = 0;
    BOOL ok = reading ? ReadFile(pipe, bytes, size, &count, &ov)
                      : WriteFile(pipe, bytes, size, &count, &ov);
    DWORD error = ok ? ERROR_SUCCESS : GetLastError();
    if (pending_ready) {
        require(!ok && error == ERROR_IO_PENDING, "required-pending-read");
        report("NPIPE PENDING read=%u bytes=%lu", reading, size);
        require(SetEvent(pending_ready), "notify-pending");
    }
    if (!ok && error == ERROR_IO_PENDING) {
        require(WaitForSingleObject(ov.hEvent, 10000) == WAIT_OBJECT_0, "completion-event");
        ok = GetOverlappedResult(pipe, &ov, &count, FALSE);
        error = ok ? ERROR_SUCCESS : GetLastError();
    }
    require(count == size && (overflow ? (!ok && error == ERROR_MORE_DATA) : ok), "completion-count-status");
    report("NPIPE COMPLETE read=%u bytes=%lu overflow=%u", reading, count, overflow);
    CloseHandle(ov.hEvent);
}
static DWORD WINAPI responder(void *unused)
{
    (void)unused;
    unsigned char request[288];
    transfer(server, request, 16, TRUE, TRUE, server_ready);
    transfer(server, request + 16, 272, TRUE, FALSE, NULL);
    for (unsigned i = 0; i < sizeof(request); ++i)
        require(request[i] == (unsigned char)(i ^ 0x5a), "request-payload");
    require(WaitForSingleObject(client_ready, 10000) == WAIT_OBJECT_0, "client-pending");
    unsigned char reply[24];
    for (unsigned i = 0; i < sizeof(reply); ++i) reply[i] = (unsigned char)(i ^ 0xa5);
    transfer(server, reply, sizeof(reply), FALSE, FALSE, NULL);
    return 0;
}
static void client_exchange(HANDLE client)
{
    require(WaitForSingleObject(server_ready, 10000) == WAIT_OBJECT_0, "server-pending");
    unsigned char request[288];
    for (unsigned i = 0; i < sizeof(request); ++i) request[i] = (unsigned char)(i ^ 0x5a);
    transfer(client, request, sizeof(request), FALSE, FALSE, NULL);
    unsigned char reply[24];
    transfer(client, reply, 16, TRUE, TRUE, client_ready);
    transfer(client, reply + 16, 8, TRUE, FALSE, NULL);
    for (unsigned i = 0; i < sizeof(reply); ++i)
        require(reply[i] == (unsigned char)(i ^ 0xa5), "reply-payload");
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, WCHAR *command, int show)
{
    (void)instance; (void)previous; (void)show;
    DWORD parent = 0;
    BOOL child = swscanf(command, L"--child=%lu", &parent) == 1;
    BOOL cross = !wcscmp(command, L"--cross-process");
    CreateDirectoryW(L"C:\\cef-probe", NULL);
    log_file = CreateFileW(child ? L"C:\\cef-probe\\npipe-child.log" : L"C:\\cef-probe\\npipe.log", GENERIC_WRITE, FILE_SHARE_READ,
                           NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (log_file == INVALID_HANDLE_VALUE) return 23;
    report("NPIPE START pid=%lu", GetCurrentProcessId());
    WCHAR name[96], ready_name[96], client_name[96];
    DWORD identity = child ? parent : GetCurrentProcessId();
    swprintf(name, 96, L"\\\\.\\pipe\\aros-npipe-%lu", identity);
    swprintf(ready_name, 96, L"Local\\aros-npipe-server-%lu", identity);
    swprintf(client_name, 96, L"Local\\aros-npipe-client-%lu", identity);
    server_ready = child ? OpenEventW(SYNCHRONIZE | EVENT_MODIFY_STATE, FALSE, ready_name)
                         : CreateEventW(NULL, TRUE, FALSE, ready_name);
    client_ready = child ? OpenEventW(SYNCHRONIZE | EVENT_MODIFY_STATE, FALSE, client_name)
                         : CreateEventW(NULL, TRUE, FALSE, client_name);
    require(server_ready && client_ready, "barriers");
    if (child) {
        HANDLE pipe = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                                  OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
        require(pipe != INVALID_HANDLE_VALUE, "child-open");
        DWORD mode = PIPE_READMODE_MESSAGE;
        require(SetNamedPipeHandleState(pipe, &mode, NULL, NULL), "child-message-mode");
        client_exchange(pipe);
        CloseHandle(pipe); CloseHandle(server_ready); CloseHandle(client_ready);
        report("NPIPE CLIENT PASS"); CloseHandle(log_file);
        return 0;
    }
    server = CreateNamedPipeW(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
                             PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
                             1, 4096, 4096, 0, NULL);
    require(server != INVALID_HANDLE_VALUE, "create-server");
    OVERLAPPED connect = {0};
    connect.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    require(connect.hEvent != NULL, "connect-event");
    require(!ConnectNamedPipe(server, &connect) && GetLastError() == ERROR_IO_PENDING, "connect-pending");
    HANDLE client = INVALID_HANDLE_VALUE;
    PROCESS_INFORMATION process = {0};
    if (cross) {
        WCHAR exe[MAX_PATH], args[MAX_PATH + 64];
        DWORD length = GetModuleFileNameW(NULL, exe, MAX_PATH);
        require(length && length < MAX_PATH, "self-image");
        swprintf(args, MAX_PATH + 64, L"\"%ls\" --child=%lu", exe, identity);
        STARTUPINFOW startup = {0}; startup.cb = sizeof(startup);
        require(CreateProcessW(exe, args, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process), "create-child");
        CloseHandle(process.hThread);
    } else {
        client = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                             OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
        require(client != INVALID_HANDLE_VALUE, "open-client");
        DWORD mode = PIPE_READMODE_MESSAGE;
        require(SetNamedPipeHandleState(client, &mode, NULL, NULL), "message-mode");
    }
    require(WaitForSingleObject(connect.hEvent, 30000) == WAIT_OBJECT_0, "connected");
    DWORD count;
    require(GetOverlappedResult(server, &connect, &count, FALSE), "connect-result");
    CloseHandle(connect.hEvent);
    HANDLE thread = CreateThread(NULL, 0, responder, NULL, 0, NULL);
    require(thread != NULL, "worker");
    if (!cross) client_exchange(client);
    require(WaitForSingleObject(thread, 10000) == WAIT_OBJECT_0, "joined");
    DWORD exit_code;
    require(GetExitCodeThread(thread, &exit_code) && exit_code == 0, "worker-result");
    if (cross) {
        require(WaitForSingleObject(process.hProcess, 30000) == WAIT_OBJECT_0, "child-exit");
        require(GetExitCodeProcess(process.hProcess, &exit_code) && exit_code == 0, "child-result");
        CloseHandle(process.hProcess);
    }
    CloseHandle(thread);
    if (client != INVALID_HANDLE_VALUE) CloseHandle(client);
    CloseHandle(server);
    CloseHandle(server_ready); CloseHandle(client_ready);
    report("NPIPE PASS cross_process=%u pending reads, message fragments, payloads, events, joined worker", cross);
    CloseHandle(log_file);
    return 0;
}
