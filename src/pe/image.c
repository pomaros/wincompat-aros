/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "image.h"
#include <string.h>
static uint16_t u16(const unsigned char *p) { return p[0] | (uint16_t)p[1]<<8; }
static uint32_t u32(const unsigned char *p) { return u16(p) | (uint32_t)u16(p+2)<<16; }
static uint64_t u64(const unsigned char *p) { return u32(p) | (uint64_t)u32(p+4)<<32; }
static void put32(unsigned char *p,uint32_t v) { for(unsigned i=0;i<4;++i) p[i]=(unsigned char)(v>>(i*8)); }
static void put64(unsigned char *p,uint64_t v) { for(unsigned i=0;i<8;++i) p[i]=(unsigned char)(v>>(i*8)); }
static int range(size_t total,size_t at,size_t size) { return at<=total && size<=total-at; }
static uint32_t extent(const unsigned char *s) { uint32_t a=u32(s+8),b=u32(s+16);return a>b?a:b; }
int wcon_pe_open_machine(const void *bytes,size_t length,uint16_t machine,struct wcon_pe *out)
{
    const unsigned char *f=bytes;
    if(!f || !out || length<64 || u16(f)!=0x5a4d) return WCON_PE_FORMAT;
    size_t pe=u32(f+60);
    if(!range(length,pe,24) || u32(f+pe)!=0x4550) return WCON_PE_FORMAT;
    uint16_t raw_machine=u16(f+pe+4);
    if(machine!=WCON_PE_I386 && machine!=WCON_PE_ARM64 && machine!=WCON_PE_AMD64 && machine!=WCON_PE_ARM64EC && machine!=WCON_PE_ARM64X)return WCON_PE_ARCH;
    if(raw_machine!=WCON_PE_I386 && raw_machine!=WCON_PE_ARM64 && raw_machine!=WCON_PE_AMD64 && raw_machine!=WCON_PE_ARM64EC && raw_machine!=WCON_PE_ARM64X)return WCON_PE_ARCH;
    int pe32=raw_machine==WCON_PE_I386;
    unsigned count=u16(f+pe+6),optional=u16(f+pe+20);
    if(!count || count>96 || optional<(pe32?224:240) || !range(length,pe+24,optional)) return WCON_PE_FORMAT;
    const unsigned char *o=f+pe+24;
    if(u16(o)!=(pe32?0x10b:0x20b) || u32(o+(pe32?92:108))!=16) return WCON_PE_FORMAT;
    uint32_t section_align=u32(o+32),file_align=u32(o+36);
    if(section_align<4096 || section_align>65536 || (section_align&(section_align-1)) || file_align<512 || file_align>65536 ||
       (file_align&(file_align-1)) || file_align>section_align) return WCON_PE_FORMAT;
    struct wcon_pe v={0};v.file=f;v.file_size=length;v.sections=count;v.machine=machine;
    v.preferred_base=pe32?u32(o+28):u64(o+24);v.image_size=u32(o+56);v.headers_size=u32(o+60);v.entry=u32(o+16);
    size_t sections=pe+24+optional;
    if(sections>UINT32_MAX || !v.image_size || (v.image_size&(section_align-1)) ||
       !v.headers_size || v.headers_size%file_align || v.headers_size>v.image_size ||
       !range(length,0,v.headers_size) || !range(v.headers_size,sections,count*40) ||
       v.entry>=v.image_size || (v.preferred_base&65535) ||
       v.preferred_base>UINT64_MAX-v.image_size ||
       (pe32 && v.preferred_base+v.image_size>UINT64_C(0x100000000))) return WCON_PE_RANGE;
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
        unsigned directory=pe32?96:112;
        uint32_t at=u32(o+directory+i*8),size=u32(o+directory+4+i*8);
        if((!at)!=(!size)) return WCON_PE_FORMAT;
        /* Security directory addresses file bytes, every other directory RVAs. */
        if(size && !range(i==4?length:v.image_size,at,size)) return WCON_PE_RANGE;
        v.directories[i][0]=at;v.directories[i][1]=size;
    }
    /* On-disk ARM64X commonly says ARM64; ARM64EC commonly says AMD64.
     * Classify from CHPE metadata, not an inspector's normalized machine label. */
    uint64_t chpe=0;
    if(!pe32 && v.directories[10][1]>=208) {
        const unsigned char *cfg=NULL;uint32_t rva=v.directories[10][0];
        if(range(v.headers_size,rva,208))cfg=f+rva;
        for(unsigned i=0;!cfg && i<count;++i) {
            const unsigned char *s=f+sections+i*40;uint32_t va=u32(s+12);
            if(rva>=va && range(u32(s+16),rva-va,208))cfg=f+u32(s+20)+(rva-va);
        }
        if(!cfg)return WCON_PE_RANGE;
        if(u32(cfg)>=208)chpe=u64(cfg+200);
        if(chpe && (chpe<v.preferred_base || !range(v.image_size,(size_t)(chpe-v.preferred_base),4)))return WCON_PE_RANGE;
    }
    uint16_t classified=raw_machine;
    if(chpe && raw_machine==WCON_PE_ARM64)classified=WCON_PE_ARM64X;
    if(chpe && raw_machine==WCON_PE_AMD64)classified=WCON_PE_ARM64EC;
    if((classified==WCON_PE_ARM64X || classified==WCON_PE_ARM64EC) && !chpe)return WCON_PE_FORMAT;
    if(classified!=machine)return WCON_PE_ARCH;
    *out=v;return WCON_PE_OK;
}
int wcon_pe_open(const void *bytes,size_t length,struct wcon_pe *out)
{
    return wcon_pe_open_machine(bytes,length,WCON_PE_ARM64,out);
}
int wcon_pe_copy_image(const struct wcon_pe *p,void *storage,size_t capacity)
{
    if(!p || !storage || capacity<p->image_size)return WCON_PE_RANGE;
    if(p->mapped_view)return WCON_PE_ARCH;
    unsigned char *image=storage;
    memset(image,0,p->image_size);memcpy(image,p->file,p->headers_size);
    for(unsigned i=0;i<p->sections;++i) {
        const unsigned char *s=p->file+p->section_offset+i*40;
        if(u32(s+16)) memcpy(image+u32(s+12),p->file+u32(s+20),u32(s+16));
    }
    return WCON_PE_OK;
}
int wcon_pe_materialize(const struct wcon_pe *p,void *storage,size_t capacity,uint64_t base)
{
    if(!p || !storage || capacity<p->image_size || (base&65535) || base>UINT64_MAX-p->image_size)
        return WCON_PE_RANGE;
    if(p->machine==WCON_PE_I386 && (base>=UINT64_C(0x100000000) ||
       base+p->image_size>UINT64_C(0x100000000)))return WCON_PE_RANGE;
    if(p->machine==WCON_PE_ARM64X)return WCON_PE_ARCH; /* dynamic view selection is explicit */
    int result=wcon_pe_copy_image(p,storage,capacity);if(result)return result;
    unsigned char *image=storage;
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
            unsigned width=p->machine==WCON_PE_I386?4:8;
            if(type!=(width==4?3:10) || target>SIZE_MAX || !range(p->image_size,(size_t)target,width)) return WCON_PE_RELOCATION;
            if(width==4)put32(image+(size_t)target,u32(image+(size_t)target)+(uint32_t)delta);
            else put64(image+(size_t)target,u64(image+(size_t)target)+delta);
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

int wcon_pe_find_ordinal(const struct wcon_pe *p,const void *storage,size_t capacity,
    uint32_t ordinal,struct wcon_pe_export *result)
{
    if(!p || !storage || !result || capacity<p->image_size) return WCON_PE_RANGE;
    const unsigned char *image=storage;
    uint32_t at=p->directories[0][0],size=p->directories[0][1];
    if(!size) return WCON_PE_NOT_FOUND;
    if(size<40 || !range(p->image_size,at,size)) return WCON_PE_FORMAT;
    uint32_t first=u32(image+at+16),count=u32(image+at+20),table=u32(image+at+28);
    if(ordinal<first || ordinal-first>=count) return WCON_PE_NOT_FOUND;
    if(count>p->image_size/4 || !range(p->image_size,table,(size_t)count*4)) return WCON_PE_RANGE;
    uint32_t target=u32(image+table+(ordinal-first)*4);
    if(!target) return WCON_PE_NOT_FOUND;
    if(target>=p->image_size) return WCON_PE_RANGE;
    struct wcon_pe_export found={target,NULL};
    if(target>=at && target-at<size) {
        if(!memchr(image+target,0,size-(target-at))) return WCON_PE_FORMAT;
        found.forwarder=(const char *)image+target;
    }
    *result=found;return WCON_PE_OK;
}
static unsigned lower(unsigned c) { return c>='A' && c<='Z' ? c+('a'-'A') : c; }
static size_t module_length(const char *name)
{
    size_t n=strlen(name);
    if(n>=4 && name[n-4]=='.' && lower((unsigned char)name[n-3])=='d' &&
       lower((unsigned char)name[n-2])=='l' && lower((unsigned char)name[n-1])=='l') n-=4;
    return n;
}
static int module_equal(const char *a,const char *b)
{
    size_t n=module_length(a);
    if(n!=module_length(b)) return 0;
    for(size_t i=0;i<n;++i) if(lower((unsigned char)a[i])!=lower((unsigned char)b[i])) return 0;
    return 1;
}
static int resolve_export(const struct wcon_pe_module *modules,size_t count,
    const char *dll,const char *name,uint32_t ordinal,unsigned depth,uint64_t *address)
{
    if(depth>=32) return WCON_PE_FORMAT;
    const struct wcon_pe_module *m=NULL;
    for(size_t i=0;i<count;++i) if(module_equal(modules[i].name,dll)) { m=&modules[i];break; }
    if(!m) return WCON_PE_NOT_FOUND;
    struct wcon_pe_export symbol;
    int rc=name ? wcon_pe_find_export(m->pe,m->image,m->capacity,name,&symbol) :
        wcon_pe_find_ordinal(m->pe,m->image,m->capacity,ordinal,&symbol);
    if(rc) return rc;
    if(!symbol.forwarder) { *address=m->base+symbol.rva;return WCON_PE_OK; }
    const char *dot=strrchr(symbol.forwarder,'.');
    char target[256];
    if(!dot || dot==symbol.forwarder || (size_t)(dot-symbol.forwarder)>=sizeof(target) || !dot[1]) return WCON_PE_FORMAT;
    memcpy(target,symbol.forwarder,(size_t)(dot-symbol.forwarder));target[dot-symbol.forwarder]=0;
    name=dot+1;ordinal=0;
    if(*name=='#') {
        const char *n=++name;
        if(!*n) return WCON_PE_FORMAT;
        while(*n) { if(*n<'0' || *n>'9' || ordinal>(UINT32_MAX-(unsigned)(*n-'0'))/10) return WCON_PE_FORMAT;
            ordinal=ordinal*10+(unsigned)(*n++-'0'); }
        name=NULL;
    }
    return resolve_export(modules,count,target,name,ordinal,depth+1,address);
}
int wcon_pe_bind_imports(const struct wcon_pe_module *modules,size_t count,
    struct wcon_pe_fixup *scratch,size_t capacity,size_t *used)
{
    if(!modules || !count || !scratch || !used) return WCON_PE_RANGE;
    for(size_t i=0;i<count;++i) {
        const struct wcon_pe_module *m=&modules[i];
        if(!m->name || !*m->name || !m->pe || !m->image || m->capacity<m->pe->image_size ||
           (m->base&65535) || m->base>UINT64_MAX-m->pe->image_size) return WCON_PE_RANGE;
        if(m->pe->machine==WCON_PE_I386 && (m->base>=UINT64_C(0x100000000) ||
           m->base+m->pe->image_size>UINT64_C(0x100000000)))return WCON_PE_RANGE;
        for(size_t j=0;j<i;++j) {
            const struct wcon_pe_module *n=&modules[j];
            if(module_equal(m->name,n->name) ||
               (m->base<n->base+n->pe->image_size && n->base<m->base+m->pe->image_size)) return WCON_PE_OVERLAP;
        }
    }
    size_t planned=0;
    for(size_t i=0;i<count;++i) {
        const struct wcon_pe_module *m=&modules[i];const unsigned char *image=m->image;
        unsigned width=m->pe->machine==WCON_PE_I386?4:8;
        uint64_t ordinal_flag=width==4?UINT64_C(0x80000000):UINT64_C(0x8000000000000000);
        uint32_t start=m->pe->directories[1][0],size=m->pe->directories[1][1];
        if(!size) continue;
        int terminated=0;
        for(size_t pos=0;range(size,pos,20);pos+=20) {
            const unsigned char *d=image+start+pos;
            uint32_t lookup=u32(d),name=u32(d+12),iat=u32(d+16);
            if(!lookup && !u32(d+4) && !u32(d+8) && !name && !iat) { terminated=1;break; }
            if(!name || name>=m->pe->image_size || !memchr(image+name,0,m->pe->image_size-name) || !iat) return WCON_PE_FORMAT;
            if(!lookup) lookup=iat;
            for(size_t j=0;;++j) {
                size_t at=(size_t)lookup+j*width,slot=(size_t)iat+j*width;
                if(!range(m->pe->image_size,at,width) || !range(m->pe->image_size,slot,width)) return WCON_PE_RANGE;
                uint64_t thunk=width==4?u32(image+at):u64(image+at),value;
                if(!thunk) break;
                uint32_t directory=m->pe->directories[12][0],extent=m->pe->directories[12][1];
                if(slot<directory || !range(extent,slot-directory,width)) return WCON_PE_RANGE;
                if(slot<(uint64_t)start+size && start<slot+width) return WCON_PE_OVERLAP;
                int rc;
                if(thunk&ordinal_flag) {
                    if(thunk&~(ordinal_flag|UINT64_C(0xffff))) return WCON_PE_FORMAT;
                    rc=resolve_export(modules,count,(const char *)image+name,NULL,(uint32_t)(thunk&65535),0,&value);
                } else {
                    if(thunk>UINT32_MAX || !range(m->pe->image_size,(size_t)thunk,3) ||
                       !memchr(image+(size_t)thunk+2,0,m->pe->image_size-(size_t)thunk-2)) return WCON_PE_FORMAT;
                    rc=resolve_export(modules,count,(const char *)image+name,(const char *)image+(size_t)thunk+2,0,0,&value);
                }
                if(rc) return rc;
                if(width==4 && value>UINT32_MAX)return WCON_PE_RANGE;
                if(planned==capacity) return WCON_PE_CAPACITY;
                for(size_t k=0;k<planned;++k)
                    if(scratch[k].module==i && slot<(uint64_t)scratch[k].rva+width && scratch[k].rva<slot+width) return WCON_PE_OVERLAP;
                scratch[planned++]=(struct wcon_pe_fixup){i,(uint32_t)slot,value};
            }
        }
        if(!terminated) return WCON_PE_FORMAT;
    }
    for(size_t i=0;i<planned;++i) {
        const struct wcon_pe_module *m=&modules[scratch[i].module];
        if(m->pe->machine==WCON_PE_I386)put32(m->image+scratch[i].rva,(uint32_t)scratch[i].value);
        else put64(m->image+scratch[i].rva,scratch[i].value);
    }
    *used=planned;return WCON_PE_OK;
}
