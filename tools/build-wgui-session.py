#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build the Windows named shared-section fixture; never an execution verdict."""
import argparse, hashlib, json, subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--machine', choices=('arm64','x64'), default='arm64')
    parser.add_argument('--wine', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--llvm-bin', type=Path, default=Path('/opt/homebrew/opt/llvm/bin'))
    parser.add_argument('--linker', type=Path, default=Path('/opt/homebrew/bin/lld-link'))
    args = parser.parse_args()
    source, out = args.wine.resolve(), args.out.resolve()
    if out.exists(): parser.error('use a fresh output directory')
    actual = subprocess.check_output(['git','rev-parse','HEAD'], cwd=source, text=True).strip()
    if not (source/'dlls/ntdll/aros/server_session.h').is_file(): parser.error('named-session source cohort required')
    if subprocess.check_output(['git','status','--porcelain'], cwd=source): parser.error('Wine source must be clean')
    out.mkdir(parents=True)
    clang, dlltool, readobj = [args.llvm_bin/name for name in ['clang','llvm-dlltool','llvm-readobj']]
    code, exports = ROOT/'tests/w-gui/shared-session.c', ROOT/'tests/w-con/kernel32.def'
    triple, dll_machine, pe_machine = {
        'arm64': ('aarch64-w64-windows-gnu','arm64','IMAGE_FILE_MACHINE_ARM64'),
        'x64': ('x86_64-w64-windows-gnu','i386:x86-64','IMAGE_FILE_MACHINE_AMD64'),
    }[args.machine]
    nt_exports=ROOT/'tests/w-gui/shared-session-ntdll.def'
    commands = [
        [str(clang),'--target='+triple,'-ffreestanding','-fno-stack-protector','-O1',
         '-I'+str(source/'include'),'-I'+str(source/'include/msvcrt'),'-MD','-MF',str(out/'console.d'),
         '-c',str(code),'-o',str(out/'console.obj')],
        [str(dlltool),'-m',dll_machine,'-d',str(exports),'-l',str(out/'kernel32.lib')],
        [str(dlltool),'-m',dll_machine,'-d',str(nt_exports),'-l',str(out/'ntdll.lib')],
        [str(args.linker),'/machine:'+args.machine,'/subsystem:console','/entry:mainCRTStartup','/nodefaultlib',
         '/dynamicbase','/nxcompat','/timestamp:0','/out:'+str(out/'console.exe'),str(out/'console.obj'),str(out/'kernel32.lib'),str(out/'ntdll.lib')],
        [str(readobj),'--file-headers','--coff-imports',str(out/'console.exe')]]
    result = {'result':'FAIL','scope':'Windows PE compilation and import inspection only; not Wine or AROS execution',
              'machine':args.machine,'wine_headers_commit':actual,'commands':[]}
    try:
        for index, command in enumerate(commands):
            run = subprocess.run(command, capture_output=True, text=True, timeout=60)
            (out/f'step-{index}.log').write_text(run.stdout+run.stderr)
            result['commands'].append({'command':command,'exit':run.returncode})
            if run.returncode: raise RuntimeError(f'command {index} failed')
        report = (out/'step-4.log').read_text()
        if pe_machine not in report or 'IMAGE_SUBSYSTEM_WINDOWS_CUI' not in report:
            raise RuntimeError('wrong binary architecture or subsystem')
        required = exports.read_text().split('EXPORTS\n')[1].split()+nt_exports.read_text().split('EXPORTS\n')[1].split()
        for name in required:
            if 'Symbol: '+name+' (' not in report: raise RuntimeError('missing import '+name)
        inputs = [code,exports,nt_exports,Path(__file__),clang,dlltool,readobj,args.linker]
        dependencies = (out/'console.d').read_text().replace('\\\n','').split(': ',1)[1].split()
        inputs += [Path(x) for x in dependencies]
        result['inputs'] = {str(p.resolve()):hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs}
        result['binary_sha256'] = hashlib.sha256((out/'console.exe').read_bytes()).hexdigest()
        result['imports'] = required
        result['result'] = 'PE_BUILD_PASS_NOT_EXECUTED'
    except Exception as error:
        result['error'] = str(error)
    (out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(result['result'],result.get('error',''))
    return int(result['result']!='PE_BUILD_PASS_NOT_EXECUTED')
if __name__ == '__main__': raise SystemExit(main())
