#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Extract genuine Windows GDI glyph pixels from a stopped, qualified AROS disk."""
import argparse,fcntl,hashlib,json,os,re,struct,subprocess,zlib
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--fixture-manifest',type=Path,required=True)
p.add_argument('--profile',type=Path,required=True);p.add_argument('--out',type=Path,required=True)
p.add_argument('--scale',type=int,default=16)
a=p.parse_args();profile=a.profile.resolve();out=a.out.resolve()
if out.exists():p.error('fresh output required')
if not 1<=a.scale<=32:p.error('scale must be1..32')
def sha(path):
 h=hashlib.sha256()
 with path.open('rb') as f:
  for chunk in iter(lambda:f.read(1024*1024),b''):h.update(chunk)
 return h.hexdigest()
out.mkdir(parents=True)
with (profile/'profile.lock').open('a') as lock:
 fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
 result=json.loads((profile/'result.json').read_text());verdict=json.loads((profile/'runtime/verdict.json').read_text())
 fixture=json.loads(a.fixture_manifest.read_text())
 if fixture['result']!='PE_BUILD_PASS_NOT_EXECUTED' or not fixture.get('font_proof'):raise SystemExit('font fixture manifest required')
 if fixture['binary_sha256'] not in [h for name,h in result['input_hashes'].items() if name.endswith('/console.exe')]:raise SystemExit('runtime did not execute this font fixture')
 if result['result']!='PASS_COHERENT_AROS' or verdict['result']!='PASS' or not verdict['image_kept']:raise SystemExit('qualified retained image required')
 disk=profile/'runtime/System.img'
 used=subprocess.run(['lsof',str(disk)],capture_output=True)
 if used.returncode!=1 or used.stdout:raise SystemExit('disk has live consumers or lsof failed')
 if sha(disk)!=verdict['image_after_sha256']:raise SystemExit('disk identity changed')
 command=['mcopy','-i',str(disk)+'@@67108864','::/font-glyph.pgm',str(out/'font-glyph.pgm')]
 subprocess.run(command,env={**os.environ,'MTOOLS_SKIP_CHECK':'1'},check=True)
 if sha(disk)!=verdict['image_after_sha256']:raise SystemExit('read-only extraction changed disk')
b=(out/'font-glyph.pgm').read_bytes();match=re.match(rb'P5\s+(\d+)\s+(\d+)\s+255\s',b)
if not match:raise SystemExit('invalid PGM')
w,h=map(int,match.groups());pixels=b[match.end():]
if not (0<w<=256 and 0<h<=256 and len(pixels)==w*h and min(pixels)<255 and max(pixels)==255):raise SystemExit('invalid glyph data')
def png(path,width,height,data):
 def chunk(kind,data):return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
 raw=b''.join(b'\0'+data[y*width:(y+1)*width] for y in range(height))
 path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b''))
png(out/'font-glyph.png',w,h,pixels)
zoom=b''.join(b''.join(bytes([v])*a.scale for v in pixels[y*w:(y+1)*w]) for y in range(h) for _ in range(a.scale))
png(out/'font-glyph-zoom.png',w*a.scale,h*a.scale,zoom)
receipt={'result':'REAL_WINDOWS_GDI_GLYPH_EXTRACTED_FROM_QUALIFIED_AROS_DISK','width':w,'height':h,'minimum':min(pixels),'maximum':max(pixels),'ink_pixels':sum(v<255 for v in pixels),'source_disk_sha256':verdict['image_after_sha256'],'read_only_extraction_unchanged_disk':True,'extraction_command':command,'scale':a.scale,'preview':'nearest-neighbor; original PGM and1x PNG retained','files':{str(f):sha(f) for f in out.iterdir() if f.is_file()},'tool_sha256':sha(Path(__file__).resolve()),'fixture_manifest_sha256':sha(a.fixture_manifest),'fixture_binary_sha256':fixture['binary_sha256']}
(out/'result.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps({k:receipt[k] for k in ['result','width','height','ink_pixels']}))
