/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "text.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static void put32(unsigned char *p,unsigned n)
{p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n;}
static size_t fixture(unsigned char *p,const char *id,const void *text,size_t length)
{
    size_t bytes=20+length+(length&1);memcpy(p,"FORM",4);put32(p+4,(unsigned)(bytes-8));
    memcpy(p+8,"FTXT",4);memcpy(p+12,id,4);put32(p+16,(unsigned)length);
    if(length)memcpy(p+20,text,length);if(length&1)p[20+length]=0;return bytes;
}
int main(void)
{
    /* Independent UTF16LE, UTF8 and legacy fixtures, including surrogate pair. */
    const unsigned char windows[]={65,0,0xe9,0,0xac,0x20,0x3d,0xd8,0,0xde,13,0,10,0,0,0};
    const unsigned char utf8[]={65,0xc3,0xa9,0xe2,0x82,0xac,0xf0,0x9f,0x98,0x80,10};
    const unsigned char legacy[]={65,0xe9,'?','?',10};
    unsigned char encoded[256],decoded[256],other[256],short_buffer[256];size_t required,lost,bytes;
    memset(encoded,0x55,sizeof(encoded));
    assert(pc_text_export(windows,sizeof(windows),encoded,1,&required,&lost)==PC_TEXT_SMALL);
    assert(lost==2 && encoded[0]==0x55);
    assert(pc_text_export(windows,sizeof(windows),encoded,sizeof(encoded),&required,&lost)==PC_TEXT_OK);
    assert(required==46 && !memcmp(encoded+20,legacy,sizeof(legacy)) && encoded[25]==0);
    assert(!memcmp(encoded+26,"UTF8",4) && !memcmp(encoded+34,utf8,sizeof(utf8)) && encoded[45]==0);
    assert(pc_text_import(encoded,required,decoded,sizeof(decoded),&bytes)==PC_TEXT_OK);
    assert(bytes==sizeof(windows) && !memcmp(decoded,windows,bytes));
    memset(short_buffer,0x55,sizeof(short_buffer));
    assert(pc_text_import(encoded,required,short_buffer,1,&bytes)==PC_TEXT_SMALL);
    for(size_t i=0;i<sizeof(short_buffer);i++)assert(short_buffer[i]==0x55);
    size_t size=fixture(other,"CHRS","\xe9\n",2);
    const unsigned char native_expected[]={0xe9,0,13,0,10,0,0,0};
    assert(pc_text_import(other,size,decoded,sizeof(decoded),&bytes)==PC_TEXT_OK);
    assert(bytes==sizeof(native_expected) && !memcmp(decoded,native_expected,bytes));
    /* Chunk order must not pick legacy CHRS when Unicode occurs first. */
    size_t first=fixture(other,"UTF8",utf8,sizeof(utf8));
    memcpy(other+first,"CHRS",4);put32(other+first+4,1);other[first+8]='Z';other[first+9]=0;put32(other+4,(unsigned)(first+2));
    assert(pc_text_import(other,first+10,decoded,sizeof(decoded),&bytes)==PC_TEXT_OK);
    assert(bytes==sizeof(windows) && !memcmp(decoded,windows,bytes));
    memcpy(other,windows,sizeof(windows));
    assert(pc_text_export(other,sizeof(windows),other,sizeof(other),&bytes,&lost)==PC_TEXT_INVALID);
    assert(!memcmp(other,windows,sizeof(windows)));
    memcpy(other,encoded,required);
    assert(pc_text_import(other,required,other,sizeof(other),&bytes)==PC_TEXT_INVALID);
    assert(!memcmp(other,encoded,required));
    /* Standard CSET0 is Latin1; unknown declarations cannot silently decode. */
    size=fixture(other,"CSET",(unsigned char[32]){0},32);
    memcpy(other+size,"CHRS",4);put32(other+size+4,1);other[size+8]=0xe9;other[size+9]=0;
    put32(other+4,(unsigned)(size+2));
    assert(pc_text_import(other,size+10,decoded,sizeof(decoded),&bytes)==PC_TEXT_OK);
    assert(bytes==4 && decoded[0]==0xe9 && !decoded[1] && !decoded[2] && !decoded[3]);
    other[23]=1;
    assert(pc_text_import(other,size+10,decoded,sizeof(decoded),&bytes)==PC_TEXT_UNSUPPORTED);
    size=fixture(other,"UTF8",NULL,0);
    assert(pc_text_import(other,size,decoded,sizeof(decoded),&bytes)==PC_TEXT_OK && bytes==2 && !decoded[0] && !decoded[1]);
    memcpy(other,"FORM",4);put32(other+4,4);memcpy(other+8,"FTXT",4);
    assert(pc_text_import(other,12,decoded,sizeof(decoded),&bytes)==PC_TEXT_OK && bytes==2);
    size=fixture(other,"CHRS","A\r",2);
    memcpy(other+size,"CHRS",4);put32(other+size+4,2);other[size+8]=10;other[size+9]='B';
    put32(other+4,(unsigned)(size+2));
    const unsigned char split_expected[]={65,0,13,0,10,0,66,0,0,0};
    assert(pc_text_import(other,size+10,decoded,sizeof(decoded),&bytes)==PC_TEXT_OK);
    assert(bytes==sizeof(split_expected) && !memcmp(decoded,split_expected,bytes));
    /* Truncated structures and invalid encodings never publish partial text. */
    const unsigned char bad_utf8[][4]={{0xc0,0x80,0,0},{0xed,0xa0,0x80,0},{0xf4,0x90,0x80,0x80},{0xe2,0x82,0,0}};
    const size_t bad_lengths[]={2,3,4,2};
    for(unsigned i=0;i<4;i++) {
        size=fixture(other,"UTF8",bad_utf8[i],bad_lengths[i]);memset(decoded,0x55,sizeof(decoded));
        assert(pc_text_import(other,size,decoded,sizeof(decoded),&bytes)==PC_TEXT_INVALID);
        for(size_t j=0;j<sizeof(decoded);j++)assert(decoded[j]==0x55);
    }
    for(size_t i=0;i<required;i++)assert(pc_text_import(encoded,i,decoded,sizeof(decoded),&bytes)==PC_TEXT_INVALID);
    const unsigned char bad_surrogate[]={65,0,0,0xd8,0,0};
    memset(other,0x55,sizeof(other));assert(pc_text_export(bad_surrogate,sizeof(bad_surrogate),other,sizeof(other),&bytes,&lost)==PC_TEXT_INVALID);
    for(size_t i=0;i<sizeof(other);i++)assert(other[i]==0x55);
    size=fixture(other,"CHRS","\x1b[31m",5);assert(pc_text_import(other,size,decoded,sizeof(decoded),&bytes)==PC_TEXT_UNSUPPORTED);
    /* Deterministic malformed payload corpus under ASan/UBSan. */
    unsigned random=0x652346u;
    for(unsigned i=0;i<20000;i++) {
        unsigned char payload[64];random=random*1664525u+1013904223u;size_t length=random%65;
        for(size_t j=0;j<length;j++){random=random*1664525u+1013904223u;payload[j]=random>>24;}
        size=fixture(other,(i&1)?"UTF8":"CHRS",payload,length);memset(decoded,0x55,sizeof(decoded));
        int result=pc_text_import(other,size,decoded,sizeof(decoded),&bytes);
        if(result!=PC_TEXT_OK)for(size_t j=0;j<sizeof(decoded);j++)assert(decoded[j]==0x55);
        else {
            size_t needed,subs;assert(pc_text_export(decoded,bytes,short_buffer,sizeof(short_buffer),&needed,&subs)==PC_TEXT_OK);
        }
        if(i%3==0){put32(other+16,0xffffffffu);assert(pc_text_import(other,size,decoded,sizeof(decoded),&bytes)==PC_TEXT_INVALID);}
    }
    puts("PASS clipboard text unicode=1 legacy=1 newline=1 order=1 malformed=1 corpus=20000");
    return 0;
}
