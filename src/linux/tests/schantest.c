/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Schannel client handshake from a 32-bit Windows program (the path the
 * Battle.net installer takes): connect to HOST:443 and drive
 * InitializeSecurityContext until the handshake completes, printing every
 * status. Prints SCHANTEST PASS or the failing status. */
#define SECURITY_WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <security.h>
#include <schannel.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    const char *host = argc > 1 ? argv[1] : "example.com";
    WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd);
    struct addrinfo hints = {0}, *res;
    hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, "443", &hints, &res)) { printf("SCHANTEST FAIL resolve %d\n", WSAGetLastError()); return 1; }
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connect(s, res->ai_addr, (int)res->ai_addrlen)) { printf("SCHANTEST FAIL connect %d\n", WSAGetLastError()); return 1; }
    SCHANNEL_CRED sc = {0};
    sc.dwVersion = SCHANNEL_CRED_VERSION;
    sc.dwFlags = SCH_CRED_NO_DEFAULT_CREDS | SCH_CRED_MANUAL_CRED_VALIDATION;
    CredHandle cred; TimeStamp ts;
    SECURITY_STATUS st = AcquireCredentialsHandleA(NULL, (char *)UNISP_NAME_A, SECPKG_CRED_OUTBOUND, NULL, &sc, NULL, NULL, &cred, &ts);
    printf("SCHANTEST AcquireCredentialsHandle %08lx\n", (unsigned long)st);
    if (st) return 1;
    CtxtHandle ctx; int have = 0;
    static char in[65536]; DWORD inlen = 0;
    ULONG req = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY | ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM;
    for (int round = 0; round < 20; ++round) {
        SecBuffer ib[2] = {{inlen, SECBUFFER_TOKEN, in}, {0, SECBUFFER_EMPTY, NULL}};
        SecBufferDesc id = {SECBUFFER_VERSION, 2, ib};
        SecBuffer ob[1] = {{0, SECBUFFER_TOKEN, NULL}};
        SecBufferDesc od = {SECBUFFER_VERSION, 1, ob};
        ULONG attr;
        st = InitializeSecurityContextA(&cred, have ? &ctx : NULL, (char *)host, req, 0, 0, have ? &id : NULL, 0, &ctx, &od, &attr, &ts);
        have = 1;
        printf("SCHANTEST round %d status %08lx out %lu extra %lu\n", round, (unsigned long)st, ob[0].cbBuffer,
               ib[1].BufferType == SECBUFFER_EXTRA ? ib[1].cbBuffer : 0);
        if (ob[0].cbBuffer && ob[0].pvBuffer) {
            send(s, ob[0].pvBuffer, ob[0].cbBuffer, 0);
            FreeContextBuffer(ob[0].pvBuffer);
        }
        if (st == SEC_E_OK) { puts("SCHANTEST PASS"); return 0; }
        if (st != SEC_I_CONTINUE_NEEDED && st != SEC_E_INCOMPLETE_MESSAGE) { printf("SCHANTEST FAIL %08lx\n", (unsigned long)st); return 1; }
        if (st == SEC_I_CONTINUE_NEEDED) {
            /* unread handshake bytes stay at the end of the input */
            DWORD extra = ib[1].BufferType == SECBUFFER_EXTRA ? ib[1].cbBuffer : 0;
            memmove(in, in + inlen - extra, extra); inlen = extra;
            if (extra) continue;
        }
        int n = recv(s, in + inlen, sizeof(in) - inlen, 0);
        if (n <= 0) { printf("SCHANTEST FAIL recv %d %d\n", n, WSAGetLastError()); return 1; }
        inlen += n;
    }
    puts("SCHANTEST FAIL rounds");
    return 1;
}
