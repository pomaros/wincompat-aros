#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Sanitized bounded PEM/DER snapshot checks; no X.509 or trust validation."""
import argparse,hashlib,json,re,ssl,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--bundle',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
bundle=a.bundle.resolve();out=a.out.resolve()
if out.exists():p.error('use fresh output')
out.mkdir(parents=True);(out/'der').mkdir()
sources=[root/'src/certs/store.c',root/'src/certs/store.h',root/'tests/certs/store.c',Path(__file__).resolve(),bundle]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
x={'result':'FAIL','scope':__doc__,'inputs':{str(f):sha(f) for f in sources},'commands':[]}
try:
    commands=[['clang','-std=c11','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined',str(sources[0]),str(sources[2]),'-o',str(out/'test')],[str(out/'test'),str(bundle),str(out/'der')]]
    for i,cmd in enumerate(commands):
        r=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/f'step-{i}.log').write_text(r.stdout+r.stderr);x['commands'].append({'argv':cmd,'exit':r.returncode})
        if r.returncode or r.stderr:raise RuntimeError(f'step{i} failed')
    expected=[ssl.PEM_cert_to_DER_cert(m) for m in re.findall(r'-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----',bundle.read_text(),re.S)]
    actual=[f.read_bytes() for f in sorted((out/'der').glob('*.der'))]
    if not expected or expected!=actual:raise RuntimeError('C snapshots differ from independent Python decoder')
    if x['inputs']!={str(f):sha(f) for f in sources}:raise RuntimeError('inputs changed')
    x.update(result='HOST_CERT_PEM_PASS_NOT_TRUST_VALIDATED',certificates=len(actual),der_sha256=hashlib.sha256(b''.join(actual)).hexdigest())
except Exception as e:x['error']=str(e)
(out/'result.json').write_text(json.dumps(x,indent=2)+'\n');print(x['result'],x.get('error',''));raise SystemExit(x['result']=='FAIL')
