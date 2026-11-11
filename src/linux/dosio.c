/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Native file access for the controller, on the calling task.
 *
 * The AROS C library keeps one descriptor table per opener and, for a task
 * that is not the program's own, runs each call through a temporary DOS
 * process. So in served mode every file call went to the first task, one at
 * a time, while the calling thread waited holding the big lock: one CPU did
 * all the file work and the others waited for it.
 *
 * Every thread of the controller is a DOS process (AROS pthreads are), so
 * each can call DOS itself. This file does what the C library calls did, with
 * the same DOS operations: a shared lock to look at the object, MODE_OLDFILE
 * to open it, MODE_NEWFILE to create it, SetFileSize to truncate it, and the
 * same conversion between DOS dates and Unix times, so that a time the
 * controller reported before this change is the time it reports now.
 * Descriptors are indexes into a table of this file; a dup shares the handle
 * and its position, as it did in the C library. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <utime.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include "dosio.h"

extern int __stdc_gmtoffset(void);
#define OFFSET_FROM_1970 (2922LL * 24 * 60 * 60)

struct dhandle { BPTR fh; int refs; };
enum { DIO_MAX = 4096, DIO_BASE = 1 << 20 }; /* descriptors far from the C library's */
static struct dhandle *dio_table[DIO_MAX];
static pthread_mutex_t dio_lock = PTHREAD_MUTEX_INITIALIZER;

int dio_is(int fd) { return fd >= DIO_BASE && fd < DIO_BASE + DIO_MAX; }

static int dio_errno(LONG e)
{
    switch (e) {
    case ERROR_OBJECT_NOT_FOUND: case ERROR_DIR_NOT_FOUND: case ERROR_DEVICE_NOT_MOUNTED: return ENOENT;
    case ERROR_OBJECT_EXISTS: return EEXIST;
    case ERROR_OBJECT_IN_USE: return EBUSY;
    case ERROR_DISK_FULL: return ENOSPC;
    case ERROR_DIRECTORY_NOT_EMPTY: return ENOTEMPTY;
    case ERROR_OBJECT_WRONG_TYPE: return ENOTDIR;
    case ERROR_DISK_WRITE_PROTECTED: case ERROR_WRITE_PROTECTED: return EROFS;
    case ERROR_READ_PROTECTED: case ERROR_DELETE_PROTECTED: return EACCES;
    case ERROR_NO_FREE_STORE: return ENOMEM;
    case ERROR_OBJECT_TOO_LARGE: return EFBIG;
    case ERROR_INVALID_COMPONENT_NAME: return EINVAL;
    case ERROR_SEEK_ERROR: return EINVAL;
    case ERROR_NOT_A_DOS_DISK: case ERROR_NO_DISK: return EIO;
    default: return EIO;
    }
}
static int dio_fail(void) { errno = dio_errno(IoErr()); return -1; }

static int dio_slot(BPTR fh)
{
    struct dhandle *h = malloc(sizeof(*h));
    if (!h) { errno = ENOMEM; return -1; }
    h->fh = fh; h->refs = 1;
    pthread_mutex_lock(&dio_lock);
    for (int i = 0; i < DIO_MAX; ++i)
        if (!dio_table[i]) { dio_table[i] = h; pthread_mutex_unlock(&dio_lock); return DIO_BASE + i; }
    pthread_mutex_unlock(&dio_lock);
    free(h);
    errno = EMFILE;
    return -1;
}
static BPTR dio_fh(int fd)
{
    if (!dio_is(fd)) return BNULL;
    struct dhandle *h = dio_table[fd - DIO_BASE];
    return h ? h->fh : BNULL;
}

