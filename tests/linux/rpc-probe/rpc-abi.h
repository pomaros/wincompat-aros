/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * The selected MinGW rpc.h checks x86_64/ia64, omitting ARM64.
 * Select the actual Win64 ABI before rpcndr.h is parsed. */
#if !defined(_WIN64) || !defined(__aarch64__)
#error This shim applies only to Windows ARM64
#endif
#define __RPC_WIN64__
#include <rpc.h>
#undef __RPC_WIN32__
