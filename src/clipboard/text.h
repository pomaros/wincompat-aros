/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_CLIPBOARD_TEXT_H
#define POM_CLIPBOARD_TEXT_H
#include <stddef.h>
#include <stdint.h>
enum pc_text_status { PC_TEXT_OK, PC_TEXT_INVALID, PC_TEXT_UNSUPPORTED, PC_TEXT_SMALL };
/* UTF16LE includes one terminal NUL. FTXT contains no terminal NULs. The full
 * Unicode value is preserved in UTF8; legacy CHRS uses Latin1 with explicit
 * substitution counts. CRLF/CR export as LF; native CRLF/CR/LF import as CRLF.
 * Input and output must not overlap; overlapping ranges are refused.
 * Errors and short destinations leave output bytes unchanged. No allocation. */
int pc_text_export(const void *, size_t, void *, size_t, size_t *, size_t *);
int pc_text_import(const void *, size_t, void *, size_t, size_t *);
#endif
