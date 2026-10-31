#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Bind retained semantic controls to the candidate; never qualify AROS execution."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    if not __debug__:
        sys.exit('Run without Python optimization: evidence assertions are required')
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,required=True)
    parser.add_argument('--out',type=Path,required=True)
    a=parser.parse_args();core=a.source.resolve();out=a.out.resolve()
    if out.exists():parser.error('fresh output required')
    result={'result':'FAIL','scope':__doc__,'source_commit':subprocess.check_output(
        ['git','-C',str(core),'rev-parse','HEAD'],text=True).strip(),'controls':[],'receipts':{}}
    expected={
        'root-host':{'keep-user':'deny-el0','omit-uxn':'force-uxn','omit-pxn':'preserve-el1-execute','ignore-budget':'budget-refusal','unused-root':'unused-root-entry'},
        'entry-controls':{'entry-keeps-root':'runtime-trusted-root','entry-keeps-tls':'runtime-kernel-tls','return-keeps-tls':'runtime-task-tls'},
        'root-controls':{'clone-keeps-user':'guest-kernel-access'},
        'buffer-controls':{'reset-record-generation':'buffer-cross-queue-generation','stale-worker':'buffer-cross-queue-worker','foreign-domain':'buffer-foreign-domain','stale-domain':'buffer-stale-domain','foreign-page':'buffer-foreign-page','readonly-ledger':'buffer-readonly-ledger','cancel-early-release':'buffer-cross-queue-pinned'},
        'mmu-controls':{'shared-backing':'guest-data','admit-supervisor':'guest-svc','skip-protect':'completion-counts','expose-kernel':'guest-kernel-access'},
    }
    def receipt(folder):
        p=ROOT/'artifacts'/folder/'result.json';d=json.loads(p.read_text())
        result['receipts'][str(p)]=sha(p);return p.parent,d
    try:
        if subprocess.check_output(['git','-C',str(core),'status','--porcelain']):raise ValueError('candidate source dirty')
        for suite,controls in expected.items():
            folder,d=receipt('w-iso-coherent-'+suite)
            assert d['result']=='PASS' and d['source_commit']==result['source_commit']
            for name,digest in d['input_hashes'].items():assert sha(core/name)==digest,name
            rows={r['name']:r for r in d['records']}
            assert rows['baseline']['exit']==0 and rows['baseline']['result']=='PASS'
            for name,oracle in controls.items():
                r=rows[name];output=r.get('output',r.get('stdout','')).splitlines()
                assert r['exit']==1 and not r.get('timeout') and not r.get('stderr')
                assert output[-1]=='FAIL '+oracle and r['result']=='PASS'
                result['controls'].append({'suite':suite,'name':name,'oracle':output[-1]})
        folder,d=receipt('w-iso-retirement-fence-host-committed')
        assert d['result']=='PASS'
        for item in d['inputs']:
            relative=item['path'].split('/w-iso-integration-source/')[1]
            assert sha(core/relative)==item['sha256'],relative
        assertions={
            'mutant-no-idle-rescan':'Assertion failed: (!transition)',
            'mutant-wrongcpu':'Assertion failed: (detached && context == &base)',
            'mutant-early-publication':'Assertion failed: (phase==3)',
            'mutant-post-publication-read':'ERROR: AddressSanitizer: heap-use-after-free',
            'mutant-retire-during-dispatch':'Assertion failed: (!retirement_fence() && ended==2 && !flushed && !held)',
            'mutant-retire-live-task':'Assertion failed: (!retirement_fence() && ended==1 && !flushed && !held)',
            'mutant-retire-without-tlbi':'Assertion failed: (retirement_fence() && ended==3 && flushed==1 && !held)',
        }
        rows={r['name']:r for r in d['cases']}
        for name,oracle in assertions.items():
            assert not rows[name]['expected_pass'] and rows[name]['returncode']!=0
            log=folder/(name+'.log');assert oracle in log.read_text()
            result['controls'].append({'suite':'retirement','name':name,'oracle':oracle,'log_sha256':sha(log)})
        folder,d=receipt('w-iso-lifecycle-host-committed');assert d['result']=='HOST_PASS'
        helper=core/'developer/debug/test/kernel/restricted_lifecycle_host/run.py'
        module=runpy.run_path(str(helper));source=(core/'arch/aarch64-apple/kernel/restricted.c').read_text()
        extracted=''.join(module['body'](source,n) for n in ['r_slot(uintptr_t','r_lifecycle(struct','r_claim_reap(struct'])
        assert extracted==(folder/'actual/actual.inc').read_text()
        for name,digest in d['inputs'].items():
            relative=name.split('/w-iso-integration-source/')[1]
            if relative!='arch/aarch64-apple/kernel/restricted.c':assert sha(core/relative)==digest
        assertions={'duplicate-reap':('!r_claim_reap(&foreign)',79),
            'wrong-publisher':('!call(R_PUBLISH,(uintptr_t)&p,&other,&context)',66),
            'wrong-context':('!call(R_PUBLISH,(uintptr_t)&p,&owner,&foreign)',67),
            'wrong-releaser':('!call(R_RELEASED,(uintptr_t)slots[i],&other,&foreign)',81),
            'early-reuse':('!call(R_CLAIM,0,&other,&foreign)',82),
            'undrained-release':('!r_claim_reap(&foreign)',74)}
        rows={r['name']:r for r in d['variants']};assert rows['actual']['exit']==0
        for name,(oracle,line) in assertions.items():
            log=folder/name/'run.log';text=log.read_text()
            assert rows[name]['exit']!=0 and 'Assertion failed: ('+oracle+')' in text and 'line '+str(line)+'.' in text
            result['controls'].append({'suite':'lifecycle','name':name,'oracle':oracle,'log_sha256':sha(log)})
        result['lifecycle_helpers_sha256']=hashlib.sha256(extracted.encode()).hexdigest()
        result['result']='PASS_CONTROLS_ONLY'
    except Exception as error:result['error']=repr(error)
    out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({'result':result['result'],'controls':len(result['controls']),'error':result.get('error')}))
    return int(result['result']!='PASS_CONTROLS_ONLY')
if __name__=='__main__':raise SystemExit(main())
