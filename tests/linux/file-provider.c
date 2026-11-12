/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Bounded real file I/O, shared worker descriptors and large EOF positions.
 * Writes only a disposable small fixture; never allocates a multi-GB gap. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { printf("FILE_PROVIDER FAIL line=%d errno=%d\n",__LINE__,errno); return 1; } } while (0)
static int shared_fd;
static void *worker(void *opaque)
{
    unsigned id=(unsigned)(uintptr_t)opaque;
    unsigned char bytes[256];memset(bytes,(int)(0x31+id),sizeof(bytes));
    if (pwrite(shared_fd,bytes,sizeof(bytes),(off_t)(id*sizeof(bytes)))!=sizeof(bytes)) return (void *)1;
    memset(bytes,0,sizeof(bytes));
    if (pread(shared_fd,bytes,sizeof(bytes),(off_t)(id*sizeof(bytes)))!=sizeof(bytes)) return (void *)2;
    for (unsigned i=0;i<sizeof(bytes);++i) if (bytes[i]!=0x31+id) return (void *)3;
    return NULL;
}
int main(void)
{
    char directory[]="/home/aros/file-provider-XXXXXX",path[160];
    CHECK(mkdtemp(directory));snprintf(path,sizeof(path),"%s/data",directory);
    shared_fd=open(path,O_RDWR|O_CREAT|O_EXCL,0600);CHECK(shared_fd>=0);
    struct stat st;unsigned char bytes[1024];
    CHECK(!ftruncate(shared_fd,sizeof(bytes)));
    CHECK(lseek(shared_fd,17,SEEK_SET)==17);
    pthread_t a,b;CHECK(!pthread_create(&a,NULL,worker,(void *)(uintptr_t)0));
    CHECK(!pthread_create(&b,NULL,worker,(void *)(uintptr_t)1));
    void *status;CHECK(!pthread_join(a,&status) && !status);CHECK(!pthread_join(b,&status) && !status);
    CHECK(lseek(shared_fd,0,SEEK_CUR)==17);
    int copy=dup(shared_fd);CHECK(copy>=0);CHECK(lseek(copy,29,SEEK_SET)==29);
    CHECK(lseek(shared_fd,0,SEEK_CUR)==29);CHECK(!close(copy));
    const off_t far=(off_t)3*1024*1024*1024;
    CHECK(pread(shared_fd,bytes,1,far)==0 && lseek(shared_fd,0,SEEK_CUR)==29);
    CHECK(lseek(shared_fd,far,SEEK_SET)==far && read(shared_fd,bytes,1)==0);
    CHECK(!fstat(shared_fd,&st) && st.st_size==sizeof(bytes));
    CHECK(write(shared_fd,bytes,0)==0 && !fstat(shared_fd,&st) && st.st_size==sizeof(bytes));
    CHECK(lseek(shared_fd,29,SEEK_SET)==29);
    CHECK(pwrite(shared_fd,"Z",1,2048)==1 && lseek(shared_fd,0,SEEK_CUR)==29);
    CHECK(pread(shared_fd,bytes,sizeof(bytes),1024)==sizeof(bytes));
    for (unsigned i=0;i<sizeof(bytes);++i) CHECK(!bytes[i]);
    CHECK(!fstat(shared_fd,&st) && st.st_size==2049);
    CHECK(!fsync(shared_fd));CHECK(!close(shared_fd));
    shared_fd=open(path,O_RDONLY);CHECK(shared_fd>=0);
    CHECK(pread(shared_fd,bytes,1,2048)==1 && bytes[0]=='Z');CHECK(!close(shared_fd));
    CHECK(!unlink(path) && !rmdir(directory));
    puts("FILE_PROVIDER PASS workers=2 shared_fd dup_cursor pread_pwrite_cursor EOF_3GiB zero_write gap_zero flush reopen cleanup");
    return 0;
}
