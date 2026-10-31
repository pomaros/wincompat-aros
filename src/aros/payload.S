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
 mov x0, #0
 svc #0xa541
Failed:
 mov x0, #-9
 svc #0xa541
 b Failed
WineBootstrapEnd:
.balign 16
.global RawNtdll,RawNtdllEnd
RawNtdll:
.incbin WCON_NTDLL_FILE
RawNtdllEnd:
