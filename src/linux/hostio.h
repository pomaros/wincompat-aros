/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * The AROS C library's file calls, run on the controller's first task.
 *
 * In served mode a Linux call is handled by the task of the thread that makes
 * it. The C library resolves paths against the program's working directory,
 * and for a task that is not the program's own it does so by starting a
 * temporary DOS process for each call; many tasks doing that at once on two
 * CPUs brought the kernel down. So the file calls below are handed to the
 * first task, which makes them exactly as the service loop always did, and
 * the caller waits for the result. Include after the system headers, in the
 * files that touch the native file system. */
#ifndef LINUX_HOSTIO_H
#define LINUX_HOSTIO_H
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include <utime.h>

#include "dosio.h"
void host_run(void (*job)(void *), void *argument);
/* --native-io: file calls go to DOS on the calling task (dosio.c), not to the first task */
extern int host_native_io;
extern int host_no_ntsync; /* --no-ntsync: no /dev/ntsync, Wine waits through its server */
/* Counts every call below that can change what a path names or what stat
 * says of it. fs.c keeps answers about paths only as long as it stands. */
extern unsigned host_fs_generation;

enum { IO_OPEN, IO_CLOSE, IO_READ, IO_WRITE, IO_LSEEK, IO_FSTAT, IO_STAT, IO_FTRUNCATE, IO_FSYNC,
       IO_MKDIR, IO_RMDIR, IO_UNLINK, IO_RENAME, IO_DUP, IO_UTIME, IO_PREAD, IO_PWRITE, IO_STATVFS };
