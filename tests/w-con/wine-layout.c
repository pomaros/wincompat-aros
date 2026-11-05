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
_Static_assert(offsetof(TEB,WowTebOffset)==0x180c,"native WoW64 TEB offset");
_Static_assert(offsetof(TEB,TlsSlots[1])==0x1488,"WoW64 CPU area slot");
_Static_assert(offsetof(TEB32,GdiBatchCount)==0xf70,"WoW64 native TEB back pointer");
_Static_assert(offsetof(TEB32,WowTebOffset)==0xfdc,"WoW64 TEB back offset");
_Static_assert(offsetof(TEB32,ActivationContextStack)==0x184,"WoW64 activation stack");
_Static_assert(offsetof(TEB32,ActivationContextStackPointer)==0x1a8,"WoW64 activation pointer");
_Static_assert(offsetof(PEB32,OSMajorVersion)==0xa4 && offsetof(PEB32,OSPlatformId)==0xb0,"WoW64 OS version");
_Static_assert(offsetof(PEB32,ApiSetMap)==0x38 && offsetof(PEB32,NumberOfProcessors)==0x64,"WoW64 PEB fields");
_Static_assert(sizeof(WOW64_CPURESERVED)==4 && _Alignof(I386_CONTEXT)==4,"WoW64 CPU context placement");
_Static_assert(offsetof(I386_CONTEXT,Eax)==0xb0 && offsetof(I386_CONTEXT,Ebx)==0xa4,"WoW64 entry arguments");
_Static_assert(offsetof(I386_CONTEXT,Eip)==0xb8 && offsetof(I386_CONTEXT,Esp)==0xc4,"WoW64 entry PC and stack");
_Static_assert(sizeof(I386_CONTEXT)==716 && offsetof(I386_CONTEXT,ExtendedRegisters)==0xcc,"WoW64 FXSAVE context");
_Static_assert(offsetof(I386_CONTEXT,FloatSave.TagWord)==0x24,"WoW64 legacy FPU tags");
_Static_assert(offsetof(XSAVE_FORMAT,MxCsr)==24 && offsetof(XSAVE_FORMAT,MxCsr_Mask)==28,"WoW64 FXSAVE SIMD control");
_Static_assert(sizeof(MEM_ADDRESS_REQUIREMENTS)==24,"address requirement snapshot");
_Static_assert(offsetof(MEM_ADDRESS_REQUIREMENTS,HighestEndingAddress)==8 && offsetof(MEM_ADDRESS_REQUIREMENTS,Alignment)==16,"address requirement fields");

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

/* Thread startup outputs used by pinned kernelbase CreateRemoteThreadEx. */
_Static_assert(sizeof(CLIENT_ID)==16,"client id pair");
_Static_assert(offsetof(CLIENT_ID,UniqueThread)==8,"thread id output");
_Static_assert(sizeof(PS_ATTRIBUTE)==32,"thread attribute stride");
_Static_assert(offsetof(PS_ATTRIBUTE,Size)==8,"attribute size");
_Static_assert(offsetof(PS_ATTRIBUTE,ValuePtr)==16,"attribute output pointer");
_Static_assert(offsetof(PS_ATTRIBUTE,ReturnLength)==24,"attribute return length");
_Static_assert(offsetof(PS_ATTRIBUTE_LIST,Attributes[2])==72,"two thread attributes");
_Static_assert(PS_ATTRIBUTE_CLIENT_ID==0x10003,"client id attribute");
_Static_assert(PS_ATTRIBUTE_TEB_ADDRESS==0x10004,"TEB attribute");
_Static_assert(THREAD_CREATE_FLAGS_CREATE_SUSPENDED==1,"initial suspension");
_Static_assert(THREAD_ALL_ACCESS==0x1fffff,"thread access mask");
_Static_assert(sizeof(THREAD_BASIC_INFORMATION)==48,"thread query size");
_Static_assert(offsetof(THREAD_BASIC_INFORMATION,ExitStatus)==0,"thread exit status");
_Static_assert(offsetof(THREAD_BASIC_INFORMATION,TebBaseAddress)==8,"thread query TEB");
_Static_assert(offsetof(THREAD_BASIC_INFORMATION,ClientId)==16,"thread query IDs");
_Static_assert(offsetof(THREAD_BASIC_INFORMATION,AffinityMask)==32,"thread affinity");
_Static_assert(offsetof(THREAD_BASIC_INFORMATION,Priority)==40,"thread priority");
_Static_assert(offsetof(THREAD_BASIC_INFORMATION,BasePriority)==44,"thread base priority");
