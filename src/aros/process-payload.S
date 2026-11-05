/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
.section .rodata.wcon,"a"
.balign 16
.global WineBootstrap,WineBootstrapEnd
WineBootstrap:
 mov x19,x1
 mov x20,x0
 mov x26,sp
 tbnz x20,#63,Child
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
 b Initialize
Child:
 mov x9,#20
 stp x9,x26,[x19]
 and x9,x20,#0x7fffffffffffffff
 str x9,[x19,#16]
 mov x0,x19
 add x1,x19,#512
 bl Request
#ifdef WCON_WOW64
 /* Publish this child's owned TEB/CPU snapshot before any Wine instruction.
  * The native controller checks channel, identity and sequential offsets. */
 add x28,x19,#512
 ldr x22,[x28,#8]
 mov x23,#0x6000
 mov x24,#0
ChildTeb:
 mov x9,#22
 stp x9,x24,[x19]
 and x9,x20,#0x7fffffffffffffff
 str x9,[x19,#16]
 mov x0,x19
 add x1,x22,x24
 bl Request
 add x24,x24,#256
 cmp x24,x23
 b.lo ChildTeb
#endif
Initialize:
 add x28,x19,#512
 ldr x18,[x28,#8]
#if WCON_RESTRICTED_API>=34
 /* API34: lazily committed pages are backed on first access, before this
  * thread touches any Windows memory. */
 adr x0,WineFaultEntry
 svc #0xa545
 cmp x0,#1
 b.ne Failed
#endif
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
 ldp x9,x10,[x28,#72]
 stp x9,x10,[x18,#0x40]
#ifdef WCON_WOW64
 add x11,x18,#2,lsl #12
 stp w9,w10,[x11,#0x20]
#endif
 ldr x26,[x28,#16]
 str x26,[x18,#0x60]
 ldr x9,[x28,#88]
 cbnz x9,Context
 ldr x9,[x28,#56]
 str x9,[x26,#0x10]
 ldr x9,[x28,#48]
 str x9,[x26,#0x20]
 ldr x9,[x28,#160] /* apiset map, or zero */
 str x9,[x26,#0x68]
 ldr w9,[x28,#104] /* actual process CPU count from native basic profile */
 str w9,[x26,#0xb8]
#ifdef WCON_WOW64
 add x11,x26,#1,lsl #12
 str w9,[x11,#0x64]
#endif
 mov w9,#2
 str w9,[x26,#0x124]
 mov w9,#10
 str w9,[x26,#0x118]
Context:
#ifdef WCON_ARM64EC
 ldr x9,[x28,#112]
 str x9,[x26,#0x368]
 /* Wine debug_info follows the TEB32 at +0x2000. Keep CPU state
  * beyond that storage and the +0x4000 syscall mailbox. */
 add x9,x18,#5,lsl #12
 str x9,[x18,#0x1788]
 ldp x10,x11,[x28,#120]
 stp x10,x11,[x9,#8]
 add x10,x9,#0x100
 str x10,[x9,#0x18]
#endif
 /* Context lives at top of committed Windows stack. Fields are checked
  * against pinned Wine CONTEXT by wine-layout.c before this is compiled. */
 sub sp,sp,#0x390
 mov x0,sp
 mov w9,#0x7
 movk w9,#0x40,lsl #16
 str w9,[x0]
 ldr x9,[x28,#32]
 str x9,[x0,#8]
 ldr x9,[x28,#96]
 str x9,[x0,#16]
 str x18,[x0,#0x98]
 ldr x9,[x28,#24]
 str x9,[x0,#0x100]
 ldr x9,[x28,#40]
 str x9,[x0,#0x108]
 mov x24,x0
 ldr x22,[x28]
#if WCON_RESTRICTED_API>=33
 /* API33: every Windows thread receives synchronous exceptions through the
  * bootstrap's exception entry, which dispatches to the real ntdll. */
 ldr x9,[x28,#136]
 str x9,[x18,#0x4100]
 ldr x9,[x28,#144]
 str x9,[x18,#0x4108]
 ldr x9,[x28,#152]
 str x9,[x18,#0x4110]
 adr x0,__wine_aros_exception_entry
 svc #0xa551
 cmp x0,#1
 b.ne Failed
#endif
 ldr x9,[x28,#88]
 cbz x9,EnterWine
 /* TEB and initial context are ready before the parent can activate it.
  * Controller suspends this actual channel before completing creation. */
 mov x9,#21
 stp x9,x18,[x19]
 mov x0,x19
 add x1,x19,#512
 bl Request
EnterWine:
 mov x0,x24
 mov x1,#0
 mov x2,#0
 mov x3,#0
 blr x22
Failed:
 mov x0,#-9
 svc #0xa541
 b Failed
#if WCON_RESTRICTED_API>=34
/* Fault repair on the kernel fault stack: x0 = FAR, x1 = ESR, x2 = PC,
 * x3 = generation; every other register is the faulting thread's, so x18 is
 * its TEB. Ask the controller to back the page (command 40, TEB+0x4800
 * scratch, never the syscall mailbox the fault may have interrupted), then
 * resume; anything it refuses becomes a Windows exception. */
WineFaultEntry:
 mov x4,x2
 mov x5,x3
 add x9,x18,#4,lsl #12
 add x9,x9,#0x800
 mov x10,#40
 stp x10,x0,[x9]
 str x1,[x9,#16]
 mov x0,x9
 add x1,x9,#0x100
 mov x2,#256
 mov x3,#0
 svc #0xa542
 cbz x0,FaultDecline
 mov x6,x0
FaultCollect:
 mov x0,x6
 svc #0xa543
 cbz x0,FaultCollect
 ldr w10,[x9,#0x100]
 cbnz w10,FaultDecline
 mov x0,x4
 mov x1,x5
 svc #0xa547
FaultDecline:
 mov x0,x4
 mov x1,x5
 svc #0xa552
 mov x0,#-10
 svc #0xa541
#endif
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
#ifdef WCON_WOW64
.balign 16
.global RawWowNtdll,RawWowNtdllEnd
RawWowNtdll:
.incbin WCON_WOW64_NTDLL_FILE
RawWowNtdllEnd:
#endif
