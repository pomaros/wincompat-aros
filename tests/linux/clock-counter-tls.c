/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <gnutls/crypto.h>
#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
static int (*hash_fast)(gnutls_digest_algorithm_t,const void *,size_t,void *);
static int (*random_bytes)(gnutls_rnd_level_t,void *,size_t);
static const unsigned char expected[32]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
static void *worker(void *unused){
    (void)unused;unsigned char digest[32],a[32],b[32];struct timespec t;
    int ok=!hash_fast(GNUTLS_DIG_SHA256,"abc",3,digest)&&!memcmp(digest,expected,32)&&
        !random_bytes(GNUTLS_RND_NONCE,a,sizeof(a))&&!random_bytes(GNUTLS_RND_NONCE,b,sizeof(b))&&memcmp(a,b,sizeof(a))&&
        !clock_gettime(CLOCK_BOOTTIME,&t);
    return (void *)(uintptr_t)!ok;
}
int main(void){
    void *lib=dlopen("/usr/lib/libgnutls.so.30",RTLD_NOW|RTLD_LOCAL);
    if(!lib){printf("TLS_DLOPEN failure=%s\n",dlerror());return 1;}
    int (*init)(void)=dlsym(lib,"gnutls_global_init");void (*deinit)(void)=dlsym(lib,"gnutls_global_deinit");
    hash_fast=dlsym(lib,"gnutls_hash_fast");random_bytes=dlsym(lib,"gnutls_rnd");
    if(!init||!deinit||!hash_fast||!random_bytes||init()<0)return 2;
    int errors=(int)(uintptr_t)worker(0);pthread_t threads[4];int created=0;
    for(int i=0;i<4;i++){if(pthread_create(&threads[i],0,worker,0)){errors++;break;}created++;}
    for(int i=0;i<created;i++){void *r=(void *)1;if(pthread_join(threads[i],&r)||r)errors++;}
    deinit();dlclose(lib);printf("TLS_CLOCK dynamic_workers=%d errors=%d\n",created,errors);return errors?3:0;
}
