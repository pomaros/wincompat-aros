/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
.section .rodata.wcon,"a"
.balign 16
.global WineBootstrap,WineBootstrapEnd
WineBootstrap:
 mov x19,x1
 mov x20,x0
 mov x26,sp
 mov x21,#0
Region:
 mov x9,#10
 stp x9,x21,[x19]
 mov x0,x19
 add x1,x19,#512
 bl Request
 add x9,x19,#512
 ldp x22,x23,[x9]
 mov x24,#0
Chunk:
 mov x9,#11
 stp x9,x21,[x19]
 str x24,[x19,#16]
 mov x0,x19
 add x1,x22,x24
 bl Request
 add x24,x24,#256
 cmp x24,x23
 b.lo Chunk
 add x21,x21,#1
 cmp x21,x20
 b.lo Region
 mov x9,#12
 stp x9,x26,[x19]
 mov x0,x19
 add x1,x19,#512
 bl Request
 add x28,x19,#512
 ldr x18,[x28,#8]
 add x9,x18,#4,lsl #12
 str x9,[x18,#0x378]
 str x18,[x18,#0x30]
 /* Empty per-thread activation stack and embedded Unicode scratch storage.
  * All addresses belong to this zero-filled TEB; layouts are compile-checked. */
 add x9,x18,#0x290
 str x9,[x18,#0x2c8]
 add x10,x9,#8
 stp x10,x10,[x9,#8]
 add x9,x18,#0x1000
 add x9,x9,#0x268
 str x9,[x18,#0x1260]
 mov w9,#522
 strh w9,[x18,#0x125a]
 ldr x9,[x28,#24]
 str x9,[x18,#8]
 mov sp,x9
 ldr x9,[x28,#64]
 str x9,[x18,#16]
 mov x9,#1
 stp x9,x9,[x18,#0x40]
 ldr x26,[x28,#16]
 str x26,[x18,#0x60]
 ldr x9,[x28,#56]
 str x9,[x26,#0x10]
 ldr x9,[x28,#48]
 str x9,[x26,#0x20]
 mov w9,#2
 str w9,[x26,#0xb8]
 str w9,[x26,#0x124]
 mov w9,#10
 str w9,[x26,#0x118]
 /* Context lives at top of committed Windows stack. Fields are checked
  * against pinned Wine CONTEXT by wine-layout.c before this is compiled. */
 sub sp,sp,#0x390
 mov x0,sp
 mov w9,#0x7
 movk w9,#0x40,lsl #16
 str w9,[x0]
 ldr x9,[x28,#32]
 str x9,[x0,#8]
 str x26,[x0,#16]
 str x18,[x0,#0x98]
 ldr x9,[x28,#24]
 str x9,[x0,#0x100]
 ldr x9,[x28,#40]
 str x9,[x0,#0x108]
 mov x1,#0
 mov x2,#0
 mov x3,#0
 ldr x16,[x28]
 blr x16
Failed:
 mov x0,#-9
 svc #0xa541
 b Failed
Request:
 mov x27,x30
 mov x2,#256
 mov x3,#0
 svc #0xa542
 cbz x0,Failed
 mov x25,x0
Collect:
 mov x0,x25
 svc #0xa543
 cbz x0,Collect
 ret x27
#include WCON_WINE_DISPATCHER
WineBootstrapEnd:
.balign 16
.global RawNtdll,RawNtdllEnd,RawConsole,RawConsoleEnd
RawNtdll:
.incbin WCON_NTDLL_FILE
RawNtdllEnd:
.balign 16
RawConsole:
.incbin WCON_CONSOLE_FILE
RawConsoleEnd:
