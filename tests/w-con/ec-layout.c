/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stddef.h>
#include <stdarg.h>
#include <windef.h>
#include <winternl.h>
_Static_assert(offsetof(PEB,EcCodeBitMap)==0x368,"published EC code bitmap");
_Static_assert(offsetof(TEB,ChpeV2CpuAreaInfo)==0x1788,"per-thread EC CPU area");
_Static_assert(offsetof(CHPE_V2_CPU_AREA_INFO,EmulatorStackBase)==8,"EC stack base");
_Static_assert(offsetof(CHPE_V2_CPU_AREA_INFO,EmulatorStackLimit)==16,"EC stack limit");
_Static_assert(offsetof(CHPE_V2_CPU_AREA_INFO,ContextAmd64)==24,"EC context pointer");
_Static_assert(sizeof(CHPE_V2_CPU_AREA_INFO)<=0x100,"CPU area precedes owned context");
_Static_assert(sizeof(ARM64EC_NT_CONTEXT)==0x4d0,"full EC context storage");
_Static_assert(0x5100+sizeof(ARM64EC_NT_CONTEXT)<=0x6000,"EC context fits dedicated sixth page");
_Static_assert(0x2000+sizeof(TEB32)+0x800<=0x4000,"Wine debug_info precedes syscall scratch");
_Static_assert(0x4000+256<=0x5000,"syscall mailbox precedes owned CPU area");
_Static_assert(0x2000+sizeof(TEB32)+0x800<=0x5000,"Wine debug_info does not overlap CPU area");
