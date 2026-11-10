/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Code window of a Linux personality domain. Every domain thread enters here
 * with x0 = its seed and x1 = the domain DATA page. The thread asks the
 * controller for its start state through slot (seed & 15) of the DATA page,
 * then jumps to it: reply words 0..5 = pc, sp, x0, x1, x2, tpidr_el0. */
.section .rodata.linuxstub,"a"
.balign 16
.global LinuxStub,LinuxStubEnd
LinuxStub:
    msr tpidr_el0, xzr
    and x9, x0, #15
    add x19, x1, x9, lsl #8
    mov x9, #2
    stp x9, x0, [x19]
    mov x0, x19
    mov x1, x19
    mov x2, #256
    mov x3, #0
    svc #0xa542
    cbz x0, 3f
    mov x20, x0
1:  mov x0, x20
    svc #0xa543
    cbz x0, 1b
    ldp x9, x10, [x19, #0]
    cbz x9, 3f
    ldp x0, x1, [x19, #16]
    ldp x2, x11, [x19, #32]
    msr tpidr_el0, x11
    mov sp, x10
    mov x29, #0
    mov x30, #0
    br x9
3:  mov x0, #127
    svc #0xa541
    b 3b
LinuxStubEnd:

/* The same for a thread served by its own native task (API 38): one call
 * that leaves the domain and comes back with the start state. The request
 * also carries the thread's channel, which the controller needs to name the
 * thread to the kernel and would otherwise learn from a queued request. */
.balign 16
.global LinuxServedStub,LinuxServedStubEnd
LinuxServedStub:
    msr tpidr_el0, xzr
    and x9, x0, #15
    add x19, x1, x9, lsl #8
    mov x20, x0
    svc #0xa54b
    mov x9, #2
    stp x9, x20, [x19]
    str x0, [x19, #16]
    mov x0, x19
    svc #0xa553
    cmp x0, #1
    b.ne 4f
    ldp x9, x10, [x19, #0]
    cbz x9, 4f
    ldp x0, x1, [x19, #16]
    ldp x2, x11, [x19, #32]
    msr tpidr_el0, x11
    mov sp, x10
    mov x29, #0
    mov x30, #0
    br x9
4:  mov x0, #127
    svc #0xa541
    b 4b
LinuxServedStubEnd:
