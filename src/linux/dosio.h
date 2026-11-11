/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Native file access on the calling task (dosio.c). */
#ifndef LINUX_DOSIO_H
#define LINUX_DOSIO_H
#include <sys/types.h>
struct stat;
struct utimbuf;
int dio_is(int fd);
int dio_open(const char *path, int flags, int mode);
int dio_close(int fd);
int dio_dup(int fd);
ssize_t dio_read(int fd, void *buffer, size_t size);
ssize_t dio_write(int fd, const void *buffer, size_t size);
off_t dio_lseek(int fd, off_t offset, int whence);
ssize_t dio_pread(int fd, void *buffer, size_t size, off_t at);
ssize_t dio_pwrite(int fd, const void *buffer, size_t size, off_t at);
int dio_fstat(int fd, struct stat *st);
int dio_stat(const char *path, struct stat *st);
int dio_ftruncate(int fd, off_t size);
int dio_fsync(int fd);
int dio_mkdir(const char *path, int mode);
int dio_unlink(const char *path);
int dio_rename(const char *from, const char *to);
int dio_utime(const char *path, const struct utimbuf *times);
#endif
