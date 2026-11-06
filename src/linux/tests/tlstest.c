/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * TLS through the Linux personality: GnuTLS handshake with a host on 443
 * over a blocking socket, full GnuTLS log on stderr. Prints TLSTEST PASS
 * with the negotiated protocol, or the GnuTLS error. */
#include <gnutls/gnutls.h>
#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void logf_(int level, const char *s) { fprintf(stderr, "TLSLOG <%d> %s", level, s); }

int main(int argc, char **argv)
{
    const char *host = argc > 1 ? argv[1] : "example.com";
    gnutls_global_set_log_function(logf_);
    gnutls_global_set_log_level(argc > 2 ? 9 : 4);
    int rc = gnutls_global_init();
    if (rc) { printf("TLSTEST FAIL init %s\n", gnutls_strerror(rc)); return 1; }
    struct addrinfo hints = {0}, *res;
    hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, "443", &hints, &res)) { puts("TLSTEST FAIL resolve"); return 1; }
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(s, res->ai_addr, res->ai_addrlen)) { puts("TLSTEST FAIL connect"); return 1; }
    gnutls_session_t ses;
    gnutls_certificate_credentials_t cred;
    gnutls_certificate_allocate_credentials(&cred);
    gnutls_certificate_set_x509_system_trust(cred);
    gnutls_init(&ses, GNUTLS_CLIENT);
    gnutls_server_name_set(ses, GNUTLS_NAME_DNS, host, strlen(host));
    rc = gnutls_priority_set_direct(ses, "NORMAL:%LATEST_RECORD_VERSION:-VERS-ALL:+VERS-TLS1.2:+VERS-TLS1.1:+VERS-TLS1.0", NULL);
    if (rc) { printf("TLSTEST FAIL priority %s\n", gnutls_strerror(rc)); return 1; }
    gnutls_credentials_set(ses, GNUTLS_CRD_CERTIFICATE, cred);
    gnutls_transport_set_int(ses, s);
    do rc = gnutls_handshake(ses); while (rc < 0 && !gnutls_error_is_fatal(rc));
    if (rc < 0) { printf("TLSTEST FAIL handshake %d %s\n", rc, gnutls_strerror(rc)); return 1; }
    printf("TLSTEST PASS %s\n", gnutls_protocol_get_name(gnutls_protocol_get_version(ses)));
    gnutls_bye(ses, GNUTLS_SHUT_RDWR);
    return 0;
}
