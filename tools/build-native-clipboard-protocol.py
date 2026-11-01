#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build the native Wine clipboard protocol with Native provider probe; no Windows/runtime verdict."""
import argparse,hashlib,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
p=argparse.ArgumentParser(description=__doc__)
for name in ['build','source','cross','out','wine']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
build=a.build.resolve();core=a.source.resolve();cross=a.cross.resolve();sdk=build/'bin/apple-aarch64/AROS/Developer';code=ROOT/'tests/native/clipboard-protocol.c';wine=a.wine.resolve();backend=wine/'dlls/ntdll/aros'
assert not subprocess.check_output(['git','status','--porcelain'],cwd=wine)
metadata=json.loads((build/'vm-build-environment.json').read_text())
revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=core,text=True).strip()
assert not subprocess.check_output(['git','status','--porcelain'],cwd=core)
assert metadata['source_revision']==revision
libraries=['pthread','posixc','stdcio','stdc','dos','exec','aros','autoinit','libinit','utility','amiga','arossupport']
cmd=[str(cross),'--target=aarch64-unknown-aros','-O2','-Wall','-Wextra','-Werror','-mcmodel=large','-fno-pic','-fno-pie','-MD','-MF',str(out/'probe.d'),'-isystem',str(sdk/'include/aros/posixc'),'-isystem',str(sdk/'include/aros/stdc'),'-isystem',str(sdk/'include'),'-nostartfiles','-nodefaultlibs','-B'+str(build/'bin/darwin-aarch64/tools'),'-L'+str(sdk/'lib'),'-L'+str(cross.parents[1]/'lib/generic'),str(sdk/'lib/startup.o'),'-I'+str(ROOT/'src/clipboard'),'-I'+str(backend),str(code),str(backend/'server_clipboard.c'),'-o',str(out/'clipboard-protocol-probe'),'-Wl,--start-group',*['-l'+x for x in libraries],'-Wl,--end-group','-lclang_rt.builtins-aarch64']
r=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/'build.log').write_text(r.stdout+r.stderr)
result={'result':'FAIL','scope':__doc__,'source_commit':revision,'wine_commit':subprocess.check_output(['git','rev-parse','HEAD'],cwd=wine,text=True).strip(),'sdk_metadata':metadata,'command':cmd,'exit':r.returncode}
if not r.returncode:
 deps=(out/'probe.d').read_text().replace('\\\n','').split(': ',1)[1].split()
 files=[Path(x) for x in deps]+[code,backend/'server_clipboard.c',backend/'server_clipboard.h',ROOT/'src/clipboard/service.h']+[Path(__file__).resolve(),cross,cross.parents[1]/'lib/generic/libclang_rt.builtins-aarch64.a',sdk/'lib/startup.o',sdk/'lib/libstdc.a',sdk/'lib/libposixc.a',*[sdk/'lib'/('lib'+x+'.a') for x in libraries],build/'bin/apple-aarch64/AROS/Devs/clipboard.device']
 sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
 result.update(result='NATIVE_COMPILED_NOT_EXECUTED',binary_sha256=sha(out/'clipboard-protocol-probe'),inputs={str(f):sha(f) for f in files})
(out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(result['result']);raise SystemExit(bool(r.returncode))
