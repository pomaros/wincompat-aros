#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Check owned software surface transactions on HOST; optionally compile for AROS."""
import argparse,hashlib,json,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--out',type=Path,required=True);p.add_argument('--sdk',type=Path);p.add_argument('--cross',type=Path)
a=p.parse_args();root=Path(__file__).resolve().parent.parent;out=a.out.resolve()
if out.exists():p.error('fresh output required')
if bool(a.sdk)!=bool(a.cross):p.error('--sdk and --cross required together')
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
files=[root/'src/surface/store.c',root/'src/surface/store.h',root/'tests/w-gui/surface-store.c',Path(__file__).resolve()]
r={'result':'FAIL','scope':__doc__,'inputs':{str(f):sha(f) for f in files},'commands':[]};out.mkdir(parents=True)
try:
 commands=[['clang','-std=c11','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined',str(files[0]),str(files[2]),'-o',str(out/'test')],[str(out/'test')]]
 if a.sdk:
  sdk=a.sdk.resolve();cross=a.cross.resolve();r['cross_sha256']=sha(cross)
  commands.append([str(cross),'--target=aarch64-unknown-aros','-O2','-Wall','-Wextra','-Werror','-mcmodel=large','-ffreestanding','-isystem',str(sdk/'include/aros/stdc'),'-isystem',str(sdk/'include'),'-c',str(files[0]),'-o',str(out/'store-aros.o')])
 for i,cmd in enumerate(commands):
  run=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/f'{i}.log').write_text(run.stdout+run.stderr);r['commands'].append({'argv':cmd,'exit':run.returncode})
  if run.returncode:raise RuntimeError(f'command{i} failed')
  if i==1 and 'PASS surface store:' not in run.stdout:raise RuntimeError('missing workload marker')
 r['result']='HOST_PASS_AROS_OBJECT_NOT_EXECUTED' if a.sdk else 'HOST_PASS_NOT_EXECUTED'
except Exception as e:r['error']=str(e)
(out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(r['result']);raise SystemExit(r['result']=='FAIL')
