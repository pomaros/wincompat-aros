/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "image.h"
#include <string.h>

static uint16_t read16(const unsigned char *p)
{ return p[0] | (uint16_t)p[1]<<8; }
static uint32_t read32(const unsigned char *p)
{ return read16(p) | (uint32_t)read16(p+2)<<16; }
static uint64_t read64(const unsigned char *p)
{ return read32(p) | (uint64_t)read32(p+4)<<32; }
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

static int overlap(const void *a,size_t an,const void *b,size_t bn)
{
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
    return an && bn && (x<=y?y-x<an:x-y<bn);
}
static int projected_layout(const struct wcon_pe *p,const unsigned char *image,struct wcon_pe *out)
{
    uint32_t nt=read32(p->file+60),optional=nt+24;
    if(read32(image+60)!=nt || read32(image+nt)!=0x4550 ||
       (read16(image+nt+4)!=WCON_PE_AMD64 && read16(image+nt+4)!=WCON_PE_ARM64EC) ||
       read16(image+nt+6)!=p->sections || read16(image+nt+20)!=read16(p->file+nt+20) ||
       read16(image)!=0x5a4d || read16(image+optional)!=0x20b || read64(image+optional+24)!=p->preferred_base ||
       read32(image+optional+56)!=p->image_size || read32(image+optional+60)!=p->headers_size ||
       read32(image+optional+108)!=16 ||
       memcmp(image+p->section_offset,p->file+p->section_offset,p->sections*40))return WCON_PE_FORMAT;
    uint32_t entry=read32(image+optional+16);int executable=!entry;
    for(unsigned i=0;i<p->sections;++i) {
        const unsigned char *s=p->file+p->section_offset+i*40;
        uint32_t va=read32(s+12),size=read32(s+8),raw=read32(s+16);
        if(raw>size)size=raw;
        if(entry>=va && entry-va<size && (read32(s+36)&0x20000000))executable=1;
    }
    if(!executable)return WCON_PE_FORMAT;
    for(unsigned i=0;i<16;++i) {
        uint32_t at=read32(image+optional+112+i*8),size=read32(image+optional+116+i*8);
        if((!at)!=(!size))return WCON_PE_FORMAT;
        if(size && !fits(i==4?p->file_size:p->image_size,at,size))return WCON_PE_RANGE;
    }
    struct wcon_pe view=*p;view.machine=WCON_PE_ARM64EC;view.mapped_view=1;view.entry=entry;
    for(unsigned i=0;i<16;++i) {
        view.directories[i][0]=read32(image+optional+112+i*8);
        view.directories[i][1]=read32(image+optional+116+i*8);
    }
    *out=view;return WCON_PE_OK;
}
int wcon_pe_materialize_arm64ec(const struct wcon_pe *p,void *storage,size_t capacity,
    uint64_t base,void *scratch,size_t scratch_capacity,size_t *needed)
{
    if(!p || !storage || !needed || capacity<p->image_size ||
       (base&65535) || base>UINT64_MAX-p->image_size ||
       overlap(storage,p->image_size,p->file,p->file_size))return WCON_PE_RANGE;
    int result=wcon_pe_copy_arm64ec_image(p,storage,capacity);
    if(result)return result;
    unsigned char *image=storage;
    struct wcon_pe view;
    result=projected_layout(p,image,&view);if(result)return result;
    uint32_t optional=read32(p->file+60)+24;
    if(base==p->preferred_base){*needed=0;return WCON_PE_OK;}
    uint32_t at=read32(image+optional+152),size=read32(image+optional+156);
    if(!size)return WCON_PE_RELOCATION;
    *needed=size;
    if(!scratch || scratch_capacity<size)return WCON_PE_CAPACITY;
    if(overlap(scratch,size,storage,p->image_size) ||
       overlap(scratch,size,p->file,p->file_size))return WCON_PE_RANGE;
    /* A relocation may itself target image metadata. Parse only this private
     * snapshot, so earlier writes cannot change subsequent relocation records. */
    memcpy(scratch,image+at,size);
    const unsigned char *relocations=scratch;
    uint64_t delta=base-p->preferred_base;
    for(size_t pos=0;pos<size;) {
        if(!fits(size,pos,8))return WCON_PE_RELOCATION;
        uint32_t page=read32(relocations+pos),block=read32(relocations+pos+4);
        if((page&4095) || block<8 || (block&1) || !fits(size,pos,block))return WCON_PE_RELOCATION;
        for(size_t off=pos+8;off<pos+block;off+=2) {
            unsigned word=read16(relocations+off),type=word>>12;
            if(!type)continue;
            uint64_t target=(uint64_t)page+(word&4095);
            if(type!=10 || target>p->image_size || 8>p->image_size-target)return WCON_PE_RELOCATION;
            uint64_t value=read64(image+(size_t)target)+delta;
            for(unsigned i=0;i<8;++i)image[(size_t)target+i]=(unsigned char)(value>>(8*i));
        }
        pos+=block;
    }
    return WCON_PE_OK;
}