int dio_open(const char *path, int flags, int mode)
{
    (void)mode;
    BPTR lock = Lock((CONST_STRPTR)path, SHARED_LOCK);
    if (!lock) {
        LONG e = IoErr();
        if (e != ERROR_OBJECT_NOT_FOUND || !(flags & O_CREAT)) { errno = e == ERROR_OBJECT_WRONG_TYPE ? ENOTDIR : dio_errno(e); return -1; }
        BPTR created = Open((CONST_STRPTR)path, MODE_NEWFILE);
        if (created) Close(created);
    } else {
        if ((flags & O_CREAT) && (flags & O_EXCL)) { UnLock(lock); errno = EEXIST; return -1; }
        struct FileInfoBlock *fib = AllocDosObject(DOS_FIB, NULL);
        int dir = fib && Examine(lock, fib) && fib->fib_DirEntryType > 0;
        if (fib) FreeDosObject(DOS_FIB, fib);
        UnLock(lock);
        if (dir) { errno = EISDIR; return -1; }
    }
    /* As the C library: O_WRITE is O_WRONLY, and a descriptor that writes is MODE_READWRITE */
    BPTR fh = Open((CONST_STRPTR)path, (flags & O_WRONLY) ? MODE_READWRITE : MODE_OLDFILE);
    if (!fh) return dio_fail();
    if ((flags & O_TRUNC) && (flags & (O_RDWR | O_WRONLY)) && SetFileSize(fh, 0, OFFSET_BEGINNING) != 0) {
        LONG e = IoErr();
        if (e != ERROR_NOT_IMPLEMENTED && e != ERROR_ACTION_NOT_KNOWN) { Close(fh); errno = dio_errno(e); return -1; }
    }
    if ((flags & O_APPEND) && (flags & (O_RDWR | O_WRONLY)) && Seek(fh, 0, OFFSET_END) == -1) { Close(fh); return dio_fail(); }
    int fd = dio_slot(fh);
    if (fd < 0) Close(fh);
    return fd;
}

int dio_close(int fd)
{
    if (!dio_is(fd)) { errno = EBADF; return -1; }
    pthread_mutex_lock(&dio_lock);
    struct dhandle *h = dio_table[fd - DIO_BASE];
    dio_table[fd - DIO_BASE] = NULL;
    int last = h && --h->refs == 0;
    pthread_mutex_unlock(&dio_lock);
    if (!h) { errno = EBADF; return -1; }
    if (last) { Close(h->fh); free(h); }
    return 0;
}

int dio_dup(int fd)
{
    if (!dio_is(fd)) { errno = EBADF; return -1; }
    pthread_mutex_lock(&dio_lock);
    struct dhandle *h = dio_table[fd - DIO_BASE];
    if (!h) { pthread_mutex_unlock(&dio_lock); errno = EBADF; return -1; }
    for (int i = 0; i < DIO_MAX; ++i)
        if (!dio_table[i]) { dio_table[i] = h; ++h->refs; pthread_mutex_unlock(&dio_lock); return DIO_BASE + i; }
    pthread_mutex_unlock(&dio_lock);
    errno = EMFILE;
    return -1;
}

ssize_t dio_read(int fd, void *buffer, size_t size)
{
    BPTR fh = dio_fh(fd);
    if (!fh) { errno = EBADF; return -1; }
    if (size > 0x7ffff000) size = 0x7ffff000;
    LONG n = Read(fh, buffer, (LONG)size);
    return n < 0 ? dio_fail() : n;
}
ssize_t dio_write(int fd, const void *buffer, size_t size)
{
    BPTR fh = dio_fh(fd);
    if (!fh) { errno = EBADF; return -1; }
    if (size > 0x7ffff000) size = 0x7ffff000;
    LONG n = Write(fh, (APTR)buffer, (LONG)size);
    return n < 0 ? dio_fail() : n;
}
off_t dio_lseek(int fd, off_t offset, int whence)
{
    BPTR fh = dio_fh(fd);
    if (!fh) { errno = EBADF; return -1; }
    LONG mode = whence == SEEK_SET ? OFFSET_BEGINNING : whence == SEEK_CUR ? OFFSET_CURRENT : OFFSET_END;
    if (offset != (off_t)(LONG)offset) { errno = EFBIG; return -1; }
    if (Seek(fh, (LONG)offset, mode) == -1) return dio_fail();
    LONG now = Seek(fh, 0, OFFSET_CURRENT);
    return now == -1 ? dio_fail() : (off_t)now;
}
ssize_t dio_pread(int fd, void *buffer, size_t size, off_t at)
{
    BPTR fh = dio_fh(fd);
    if (!fh) { errno = EBADF; return -1; }
    if (at != (off_t)(LONG)at) { errno = EFBIG; return -1; }
    if (Seek(fh, (LONG)at, OFFSET_BEGINNING) == -1) return dio_fail();
    return dio_read(fd, buffer, size);
}
ssize_t dio_pwrite(int fd, const void *buffer, size_t size, off_t at)
{
    BPTR fh = dio_fh(fd);
    if (!fh) { errno = EBADF; return -1; }
    if (at != (off_t)(LONG)at) { errno = EFBIG; return -1; }
    if (Seek(fh, (LONG)at, OFFSET_BEGINNING) == -1) return dio_fail();
    return dio_write(fd, buffer, size);
}

