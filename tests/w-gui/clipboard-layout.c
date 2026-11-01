/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Pinned Wine clipboard wire ABI; compilation is not runtime evidence. */
#define __WINESRC__
#include <stddef.h>
#include <wine/server.h>
_Static_assert(REQ_open_clipboard==207 && REQ_close_clipboard==208 && REQ_empty_clipboard==209,"clipboard ownership opcodes");
_Static_assert(REQ_set_clipboard_data==210 && REQ_get_clipboard_data==211 && REQ_get_clipboard_formats==212,"clipboard data opcodes");
_Static_assert(REQ_enum_clipboard_formats==213 && REQ_release_clipboard==214 && REQ_get_clipboard_info==215,"clipboard state opcodes");
_Static_assert(REQ_set_clipboard_viewer==216 && REQ_add_clipboard_listener==217 && REQ_remove_clipboard_listener==218,"clipboard notification opcodes");
_Static_assert(offsetof(struct open_clipboard_request,window)==12 && offsetof(struct open_clipboard_reply,owner)==8,"open clipboard");
_Static_assert(offsetof(struct close_clipboard_reply,viewer)==8 && offsetof(struct close_clipboard_reply,owner)==12,"close clipboard");
_Static_assert(offsetof(struct set_clipboard_data_request,format)==12 && offsetof(struct set_clipboard_data_request,lcid)==16 && offsetof(struct set_clipboard_data_reply,seqno)==8,"set format");
_Static_assert(offsetof(struct get_clipboard_data_request,format)==12 && offsetof(struct get_clipboard_data_request,render)==16 && offsetof(struct get_clipboard_data_request,cached)==20 && offsetof(struct get_clipboard_data_request,seqno)==24,"get data cache request");
_Static_assert(offsetof(struct get_clipboard_data_reply,from)==8 && offsetof(struct get_clipboard_data_reply,owner)==12 && offsetof(struct get_clipboard_data_reply,seqno)==16 && offsetof(struct get_clipboard_data_reply,total)==20,"get data reply");
_Static_assert(offsetof(struct get_clipboard_formats_request,format)==12 && offsetof(struct get_clipboard_formats_reply,count)==8,"format enumeration");
_Static_assert(offsetof(struct get_clipboard_info_reply,window)==8 && offsetof(struct get_clipboard_info_reply,owner)==12 && offsetof(struct get_clipboard_info_reply,viewer)==16 && offsetof(struct get_clipboard_info_reply,seqno)==20,"clipboard info");
