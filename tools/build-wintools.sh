#!/bin/bash
# Build the small Windows test tools (loadtest) for i386 and aarch64 with Wine's winegcc.
set -e
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
B="$BASE"
W=$B/Build/w-unix-wine
TT=$B/Build/w-con-wine-tools/tools
OUT=$B/Build/w-linux-tools
mkdir -p "$OUT" "$W/tools/winebuild"
ln -sf "$TT/winebuild/winebuild" "$W/tools/winebuild/winebuild"
export PATH=/opt/homebrew/opt/llvm/bin:$PATH
for a in i386:i686 aarch64:aarch64; do
  arch=${a%%:*}; tgt=${a##*:}
  L=()
  for d in kernel32 msvcrt ucrtbase winecrt0 ntdll; do L+=("-L$W/dlls/$d/$arch-windows"); done
  "$TT/winegcc/winegcc" --wine-objdir "$W" -b "$tgt-windows" -mconsole -municode -fno-stack-protector \
    -I "$B/references/wine-wincompat/include" -I "$B/references/wine-wincompat/include/msvcrt" \
    -o "$OUT/loadtest-$arch.exe" "$B/wincompat-aros/src/linux/tests/loadtest.c" "${L[@]}" -lwinecrt0 -lucrtbase -lkernel32 2>&1 | grep -v warning || true
done
ls -la "$OUT"