static void dio_fill(struct stat *st, const struct FileInfoBlock *fib)
{
    memset(st, 0, sizeof(*st));
    st->st_size = fib->fib_DirEntryType > 0 ? 0 : (off_t)(ULONG)fib->fib_Size;
    st->st_mtime = ((long long)fib->fib_Date.ds_Days * 24 * 60 + fib->fib_Date.ds_Minute + __stdc_gmtoffset()) * 60 +
                   fib->fib_Date.ds_Tick / TICKS_PER_SECOND + OFFSET_FROM_1970;
    st->st_atime = st->st_ctime = st->st_mtime;
    st->st_mode = (fib->fib_DirEntryType > 0 ? S_IFDIR : S_IFREG) | 0755;
    st->st_nlink = 1;
}
int dio_fstat(int fd, struct stat *st)
{
    BPTR fh = dio_fh(fd);
    if (!fh) { errno = EBADF; return -1; }
    struct FileInfoBlock *fib = AllocDosObject(DOS_FIB, NULL);
    if (!fib) { errno = ENOMEM; return -1; }
    int ok = ExamineFH(fh, fib);
    if (ok) dio_fill(st, fib);
    FreeDosObject(DOS_FIB, fib);
    return ok ? 0 : dio_fail();
}
int dio_stat(const char *path, struct stat *st)
{
    BPTR lock = Lock((CONST_STRPTR)path, SHARED_LOCK);
    if (!lock) return dio_fail();
    struct FileInfoBlock *fib = AllocDosObject(DOS_FIB, NULL);
    int ok = fib && Examine(lock, fib);
    if (ok) dio_fill(st, fib);
    LONG e = IoErr();
    if (fib) FreeDosObject(DOS_FIB, fib);
    UnLock(lock);
    if (!ok) { errno = fib ? dio_errno(e) : ENOMEM; return -1; }
    return 0;
}
int dio_ftruncate(int fd, off_t size)
{
    BPTR fh = dio_fh(fd);
    if (!fh) { errno = EBADF; return -1; }
    if (size != (off_t)(LONG)size) { errno = EFBIG; return -1; }
    LONG keep = Seek(fh, 0, OFFSET_CURRENT);
    LONG r = SetFileSize(fh, (LONG)size, OFFSET_BEGINNING);
    if (keep != -1) Seek(fh, keep, OFFSET_BEGINNING);
    return r == -1 ? dio_fail() : 0;
}
int dio_fsync(int fd)
{
    BPTR fh = dio_fh(fd);
    if (!fh) { errno = EBADF; return -1; }
    SetIoErr(0);
    if (!Flush(fh)) return dio_fail();
    struct FileHandle *handle = BADDR(fh);
    if (!handle->fh_Type) { errno = EINVAL; return -1; }
    SetIoErr(0);
    if (!DoPkt(handle->fh_Type, ACTION_FLUSH, 0, 0, 0, 0, 0)) return dio_fail();
    return 0;
}
int dio_mkdir(const char *path, int mode)
{
    (void)mode;
    BPTR lock = CreateDir((CONST_STRPTR)path);
    if (!lock) return dio_fail();
    UnLock(lock);
    return 0;
}
int dio_unlink(const char *path) { return DeleteFile((CONST_STRPTR)path) ? 0 : dio_fail(); }
int dio_rename(const char *from, const char *to)
{
    if (Rename((CONST_STRPTR)from, (CONST_STRPTR)to)) return 0;
    /* POSIX rename replaces an existing target in one operation, as the C library does */
    if (IoErr() == ERROR_OBJECT_EXISTS && ReplaceObject((CONST_STRPTR)from, (CONST_STRPTR)to)) return 0;
    return dio_fail();
}
int dio_utime(const char *path, const struct utimbuf *times)
{
    struct DateStamp ds;
    long long t = times ? (long long)times->modtime : -1;
    if (t < 0) DateStamp(&ds);
    else {
        long long local = t - OFFSET_FROM_1970 - (long long)__stdc_gmtoffset() * 60;
        if (local < 0) local = 0;
        ds.ds_Days = (LONG)(local / (60 * 60 * 24));
        ds.ds_Minute = (LONG)((local / 60) % (60 * 24));
        ds.ds_Tick = (LONG)((local % 60) * TICKS_PER_SECOND);
    }
    return SetFileDate((CONST_STRPTR)path, &ds) ? 0 : dio_fail();
}
