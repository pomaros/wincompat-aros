#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""HOST PE32 admission/relocation/import checks, including actual application binaries; no execution."""
import argparse,hashlib,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--out',type=Path,required=True)
p.add_argument('--pe',type=Path,action='append',default=[])
a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
inputs=[ROOT/'src/pe/image.c',ROOT/'src/pe/image.h',Path(__file__).resolve(),Path(__file__).with_name('pe32.c').resolve(),*[x.resolve() for x in a.pe]]
hashes=lambda:{str(f):hashlib.sha256(f.read_bytes()).hexdigest() for f in inputs}
r={'result':'FAIL','scope':__doc__,'inputs':hashes(),'commands':[]}
try:
 commands=[['clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-g','-I'+str(ROOT/'src/pe'),str(inputs[0]),str(inputs[3]),'-o',str(out/'test')],[str(out/'test'),*[str(x.resolve()) for x in a.pe]]]
 for i,cmd in enumerate(commands):
  call=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/f'step-{i}.log').write_text(call.stdout+call.stderr);r['commands'].append({'argv':cmd,'exit':call.returncode})
  assert call.returncode==0 and not call.stderr,f'step{i} failed or emitted diagnostics'
 assert 'PASS PE32 headers,' in call.stdout and 'PASS PE32 named/ordinal imports,' in call.stdout
 assert call.stdout.count('PASS real PE32 materialized')==len(a.pe)
 assert hashes()==r['inputs'],'inputs changed'
 r['result']='HOST_PE32_PASS_NOT_EXECUTED'
except Exception as e:r['error']=str(e)
(out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(r['result'],r.get('error',''));raise SystemExit(r['result']=='FAIL')
