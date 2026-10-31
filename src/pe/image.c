/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "image.h"
#include <string.h>
static uint16_t u16(const unsigned char *p) { return p[0] | (uint16_t)p[1]<<8; }
static uint32_t u32(const unsigned char *p) { return u16(p) | (uint32_t)u16(p+2)<<16; }
static uint64_t u64(const unsigned char *p) { return u32(p) | (uint64_t)u32(p+4)<<32; }
static void put64(unsigned char *p,uint64_t v) { for(unsigned i=0;i<8;++i) p[i]=(unsigned char)(v>>(i*8)); }
static int range(size_t total,size_t at,size_t size) { return at<=total && size<=total-at; }
static uint32_t extent(const unsigned char *s) { uint32_t a=u32(s+8),b=u32(s+16);return a>b?a:b; }
int wcon_pe_open(const void *bytes,size_t length,struct wcon_pe *out)
{
    const unsigned char *f=bytes;
    if(!f || !out || length<64 || u16(f)!=0x5a4d) return WCON_PE_FORMAT;
    size_t pe=u32(f+60);
    if(!range(length,pe,24) || u32(f+pe)!=0x4550) return WCON_PE_FORMAT;
    if(u16(f+pe+4)!=0xaa64) return WCON_PE_ARCH;
    unsigned count=u16(f+pe+6),optional=u16(f+pe+20);
    if(!count || count>96 || optional<240 || !range(length,pe+24,optional)) return WCON_PE_FORMAT;
    const unsigned char *o=f+pe+24;
    if(u16(o)!=0x20b || u32(o+108)!=16) return WCON_PE_FORMAT;
    uint32_t section_align=u32(o+32),file_align=u32(o+36);
    if(section_align<4096 || section_align>65536 || (section_align&(section_align-1)) || file_align<512 || file_align>65536 ||
       (file_align&(file_align-1)) || file_align>section_align) return WCON_PE_FORMAT;
    struct wcon_pe v={0};v.file=f;v.file_size=length;v.sections=count;
    v.preferred_base=u64(o+24);v.image_size=u32(o+56);v.headers_size=u32(o+60);v.entry=u32(o+16);
    size_t sections=pe+24+optional;
    if(sections>UINT32_MAX || !v.image_size || (v.image_size&(section_align-1)) ||
       !v.headers_size || v.headers_size%file_align || v.headers_size>v.image_size ||
       !range(length,0,v.headers_size) || !range(v.headers_size,sections,count*40) ||
       v.entry>=v.image_size || (v.preferred_base&65535) ||
       v.preferred_base>UINT64_MAX-v.image_size) return WCON_PE_RANGE;
    v.section_offset=(uint32_t)sections;
    int executable_entry=!v.entry;
    for(unsigned i=0;i<count;++i) {
        const unsigned char *s=f+sections+i*40;
        uint32_t va=u32(s+12),size=extent(s),raw=u32(s+20),raw_size=u32(s+16),flags=u32(s+36);
        if(!size || (va&(section_align-1)) || va<v.headers_size || !range(v.image_size,va,size) ||
           (raw_size && (raw%file_align || raw_size%file_align || raw<v.headers_size || !range(length,raw,raw_size))))
            return WCON_PE_RANGE;
        if((flags&0xa0000000U)==0xa0000000U) return WCON_PE_FORMAT; /* no writable executable sections */
        for(unsigned j=0;j<i;++j) {
            const unsigned char *t=f+sections+j*40;
            uint32_t other=u32(t+12),n=extent(t);
            /* Distinct sections must not share protection pages. */
            uint64_t end=((uint64_t)va+size+4095)&~UINT64_C(4095);
            uint64_t other_end=((uint64_t)other+n+4095)&~UINT64_C(4095);
            if(va<other_end && other<end) return WCON_PE_OVERLAP;
        }
        if(v.entry>=va && v.entry-va<size && (flags&0x20000000U)) executable_entry=1;
    }
    if(!executable_entry) return WCON_PE_FORMAT;
    for(unsigned i=0;i<16;++i) {
        uint32_t at=u32(o+112+i*8),size=u32(o+116+i*8);
        if((!at)!=(!size)) return WCON_PE_FORMAT;
        /* Security directory addresses file bytes, every other directory RVAs. */
        if(size && !range(i==4?length:v.image_size,at,size)) return WCON_PE_RANGE;
        v.directories[i][0]=at;v.directories[i][1]=size;
    }
    *out=v;return WCON_PE_OK;
}
int wcon_pe_materialize(const struct wcon_pe *p,void *storage,size_t capacity,uint64_t base)
{
    if(!p || !storage || capacity<p->image_size || (base&65535) || base>UINT64_MAX-p->image_size)
        return WCON_PE_RANGE;
    unsigned char *image=storage;
    memset(image,0,p->image_size);memcpy(image,p->file,p->headers_size);
    for(unsigned i=0;i<p->sections;++i) {
        const unsigned char *s=p->file+p->section_offset+i*40;
        if(u32(s+16)) memcpy(image+u32(s+12),p->file+u32(s+20),u32(s+16));
    }
    if(base==p->preferred_base) return WCON_PE_OK;
    uint32_t at=p->directories[5][0],size=p->directories[5][1];
    if(!size) return WCON_PE_RELOCATION;
    uint64_t delta=base-p->preferred_base;
    /* Read relocation metadata from an immutable snapshot so relocations cannot
     * overwrite later fixups. The caller's file view supplies each directory
     * byte through its owning section, not through the mutable image. */
    const unsigned char *reloc=NULL;
    for(unsigned i=0;i<p->sections;++i) {
        const unsigned char *s=p->file+p->section_offset+i*40;
        uint32_t va=u32(s+12),raw=u32(s+16);
        if(at>=va && range(raw,at-va,size)) { reloc=p->file+u32(s+20)+(at-va);break; }
    }
    if(!reloc) return WCON_PE_RELOCATION;
    for(size_t pos=0;pos<size;) {
        if(!range(size,pos,8)) return WCON_PE_RELOCATION;
        uint32_t page=u32(reloc+pos),block=u32(reloc+pos+4);
        if((page&4095) || block<8 || (block&1) || !range(size,pos,block)) return WCON_PE_RELOCATION;
        for(size_t j=8;j<block;j+=2) {
            uint16_t item=u16(reloc+pos+j);unsigned type=item>>12;
            if(!type) continue;
            uint64_t target=(uint64_t)page+(item&4095);
            if(type!=10 || target>SIZE_MAX || !range(p->image_size,(size_t)target,8)) return WCON_PE_RELOCATION;
            put64(image+(size_t)target,u64(image+(size_t)target)+delta);
        }
        pos+=block;
    }
    return WCON_PE_OK;
}

