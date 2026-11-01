# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Bounded RGB decoding of independently captured QEMU PNG images."""
import struct,zlib

def read_png(path):
 b=path.read_bytes();assert b[:8]==b'\x89PNG\r\n\x1a\n';pos=8;data=b''
 while pos<len(b):
  size=struct.unpack_from('>I',b,pos)[0];k=b[pos+4:pos+8];v=b[pos+8:pos+8+size];pos+=size+12
  assert zlib.crc32(k+v)==struct.unpack_from('>I',b,pos-4)[0], 'PNG CRC mismatch'
  if k==b'IHDR':w,h,depth,color,_,_,interlace=struct.unpack('>2I5B',v);assert 0<w<=4096 and 0<h<=4096 and depth==8 and color in (2,6) and not interlace
  if k==b'IDAT':data+=v
 bpp=3 if color==2 else 4;stride=w*bpp;expected=h*(stride+1);decoder=zlib.decompressobj();raw=decoder.decompress(data,expected+1);assert len(raw)==expected and decoder.eof and not decoder.unused_data; prev=bytes(stride);rgb=bytearray();at=0
 for _ in range(h):
  mode=raw[at];row=bytearray(raw[at+1:at+1+stride]);at+=stride+1
  for x in range(stride):
   a=row[x-bpp] if x>=bpp else 0;c=prev[x-bpp] if x>=bpp else 0;up=prev[x]
   if mode==0:n=0
   elif mode==1:n=a
   elif mode==2:n=up
   elif mode==3:n=(a+up)//2
   else:
    assert mode==4;t=a+up-c;ds=[abs(t-a),abs(t-up),abs(t-c)];n=[a,up,c][ds.index(min(ds))]
   row[x]=(row[x]+n)&255
  if bpp==3:rgb.extend(row)
  else:
   for x in range(w):rgb.extend(row[x*4:x*4+3])
  prev=row
 return w,h,bytes(rgb)

