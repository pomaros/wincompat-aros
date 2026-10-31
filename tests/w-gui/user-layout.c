/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Pinned Wine ABI checks for the GUI callback boundary; no runtime claim.
 */
#define __WINESRC__
#include <stdarg.h>
#include <stddef.h>
#include <windef.h>
#include <winbase.h>
#include <winternl.h>
#include <ntuser.h>
#include "win32syscalls.h"
#define SYSCALL_ENTRY(id,name,args) wgui_id_##name = id,
enum { ALL_SYSCALLS };
#undef SYSCALL_ENTRY
_Static_assert(sizeof(void *)==8,"Windows ARM64 pointers");
_Static_assert(NTUSER_NB_PROCS==17 && NTUSER_NB_WORKERS==11,"client table counts");
_Static_assert(sizeof(ntuser_client_func_ptr)==8,"client slot stride");
_Static_assert(sizeof(struct ntuser_client_procs_table)==360,"complete table size");
_Static_assert(offsetof(struct ntuser_client_procs_table,W)==136,"Unicode table offset");
_Static_assert(offsetof(struct ntuser_client_procs_table,workers)==272,"worker table offset");
_Static_assert(NTUSER_WNDPROC_BUTTON==7 && NTUSER_WNDPROC_EDIT==11,"control indexes");
_Static_assert(offsetof(TEB,Peb)==0x60,"TEB process pointer");
_Static_assert(offsetof(PEB,KernelCallbackTable)==0x58,"Windows callback table");
_Static_assert(wgui_id_NtUserInitializeClientPfnArrays==0x147a,"pinned GUI syscall");
