#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Package an isolated coherent QEMU disk for restricted-task qualification."""
import argparse,fcntl,hashlib,json,shutil,subprocess,sys
from pathlib import Path
BASE=Path(__file__).resolve().parents[2]
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build',type=Path,required=True)
    p.add_argument('--efi',type=Path,required=True)
    p.add_argument('--out',type=Path,required=True)
    p.add_argument('--work-size',type=int,choices=range(256,2049,64),default=256,metavar='MIB',help='private FAT16 WORK capacity')
    p.add_argument('--smp',action='store_true',help='bounded two-CPU QEMU qualification distribution')
    p.add_argument('--loader-reservation',type=int,choices=[128,256,384,512],default=128,help='declared qualification profile MiB, applied before final disk/provenance assembly')
    a=p.parse_args();build=a.build.resolve();efi=a.efi.resolve(strict=True);out=a.out.resolve()
    if out.exists():p.error('fresh output directory required')
    if (build/'DEVELOPMENT-DELTA.json').exists():p.error('coherent SDK required')
    meta=json.loads((build/'vm-build-environment.json').read_text())
    source=Path(json.loads((build/'vm-configure-command.json').read_text())[0]).parent
    configure=json.loads((build/'vm-configure-command.json').read_text())
    if a.smp != ('--enable-target-variant=smp' in configure):
        p.error('select --smp exactly for a configured SMP SDK')
    revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=source,text=True).strip()
    if revision!=meta['source_revision'] or subprocess.check_output(['git','status','--porcelain'],cwd=source):
        p.error('clean frozen matching source required')
    tools=BASE/'pomaros-vm/tools';firmware=Path('/opt/homebrew/share/qemu/edk2-aarch64-code.fd')
    inputs=[efi,firmware,build/'vm-build-environment.json',Path(__file__).resolve()]
    inputs += sorted(tools.glob('*.py'))
    if a.loader_reservation!=128:
        import qualification_profile
        inputs += qualification_profile.inputs()
    inputs += sorted(x for x in (build/'bin/apple-aarch64/AROS').rglob('*') if x.is_file())
    hashes={str(x):sha(x) for x in inputs}
    out.mkdir(parents=True);result={'result':'FAIL','source_revision':revision,'inputs':hashes,'commands':[]}
    with (out/'profile.lock').open('x') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        try:
            resources=out/'Resources';resources.mkdir();distribution=out/'distribution';esp=distribution/'esp'
            commands=[['python3',str(tools/'distribution.py'),'package','--backend','qemu',
                '--build',str(build),'--efi',str(efi),'--output',str(distribution),'--work-size',str(a.work_size),
                *(['--smp-exec'] if a.smp else [])],
                ['python3',str(tools/'make-disk.py'),'--esp',str(esp),'--work-volume','--output',str(resources/'System.img')]]
            for i,cmd in enumerate(commands):
                with (out/f'package-{i}.log').open('w') as log:
                    r=subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT)
                result['commands'].append({'argv':cmd,'exit':r.returncode})
                if r.returncode:raise RuntimeError(f'packaging step {i} failed')
                if i==0 and a.loader_reservation!=128:
                    result['qualification_profile']=qualification_profile.prepare(esp,out/'qualification-profile',a.loader_reservation)
            guest=json.loads((esp/'provenance.json').read_text())
            if guest['source_revision']!=revision:raise RuntimeError('packaged source mismatch')
            if not guest.get('distribution') or not (esp/'WORK/System/C').is_dir():
                raise RuntimeError('complete distribution runtime required')
            for path,digest in guest['inputs'].items():
                if sha(Path(path))!=digest:raise RuntimeError('packaged input changed: '+path)
            shutil.copy2(firmware,resources/'edk2-aarch64-code.fd')
            (resources/'provenance.json').write_text(json.dumps({'guest':guest,'scope':'isolated coherent qualification candidate'},indent=2)+'\n')
            if hashes!={str(x):sha(x) for x in inputs}:raise RuntimeError('inputs changed during packaging')
            if subprocess.check_output(['git','rev-parse','HEAD'],cwd=source,text=True).strip()!=revision:
                raise RuntimeError('source moved during packaging')
            if subprocess.check_output(['git','status','--porcelain'],cwd=source):raise RuntimeError('source changed during packaging')
            result['outputs']={str(x):sha(x) for x in resources.iterdir() if x.is_file()}
            result['result']='PACKAGED_NOT_EXECUTED'
        except Exception as e:result['error']=str(e)
        (out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:result[k] for k in ('result','error') if k in result}))
    return int(result['result']!='PACKAGED_NOT_EXECUTED')
if __name__=='__main__':sys.exit(main())
