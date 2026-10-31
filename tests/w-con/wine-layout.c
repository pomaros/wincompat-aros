/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdarg.h>
#include <stddef.h>
#include "windef.h"
#include "winternl.h"
_Static_assert(sizeof(void *)==8,"64-bit");
_Static_assert(offsetof(TEB,Tib.Self)==0x30,"self");
_Static_assert(offsetof(TEB,Tib.StackBase)==8,"stack base");
_Static_assert(offsetof(TEB,Tib.StackLimit)==16,"stack limit");
_Static_assert(offsetof(TEB,ClientId)==0x40,"ids");
_Static_assert(offsetof(TEB,Peb)==0x60,"peb");
_Static_assert(offsetof(PEB,ProcessHeap)==0x30,"heap");
_Static_assert(offsetof(PEB,NumberOfProcessors)==0xb8,"cpu count");
_Static_assert(offsetof(PEB,OSPlatformId)==0x124,"platform");
_Static_assert(offsetof(PEB,OSMajorVersion)==0x118,"major");
_Static_assert(0x2000+sizeof(TEB32)+0x800<=4*4096,"debug area fits TEB reservation");

_Static_assert(sizeof(MEMORY_BASIC_INFORMATION)==48,"memory query size");
_Static_assert(offsetof(MEMORY_BASIC_INFORMATION,AllocationBase)==8,"query allocation");
_Static_assert(offsetof(MEMORY_BASIC_INFORMATION,AllocationProtect)==16,"query allocation protection");
_Static_assert(offsetof(MEMORY_BASIC_INFORMATION,RegionSize)==24,"query size");
_Static_assert(offsetof(MEMORY_BASIC_INFORMATION,State)==32,"query state");
_Static_assert(offsetof(MEMORY_BASIC_INFORMATION,Protect)==36,"query protection");
_Static_assert(offsetof(MEMORY_BASIC_INFORMATION,Type)==40,"query type");

_Static_assert(sizeof(CONTEXT)==0x390,"ARM64 context size");
_Static_assert(CONTEXT_FULL==0x400007,"ARM64 full context flags");
_Static_assert(offsetof(CONTEXT,X0)==8,"context entry");
_Static_assert(offsetof(CONTEXT,X1)==16,"context argument");
_Static_assert(offsetof(CONTEXT,X18)==0x98,"context TEB");
_Static_assert(offsetof(CONTEXT,Sp)==0x100,"context stack");
_Static_assert(offsetof(CONTEXT,Pc)==0x108,"context PC");
_Static_assert(offsetof(PEB,ImageBaseAddress)==0x10,"main image");
_Static_assert(offsetof(PEB,ProcessParameters)==0x20,"parameters");

_Static_assert(offsetof(TEB,ActivationContextStack)==0x290,"embedded activation stack");
_Static_assert(offsetof(TEB,ActivationContextStackPointer)==0x2c8,"activation stack pointer");
_Static_assert(offsetof(ACTIVATION_CONTEXT_STACK,ActiveFrame)==0,"active frame");
_Static_assert(offsetof(ACTIVATION_CONTEXT_STACK,FrameListCache)==8,"frame cache");
_Static_assert(sizeof(ACTIVATION_CONTEXT_STACK)==40,"activation stack size");
_Static_assert(offsetof(TEB,StaticUnicodeString)==0x1258,"static unicode descriptor");
_Static_assert(offsetof(TEB,StaticUnicodeString.Buffer)==0x1260,"static unicode pointer");
_Static_assert(offsetof(TEB,StaticUnicodeString.MaximumLength)==0x125a,"static unicode capacity");
_Static_assert(offsetof(TEB,StaticUnicodeBuffer)==0x1268,"static unicode buffer");
_Static_assert(sizeof(((TEB *)0)->StaticUnicodeBuffer)==522,"static unicode bytes");
