/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
.text
.balign 16
.global __wine_aros_tls_padding_probe
__wine_aros_tls_padding_probe:
    sub sp, sp, #32
    stp x29, x30, [sp]
    mrs x4, FPCR
    mrs x5, FPSR
    stp x4, x5, [sp, #16]
    mov x2, x0
    mov x0, #-2
    mov x1, #10
    movk x1, #0xa55a, lsl #32
    mov x3, #4
    movk x3, #0x5aa5, lsl #32
    movi v0.16b, #0x11
    movi v7.16b, #0x22
    movi v16.16b, #0x33
    movi v31.16b, #0x44
    mov x4, #0x400000
    msr FPCR, x4
    mov x4, #1
    movk x4, #0x800, lsl #16
    msr FPSR, x4
    mov x4, #0xa0000000
    msr NZCV, x4
    bl NtSetInformationThread
    mrs x4, NZCV
    cbnz w0, 2f
    mov x5, #0xa0000000
    cmp x4, x5
    b.ne 1f
    mrs x4, FPCR
    mov x5, #0x400000
    cmp x4, x5
    b.ne 1f
    mrs x4, FPSR
    mov x5, #1
    movk x5, #0x800, lsl #16
    cmp x4, x5
    b.ne 1f
.macro CHECK_VECTOR reg, byte
    movi v1.16b, #\byte
    eor v1.16b, v1.16b, v\reg\().16b
    umaxv b1, v1.16b
    umov w4, v1.b[0]
    cbnz w4, 1f
.endm
    CHECK_VECTOR 0, 0x11
    CHECK_VECTOR 7, 0x22
    CHECK_VECTOR 16, 0x33
    CHECK_VECTOR 31, 0x44
    b 2f
1:
    mov w0, #0xc0000001
2:
    ldp x4, x5, [sp, #16]
    msr FPCR, x4
    msr FPSR, x5
    ldp x29, x30, [sp]
    add sp, sp, #32
    ret
