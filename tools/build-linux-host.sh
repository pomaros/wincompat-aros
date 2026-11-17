#!/bin/sh
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
# Build the native LinuxHost controller (Linux personality for restricted domains).
# AROS_BUILD selects the SDK; API_INCLUDE must match its composed core headers.
set -e
BASE=/Users/jkn/Source/aros-project
B=${AROS_BUILD:-$BASE/Build/w-gfx-main-sdk}
SDK=$B/bin/apple-aarch64/AROS/Developer
HOST=$B/bin/darwin-aarch64/tools
CROSS=$BASE/aros-crosstools
API=${API_INCLUDE:-$BASE/aros-core/arch/aarch64-apple/include}
SRC=$BASE/wincompat-aros/src/linux
OUT=${1:-$BASE/Build/w-linux-host}
if [ ! -f "$API/aros/apple/restricted.h" ]; then
  echo "missing restricted-domain API header under $API" >&2
  exit 2
fi
if [ ! -f "$SDK/lib/startup.o" ]; then
  echo "missing SDK startup under $SDK; select AROS_BUILD" >&2
  exit 2
fi
mkdir -p "$OUT"
"$CROSS/bin/clang" --target=aarch64-unknown-aros -O2 -g -Wall -Wno-unused-function -mcmodel=large -fno-pic -fno-pie \
  -I"$API" -I"$BASE/aros-core/workbench/devs/AHI/Include/C" -isystem "$SDK/include/aros/posixc" -isystem "$SDK/include/aros/stdc" -isystem "$SDK/include" \
  -nostartfiles -nodefaultlibs -B"$HOST" -L"$SDK/lib" -L"$CROSS/lib/generic" "$SDK/lib/startup.o" \
  "$SRC/host.c" "$SRC/fdtable.c" "$SRC/mem.c" "$SRC/fs.c" "$SRC/ipc.c" "$SRC/ntsync.c" "$SRC/elf.c" "$SRC/display.c" "$SRC/oss.c" "$SRC/net.c" "$SRC/dosio.c" "$SRC/gdbstub.c" "$SRC/stub.S" \
  -o "$OUT/LinuxHost" \
  -Wl,--start-group -lpthread -lposixc -lstdcio -lstdc -ldos -lexec -laros -lautoinit -llibinit -lutility -lamiga -larossupport -lintuition -lkeymap -lgraphics -lcybergraphics -Wl,--end-group \
  -lclang_rt.builtins-aarch64
ls -la "$OUT/LinuxHost"
