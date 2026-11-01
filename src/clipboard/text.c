/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "text.h"
#include <string.h>
#include <limits.h>
static int overlaps(const void *a,size_t an,const void *b,size_t bn)
{
    uintptr_t aa=(uintptr_t)a,bb=(uintptr_t)b;
    return aa<=bb?bb-aa<an:aa-bb<bn;
}
static uint32_t be32(const unsigned char *p)
{return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static void put_be32(unsigned char *p,uint32_t n)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(n>>(24-8*i));}
static uint32_t le16(const unsigned char *p){return p[0]|((uint32_t)p[1]<<8);}
static int plain(uint32_t cp)
{return cp==9 || cp==10 || cp==13 || (cp>=32 && (cp<127 || cp>=160));}
static int next16(const unsigned char *p,size_t end,size_t *at,uint32_t *cp)
{
    uint32_t n=le16(p+*at);*at+=2;
    if(n>=0xd800 && n<=0xdbff) {
        if(end-*at<2)return PC_TEXT_INVALID;
        uint32_t low=le16(p+*at);*at+=2;
        if(low<0xdc00 || low>0xdfff)return PC_TEXT_INVALID;
        n=0x10000+((n-0xd800)<<10)+(low-0xdc00);
    } else if(n>=0xdc00 && n<=0xdfff)return PC_TEXT_INVALID;
    if(!n)return PC_TEXT_INVALID;
    if(!plain(n))return PC_TEXT_UNSUPPORTED;
    if(n==13) {
        if(end-*at>=2 && le16(p+*at)==10)*at+=2;
        n=10;
    }
    *cp=n;return PC_TEXT_OK;
}
static unsigned utf8_size(uint32_t n)
{return n<0x80?1:n<0x800?2:n<0x10000?3:4;}
static unsigned put_utf8(unsigned char *p,uint32_t n)
{
    unsigned count=utf8_size(n);
    if(count==1)p[0]=(unsigned char)n;
    else {
        for(unsigned i=count-1;i;i--){p[i]=(unsigned char)(0x80|(n&63));n>>=6;}
        p[0]=(unsigned char)((count==2?0xc0:count==3?0xe0:0xf0)|n);
    }
    return count;
}
int pc_text_export(const void *input,size_t bytes,void *output,size_t capacity,size_t *required,size_t *substitutions)
{
    const unsigned char *src=input;unsigned char *dst=output;
    size_t at=0,legacy=0,utf8=0,lost=0;uint32_t cp;int result;
    if(!required || !substitutions)return PC_TEXT_INVALID;
    *required=*substitutions=0;
    if(!src || bytes<2 || (bytes&1) || le16(src+bytes-2))return PC_TEXT_INVALID;
    while(at<bytes-2) {
        result=next16(src,bytes-2,&at,&cp);if(result)return result;
        if(utf8>UINT32_MAX-utf8_size(cp) || legacy==UINT32_MAX)return PC_TEXT_INVALID;
        legacy++;utf8+=utf8_size(cp);if(cp>255)lost++;
    }
    /* Both chunk sizes and total FORM size must fit the IFF 32-bit lengths. */
    uint64_t total=12ull+8+legacy+(legacy&1)+8+utf8+(utf8&1);
    if(total>SIZE_MAX || total-8>UINT32_MAX)return PC_TEXT_INVALID;
    *required=(size_t)total;*substitutions=lost;
    if(capacity<total)return PC_TEXT_SMALL;
    if(!dst || overlaps(src,bytes,dst,(size_t)total))return PC_TEXT_INVALID;
    memcpy(dst,"FORM",4);put_be32(dst+4,(uint32_t)(total-8));memcpy(dst+8,"FTXTCHRS",8);
    put_be32(dst+16,(uint32_t)legacy);
    size_t utf8_header=20+legacy+(legacy&1),li=20,ui=utf8_header+8;
    if(legacy&1)dst[20+legacy]=0;
    memcpy(dst+utf8_header,"UTF8",4);put_be32(dst+utf8_header+4,(uint32_t)utf8);
    at=0;
    while(at<bytes-2) {
        /* The immutable input was completely validated by the first pass. */
        result=next16(src,bytes-2,&at,&cp);if(result)return result;
        dst[li++]=(unsigned char)(cp<=255?cp:'?');ui+=put_utf8(dst+ui,cp);
    }
    if(utf8&1)dst[ui]=0;
    return PC_TEXT_OK;
}
static int next8(const unsigned char *src,size_t end,size_t *at,uint32_t *cp)
{
    uint32_t n=src[(*at)++],minimum;unsigned count;
    if(n<0x80){*cp=n;return PC_TEXT_OK;}
    if(n>=0xc2 && n<=0xdf){count=1;minimum=0x80;n&=31;}
    else if(n>=0xe0 && n<=0xef){count=2;minimum=0x800;n&=15;}
    else if(n>=0xf0 && n<=0xf4){count=3;minimum=0x10000;n&=7;}
    else return PC_TEXT_INVALID;
    if(end-*at<count)return PC_TEXT_INVALID;
    while(count--){unsigned c=src[(*at)++];if((c&0xc0)!=0x80)return PC_TEXT_INVALID;n=(n<<6)|(c&63);}
    if(n<minimum || n>0x10ffff || (n>=0xd800 && n<=0xdfff))return PC_TEXT_INVALID;
    *cp=n;return PC_TEXT_OK;
}
static void put16(unsigned char *dst,size_t at,uint32_t cp)
{dst[at]=(unsigned char)cp;dst[at+1]=(unsigned char)(cp>>8);}
static int emit(unsigned char *dst,size_t *count,uint32_t cp)
{
    size_t added=cp>0xffff?4:2;
    if(*count>SIZE_MAX-added)return PC_TEXT_INVALID;
    if(dst) {
        if(cp>0xffff){cp-=0x10000;put16(dst,*count,0xd800+(cp>>10));put16(dst,*count+2,0xdc00+(cp&1023));}
        else put16(dst,*count,cp);
    }
    *count+=added;return PC_TEXT_OK;
}
static int decode(const unsigned char *src,size_t bytes,int unicode,unsigned char *dst,size_t *required)
{
    size_t count=0,chunk=12;int previous_cr=0;
    while(chunk<bytes) {
        size_t length=be32(src+chunk+4),at=chunk+8,end=at+length;
        int selected=!memcmp(src+chunk,unicode?"UTF8":"CHRS",4);
        if(selected)while(at<end) {
            uint32_t cp;int result;
            if(unicode){result=next8(src,end,&at,&cp);if(result)return result;}
            else cp=src[at++];
            if(!cp)return PC_TEXT_INVALID;
            if(!plain(cp))return PC_TEXT_UNSUPPORTED;
            if(cp==10 && previous_cr){previous_cr=0;continue;}
            previous_cr=cp==13;
            if(cp==10 || cp==13) {
                if((result=emit(dst,&count,13)))return result;
                cp=10;
            }
            if((result=emit(dst,&count,cp)))return result;
        }
        chunk=end+(length&1);
    }
    int result=emit(dst,&count,0);if(result)return result;
    *required=count;return PC_TEXT_OK;
}
int pc_text_import(const void *input,size_t bytes,void *output,size_t capacity,size_t *required)
{
    const unsigned char *src=input;int unicode=0,other_charset=0;
    size_t chunk=12;int result;
    if(!required)return PC_TEXT_INVALID;
    *required=0;
    if(!src || bytes<12 || memcmp(src,"FORM",4) || memcmp(src+8,"FTXT",4) || be32(src+4)!=(uint64_t)bytes-8)return PC_TEXT_INVALID;
    while(chunk<bytes) {
        if(bytes-chunk<8)return PC_TEXT_INVALID;
        size_t length=be32(src+chunk+4);
        if(length>bytes-chunk-8 || (length&1)>bytes-chunk-8-length)return PC_TEXT_INVALID;
        if(!memcmp(src+chunk,"UTF8",4))unicode=1;
        if(!memcmp(src+chunk,"CSET",4)) {
            if(length!=32)return PC_TEXT_INVALID;
            if(be32(src+chunk+8))other_charset=1;
        }
        chunk+=8+length+(length&1);
    }
    if(!unicode && other_charset)return PC_TEXT_UNSUPPORTED;
    result=decode(src,bytes,unicode,NULL,required);if(result){*required=0;return result;}
    if(capacity<*required)return PC_TEXT_SMALL;
    if(!output || overlaps(src,bytes,output,*required))return PC_TEXT_INVALID;
    return decode(src,bytes,unicode,output,required);
}
