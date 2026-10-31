#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Sanitized HOST test for bootstrap PE layout/relocations; never execute PE code."""
import argparse,hashlib,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,required=True)
    p.add_argument('--pe',type=Path,action='append',default=[])
    a=p.parse_args();out=a.out.resolve()
    if out.exists():p.error('fresh output required')
    out.mkdir(parents=True)
    inputs=[ROOT/'src/pe/image.c',ROOT/'src/pe/image.h',ROOT/'tests/pe/image.c',Path(__file__)]+[x.resolve() for x in a.pe]
    def hashes():return {str(x):hashlib.sha256(x.read_bytes()).hexdigest() for x in inputs}
    result={'result':'FAIL','scope':__doc__,'inputs':hashes(),'commands':[]}
    try:
        commands=[['clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-g',
            '-I'+str(ROOT/'src/pe'),str(inputs[0]),str(inputs[2]),'-o',str(out/'test')],
            [str(out/'test')]+[str(x.resolve()) for x in a.pe]]
        for i,cmd in enumerate(commands):
            run=subprocess.run(cmd,capture_output=True,text=True,timeout=60)
            (out/f'step-{i}.log').write_text(run.stdout+run.stderr)
            result['commands'].append({'command':cmd,'exit':run.returncode})
            if run.returncode or run.stderr:raise RuntimeError(f'step {i} failed or emitted diagnostics')
        if 'PASS synthetic ARM64 PE:' not in run.stdout or run.stdout.count('PASS materialized ')!=len(a.pe):
            raise RuntimeError('missing fixture or real-module checks')
        if 'PASS ordinal import,' not in run.stdout or (len(a.pe)==4 and 'PASS bound real Wine graph modules=4' not in run.stdout):
            raise RuntimeError('missing import/forwarder checks')
        if hashes()!=result['inputs']:raise RuntimeError('inputs changed')
        result['result']='HOST_PASS_NOT_EXECUTED'
    except Exception as e:result['error']=str(e)
    (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(result['result'],result.get('error',''))
    return result['result']!='HOST_PASS_NOT_EXECUTED'
if __name__=='__main__':raise SystemExit(main())
