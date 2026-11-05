/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_CERT_STORE_H
#define POM_CERT_STORE_H
#include <stddef.h>
#include <stdint.h>
#define POM_CERTS_INPUT_LIMIT (2u*1024u*1024u)
#define POM_CERTS_CERT_LIMIT 65536u
#define POM_CERTS_COUNT_LIMIT 512u
struct pom_cert_blob {unsigned char *bytes;size_t length;};
struct pom_cert_store {struct pom_cert_blob *certs;size_t count;};
enum pom_cert_status {POM_CERT_OK,POM_CERT_FORMAT,POM_CERT_CAPACITY,POM_CERT_ALLOC};
/* Decode public PEM certificate blocks to owned DER containers. This is not
 * X.509, chain, signature or trust validation: the crypto provider owns those.
 * A failed load preserves the old store. No borrowed input survives success. */
int pom_certs_load(struct pom_cert_store *,const void *,size_t);
void pom_certs_destroy(struct pom_cert_store *);
#endif
