#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build the native QEMU development transport against an explicit SDK."""
import argparse,hashlib,json,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for name in ('build','cross','out'):p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
root=Path(__file__).resolve().parents[1];build=a.build.resolve();cross=a.cross.resolve();sdk=build/'bin/apple-aarch64/AROS/Developer';source=root/'src/aros/WineDev.c'
libraries=['posixc','stdcio','stdc','dos','exec','aros','autoinit','libinit','utility','amiga','arossupport']
cmd=[str(cross),'--target=aarch64-unknown-aros','-O2','-Wall','-Wextra','-Werror','-mcmodel=large','-fno-pic','-fno-pie','-MD','-MF',str(out/'WineDev.d'),'-isystem',str(sdk/'include/aros/posixc'),'-isystem',str(sdk/'include/aros/stdc'),'-isystem',str(sdk/'include'),'-nostartfiles','-nodefaultlibs','-B'+str(build/'bin/darwin-aarch64/tools'),'-L'+str(sdk/'lib'),'-L'+str(cross.parents[1]/'lib/generic'),str(sdk/'lib/startup.o'),str(source),'-o',str(out/'WineDev'),'-Wl,--start-group',*['-l'+x for x in libraries],'-Wl,--end-group','-lclang_rt.builtins-aarch64']
r=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/'build.log').write_text(r.stdout+r.stderr)
receipt={'result':'FAIL' if r.returncode else 'NATIVE_BUILT_NOT_EXECUTED','command':cmd,'exit':r.returncode,'sdk_metadata':json.loads((build/'vm-build-environment.json').read_text()),'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest()}
if not r.returncode:receipt['binary_sha256']=hashlib.sha256((out/'WineDev').read_bytes()).hexdigest()
(out/'result.json').write_text(json.dumps(receipt,indent=2)+'\n');print(receipt['result']);raise SystemExit(bool(r.returncode))
