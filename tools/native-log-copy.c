/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <exec/types.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/fd.h>
#include <libraries/fd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "__fdesc.h"
#include "fd_private.h"
struct Library *FDBase;
static unsigned char bytes[65536];
static int selftest(void)
{
    const char *path="VMWORK0:fd-log-copy-check2.tmp";
    BPTR old=Lock((CONST_STRPTR)path,ACCESS_READ);if(old){UnLock(old);return 11;}
    BPTR original=Open((CONST_STRPTR)path,MODE_NEWFILE);if(!original)return 12;
    if(Write(original,"abc",3)!=3){Close(original);return 13;}
    LONG before=Seek(original,0,OFFSET_CURRENT);
    unsigned char buf[3];
    LONG seek=Seek(original,0,OFFSET_BEGINNING);
    LONG n=seek<0?-1:Read(original,buf,3);
    LONG restore=Seek(original,before,OFFSET_BEGINNING);
    LONG after=Seek(original,0,OFFSET_CURRENT);
    Close(original);DeleteFile((CONST_STRPTR)path);
    if(before!=3 || seek<0 || n!=3 || memcmp(buf,"abc",3) || restore<0 || after!=3)return 15;
    puts("FD_LOG_COPY SELFTEST_PASS read/restore original position");return 0;
}
int main(int argc,char **argv)
{
    if(argc==2 && !strcmp(argv[1],"--selftest"))return selftest();
    if(argc!=4)return 2;
    char *end;long number=strtol(argv[1],&end,10);if(*end || number<3 || number>1048575)return 2;
    FDBase=OpenLibrary((CONST_STRPTR)"fd.library",51);if(!FDBase)return 3;
    struct fd_base *registry=(void *)FDBase;
    if(FDBase->lib_PosSize<offsetof(struct fd_base,fd_OwnerHooks)){CloseLibrary(FDBase);return 3;}
    /* Guard retirement through the registry, then serialize the raw DOS
     * cursor with the same I/O lock used by the owning POSIX runtime. */
    ObtainSemaphore(&registry->fd_Lock);
    fdesc *desc=FD_GetOwner(number)==FD_OWNER_POSIXC?FD_GetData(number):NULL;
    if(!desc || !desc->fcb || (desc->fcb->privflags&_FCB_ISDIR)){
        ReleaseSemaphore(&registry->fd_Lock);CloseLibrary(FDBase);return 4;
    }
    fcb *file=desc->fcb;__fcb_lock(file);
    struct FileInfoBlock fib;
    int result=0;LONG used=0,before=-1;BOOL moved=FALSE;
    if(!ExamineFH(file->handle,&fib) || strcmp((const char *)fib.fib_FileName,argv[2]))result=5;
    if(!result){before=Seek(file->handle,0,OFFSET_CURRENT);if(before<0)result=6;}
    if(!result){if(Seek(file->handle,0,OFFSET_BEGINNING)<0)result=6;else moved=TRUE;}
    while(!result && used<(LONG)sizeof(bytes)){
        LONG n=Read(file->handle,bytes+used,sizeof(bytes)-used);
        if(n<0){result=7;break;}if(!n)break;used+=n;
    }
    if(moved && Seek(file->handle,before,OFFSET_BEGINNING)<0)result=16;
    LONG after=Seek(file->handle,0,OFFSET_CURRENT),error=IoErr();
    __fcb_unlock(file);ReleaseSemaphore(&registry->fd_Lock);CloseLibrary(FDBase);
    if(result){printf("FD_LOG_COPY FAILED result=%d ioerr=%ld before=%ld after=%ld\n",result,(long)error,(long)before,(long)after);return result;}
    if(after!=before)return 17;
    BPTR output=Open((CONST_STRPTR)argv[3],MODE_NEWFILE);if(!output)return 8;
    LONG done=0;
    while(done<used){LONG n=Write(output,bytes+done,used-done);if(n<=0){Close(output);return 9;}done+=n;}
    if(!Close(output))return 10;
    printf("FD_LOG_COPY COPIED bytes=%ld cap=%lu before=%ld after=%ld source=%s\n",(long)done,(unsigned long)sizeof(bytes),(long)before,(long)after,argv[2]);
    return 0;
}
