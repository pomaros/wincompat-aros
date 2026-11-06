#!/bin/sh
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
# Build FreeType 2.14.3 (references/freetype-wincompat) for aarch64-linux-musl
# into the musl sysroot, so Wine's gdi32/win32u render TrueType text.
set -e
B=/Users/jkn/Source/aros-project/Build
SRC=/Users/jkn/Source/aros-project/references/freetype-wincompat
SYSROOT=$B/w-unix-musl/aarch64
OUT=$B/w-unix-freetype
X=/Users/jkn/Source/aros-project/aros-crosstools/bin
rm -rf $OUT && mkdir -p $OUT
cmake -S $SRC -B $OUT -G Ninja -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
  -DCMAKE_C_COMPILER=$B/w-unix-musl/bin/musl-clang -DCMAKE_AR=$X/llvm-ar -DCMAKE_RANLIB=$X/llvm-ranlib \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$SYSROOT -DBUILD_SHARED_LIBS=ON \
  -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON > $OUT/configure.log 2>&1
ninja -C $OUT > $OUT/build.log 2>&1
ninja -C $OUT install >> $OUT/build.log 2>&1
ls -la $SYSROOT/lib/libfreetype.so*