int wcon_pe_arm64ec_metadata(const struct wcon_pe *p,const void *storage,size_t capacity,
    uint64_t base,struct wcon_pe_ec_metadata *out)
{
    if(!p || !storage || !out || capacity<p->image_size || base>UINT64_MAX-p->image_size)return WCON_PE_RANGE;
    if(p->machine!=WCON_PE_ARM64EC)return WCON_PE_ARCH;
    const unsigned char *image=storage;
    uint32_t cfg=p->directories[10][0],size=p->directories[10][1];
    if(size<208 || !fits(p->image_size,cfg,size) || read32(image+cfg)<208)return WCON_PE_FORMAT;
    uint64_t pointer=read64(image+cfg+200);
    if(pointer<base || !fits(p->image_size,(size_t)(pointer-base),80))return WCON_PE_RANGE;
    const unsigned char *meta=image+(size_t)(pointer-base);
    struct wcon_pe_ec_metadata m={read32(meta),read32(meta+4),read32(meta+8),read32(meta+16),read32(meta+52),read32(meta+44),read32(meta+76)};
    if(m.version!=1 && m.version!=2)return WCON_PE_FORMAT;
    if(m.code_map_count>p->image_size/8 || m.redirection_count>p->image_size/8 ||
       !fits(p->image_size,m.code_map,(size_t)m.code_map_count*8) ||
       !fits(p->image_size,m.redirections,(size_t)m.redirection_count*8) ||
       (m.auxiliary_iat && !fits(p->image_size,m.auxiliary_iat,8)) ||
       (m.auxiliary_iat_copy && !fits(p->image_size,m.auxiliary_iat_copy,8)))return WCON_PE_RANGE;
    if((m.code_map_count && !m.code_map) || (m.redirection_count && !m.redirections))return WCON_PE_FORMAT;
    uint32_t previous=0;
    for(uint32_t i=0;i<m.redirection_count;++i) {
        const unsigned char *entry=image+m.redirections+i*8;
        uint32_t source=read32(entry),destination=read32(entry+4);
        if(source>=p->image_size || destination>=p->image_size)return WCON_PE_RANGE;
        if(i && source<=previous)return WCON_PE_FORMAT;
        previous=source;
    }
    for(uint32_t i=0;i<m.code_map_count;++i) {
        const unsigned char *entry=image+m.code_map+i*8;
        uint32_t start=read32(entry),length=read32(entry+4);
        if((start&3)==3 || !length || !fits(p->image_size,start&~3u,length))return WCON_PE_RANGE;
    }
    *out=m;return WCON_PE_OK;
}

int wcon_pe_arm64ec_view(const struct wcon_pe *p,const void *storage,size_t capacity,
    uint64_t base,struct wcon_pe *out)
{
    if(!p || !p->file || !storage || !out || capacity<p->image_size)return WCON_PE_RANGE;
    if(p->machine!=WCON_PE_ARM64X || p->mapped_view)return WCON_PE_ARCH;
    struct wcon_pe view;int result=projected_layout(p,storage,&view);if(result)return result;
    struct wcon_pe_ec_metadata meta;
    result=wcon_pe_arm64ec_metadata(&view,storage,capacity,base,&meta);if(result)return result;
    *out=view;return WCON_PE_OK;
}

