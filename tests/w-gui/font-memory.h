/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Real GDI/FreeType font metrics and grayscale glyphs, not native presentation.
 */
extern const BYTE FontProbeData[],FontProbeDataEnd[];
static char *font_decimal(char *out,unsigned value)
{
    char digits[10];unsigned n=0;
    do{digits[n++]='0'+value%10;value/=10;}while(value);
    while(n)*out++=digits[--n];return out;
}
static void font_memory_checks(void)
{
    HMODULE gdi=LoadLibraryW(L"gdi32.dll");if(!gdi)fail(479);
#define FONT_API(name) __typeof__(name) *p##name=(void *)GetProcAddress(gdi,#name);if(!p##name)fail(480)
    FONT_API(AddFontMemResourceEx);FONT_API(RemoveFontMemResourceEx);
    FONT_API(CreateCompatibleDC);FONT_API(DeleteDC);FONT_API(CreateFontW);
    FONT_API(SelectObject);FONT_API(DeleteObject);FONT_API(GetTextMetricsW);
    FONT_API(GetTextFaceW);FONT_API(GetTextExtentPoint32W);FONT_API(GetGlyphOutlineW);
#undef FONT_API
    DWORD count=0;HANDLE resource=pAddFontMemResourceEx((void *)FontProbeData,FontProbeDataEnd-FontProbeData,NULL,&count);
    if(!resource || !count)fail(481);
    HDC dc=pCreateCompatibleDC(NULL);if(!dc)fail(482);
    HFONT font=pCreateFontW(-24,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,L"Tahoma");
    if(!font)fail(483);
    HGDIOBJ previous=pSelectObject(dc,font);if(!previous || previous==HGDI_ERROR)fail(484);
    TEXTMETRICW metrics;WCHAR face[64];SIZE size;WCHAR text[]={L'A',0x03a9};
    if(!pGetTextMetricsW(dc,&metrics) || metrics.tmHeight<=0 || metrics.tmAscent<=0 ||
       !pGetTextFaceW(dc,64,face) || memcmp(face,L"Tahoma",14) ||
       !pGetTextExtentPoint32W(dc,text,2,&size) || size.cx<=0 || size.cy<=0)fail(485);
    MAT2 matrix={0};matrix.eM11.value=matrix.eM22.value=1;
    GLYPHMETRICS glyph;static BYTE bitmap[4096];
    DWORD length=pGetGlyphOutlineW(dc,L'A',GGO_GRAY8_BITMAP,&glyph,0,NULL,&matrix);
    if(length==GDI_ERROR || !length || length>sizeof(bitmap) || !glyph.gmBlackBoxX || !glyph.gmBlackBoxY || glyph.gmCellIncX<=0)fail(486);
    if(pGetGlyphOutlineW(dc,L'A',GGO_GRAY8_BITMAP,&glyph,length,bitmap,&matrix)!=length)fail(487);
    unsigned coverage=0;for(DWORD i=0;i<length;++i){if(bitmap[i]>64)fail(488);coverage+=bitmap[i];}
    if(!coverage)fail(489);
    /* Persist genuine GDI output for independent host extraction/inspection. */
    unsigned width=glyph.gmBlackBoxX,height=glyph.gmBlackBoxY,stride=(width+3)&~3u;
    if(width>128 || length!=stride*height)fail(492);
    HANDLE file=CreateFileW(L"C:\\font-glyph.pgm",GENERIC_READ|GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)fail(493);
    char header[64]={'P','5','\n'},*end=header+3;DWORD wrote;
    end=font_decimal(end,width);*end++=' ';end=font_decimal(end,height);*end++='\n';
    const char suffix[]="255\n";memcpy(end,suffix,4);end+=4;
    if(!WriteFile(file,header,end-header,&wrote,NULL) || wrote!=(DWORD)(end-header))fail(494);
    for(unsigned y=0;y<height;++y){
        BYTE row[128];for(unsigned x=0;x<width;++x)row[x]=255-bitmap[y*stride+x]*255/64;
        if(!WriteFile(file,row,width,&wrote,NULL) || wrote!=width)fail(495);
    }
    if(!CloseHandle(file))fail(496);
    if(!pSelectObject(dc,previous) || !pDeleteObject(font) || !pDeleteDC(dc) || !pRemoveFontMemResourceEx(resource) || !FreeLibrary(gdi))fail(490);
}
