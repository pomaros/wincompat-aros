#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Check actual Box64EC/Wine import graph against LLVM metadata; no Windows execution."""
import argparse,hashlib,json,re,struct,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
for name in ('hybrid','translator','readobj','out'):p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();out=a.out.resolve()
if out.exists():p.error('fresh output required')
out.mkdir(parents=True);sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
files=[Path(__file__).resolve(),ROOT/'src/pe/image.c',ROOT/'src/pe/image.h',ROOT/'src/pe/hybrid.c',ROOT/'tests/pe/ec-imports.c',a.hybrid.resolve(),a.translator.resolve(),a.readobj.resolve()]
r={'result':'FAIL','scope':__doc__,'inputs':{str(f):sha(f) for f in files},'commands':[]}
try:
 inspections=[]
 for name,path in [('ntdll',a.hybrid),('box64ec',a.translator)]:
  cmd=[str(a.readobj.resolve()),'--coff-imports','--coff-exports','--coff-load-config',str(path.resolve())]
  run=subprocess.run(cmd,capture_output=True,text=True,timeout=30);(out/(name+'-llvm.txt')).write_text(run.stdout+run.stderr)
  r['commands'].append({'argv':cmd,'exit':run.returncode});assert not run.returncode and not run.stderr
  inspections.append(run.stdout)
 native,box=inspections;alternate=native.split('HybridObject {',1)[1]
 exports={name:int(rva,16) for name,rva in re.findall(r'Name: (\S+)\s+RVA: (0x[0-9a-fA-F]+)',alternate)}
 imported=re.findall(r'Symbol: (\S+) \(',box);assert imported and 'Name: ntdll.dll' in box
 iat=int(re.search(r'ImportAddressTableRVA: (0x[0-9a-fA-F]+)',box)[1],16)
 redirects={int(src,16):int(dst,16) for src,dst in re.findall(r'(0x[0-9a-fA-F]+) -> (0x[0-9a-fA-F]+)',box.split('RedirectionMetadata [',1)[1].split(']',1)[0])}
 box_exports={name:int(rva,16) for name,rva in re.findall(r'Name: (\S+)\s+RVA: (0x[0-9a-fA-F]+)',box)}
 commands=[['clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-g','-I'+str(ROOT/'src/pe'),str(files[1]),str(files[3]),str(files[4]),'-o',str(out/'test')],
  [str(out/'test'),str(a.hybrid.resolve()),str(a.translator.resolve()),str(len(imported)),str(out)]]
 for i,cmd in enumerate(commands):
  run=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/f'step-{i}.log').write_text(run.stdout+run.stderr)
  r['commands'].append({'argv':cmd,'exit':run.returncode});assert not run.returncode and not run.stderr
 actual={int(at,16):int(value,16) for at,value in re.findall(r'^IAT ([0-9a-f]+) ([0-9a-f]+)$',run.stdout,re.M)}
 expected={iat+i*8:0x200000000+exports[name] for i,name in enumerate(imported)}
 assert actual==expected,'IAT differs from independent LLVM export lookup'
 entries=[]
 for name,src,dst in re.findall(r'^EXPORT (\S+) ([0-9a-f]+) ([0-9a-f]+)$',run.stdout,re.M):
  source,target=int(src,16),int(dst,16);assert source==box_exports[name] and target==redirects.get(source,source)
  entries.append({'name':name,'source':source,'target':target})
 assert len(entries)==10
 source,target=[int(x,16) for x in re.search(r'^ENTRY ([0-9a-f]+) ([0-9a-f]+)$',run.stdout,re.M).groups()]
 raw=a.translator.read_bytes();pe=struct.unpack_from('<I',raw,60)[0]
 assert source==struct.unpack_from('<I',raw,pe+24+16)[0] and target==redirects[source]
 entries.append({'name':'DllMainCRTStartup','source':source,'target':target})
 assert 'PASS actual hybrid imports:' in run.stdout
 r['ec_graph']={'ntdll_base':0x200000000,'translator_base':0x210000000,'iat':[{'rva':at,'value':value} for at,value in expected.items()],'entries':entries,'auxiliary_iat_preserved':True}
 ranges=[]
 for module,base,text in [('ntdll',0x200000000,alternate),('box64ec',0x210000000,box)]:
  code=text.split('CodeMap [',1)[1].split(']',1)[0]
  for start,end in re.findall(r'(0x[0-9a-fA-F]+) - (0x[0-9a-fA-F]+)\s+ARM64EC',code):
   ranges.append({'module':module,'start':base+int(start,16),'end':base+int(end,16)})
 assert ranges and {x['module'] for x in ranges}=={'ntdll','box64ec'}
 limit=0x500000000
 for active in (2,1,0):
  expected_bitmap=bytearray((limit//4096+7)//8)
  for region in ranges:
   if not active or (active==1 and region['module']=='box64ec'):continue
   for page in range(region['start']//4096,(region['end']+4095)//4096):expected_bitmap[page//8]|=1<<(page%8)
  assert (out/f'bitmap-{active}.bin').read_bytes()==expected_bitmap,('independent EC bitmap mismatch',active)
 r['ec_graph']['bitmap_limit']=limit;r['ec_graph']['ec_ranges']=ranges
 r['outputs']={str(out/name):sha(out/name) for name in ('ntdll-llvm.txt','box64ec-llvm.txt','step-1.log','bitmap-2.bin','bitmap-1.bin','bitmap-0.bin')}
 assert r['inputs']=={str(f):sha(f) for f in files}
 r['result']='HOST_BOX64EC_IMPORT_GRAPH_PASS_NOT_EXECUTED'
except Exception as error:r['error']=str(error)
(out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(r['result'],r.get('error',''));raise SystemExit(r['result']=='FAIL')
