/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PAGE 4096u
#define ST_COMMITTED 0x80u
#define ST_LAZY 0x40u
struct region {uint64_t start,len;int private_file,shared_prot,lazy,lazy_prot;void *mf;unsigned char state;unsigned char data[PAGE];};
struct mm {struct region *r;};
static int commits;
static struct region *find(struct mm *m,uint64_t a){return m->r&&a>=m->r->start&&a-m->r->start<m->r->len?m->r:NULL;}
static unsigned char page_state(struct region *r,uint64_t pg){(void)pg;return r->state;}
static int private_file_write(struct mm *m,struct region *r){(void)m;(void)r;return 0;}
static int commit_page(struct mm *m,struct region *r,uint64_t a,int prot){(void)m;(void)a;++commits;memset(r->data,0,sizeof(r->data));r->state=ST_COMMITTED|prot;return 1;}
#include "actual.inc"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(void){struct region r={.start=0x10000,.len=PAGE,.lazy=1,.lazy_prot=3};struct mm m={&r};
 CHECK(mm_fault(&m,0x10014,1)==1&&commits==1);r.data[20]=0x7b;
 CHECK(mm_fault(&m,0x10014,0)==1);CHECK(mm_fault(&m,0x10014,1)==1);CHECK(commits==1&&r.data[20]==0x7b);
 r.state=ST_COMMITTED|1;CHECK(mm_fault(&m,0x10014,0)==1);CHECK(mm_fault(&m,0x10014,1)==0);
 r.state=ST_COMMITTED;CHECK(mm_fault(&m,0x10014,0)==0&&mm_fault(&m,0x10014,1)==0);
 r.state=ST_COMMITTED|4;CHECK(mm_fault(&m,0x10014,0)==1&&mm_fault(&m,0x10014,1)==0);
 r.lazy=0;r.state=ST_COMMITTED|3;CHECK(mm_fault(&m,0x10014,0)==0);
 r.lazy=1;CHECK(mm_fault(&m,0x20000,0)==0);CHECK(commits==1&&r.data[20]==0x7b);
 puts("LAZY_FAULT_HOST PASS delayed peer repair, unchanged backing and protection refusals");return 0;}
