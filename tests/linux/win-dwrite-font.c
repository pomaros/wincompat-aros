/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Inspect real DirectWrite families and design metrics without Chromium. */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <dwrite.h>
#include <stdio.h>
#include <string.h>

static int check_font(IDWriteFont *font, const char *name)
{
    DWRITE_FONT_METRICS metrics = {0};
    IDWriteFontFace *face = NULL;
    IDWriteFont_GetMetrics(font, &metrics);
    HRESULT hr = IDWriteFont_CreateFontFace(font, &face);
    if (FAILED(hr)) {
        printf("DWRITE name=%s face_hr=%08lx\n", name, (unsigned long)hr);
        return 0;
    }
    const UINT32 points[] = {'H', ' '};
    UINT16 glyphs[2] = {0};
    DWRITE_GLYPH_METRICS design[2] = {{0}};
    hr = IDWriteFontFace_GetGlyphIndices(face, points, 2, glyphs);
    if (SUCCEEDED(hr)) hr = IDWriteFontFace_GetDesignGlyphMetrics(face, glyphs, 2, design, FALSE);
    printf("DWRITE name=%s units=%u ascent=%u descent=%u gap=%d glyph_H=%u glyph_space=%u advance_H=%u advance_space=%u hr=%08lx\n",
        name, metrics.designUnitsPerEm, metrics.ascent, metrics.descent, metrics.lineGap,
        glyphs[0], glyphs[1], design[0].advanceWidth, design[1].advanceWidth, (unsigned long)hr);
    IDWriteFontFace_Release(face);
    return SUCCEEDED(hr) && metrics.designUnitsPerEm && metrics.ascent && metrics.descent &&
        glyphs[0] && glyphs[1] && design[0].advanceWidth && design[1].advanceWidth;
}

int main(void)
{
    static const struct { const WCHAR *wide; const char *name; } names[] = {
        {L"Arial", "Arial"}, {L"Times New Roman", "Times New Roman"},
        {L"Courier New", "Courier New"}, {L"Segoe UI", "Segoe UI"},
        {L"Tahoma", "Tahoma"}, {L"Liberation Sans", "Liberation Sans"}
    };
    IDWriteFactory *factory = NULL;
    IDWriteFontCollection *collection = NULL;
    IDWriteGdiInterop *interop = NULL;
    HRESULT hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory, (IUnknown **)&factory);
    if (FAILED(hr)) {printf("DWRITE factory_hr=%08lx\n", (unsigned long)hr);return 2;}
    hr = IDWriteFactory_GetSystemFontCollection(factory, &collection, FALSE);
    if (FAILED(hr)) {printf("DWRITE collection_hr=%08lx\n", (unsigned long)hr);IDWriteFactory_Release(factory);return 3;}
    printf("DWRITE families=%u\n", IDWriteFontCollection_GetFontFamilyCount(collection));
    int required_ok = 0, failures = 0;
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i) {
        UINT32 index = 0; BOOL exists = FALSE;
        hr = IDWriteFontCollection_FindFamilyName(collection, names[i].wide, &index, &exists);
        printf("DWRITE family=%s exists=%d index=%u hr=%08lx\n", names[i].name, exists, index, (unsigned long)hr);
        if (FAILED(hr)) {++failures;continue;}
        if (!exists) continue;
        IDWriteFontFamily *family = NULL; IDWriteFont *font = NULL;
        hr = IDWriteFontCollection_GetFontFamily(collection, index, &family);
        if (SUCCEEDED(hr)) hr = IDWriteFontFamily_GetFirstMatchingFont(family,
            DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font);
        int ok = SUCCEEDED(hr) && check_font(font, names[i].name);
        if (!ok) ++failures;
        if (!strcmp(names[i].name, "Tahoma")) required_ok = ok;
        if (font) IDWriteFont_Release(font);
        if (family) IDWriteFontFamily_Release(family);
    }
    hr = IDWriteFactory_GetGdiInterop(factory, &interop);
    if (FAILED(hr)) ++failures;
    else for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i) {
        LOGFONTW lf = {0}; lf.lfHeight = -24;lf.lfWeight = FW_NORMAL;
        lstrcpynW(lf.lfFaceName, names[i].wide, LF_FACESIZE);
        IDWriteFont *font = NULL;
        hr = IDWriteGdiInterop_CreateFontFromLOGFONT(interop, &lf, &font);
        printf("DWRITE gdi_family=%s hr=%08lx\n", names[i].name, (unsigned long)hr);
        if (SUCCEEDED(hr)) {if (!check_font(font, names[i].name)) ++failures;IDWriteFont_Release(font);}
    }
    if (interop) IDWriteGdiInterop_Release(interop);
    IDWriteFontCollection_Release(collection);IDWriteFactory_Release(factory);
    printf("DWRITE_METRICS %s required_tahoma=%d failures=%d\n", required_ok && !failures ? "PASS" : "FAIL", required_ok, failures);
    return required_ok && !failures ? 0 : 4;
}