int wcon_pe_arm64ec_redirect(const struct wcon_pe *p,const void *storage,size_t capacity,
    uint64_t base,uint32_t source,uint32_t *out)
{
    if(!out || !p || source>=p->image_size)return WCON_PE_RANGE;
    struct wcon_pe_ec_metadata meta;
    int result=wcon_pe_arm64ec_metadata(p,storage,capacity,base,&meta);if(result)return result;
    const unsigned char *image=storage;
    uint32_t target=source;
    for(uint32_t i=0;i<meta.redirection_count;++i) {
        const unsigned char *entry=image+meta.redirections+i*8;
        if(read32(entry)==source){target=read32(entry+4);break;}
    }
    *out=target;return WCON_PE_OK;
}

int wcon_pe_arm64ec_bitmap(const struct wcon_pe_module *modules,size_t count,
    uint64_t limit,void *storage,size_t capacity,size_t *needed)
{
    if(!needed || (!modules && count) || !limit || (limit&4095) || count>SIZE_MAX/sizeof(*modules))return WCON_PE_RANGE;
    uint64_t bytes=((limit>>12)+7)/8;
    if(bytes>SIZE_MAX)return WCON_PE_RANGE;
    *needed=(size_t)bytes;
    if(storage && overlap(storage,(size_t)bytes,modules,count*sizeof(*modules)))return WCON_PE_OVERLAP;
    for(size_t i=0;i<count;++i) {
        const struct wcon_pe_module *m=modules+i;const struct wcon_pe *p=m->pe;
        if(!p || !m->image || m->capacity<p->image_size || (m->base&65535) ||
           m->base>limit || p->image_size>limit-m->base)return WCON_PE_RANGE;
        if(p->machine!=WCON_PE_ARM64EC && p->machine!=WCON_PE_AMD64 && p->machine!=WCON_PE_ARM64)return WCON_PE_ARCH;
        for(size_t j=0;j<i;++j) {
            const struct wcon_pe_module *n=modules+j;
            if(m->base<n->base+n->pe->image_size && n->base<m->base+p->image_size)return WCON_PE_OVERLAP;
        }
        if(storage && (overlap(storage,(size_t)bytes,m->image,p->image_size) ||
           overlap(storage,(size_t)bytes,p,sizeof(*p)) || overlap(storage,(size_t)bytes,p->file,p->file_size)))return WCON_PE_OVERLAP;
        if(p->machine==WCON_PE_ARM64EC) {
            struct wcon_pe_ec_metadata meta;
            int result=wcon_pe_arm64ec_metadata(p,m->image,m->capacity,m->base,&meta);if(result)return result;
        }
    }
    if(!storage || capacity<(size_t)bytes)return WCON_PE_CAPACITY;
    unsigned char *bitmap=storage;memset(bitmap,0,(size_t)bytes);
    for(size_t i=0;i<count;++i) {
        const struct wcon_pe_module *m=modules+i;const struct wcon_pe *p=m->pe;
        if(p->machine!=WCON_PE_ARM64EC)continue;
        /* The complete metadata was validated above. Inputs are immutable and
         * disjoint from the bitmap during this unpublished construction. */
        const unsigned char *cfg=m->image+p->directories[10][0];
        const unsigned char *meta=m->image+(size_t)(read64(cfg+200)-m->base);
        uint32_t map=read32(meta+4),ranges=read32(meta+8);
        for(uint32_t j=0;j<ranges;++j) {
            const unsigned char *entry=m->image+map+j*8;
            uint32_t start=read32(entry),length=read32(entry+4);
            if((start&3)!=1)continue;
            uint64_t first=(m->base+(start&~3u))>>12,last=(m->base+(start&~3u)+length-1)>>12;
            for(uint64_t page=first;page<=last;++page)bitmap[page>>3]|=(unsigned char)(1u<<(page&7));
        }
    }
    return WCON_PE_OK;
}
