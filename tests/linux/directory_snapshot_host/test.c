/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <assert.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef uintptr_t BPTR;typedef const char *CONST_STRPTR;typedef int BOOL;typedef int32_t LONG;typedef uint32_t ULONG;
#define ACCESS_READ (-2)
#define DOS_EXALLCONTROL 1
#define ED_TYPE 2
#define ERROR_NO_MORE_ENTRIES 232
#define LX_ENOENT 2
#define LX_EIO 5
#define LX_ENAMETOOLONG 36
#define SYMSUFFIX ".@sl"
struct ExAllData {struct ExAllData *ed_Next;char *ed_Name;LONG ed_Type;};
struct ExAllControl {ULONG eac_Entries;};
struct file {unsigned count;char names[16][512];unsigned char types[16];};
static struct ExAllControl control;static unsigned call,unlocks,freed,ends;static LONG error;static int mode,lock_fail,control_fail,buffer_fail;
static BPTR Lock(const char *name,int access){assert(!strcmp(name,"VMWORK0:test")&&access==ACCESS_READ);return lock_fail?0:42;}
static void UnLock(BPTR lock){assert(lock==42);++unlocks;}
static void *AllocDosObject(int type,void *tags){assert(type==DOS_EXALLCONTROL&&!tags);return control_fail?NULL:&control;}
static void FreeDosObject(int type,void *value){assert(type==DOS_EXALLCONTROL&&value==&control);++freed;}
static void *allocate_buffer(size_t n){return buffer_fail?NULL:malloc(n);}
static LONG IoErr(void){return error;}
static void ExAllEnd(BPTR lock,void *buffer,LONG size,LONG kind,struct ExAllControl *c){assert(lock==42&&buffer&&size==16384&&kind==ED_TYPE&&c==&control);++ends;}
static BOOL ExAll(BPTR lock,void *buffer,LONG size,LONG kind,struct ExAllControl *c){assert(lock==42&&buffer&&size==16384&&kind==ED_TYPE&&c==&control&&c->eac_Entries==0);unsigned current=call++;memset(buffer,0,16384);error=232;unsigned count=3;int more=0;
 if(mode==1){count=1;more=current==0;error=more?0:232;}
 if(mode==2&&current==0){count=0;more=1;error=0;}
 if(mode==3){count=0;error=218;}
 if(mode>=4&&mode<=8){count=2;more=1;error=0;}
 c->eac_Entries=count;
 const char *names[]={"alpha","sub","link.@sl"};
 for(unsigned i=0;i<count;++i){struct ExAllData *e=(void*)((char*)buffer+64*i);e->ed_Next=i+1<count?(void*)((char*)buffer+64*(i+1)):NULL;e->ed_Name=(char*)buffer+4096+1024*i;strcpy(e->ed_Name,mode==1&&current==1?"space%20name":names[i]);e->ed_Type=i==1?2:-3;}
 if(mode==4)c->eac_Entries=99999;
 if(mode==5)((struct ExAllData*)buffer)->ed_Next=(void*)((char*)buffer+1);
 if(mode==6)((struct ExAllData*)buffer)->ed_Next=NULL;
 if(mode==7)((struct ExAllData*)buffer)->ed_Name=(char*)buffer+16384;
 if(mode==8){((struct ExAllData*)buffer)->ed_Name=(char*)buffer+16380;memset((char*)buffer+16380,65,4);}
 if(mode==9){c->eac_Entries=1;struct ExAllData *e=buffer;e->ed_Next=NULL;memset(e->ed_Name,65,512);e->ed_Name[512]=0;}
 return more;}
static void decode_component(const char *in,char *out,size_t cap){size_t at=0;while(*in&&at+1<cap){if(!strncmp(in,"%20",3)){out[at++]=' ';in+=3;}else out[at++]=*in++;}out[at]=0;}
static void dir_add(struct file *f,const char *name,unsigned char type){assert(f->count<16&&strlen(name)<512);strcpy(f->names[f->count],name);f->types[f->count++]=type;}
#define malloc allocate_buffer
#include "actual.inc"
#undef malloc
static void reset(void){call=unlocks=freed=ends=0;error=0;mode=lock_fail=control_fail=buffer_fail=0;memset(&control,0,sizeof(control));}
int main(void){struct file f={0};
 reset();assert(!disk_dir_snapshot(&f,"VMWORK0:test"));assert(f.count==3&&!strcmp(f.names[0],"alpha")&&f.types[0]==8&&!strcmp(f.names[1],"sub")&&f.types[1]==4&&!strcmp(f.names[2],"link")&&f.types[2]==10&&call==1&&freed==1&&unlocks==1&&!ends);
 reset();f=(struct file){0};mode=1;assert(!disk_dir_snapshot(&f,"VMWORK0:test")&&call==2&&f.count==2&&!strcmp(f.names[1],"space name")&&unlocks==1&&freed==1&&!ends);
 reset();f=(struct file){0};mode=2;assert(!disk_dir_snapshot(&f,"VMWORK0:test")&&call==2&&f.count==3);
 reset();f=(struct file){0};mode=3;assert(disk_dir_snapshot(&f,"VMWORK0:test")==-5&&call==1&&freed==1&&unlocks==1&&!ends);
 for(int m=4;m<=8;++m){reset();f=(struct file){0};mode=m;assert(disk_dir_snapshot(&f,"VMWORK0:test")==-5&&freed==1&&unlocks==1&&ends==1);}
 reset();f=(struct file){0};mode=9;assert(disk_dir_snapshot(&f,"VMWORK0:test")==-36&&freed==1&&unlocks==1&&!ends);
 reset();f=(struct file){0};lock_fail=1;assert(disk_dir_snapshot(&f,"VMWORK0:test")==-2&&!call&&!unlocks&&!freed);
 reset();f=(struct file){0};control_fail=1;assert(disk_dir_snapshot(&f,"VMWORK0:test")==-12&&!call&&unlocks==1&&!freed);
 reset();f=(struct file){0};buffer_fail=1;assert(disk_dir_snapshot(&f,"VMWORK0:test")==-12&&!call&&unlocks==1&&freed==1);
 puts("PASS bulk directory final batches, names/types, malformed buffers and resource failures");return 0;}
