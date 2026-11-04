#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exercise actual DOS64 packet cases with sanitizer models and sparse host IO."""
import argparse,hashlib,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--source',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--negative-ref',default='fed9e79be2');a=p.parse_args();a.out.mkdir(parents=True,exist_ok=False)
common=r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
typedef int64_t QUAD;typedef uint64_t UQUAD;typedef intptr_t SIPTR;typedef uintptr_t IPTR;typedef int32_t LONG;typedef int BOOL;typedef void *APTR;
#define TRUE 1
#define FALSE 0
#define DOSTRUE -1
#define DOSFALSE 0
#define EXCLUSIVE_LOCK -1
#define OFFSET_BEGINNING -1
#define OFFSET_CURRENT 0
#define OFFSET_END 1
#define ERROR_BAD_NUMBER 115
#define ERROR_INVALID_LOCK 211
#define ERROR_OBJECT_WRONG_TYPE 212
#define ERROR_ACTION_NOT_KNOWN 209
#define ERROR_DISK_WRITE_PROTECTED 214
#define ERROR_OBJECT_TOO_LARGE 232
#define ERROR_SEEK_ERROR 219
#define BADDR(x) ((void *)(uintptr_t)(x))
#define CopyMem(s,d,n) memcpy((d),(s),(n))
#define DCMD(...) ((void)0)
#define FH_FROM(x) ((struct filehandle *)(uintptr_t)(x))
#define FHD_FILE 1
enum { ACTION_SET_FILE_SIZE=1,ACTION_SET_FILE_SIZE64,ACTION_CHANGE_FILE_SIZE64,ACTION_SEEK,ACTION_SEEK64,ACTION_CHANGE_FILE_POSITION64 };
struct Packet { LONG dp_Type; SIPTR dp_Arg1,dp_Arg2,dp_Arg3,dp_Arg4; };
static unsigned calls;static int injected;
'''
emul=r'''
struct filehandle { int type,fd; const char *name; };
static SIPTR DoSeek(void *b,struct filehandle *f,QUAD offset,LONG mode,SIPTR *error) {
 (void)b;calls++;if(injected||f->type!=FHD_FILE){*error=ERROR_SEEK_ERROR;return -1;}
 off_t old=lseek(f->fd,0,SEEK_CUR);assert(old>=0);assert(lseek(f->fd,offset,mode+1)>=0);*error=0;return old;
}
static SIPTR DoSetSize(void *b,struct filehandle *f,QUAD offset,LONG mode,SIPTR *error) {
 (void)b;calls++;if(injected||f->type!=FHD_FILE){*error=ERROR_SEEK_ERROR;return -1;}
 struct stat st;assert(fstat(f->fd,&st)==0);QUAD base=mode==OFFSET_BEGINNING?0:mode==OFFSET_CURRENT?lseek(f->fd,0,SEEK_CUR):st.st_size;
 assert(ftruncate(f->fd,base+offset)==0);*error=0;return base+offset;
}
static void notify_path(void *n,const char *p){(void)n;(void)p;}
static SIPTR dispatch(struct Packet *dp,SIPTR *error) {
 void *emulbase=NULL,*nd=NULL,*fhv=NULL;(void)fhv;struct filehandle *fh;SIPTR Res1=0,Res2=0;
 switch(dp->dp_Type) { /* CASES */ default:abort(); }
 *error=Res2;return Res1;
}
static QUAD pos(struct filehandle *h){return lseek(h->fd,0,SEEK_CUR);}
static QUAD size(struct filehandle *h){struct stat st;assert(fstat(h->fd,&st)==0);return st.st_size;}
static void reset(struct filehandle *h){assert(ftruncate(h->fd,INT64_C(0x200000000))==0);assert(lseek(h->fd,0,SEEK_SET)==0);calls=0;injected=0;}
'''
exfat=r'''
struct SB { int write_transaction_active; };struct Stream { UQUAD data_length; };struct Entry { struct Stream stream; };
struct exfat_lock { struct SB *sb;int writable,fl_Access,write_transaction,contents_modified;UQUAD position;struct Entry entry;int parent; };
static struct Globals { int unused; } globals;
static LONG TestLock(struct exfat_lock *l,struct Globals *g){(void)g;return l?0:ERROR_INVALID_LOCK;}
static LONG ExfatBeginWrite(struct SB *s){s->write_transaction_active=1;return injected?ERROR_SEEK_ERROR:0;}
static LONG ExfatAbortWrite(struct SB *s){s->write_transaction_active=0;return 0;}
static LONG ExfatResizeFile(struct SB *s,int *p,struct Entry *e,UQUAD n){(void)s;(void)p;calls++;if(injected)return ERROR_SEEK_ERROR;e->stream.data_length=n;return 0;}
/* HELPERS */
static SIPTR dispatch(struct Packet *dp,SIPTR *error) {
 struct Globals *glob=&globals;SIPTR res=0;QUAD res64=0;LONG err=0;
 switch(dp->dp_Type) { /* CASES */ default:abort(); }
 (void)res64;*error=err;return res;
}
static QUAD pos(struct exfat_lock *h){return h->position;}
static QUAD size(struct exfat_lock *h){return h->entry.stream.data_length;}
static void reset(struct exfat_lock *h){static struct SB sb;memset(h,0,sizeof(*h));memset(&sb,0,sizeof(sb));h->sb=&sb;h->writable=1;h->fl_Access=EXCLUSIVE_LOCK;h->entry.stream.data_length=INT64_C(0x200000000);calls=0;injected=0;}
'''
main=r'''
int main(void) {
 HANDLE h;INIT
 const QUAD big=INT64_C(0x10000007b),sentinel=INT64_C(0x12345678);
 for(unsigned operation=0;operation<2;operation++)for(unsigned shape=0;shape<4;shape++) {
  reset(&h);QUAD input=big,output=sentinel;unsigned char arena[24];memset(arena,0x5a,sizeof arena);memcpy(arena+2,&input,8);
  struct Packet packet={operation?ACTION_SET_FILE_SIZE64:ACTION_SEEK64,(SIPTR)&h,(SIPTR)&input,OFFSET_BEGINNING,(SIPTR)&output};
  if(shape==1)packet.dp_Arg2=packet.dp_Arg4=(SIPTR)(arena+2);
  if(shape==2)packet.dp_Arg2=0;
  if(shape==3)packet.dp_Arg4=0;
  SIPTR error=0;SIPTR result=dispatch(&packet,&error);
  if(shape<2) {
   assert(result==DOSTRUE&&error==0);QUAD got=output;if(shape==1)memcpy(&got,arena+2,8);
   assert(got==(operation?big:0));assert(operation?size(&h)==big:pos(&h)==big);
   assert(arena[0]==0x5a&&arena[1]==0x5a&&arena[10]==0x5a);
  } else {assert(result==DOSFALSE&&error==ERROR_BAD_NUMBER);assert(pos(&h)==0&&size(&h)==INT64_C(0x200000000)&&calls==0&&output==sentinel);}
 }
 reset(&h);injected=1;QUAD input=big,output=sentinel;SIPTR error=0;struct Packet packet={ACTION_SET_FILE_SIZE64,(SIPTR)&h,(SIPTR)&input,OFFSET_BEGINNING,(SIPTR)&output};assert(dispatch(&packet,&error)==DOSFALSE&&error&&output==sentinel);
 reset(&h);packet=(struct Packet){ACTION_CHANGE_FILE_POSITION64,(SIPTR)&h,big,OFFSET_BEGINNING,0};assert(dispatch(&packet,&error)==EXPECTED_OS4_SEEK&&error==0&&pos(&h)==big);
 reset(&h);packet=(struct Packet){ACTION_CHANGE_FILE_SIZE64,(SIPTR)&h,big,OFFSET_BEGINNING,0};assert(dispatch(&packet,&error)==DOSTRUE&&error==0&&size(&h)==big);
 reset(&h);packet=(struct Packet){ACTION_SEEK,(SIPTR)&h,123,OFFSET_BEGINNING,0};assert(dispatch(&packet,&error)==0&&error==0&&pos(&h)==123);
 CLEANUP
 puts("PASS actual pointer packet bodies; large values, aliased unaligned pointers, NULL-before-mutation, errors, OS4 and classic conventions");return 0;
}
'''
def extract_function(text,name):
 at=text.index('static LONG '+name+'(');end=text.index('{',at)+1;depth=1
 while depth:depth+=(text[end]=='{')-(text[end]=='}');end+=1
 return text[at:end]
def cases(text,kind):
 if kind=='emul':
  at=text.index('    case ACTION_SEEK:\n',text.index('    case ACTION_WRITE:'));end=text.index('    case ACTION_GET_FILE_POSITION64:',at);first=text[at:end];at=text.index('    case ACTION_SET_FILE_SIZE:\n',end);end=text.index('    case ACTION_SAME_LOCK:',at);return first+text[at:end]
 at=text.index('        case ACTION_SET_FILE_SIZE:\n');end=text.index('        case ACTION_GET_FILE_POSITION64:',at);return text[at:end]
paths={'emul':'arch/all-hosted/filesys/emul_handler/emul_handler.c','exfat':'rom/filesys/exfat/packet.c'};rows=[]
with tempfile.TemporaryDirectory(prefix='dos64-consumers-') as temp:
 for kind,path in paths.items():
  for negative in [False,True]:
   text=subprocess.check_output(['git','show',a.negative_ref+':'+path],cwd=a.source).decode('latin-1') if negative else (a.source/path).read_bytes().decode('latin-1')
   body=(emul if kind=='emul' else exfat).replace('/* CASES */',cases(text,kind))
   if kind=='exfat':body=body.replace('/* HELPERS */',extract_function(text,'SeekPosition')+'\n'+extract_function(text,'SizeFromOffset'))
   entry=main.replace('EXPECTED_OS4_SEEK','0' if kind=='emul' else 'DOSTRUE').replace('HANDLE','struct filehandle' if kind=='emul' else 'struct exfat_lock').replace('INIT','char file[]="dos64-sparse-XXXXXX";h.fd=mkstemp(file);assert(h.fd>=0);h.type=FHD_FILE;h.name=NULL;' if kind=='emul' else '').replace('CLEANUP','close(h.fd);unlink(file);' if kind=='emul' else '')
   name=kind+('-negative' if negative else '-current');source=a.out/(name+'.c');source.write_text(text[:text.index('*/')+2]+'\n/* Extracted bodies retain the AROS Public License 1.1. */\n'+common+body+entry);binary=Path(temp)/name
   built=subprocess.run(['clang','-std=c11','-D_DARWIN_C_SOURCE','-D__WORDSIZE=64','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-sanitize-recover=all',str(source),'-o',str(binary)],capture_output=True,text=True);(a.out/(name+'-build.log')).write_text(built.stdout+built.stderr);built.check_returncode()
   ran=subprocess.run([str(binary)],cwd=temp,capture_output=True,text=True);(a.out/(name+'.log')).write_text(ran.stdout+ran.stderr);expected=ran.returncode!=0 and 'Assertion failed:' in ran.stderr if negative else ran.returncode==0
   rows.append({'kind':kind,'negative':negative,'exit':ran.returncode,'expected':expected,'source_sha256':hashlib.sha256(text.encode('latin-1')).hexdigest()})
r={'result':'HOST_PACKET_PASS_NOT_AROS_EXECUTED' if all(x['expected'] for x in rows) else 'FAIL','rows':rows,'scope':__doc__,'limits':['Hosted OS4 scalar seek retains its preexisting raw previous-position result; this check preserves that behavior, not full OS4 conformance','exFAT storage calls are modeled; Hosted seek/resize use real sparse host IO','No guest filesystem execution is claimed']};(a.out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r));raise SystemExit(r['result']=='FAIL')
