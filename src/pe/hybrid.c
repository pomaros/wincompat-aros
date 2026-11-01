/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "image.h"
#include <string.h>

static uint16_t read16(const unsigned char *p)
{ return p[0] | (uint16_t)p[1]<<8; }
static uint32_t read32(const unsigned char *p)
{ return read16(p) | (uint32_t)read16(p+2)<<16; }
static int fits(size_t total,size_t offset,size_t length)
{ return offset<=total && length<=total-offset; }
static const unsigned char *file_rva(const struct wcon_pe *p,uint32_t rva,size_t length)
{
    if(fits(p->headers_size,rva,length))return p->file+rva;
    for(unsigned i=0;i<p->sections;++i) {
        const unsigned char *s=p->file+p->section_offset+i*40;
        uint32_t va=read32(s+12),raw=read32(s+16),offset=read32(s+20);
        if(rva>=va && fits(raw,rva-va,length))return p->file+offset+(rva-va);
    }
    return NULL;
}
int wcon_pe_copy_arm64ec_image(const struct wcon_pe *p,void *storage,size_t capacity)
{
    if(!p || p->machine!=WCON_PE_ARM64X)return WCON_PE_ARCH;
    if(!storage || capacity<p->image_size)return WCON_PE_RANGE;
    uint32_t cfg_size=p->directories[10][1];
    const unsigned char *cfg=file_rva(p,p->directories[10][0],cfg_size);
    if(!cfg || cfg_size<230 || read32(cfg)<230)return WCON_PE_FORMAT;
    uint32_t offset=read32(cfg+224),section=read16(cfg+228);
    if(!section || section>p->sections)return WCON_PE_RANGE;
    const unsigned char *s=p->file+p->section_offset+(section-1)*40;
    uint32_t raw=read32(s+16),va=read32(s+12),extent=read32(s+8);
    if(!fits(raw,offset,8) || !fits(extent,offset,8))return WCON_PE_RANGE;
    const unsigned char *table=file_rva(p,va+offset,8);
    if(!table || read32(table)!=1)return WCON_PE_FORMAT;
    uint32_t length=read32(table+4);
    if(!fits(raw-offset-8,0,length) || !fits(extent-offset-8,0,length))return WCON_PE_RANGE;
    table=file_rva(p,va+offset+8,length);
    if(!table)return WCON_PE_RANGE;
    int result=wcon_pe_copy_image(p,storage,capacity);
    if(result)return result;
    unsigned char *image=storage;
    unsigned found=0;
    for(size_t pos=0;pos<length;) {
        if(!fits(length,pos,12))return WCON_PE_FORMAT;
        const unsigned char *entry=table+pos;
        uint32_t bytes=read32(entry+8);
        if(!fits(length,pos+12,bytes))return WCON_PE_RANGE;
        /* v1 records use a packed 64-bit symbol followed by a 32-bit size. */
        if(read32(entry)!=6 || read32(entry+4) || found++)return WCON_PE_FORMAT;
        const unsigned char *fixups=entry+12;
        for(size_t block=0;block<bytes;) {
            if(!fits(bytes,block,8))return WCON_PE_FORMAT;
            uint32_t page=read32(fixups+block),size=read32(fixups+block+4);
            if((page&4095) || size<8 || (size&1) || !fits(bytes,block,size))return WCON_PE_FORMAT;
            for(size_t at=block+8;at<block+size;) {
                unsigned word=read16(fixups+at);at+=2;
                if(!word) {
                    while(at<block+size) {if(read16(fixups+at))return WCON_PE_FORMAT;at+=2;}
                    break;
                }
                unsigned type=(word>>12)&3,arg=word>>14;
                size_t width=type==2?4:(size_t)1<<arg;
                uint64_t target=(uint64_t)page+(word&4095);
                if(target>p->image_size || width>p->image_size-target)return WCON_PE_RANGE;
                unsigned char *dest=image+(size_t)target;
                if(type==0)memset(dest,0,width);
                else if(type==1) {
                    if(width<2 || !fits(block+size,at,width))return WCON_PE_FORMAT;
                    memcpy(dest,fixups+at,width);at+=width;
                } else if(type==2) {
                    if(!fits(block+size,at,2))return WCON_PE_FORMAT;
                    uint32_t delta=(uint32_t)read16(fixups+at)*((arg&2)?8:4);at+=2;
                    if(arg&1)delta=0u-delta;
                    uint32_t value=read32(dest)+delta;
                    for(unsigned i=0;i<4;++i)dest[i]=(unsigned char)(value>>(8*i));
                } else return WCON_PE_FORMAT;
            }
            block+=size;
        }
        pos+=12+bytes;
    }
    return found?WCON_PE_OK:WCON_PE_FORMAT;
}
