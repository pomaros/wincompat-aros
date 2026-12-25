#!/bin/sh
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
set -eu
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
SDK=$BASE/Build/w-gfx-main-sdk/bin/apple-aarch64/AROS/Developer
HOST=$BASE/Build/w-gfx-main-sdk/bin/darwin-aarch64/tools
CROSS=$BASE/aros-crosstools
OUT=${1:-$BASE/Build/w-lab-task-snapshot}
mkdir -p "$OUT"
"$CROSS/bin/clang" --target=aarch64-unknown-aros -O2 -Wall -Wextra -Werror \
  -mcmodel=large -fno-pic -fno-pie -isystem "$SDK/include/aros/posixc" \
  -isystem "$SDK/include/aros/stdc" -isystem "$SDK/include" \
  -nostartfiles -nodefaultlibs -B"$HOST" -L"$SDK/lib" -L"$CROSS/lib/generic" \
  "$SDK/lib/startup.o" "$BASE/wincompat-aros/src/aros/lab-task-snapshot.c" \
  -o "$OUT/LabTaskSnapshot" -Wl,--start-group -lposixc -lstdcio -lstdc -ldos \
  -lexec -laros -lautoinit -llibinit -lutility -lamiga -larossupport \
  -Wl,--end-group -lclang_rt.builtins-aarch64
