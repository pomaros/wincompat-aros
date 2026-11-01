#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Sanitized HOST hybrid image projection, never execute Windows code."""
import argparse,hashlib,json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
for name in ('out','hybrid','x64','translator','arm64','readobj'):p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();out=a.out.resolve()
if out.exists():p.error('fresh output required')
out.mkdir(parents=True)
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
inputs=[root/'src/pe/image.c',root/'src/pe/image.h',root/'src/pe/hybrid.c',root/'tests/pe/hybrid.c',Path(__file__).resolve(),a.hybrid.resolve(),a.x64.resolve(),a.translator.resolve(),a.arm64.resolve(),a.readobj.resolve()]
r={'result':'FAIL','scope':__doc__,'inputs':{str(f):sha(f) for f in inputs},'commands':[]}
try:
 cmd=[str(a.readobj.resolve()),'--coff-exports','--coff-load-config',str(a.hybrid.resolve())]
 run=subprocess.run(cmd,capture_output=True,text=True,timeout=30);(out/'independent-llvm.txt').write_text(run.stdout+run.stderr)
 r['commands'].append({'argv':cmd,'exit':run.returncode});assert run.returncode==0 and not run.stderr
 exports=re.findall(r'Name: LdrInitializeThunk\s+RVA: (0x[0-9a-fA-F]+)',run.stdout)
 assert len(exports)==2 and exports[0]!=exports[1],exports
 r['independent_export_views']=exports
 commands=[['clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-g','-I'+str(root/'src/pe'),str(inputs[0]),str(inputs[2]),str(inputs[3]),'-o',str(out/'test')],
  [str(out/'test'),*[str(f) for f in inputs[5:9]],*exports,'8664',str(out)]]
 for i,cmd in enumerate(commands):
  run=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/f'step-{i}.log').write_text(run.stdout+run.stderr)
  r['commands'].append({'argv':cmd,'exit':run.returncode});assert run.returncode==0 and not run.stderr
 assert 'PASS synthetic hybrid fixups:' in run.stdout and 'PASS real ARM64X projection:' in run.stdout and run.stdout.count('PASS real machine admission ')==4
 # LLVM independently enumerates the alternate-view base relocation targets.
 cmd=[str(a.readobj.resolve()),'--coff-basereloc',str(a.hybrid.resolve())]
 inspection=subprocess.run(cmd,capture_output=True,text=True,timeout=30)
 (out/'independent-relocations.txt').write_text(inspection.stdout+inspection.stderr)
 r['commands'].append({'argv':cmd,'exit':inspection.returncode});assert inspection.returncode==0 and not inspection.stderr
 alternate=inspection.stdout.rsplit('BaseReloc [',1)[1]
 targets=[int(x,16) for x in re.findall(r'Type: DIR64\s+Address: (0x[0-9a-fA-F]+)',alternate)]
 types=set(re.findall(r'Type: (\w+)',alternate));assert types<={'DIR64','ABSOLUTE'} and targets
 assert len(targets)==len(set(targets)),'oracle expects unique target locations'
 preferred=(out/'preferred.bin').read_bytes()
 for name,base in [('higher.bin',0x200000000),('lower.bin',0x100000000)]:
  expected=bytearray(preferred)
  for address in targets:
   assert address+8<=len(expected)
   value=(int.from_bytes(preferred[address:address+8],'little')+base-0x180000000)&((1<<64)-1)
   expected[address:address+8]=value.to_bytes(8,'little')
  actual=(out/name).read_bytes();assert actual==expected,('independent relocation mismatch',name)
 r['independent_relocations']={'targets':len(targets),'bases':[0x200000000,0x100000000],'whole_image_comparison':True}
 assert 'PASS synthetic hybrid relocation:' in run.stdout and 'PASS real hybrid relocation:' in run.stdout
 assert {str(f):sha(f) for f in inputs}==r['inputs']
 r['outputs']={str(out/name):sha(out/name) for name in ('preferred.bin','higher.bin','lower.bin','independent-relocations.txt')}
 r['result']='HOST_HYBRID_RELOCATION_PASS_NOT_EXECUTED'
except Exception as error:r['error']=str(error)
(out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(r['result'],r.get('error',''));raise SystemExit(r['result']=='FAIL')
