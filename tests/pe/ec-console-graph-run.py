#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Inspect and bind the actual five-module x64 console graph on HOST; never execute it."""
import argparse,hashlib,json,re,struct,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
for name in ('console','ntdll','kernel32','kernelbase','translator','readobj','out'):p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();out=a.out.resolve()
if out.exists():p.error('fresh output required')
out.mkdir(parents=True);sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
binary=[getattr(a,name).resolve() for name in ('console','ntdll','kernel32','kernelbase','translator')]
files=[Path(__file__).resolve(),ROOT/'tests/pe/ec-console-graph.c',ROOT/'src/pe/image.c',ROOT/'src/pe/image.h',ROOT/'src/pe/hybrid.c',a.readobj.resolve(),*binary]
names=['console.exe','ntdll.dll','kernel32.dll','kernelbase.dll','box64ec.dll'];bases=[0x204000000,0x200000000,0x208000000,0x20c000000,0x210000000]
r={'result':'FAIL','scope':__doc__,'inputs':{str(f):sha(f) for f in files},'commands':[]}
try:
 views=[]
 for i,path in enumerate(binary):
  cmd=[str(a.readobj.resolve()),'--coff-imports','--coff-exports','--coff-load-config',str(path)]
  run=subprocess.run(cmd,capture_output=True,text=True,timeout=30);(out/f'llvm-{i}.txt').write_text(run.stdout+run.stderr)
  r['commands'].append({'argv':cmd,'exit':run.returncode});assert not run.returncode and not run.stderr
  views.append(run.stdout.split('HybridObject {',1)[-1])
 commands=[['clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-g','-I'+str(ROOT/'src/pe'),str(files[1]),str(files[2]),str(files[4]),'-o',str(out/'test')],
  [str(out/'test'),*[str(f) for f in binary],str(out)]]
 for i,cmd in enumerate(commands):
  run=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/f'step-{i}.log').write_text(run.stdout+run.stderr)
  r['commands'].append({'argv':cmd,'exit':run.returncode});assert not run.returncode and not run.stderr
 exports=[]
 for view in views:
  table={}
  for block in re.findall(r'Export \{(.*?)\}',view,re.S):
   name=re.search(r'Name: (\S+)',block);ordinal=re.search(r'Ordinal: (\d+)',block)
   rva=re.search(r'RVA: (0x[0-9a-fA-F]+)',block);forward=re.search(r'ForwardedTo: (\S+)',block)
   assert rva or forward
   value=int(rva[1],16) if rva else forward[1]
   if name:table[name[1]]=value
   if ordinal:table['#'+ordinal[1]]=value
  exports.append(table)
 before=[(out/f'before-{i}.bin').read_bytes() for i in range(5)]
 def resolve(module,name,depth=0):
  assert depth<32
  i=names.index(module.lower());target=exports[i][name]
  if isinstance(target,str):
   dll,symbol=target.rsplit('.',1)
   return resolve(dll+'.dll' if not dll.lower().endswith('.dll') else dll,symbol,depth+1)
  return bases[i]+target
 expected={};counts=[]
 for i,v in enumerate(views):
  count=0
  for block in re.findall(r'Import \{(.*?)\}',v,re.S):
   dll=re.search(r'Name: (\S+)',block)[1];iat=int(re.search(r'ImportAddressTableRVA: (0x[0-9a-fA-F]+)',block)[1],16)
   symbols=re.findall(r'Symbol: (\S+) \(',block);assert symbols
   for j,symbol in enumerate(symbols):expected[(i,iat+j*8)]=resolve(dll,symbol)
   count+=len(symbols)
  counts.append(count)
 actual={(int(i),int(at,16)):int(value,16) for i,at,value in re.findall(r'^IAT (\d+) ([0-9a-f]+) ([0-9a-f]+)$',run.stdout,re.M)}
 assert actual==expected,'full graph IAT differs from independent LLVM export resolution'
 for i,image in enumerate(before):
  patched=bytearray(image)
  for (module,slot),value in expected.items():
   if module==i:patched[slot:slot+8]=value.to_bytes(8,'little')
  assert patched==(out/f'after-{i}.bin').read_bytes(),('unexpected binding write',names[i])
 bitmap=bytearray(0x500000000//4096//8);ranges=[]
 for i,v in enumerate(views):
  if i==0:continue
  code=v.split('CodeMap [',1)[1].split(']',1)[0]
  for lo,hi in re.findall(r'(0x[0-9a-fA-F]+) - (0x[0-9a-fA-F]+)\s+ARM64EC',code):
   lo,hi=bases[i]+int(lo,16),bases[i]+int(hi,16);ranges.append({'module':names[i],'start':lo,'end':hi})
   for page in range(lo//4096,(hi+4095)//4096):bitmap[page//8]|=1<<(page%8)
 assert bitmap==(out/'bitmap-5.bin').read_bytes()
 assert counts[0]==13 and len(expected)==len(actual) and 'PASS complete x64 console graph modules=5' in run.stdout
 r['graph']={'names':names,'bases':bases,'imports_per_module':counts,'imports':len(expected),'application_imports':13,'whole_image_binding_comparison':True,'independent_bitmap':True,'ec_ranges':ranges}
 r['outputs']={str(f):sha(f) for f in out.glob('*.bin')}
 assert r['inputs']=={str(f):sha(f) for f in files}
 r['result']='HOST_X64_CONSOLE_GRAPH_PASS_NOT_EXECUTED'
except Exception as error:r['error']=str(error)
(out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(r['result'],r.get('error',''));raise SystemExit(r['result']=='FAIL')