struct io_job {
    int op, fd, flags, mode, error;
    const char *path, *other;
    void *buffer;
    size_t size;
    off_t offset;
    struct stat *status;
    const struct utimbuf *times;
    long long result;
};
static void io_native(struct io_job *j)
{
    errno = 0;
    switch (j->op) {
    case IO_OPEN: j->result = dio_open(j->path, j->flags, j->mode); break;
    case IO_CLOSE: j->result = dio_close(j->fd); break;
    case IO_READ: j->result = dio_read(j->fd, j->buffer, j->size); break;
    case IO_WRITE: j->result = dio_write(j->fd, j->buffer, j->size); break;
    case IO_LSEEK: j->result = dio_lseek(j->fd, j->offset, j->flags); break;
    case IO_FSTAT: j->result = dio_fstat(j->fd, j->status); break;
    case IO_STAT: j->result = dio_stat(j->path, j->status); break;
    case IO_FTRUNCATE: j->result = dio_ftruncate(j->fd, j->offset); break;
    case IO_FSYNC: j->result = dio_fsync(j->fd); break;
    case IO_MKDIR: j->result = dio_mkdir(j->path, j->mode); break;
    case IO_RMDIR: case IO_UNLINK: j->result = dio_unlink(j->path); break;
    case IO_RENAME: j->result = dio_rename(j->path, j->other); break;
    case IO_DUP: j->result = dio_dup(j->fd); break;
    case IO_UTIME: j->result = dio_utime(j->path, j->times); break;
    case IO_PREAD: j->result = dio_pread(j->fd, j->buffer, j->size, j->offset); break;
    case IO_PWRITE: j->result = dio_pwrite(j->fd, j->buffer, j->size, j->offset); break;
    }
    j->error = errno;
}
static void io_do(void *opaque)
{
    struct io_job *j = opaque;
    errno = 0;
    switch (j->op) {
    case IO_OPEN: j->result = open(j->path, j->flags, j->mode); break;
    case IO_CLOSE: j->result = close(j->fd); break;
    case IO_READ: j->result = read(j->fd, j->buffer, j->size); break;
    case IO_WRITE: j->result = write(j->fd, j->buffer, j->size); break;
    case IO_LSEEK: j->result = lseek(j->fd, j->offset, j->flags); break;
    case IO_FSTAT: j->result = fstat(j->fd, j->status); break;
    case IO_STAT: j->result = stat(j->path, j->status); break;
    case IO_STATVFS: j->result = statvfs(j->path, j->buffer); break;
    case IO_FTRUNCATE: j->result = ftruncate(j->fd, j->offset); break;
    case IO_FSYNC: j->result = fsync(j->fd); break;
    case IO_MKDIR: j->result = mkdir(j->path, (mode_t)j->mode); break;
    case IO_RMDIR: j->result = rmdir(j->path); break;
    case IO_UNLINK: j->result = unlink(j->path); break;
    case IO_RENAME: j->result = rename(j->path, j->other); break;
    case IO_DUP: j->result = dup(j->fd); break;
    /* seek and transfer in one trip to the first task */
    case IO_PREAD: j->result = lseek(j->fd, j->offset, SEEK_SET) < 0 ? -1 : read(j->fd, j->buffer, j->size); break;
    case IO_PWRITE: j->result = lseek(j->fd, j->offset, SEEK_SET) < 0 ? -1 : write(j->fd, j->buffer, j->size); break;
    case IO_UTIME: j->result = utime(j->path, j->times); break;
    }
    j->error = errno;
}
static inline long long io_call(struct io_job *j)
{
    /* Volume queries use the shared POSIX provider on its owning task. In
     * particular fstatvfs is not a substitute: its current AROS entry is a stub. */
    if (host_native_io && j->op != IO_STATVFS) io_native(j);
    else host_run(io_do, j);
    errno = j->error;
    return j->result;
}
static inline int io_open(const char *path, int flags, ...)
{
    struct io_job j = {.op = IO_OPEN, .path = path, .flags = flags};
    if (flags & O_CREAT) { va_list a; va_start(a, flags); j.mode = va_arg(a, int); va_end(a); }
    if (flags & (O_CREAT | O_TRUNC | O_WRONLY | O_RDWR)) ++host_fs_generation;
    return (int)io_call(&j);
}
static inline int io_close(int fd) { struct io_job j = {.op = IO_CLOSE, .fd = fd}; return (int)io_call(&j); }
static inline ssize_t io_read(int fd, void *buffer, size_t size)
{ struct io_job j = {.op = IO_READ, .fd = fd, .buffer = buffer, .size = size}; return (ssize_t)io_call(&j); }
static inline ssize_t io_write(int fd, const void *buffer, size_t size)
{ struct io_job j = {.op = IO_WRITE, .fd = fd, .buffer = (void *)buffer, .size = size}; ++host_fs_generation; return (ssize_t)io_call(&j); }
static inline ssize_t io_pread(int fd, void *buffer, size_t size, off_t at)
{ struct io_job j = {.op = IO_PREAD, .fd = fd, .buffer = buffer, .size = size, .offset = at}; return (ssize_t)io_call(&j); }
static inline ssize_t io_pwrite(int fd, const void *buffer, size_t size, off_t at)
{ struct io_job j = {.op = IO_PWRITE, .fd = fd, .buffer = (void *)buffer, .size = size, .offset = at}; ++host_fs_generation; return (ssize_t)io_call(&j); }
static inline off_t io_lseek(int fd, off_t offset, int whence)
{ struct io_job j = {.op = IO_LSEEK, .fd = fd, .offset = offset, .flags = whence}; return (off_t)io_call(&j); }
static inline int io_fstat(int fd, struct stat *status)
{ struct io_job j = {.op = IO_FSTAT, .fd = fd, .status = status}; return (int)io_call(&j); }
static inline int io_stat(const char *path, struct stat *status)
{ struct io_job j = {.op = IO_STAT, .path = path, .status = status}; return (int)io_call(&j); }
static inline int io_statvfs(const char *path, struct statvfs *status)
{ struct io_job j = {.op = IO_STATVFS, .path = path, .buffer = status}; return (int)io_call(&j); }
static inline int io_ftruncate(int fd, off_t size)
{ struct io_job j = {.op = IO_FTRUNCATE, .fd = fd, .offset = size}; ++host_fs_generation; return (int)io_call(&j); }
static inline int io_fsync(int fd) { struct io_job j = {.op = IO_FSYNC, .fd = fd}; return (int)io_call(&j); }
static inline int io_mkdir(const char *path, mode_t mode)
{ struct io_job j = {.op = IO_MKDIR, .path = path, .mode = (int)mode}; ++host_fs_generation; return (int)io_call(&j); }
static inline int io_rmdir(const char *path) { struct io_job j = {.op = IO_RMDIR, .path = path}; ++host_fs_generation; return (int)io_call(&j); }
static inline int io_unlink(const char *path) { struct io_job j = {.op = IO_UNLINK, .path = path}; ++host_fs_generation; return (int)io_call(&j); }
static inline int io_rename(const char *from, const char *to)
{ struct io_job j = {.op = IO_RENAME, .path = from, .other = to}; ++host_fs_generation; return (int)io_call(&j); }
static inline int io_dup(int fd) { struct io_job j = {.op = IO_DUP, .fd = fd}; return (int)io_call(&j); }
static inline int io_utime(const char *path, const struct utimbuf *times)
{ struct io_job j = {.op = IO_UTIME, .path = path, .times = times}; ++host_fs_generation; return (int)io_call(&j); }

#define open io_open
#define close io_close
#define read io_read
#define write io_write
#define lseek io_lseek
#define fstat io_fstat
#define stat(path, status) io_stat(path, status)
#define statvfs(path, status) io_statvfs(path, status)
#define ftruncate io_ftruncate
#define fsync io_fsync
#define mkdir io_mkdir
#define rmdir io_rmdir
#define unlink io_unlink
#define rename io_rename
#define dup io_dup
#define utime(path, times) io_utime(path, times)
#endif
