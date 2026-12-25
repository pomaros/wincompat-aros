#!/bin/sh
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
# Build GnuTLS (with nettle and gmp) for aarch64-linux-musl into the musl
# sysroot, so Wine's Schannel, bcrypt and crypt32 have their TLS backend.
# Sources: Build/w-unix-tls/dl (gmp 6.3.0, nettle 3.10.1, gnutls 3.8.9).
set -e
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
B="$BASE/Build"
T=$B/w-unix-tls
SYSROOT=$B/w-unix-musl/aarch64
export PATH=$B/w-unix-musl/bin:/opt/homebrew/bin:$PATH
X="$BASE/aros-crosstools/bin"
# libtool must see the cross GNU-compatible linker, not macOS ld, or it builds no shared library
export CC=musl-clang AR=$X/llvm-ar RANLIB=$X/llvm-ranlib LD=$X/ld.lld NM=$X/llvm-nm OBJDUMP=$X/llvm-objdump STRIP=$X/llvm-strip lt_cv_prog_gnu_ld=yes
export CFLAGS="-O2 -fPIC" PKG_CONFIG_PATH=$SYSROOT/lib/pkgconfig PKG_CONFIG_LIBDIR=$SYSROOT/lib/pkgconfig
HOST=aarch64-linux-musl
cd $T
for f in dl/gmp-6.3.0.tar.xz dl/nettle-3.10.1.tar.gz dl/gnutls-3.8.9.tar.xz; do d=$(basename $f | sed "s/.tar.*//"); [ -d $d ] || tar xf $f; done
if [ ! -e $SYSROOT/lib/libgmp.so.10 ]; then
cd $T/gmp-6.3.0 && ./configure --host=$HOST --build=aarch64-apple-darwin --prefix=$SYSROOT --enable-shared --disable-static --disable-assembly > $T/gmp.log 2>&1 && gmake -j8 >> $T/gmp.log 2>&1
gmake install >> $T/gmp.log 2>&1
fi
echo gmp done
cd $T/nettle-3.10.1 && ./configure --host=$HOST --build=aarch64-apple-darwin --prefix=$SYSROOT --libdir=$SYSROOT/lib --enable-shared --disable-static --disable-documentation --disable-openssl --disable-assembler CPPFLAGS=-I$SYSROOT/include LDFLAGS=-L$SYSROOT/lib > $T/nettle.log 2>&1 && gmake -j8 >> $T/nettle.log 2>&1 && gmake install >> $T/nettle.log 2>&1
echo nettle done
cd $T/gnutls-3.8.9 && ./configure --host=$HOST --build=aarch64-apple-darwin --prefix=$SYSROOT --enable-shared --disable-static \
  --with-included-libtasn1 --with-included-unistring --without-p11-kit --without-tpm --without-tpm2 --without-zlib --without-brotli --without-zstd \
  --disable-tools --disable-doc --disable-tests --disable-cxx --disable-guile --without-idn --disable-nls --disable-hardware-acceleration \
  --with-default-trust-store-file=/etc/ssl/certs/ca-certificates.crt \
  CPPFLAGS=-I$SYSROOT/include LDFLAGS=-L$SYSROOT/lib > $T/gnutls.log 2>&1 && gmake -j8 >> $T/gnutls.log 2>&1 && gmake install >> $T/gnutls.log 2>&1
echo gnutls done
ls -la $SYSROOT/lib/libgnutls.so* $SYSROOT/lib/libnettle.so* $SYSROOT/lib/libhogweed.so* $SYSROOT/lib/libgmp.so*
