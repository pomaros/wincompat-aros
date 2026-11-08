/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <mswsock.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int completion(HANDLE port, OVERLAPPED *expected, ULONG_PTR key,
                      DWORD size, const char *phase)
{
    DWORD bytes = 0;
    ULONG_PTR received_key = 0;
    OVERLAPPED *overlap = NULL;
    BOOL okay = GetQueuedCompletionStatus(port, &bytes, &received_key, &overlap, 15000);
    DWORD error = okay ? 0 : GetLastError();
    printf("SOCKET_IOCP phase=%s okay=%d error=%lu bytes=%lu key=%llu overlap=%d\n",
           phase, (int)okay, (unsigned long)error, (unsigned long)bytes,
           (unsigned long long)received_key, overlap == expected);
    fflush(stdout);
    return okay && bytes == size && received_key == key && overlap == expected;
}

int main(void)
{
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data)) return 2;
    SOCKET listener = INVALID_SOCKET, client = INVALID_SOCKET, accepted = INVALID_SOCKET;
    HANDLE port = NULL;
    int result = 3;
    OVERLAPPED accept_over = {0}, read_over = {0}, eof_over = {0};
    char addresses[2 * (sizeof(struct sockaddr_in) + 16)] = {0};
    const char payload[] = "iocp-payload-731";
    char buffer[sizeof(payload)] = {0};
    DWORD bytes = 0, flags = 0;
    WSABUF receive = {sizeof(buffer), buffer};
    GUID accept_guid = WSAID_ACCEPTEX;
    LPFN_ACCEPTEX accept_ex = NULL;
    struct sockaddr_in address;
    int length = sizeof(address);
#define REQUIRE(test) do { if (!(test)) { \
    printf("SOCKET_IOCP FAIL line=%d win_error=%lu wsa_error=%d\n", \
           __LINE__, (unsigned long)GetLastError(), WSAGetLastError()); \
    fflush(stdout); goto done; } } while (0)
    listener = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
    REQUIRE(listener != INVALID_SOCKET);
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    REQUIRE(!bind(listener, (struct sockaddr *)&address, sizeof(address)));
    REQUIRE(!listen(listener, 1));
    REQUIRE(!getsockname(listener, (struct sockaddr *)&address, &length));
    REQUIRE(!WSAIoctl(listener, SIO_GET_EXTENSION_FUNCTION_POINTER,
                     &accept_guid, sizeof(accept_guid), &accept_ex, sizeof(accept_ex),
                     &bytes, NULL, NULL));
    REQUIRE(accept_ex != NULL);
    port = CreateIoCompletionPort((HANDLE)(ULONG_PTR)listener, NULL, 731, 1);
    REQUIRE(port != NULL);
    accepted = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
    REQUIRE(accepted != INVALID_SOCKET);
    REQUIRE(!accept_ex(listener, accepted, addresses, 0,
                       sizeof(struct sockaddr_in) + 16, sizeof(struct sockaddr_in) + 16,
                       &bytes, &accept_over) && WSAGetLastError() == WSA_IO_PENDING);
    client = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
    REQUIRE(client != INVALID_SOCKET);
    REQUIRE(!connect(client, (struct sockaddr *)&address, sizeof(address)));
    REQUIRE(completion(port, &accept_over, 731, 0, "accept"));
    REQUIRE(!setsockopt(accepted, SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT,
                        (const char *)&listener, sizeof(listener)));
    REQUIRE(CreateIoCompletionPort((HANDLE)(ULONG_PTR)accepted, port, 732, 1) == port);
    REQUIRE(WSARecv(accepted, &receive, 1, &bytes, &flags, &read_over, NULL) == SOCKET_ERROR
            && WSAGetLastError() == WSA_IO_PENDING);
    REQUIRE(send(client, payload, sizeof(payload), 0) == sizeof(payload));
    REQUIRE(completion(port, &read_over, 732, sizeof(payload), "read"));
    REQUIRE(!memcmp(buffer, payload, sizeof(payload)));
    REQUIRE(WSARecv(accepted, &receive, 1, &bytes, &flags, &eof_over, NULL) == SOCKET_ERROR
            && WSAGetLastError() == WSA_IO_PENDING);
    REQUIRE(!closesocket(client)); client = INVALID_SOCKET;
    REQUIRE(completion(port, &eof_over, 732, 0, "eof"));
    puts("SOCKET_IOCP PASS async accept, checked payload, peer-close completion");
    result = 0;
done:
    if (client != INVALID_SOCKET) closesocket(client);
    if (accepted != INVALID_SOCKET) closesocket(accepted);
    if (listener != INVALID_SOCKET) closesocket(listener);
    if (port) CloseHandle(port);
    WSACleanup();
    return result;
}
