#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Bind independent GUI inspection addresses to exact local ARM64 PE bytes."""
import argparse,hashlib,json,struct,re
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--map',type=Path);p.add_argument('--dll',type=Path,required=True);p.add_argument('--editor',type=Path);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
if a.out.exists():p.error('fresh location receipt required')
class PE:
 def __init__(self,path):
  self.path=path.resolve();self.data=self.path.read_bytes();d=self.data;pe=struct.unpack_from('<I',d,60)[0]
  assert d[:2]==b'MZ' and d[pe:pe+4]==b'PE\0\0' and struct.unpack_from('<H',d,pe+4)[0]==0xaa64
  self.opt=pe+24;assert struct.unpack_from('<H',d,self.opt)[0]==0x20b
  n=struct.unpack_from('<H',d,pe+6)[0];size=struct.unpack_from('<H',d,pe+20)[0];self.sections=[]
  for i in range(n):
   pos=self.opt+size+i*40;vsize,va,rawsize,offset=struct.unpack_from('<IIII',d,pos+8);flags=struct.unpack_from('<I',d,pos+36)[0];self.sections.append((va,rawsize,offset,flags))
 def offset(self,rva):
  for va,size,offset,flags in self.sections:
   if va<=rva<va+size:return offset+rva-va
  raise ValueError('unbacked RVA')
 def signature(self,signature):
  b=bytes.fromhex(signature);hits=[]
  for va,size,offset,flags in self.sections:
   if not flags&0x20000000:continue
   pos=offset
   while True:
    pos=self.data.find(b,pos,offset+size)
    if pos<0:break
    hits.append(va+pos-offset);pos+=1
  assert len(hits)==1,hits
  return hits[0]
 def export(self,name):
  rva=struct.unpack_from('<I',self.data,self.opt+112)[0];off=self.offset(rva)
  number=struct.unpack_from('<I',self.data,off+24)[0];funcs,names,ords=struct.unpack_from('<III',self.data,off+28)
  for i in range(number):
   pos=self.offset(struct.unpack_from('<I',self.data,self.offset(names)+4*i)[0]);end=self.data.index(0,pos)
   if self.data[pos:end].decode()==name:
    ordinal=struct.unpack_from('<H',self.data,self.offset(ords)+2*i)[0];return struct.unpack_from('<I',self.data,self.offset(funcs)+4*ordinal)[0]
  raise ValueError('missing export '+name)
dll=PE(a.dll);packet='f353bda9f57b01a9f25b02a9f50300aa54be41f9540300b4350300b4090080d2';flush='ff0302d1f35302a9f55b03a9f76304a9f96b05a9fb7306a9'
flush_rva=dll.signature(flush) if not a.map else int(re.search(r'\saros_surface_flush\s+([0-9a-fA-F]+)\s',a.map.read_text()).group(1),16)-struct.unpack_from('<Q',dll.data,dll.opt+24)[0]
assert dll.data[dll.offset(flush_rva):dll.offset(flush_rva)+len(bytes.fromhex(flush))]==bytes.fromhex(flush)
r={'dll':str(dll.path),'dll_sha256':hashlib.sha256(dll.data).hexdigest(),'packet_rva':dll.signature(packet),'packet_signature':packet,'flush_rva':flush_rva,'flush_signature':flush}
if a.map:r['map_sha256']=hashlib.sha256(a.map.read_bytes()).hexdigest()
if a.editor:
 editor=PE(a.editor);r['editor']=str(editor.path);r['editor_sha256']=hashlib.sha256(editor.data).hexdigest();r['editor_probe_rva']=editor.export('GuiKeyProbeState')
a.out.parent.mkdir(parents=True,exist_ok=True);a.out.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r))
