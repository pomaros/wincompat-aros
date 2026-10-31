/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
.section .rodata.wcon,"a"
.balign 16
.global WineBootstrap,WineBootstrapEnd
WineBootstrap:
 mov x19, x1
 mov x20, x0
 movz x21, #2, lsl #32
 mov x22, #0
LoadChunk:
 mov x9, #1
 stp x9, x22, [x19]
 mov x0, x19
 add x1, x21, x22
 mov x2, #256
 mov x3, #0
 svc #0xa542
 cbz x0, Failed
 mov x23, x0
CollectChunk:
 mov x0, x23
 svc #0xa543
 cbz x0, CollectChunk
 add x22, x22, #256
 cmp x22, x20
 b.lo LoadChunk
 mov x9, #2
 str x9, [x19]
 mov x0, x19
 add x1, x19, #512
 mov x2, #256
 mov x3, #0
 svc #0xa542
 cbz x0, Failed
 mov x23, x0
AwaitPublication:
 mov x0, x23
 svc #0xa543
 cbz x0, AwaitPublication
 ldr x24, [x19, #512]
 mov x9, #0
InitializeBytes:
 add x10, x19, #1024
 strb w9, [x10, x9]
 add x10, x19, #1056
 strb w9, [x10, x9]
 add x9, x9, #1
 cmp x9, #16
 b.lo InitializeBytes
 add x0, x19, #1024
 add x1, x19, #1056
 mov x2, #16
 blr x24
 cmp x0, #16
 b.ne Failed
 str x0, [x19]
 mov w9, #99
 strb w9, [x19, #1063]
 add x0, x19, #1024
 add x1, x19, #1056
 mov x2, #16
 blr x24
 cmp x0, #7
 b.ne Failed
 str x0, [x19, #8]
#ifdef WCON_WINE_DISPATCHER
 /* Real ntdll thunk must return through its own ret with our LR restored. */
 ldr x18, [x19, #528]
 add x9, x18, #4, lsl #12
 str x9, [x18, #0x378]
 ldr x24, [x19, #520]
 mov x25, #16
 mov x26, sp
 mov x27, x18
NtYieldLoop:
 blr x24
 cbnz w0, Failed
 cmp sp, x26
 b.ne Failed
 cmp x18, x27
 b.ne Failed
 subs x25, x25, #1
 b.ne NtYieldLoop
#ifdef WCON_WINE_VIRTUAL
 sub sp, sp, #32
 str xzr, [sp]
 mov x9, #5000
 str x9, [sp, #8]
 ldr x24, [x19, #536]
 ldr x25, [x19, #544]
 mov x0, #-1
 mov x1, sp
 mov x2, #0
 add x3, sp, #8
 mov x4, #0x3000
 mov x5, #4
 blr x24
 cbnz w0, Failed
 ldp x26, x9, [sp]
 mov x10, #8192
 cmp x9, x10
 b.ne Failed
 movz x10, #0x2000, lsl #16
 movk x10, #2, lsl #32
 cmp x26, x10
 b.ne Failed
 ldr x9, [x26]
 cbnz x9, Failed
 add x27, x26, #1, lsl #12
 ldr x9, [x27]
 cbnz x9, Failed
 mov x9, #123
 str x9, [x26]
 str x9, [x27]
 mov x0, #-1
 mov x1, sp
 add x2, sp, #8
 mov x3, #0x4000
 blr x25
 cbnz w0, Failed
 mov x0, #-1
 mov x1, sp
 mov x2, #0
 add x3, sp, #8
 mov x4, #0x1000
 mov x5, #4
 blr x24
 cbnz w0, Failed
 ldr x9, [x26]
 cbnz x9, Failed
 ldr x9, [x27]
 cbnz x9, Failed
 str xzr, [sp, #8]
 mov x0, #-1
 mov x1, sp
 add x2, sp, #8
 mov x3, #0x8000
 blr x25
 cbnz w0, Failed
 add sp, sp, #32
#endif
#ifdef WCON_WINE_HEAP
 /* Minimal 64-bit TIB/TEB/PEB fields consumed by Wine heap and locks. The
  * 3-page PEB region is zeroed, including Wine debug options at +0x2000. */
 str x18, [x18, #0x30]
 mov x9, sp
 str x9, [x18, #8]
 sub x9, x9, #1, lsl #12
 str x9, [x18, #16]
 mov x9, #1
 stp x9, x9, [x18, #0x40]
 movz x26, #0x0101, lsl #16
 movk x26, #2, lsl #32
 str x26, [x18, #0x60]
 mov w9, #2
 str w9, [x26, #0xb8]
 str w9, [x26, #0x124]
 mov w9, #10
 str w9, [x26, #0x118]
 ldr x24, [x19, #552]
 mov x0, #2
 mov x1, #0
 mov x2, #0
 mov x3, #0
 mov x4, #0
 mov x5, #0
 blr x24
 cbz x0, Failed
 mov x25, x0
 str x0, [x26, #0x30]
 ldr x24, [x19, #560]
 mov x1, #8
 mov x2, #512
 blr x24
 cbz x0, Failed
 mov x27, x0
 mov x9, #0
HeapBytes:
 ldrb w10, [x27, x9]
 cbnz w10, Failed
 mov w10, #0xa5
 strb w10, [x27, x9]
 add x9, x9, #1
 cmp x9, #512
 b.lo HeapBytes
#ifdef WCON_WINE_QUERY
 sub sp, sp, #64
 ldr x24, [x19, #576]
 mov x0, #-1
 ldr x1, [x19, #512]
 mov x2, #0
 mov x3, sp
 mov x4, #48
 add x5, sp, #48
 blr x24
 cbnz w0, Failed
 ldr x9, [sp, #48]
 cmp x9, #48
 b.ne Failed
 ldr x9, [sp, #8]
 cmp x9, x21
 b.ne Failed
 ldr w9, [sp, #32]
 cmp w9, #0x1000
 b.ne Failed
 ldr w9, [sp, #36]
 cmp w9, #0x20
 b.ne Failed
 ldr w9, [sp, #40]
 mov w10, #0x1000000
 cmp w9, w10
 b.ne Failed
 mov x0, #-1
 mov x1, x27
 mov x2, #0
 mov x3, sp
 mov x4, #48
 mov x5, #0
 blr x24
 cbnz w0, Failed
 ldr x9, [sp, #8]
 cmp x9, x25
 b.ne Failed
 ldr w9, [sp, #36]
 cmp w9, #4
 b.ne Failed
 ldr w9, [sp, #40]
 cmp w9, #0x20000
 b.ne Failed
 add sp, sp, #64
#endif
 ldr x24, [x19, #568]
 mov x0, x25
 mov x1, #0
 mov x2, x27
 blr x24
 cbz w0, Failed
#endif
 bl UnknownNtThunk
 mov w9, #0xc0000000
 movk w9, #0x001c
 cmp w0, w9
 b.ne Failed
#endif
 mov x0, #0
 svc #0xa541
Failed:
 mov x0, #-9
 svc #0xa541
 b Failed
#ifdef WCON_WINE_DISPATCHER
UnknownNtThunk:
 mov x8, #0xffff
 mov x9, x30
 adr x16, __wine_aros_dispatcher
 blr x16
 ret
#include WCON_WINE_DISPATCHER
#endif
WineBootstrapEnd:
.balign 16
.global RawNtdll,RawNtdllEnd
RawNtdll:
.incbin WCON_NTDLL_FILE
RawNtdllEnd:
