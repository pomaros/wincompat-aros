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
  [str(out/'test'),*[str(f) for f in inputs[5:9]],*exports,'8664']]
 for i,cmd in enumerate(commands):
  run=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/f'step-{i}.log').write_text(run.stdout+run.stderr)
  r['commands'].append({'argv':cmd,'exit':run.returncode});assert run.returncode==0 and not run.stderr
 assert 'PASS synthetic hybrid fixups:' in run.stdout and 'PASS real ARM64X projection:' in run.stdout and run.stdout.count('PASS real machine admission ')==4
 assert {str(f):sha(f) for f in inputs}==r['inputs']
 r['result']='HOST_HYBRID_PROJECTION_PASS_NOT_EXECUTED'
except Exception as error:r['error']=str(error)
(out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(r['result'],r.get('error',''));raise SystemExit(r['result']=='FAIL')