int wcon_pe_find_export(const struct wcon_pe *p,const void *storage,size_t capacity,
    const char *name,struct wcon_pe_export *result)
{
    if(!p || !storage || !name || !result || capacity<p->image_size) return WCON_PE_RANGE;
    const unsigned char *image=storage;
    uint32_t at=p->directories[0][0],size=p->directories[0][1];
    if(!size) return WCON_PE_NOT_FOUND;
    if(size<40 || !range(p->image_size,at,size)) return WCON_PE_FORMAT;
    const unsigned char *e=image+at;
    uint32_t functions=u32(e+20),names=u32(e+24),addresses=u32(e+28),strings=u32(e+32),ordinals=u32(e+36);
    if(functions>p->image_size/4 || names>p->image_size/4 ||
       !range(p->image_size,addresses,(size_t)functions*4) ||
       !range(p->image_size,strings,(size_t)names*4) || !range(p->image_size,ordinals,(size_t)names*2)) return WCON_PE_RANGE;
    for(uint32_t i=0;i<names;++i) {
        uint32_t str=u32(image+strings+i*4);
        if(str>=p->image_size || !memchr(image+str,0,p->image_size-str)) return WCON_PE_FORMAT;
        if(strcmp((const char *)image+str,name)) continue;
        uint16_t ordinal=u16(image+ordinals+i*2);
        if(ordinal>=functions) return WCON_PE_FORMAT;
        uint32_t target=u32(image+addresses+ordinal*4);
        if(!target) return WCON_PE_NOT_FOUND;
        if(target>=p->image_size) return WCON_PE_RANGE;
        struct wcon_pe_export found={target,NULL};
        if(target>=at && target-at<size) {
            if(!memchr(image+target,0,size-(target-at))) return WCON_PE_FORMAT;
            found.forwarder=(const char *)image+target;
        }
        *result=found;return WCON_PE_OK;
    }
    return WCON_PE_NOT_FOUND;
}
