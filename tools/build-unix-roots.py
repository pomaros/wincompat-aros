#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build an x86 Windows private root-transfer probe; not crypto/trust acceptance."""
import argparse,hashlib,json,re,ssl,subprocess,zlib
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--wine',type=Path,required=True);p.add_argument('--llvm-bin',type=Path,required=True);p.add_argument('--bundle',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
source=a.wine.resolve();tools=a.llvm_bin.resolve();bundle=a.bundle.resolve();out=a.out.resolve()
if out.exists():p.error('fresh output required')
locked=next(x['commit'] for x in json.loads((root/'sources.lock.json').read_text())['sources'] if x['name']=='wine')
if subprocess.check_output(['git','rev-parse','HEAD'],cwd=source,text=True).strip()!=locked or subprocess.check_output(['git','status','--porcelain'],cwd=source):p.error('use clean pinned Wine headers')
der=b''.join(ssl.PEM_cert_to_DER_cert(x) for x in re.findall(r'-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----',bundle.read_text(),re.S));count=bundle.read_text().count('-----BEGIN CERTIFICATE-----');crc=zlib.crc32(der)
if not count or not der:p.error('empty bundle')
out.mkdir(parents=True);code=root/'tests/w-con/unix-roots.c';exports=root/'tests/w-con/kernel32-unix-roots.def'
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
inputs=[code,exports,bundle,Path(__file__).resolve(),*[tools/name for name in ['clang','llvm-dlltool','lld-link','llvm-readobj']]]
x={'result':'FAIL','scope':__doc__,'inputs':{str(f):sha(f) for f in inputs},'wine_headers_commit':locked,'roots':count,'bytes':len(der),'crc32':f'{crc:08x}','der_sha256':hashlib.sha256(der).hexdigest(),'stdout':f'[W-UNX] roots={count} bytes={len(der)} crc32={crc:08x} PASS\n','commands':[]}
try:
    commands=[[str(tools/'clang'),'--target=i686-w64-windows-gnu','-ffreestanding','-fno-stack-protector','-O1','-I'+str(source/'include'),'-I'+str(source/'include/msvcrt'),f'-DEXPECTED_ROOTS={count}',f'-DEXPECTED_BYTES={len(der)}',f'-DEXPECTED_CRC=0x{crc:x}u','-c',str(code),'-o',str(out/'probe.obj')],[str(tools/'llvm-dlltool'),'-m','i386','-k','-d',str(exports),'-l',str(out/'kernel32.lib')],[str(tools/'lld-link'),'/machine:x86','/subsystem:console','/entry:mainCRTStartup','/nodefaultlib','/dynamicbase','/nxcompat','/timestamp:0','/out:'+str(out/'probe.exe'),str(out/'probe.obj'),str(out/'kernel32.lib')],[str(tools/'llvm-readobj'),'--file-headers','--coff-imports',str(out/'probe.exe')]]
    for i,cmd in enumerate(commands):
        r=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/f'step-{i}.log').write_text(r.stdout+r.stderr);x['commands'].append({'argv':cmd,'exit':r.returncode})
        if r.returncode:raise RuntimeError(f'step{i} failed')
    x.update(result='PE_BUILD_PASS_NOT_EXECUTED',binary_sha256=sha(out/'probe.exe'))
except Exception as e:x['error']=str(e)
(out/'result.json').write_text(json.dumps(x,indent=2)+'\n');print(x['result'],x.get('error',''));raise SystemExit(x['result']=='FAIL')
