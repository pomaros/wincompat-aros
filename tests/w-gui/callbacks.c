/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define __WINESRC__
#include <ntstatus.h>
#define WIN32_NO_STATUS
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <winternl.h>
#include <ntuser.h>
#define mainCRTStartup wcon_mainCRTStartup
static DWORD WINAPI callback_wait(HANDLE, DWORD);
#define WaitForSingleObject callback_wait
#include "../w-con/console.c"
#undef mainCRTStartup
#undef WaitForSingleObject
C_ASSERT(offsetof(TEB, GdiTebBatch) + 15 * sizeof(void *) == 0x368);
C_ASSERT(NtUserCallCount == 256);
extern NTSTATUS __wine_aros_user_callback(ULONG, const void *, ULONG, void **, ULONG *);
static NTSTATUS WINAPI inner(void *args, ULONG len)
{
    if (len != sizeof(ULONG) || *(ULONG *)args != 42) fail(71);
    *(ULONG *)args = 73;
    NtCallbackReturn(args, len, 0x1234);
    fail(72); return 0;
}
static NTSTATUS WINAPI outer(void *args, ULONG len)
{
    ULONG input=42, size=0;
    void *output=0;
    if (len != sizeof(ULONG) || *(ULONG *)args != 17) fail(73);
    if (__wine_aros_user_callback(1, &input, sizeof(input), &output, &size) != 0x1234) fail(74);
    if (size != sizeof(input) || !output || *(ULONG *)output != 73 || input != 42) fail(75);
    /* Ordinary return exercises original KiUserCallbackDispatcherReturn. */
    return 0x5678;
}
/* Run the same nested path on both original W-CON workers. */
static DWORD WINAPI callback_wait(HANDLE handle, DWORD timeout)
{
    DWORD result=WaitForSingleObject(handle, timeout);
    ULONG input=17, size=99;
    void *output=(void *)1;
    if (result != WAIT_OBJECT_0) return result;
    if (*(void **)((char *)NtCurrentTeb()+0x368)) fail(83);
    if (__wine_aros_user_callback(0, &input, sizeof(input), &output, &size) != 0x5678) fail(84);
    if (output || size || input != 17 || *(void **)((char *)NtCurrentTeb()+0x368)) fail(85);
    return result;
}
void mainCRTStartup(void)
{
    static KERNEL_CALLBACK_PROC table[NtUserCallCount];
    ULONG input=17, size=99;
    void *output=(void *)1;
    table[0]=outer; table[1]=inner;
    NtCurrentTeb()->Peb->KernelCallbackTable=table;
    if (NtCallbackReturn(0, 0, 0) != STATUS_NO_CALLBACK_ACTIVE) fail(76);
    if (__wine_aros_user_callback(256, &input, sizeof(input), &output, &size) != STATUS_INVALID_PARAMETER) fail(77);
    if (__wine_aros_user_callback(2, &input, sizeof(input), &output, &size) != STATUS_INVALID_PARAMETER) fail(78);
    if (__wine_aros_user_callback(0, 0, sizeof(input), &output, &size) != STATUS_INVALID_PARAMETER) fail(86);
    if (__wine_aros_user_callback(0, &input, sizeof(input), 0, &size) != STATUS_INVALID_PARAMETER) fail(87);
    if (__wine_aros_user_callback(0, &input, 0xffffffff, &output, &size) != STATUS_STACK_OVERFLOW) fail(88);
    if (output != (void *)1 || size != 99 || *(void **)((char *)NtCurrentTeb()+0x368)) fail(89);
    if (__wine_aros_user_callback(0, &input, sizeof(input), &output, &size) != 0x5678) fail(79);
    if (output || size || input != 17) fail(80);
    if (*(void **)((char *)NtCurrentTeb()+0x368)) fail(81);
    if (NtCallbackReturn(0, 0, 0) != STATUS_NO_CALLBACK_ACTIVE) fail(82);
    wcon_mainCRTStartup();
}
