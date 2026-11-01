#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build the real shared class server fixture; no GUI qualification."""
import argparse, hashlib, json, subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--wine', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--llvm-bin', type=Path, default=Path('/opt/homebrew/opt/llvm/bin'))
    parser.add_argument('--linker', type=Path, default=Path('/opt/homebrew/bin/lld-link'))
    parser.add_argument('--win32u-dll-proof',action='store_true',help='include genuine Win32u load/export/query/unload probe')
    parser.add_argument('--native-event-proof',action='store_true',help='experimental raw IDCMP source and Wine queue wake proof; requires QMP input')
    parser.add_argument('--tls-proof',action='store_true',help='ordinary/expansion TLS clear across main and two workers')
    parser.add_argument('--font-file',type=Path,help='embed a licensed real font for GDI metric/glyph checks; requires DLL proof')
    args = parser.parse_args()
    if args.native_event_proof and not args.win32u_dll_proof:parser.error('native event proof requires DLL proof')
    if args.font_file and not args.win32u_dll_proof:parser.error('font proof requires Win32u DLL proof')
    source, out = args.wine.resolve(), args.out.resolve()
    if out.exists(): parser.error('use a fresh output directory')
    actual = subprocess.check_output(['git','rev-parse','HEAD'], cwd=source, text=True).strip()
    if subprocess.check_output(['git','status','--porcelain'], cwd=source): parser.error('Wine source must be clean')
    adapter = source/'dlls/win32u/aros/guest'
    if not (adapter/'pthread.h').is_file(): parser.error('guest adapter missing')
    out.mkdir(parents=True)
    clang, dlltool, readobj = [args.llvm_bin/name for name in ['clang','llvm-dlltool','llvm-readobj']]
    code = ROOT/'tests/w-gui/server-classes.c'
    exports = ROOT/('tests/w-gui/server-classes-dll-kernel32.def' if args.win32u_dll_proof else 'tests/w-con/kernel32.def')
    nt_exports = ROOT/('tests/w-gui/server-classes-dll-ntdll.def' if args.win32u_dll_proof else 'tests/w-gui/server-classes-ntdll.def')
    base_exports,base_nt_exports=exports,nt_exports
    tls_exports=[]
    if args.tls_proof:
        tls_exports=[ROOT/'tests/w-gui/tls-kernel32.def',ROOT/'tests/w-gui/tls-ntdll.def']
        exports=out/'kernel32-exports.def';nt_exports=out/'ntdll-exports.def'
        exports.write_text(base_exports.read_text()+tls_exports[0].read_text().split('EXPORTS\n')[1])
        nt_exports.write_text(base_nt_exports.read_text()+tls_exports[1].read_text().split('EXPORTS\n')[1])
    assembly = source/'dlls/ntdll/aros/server_packet_arm64.S'
    commands = [
        [str(clang),'--target=aarch64-w64-windows-gnu','-DWINE_AROS_GUEST','-D__WINE_PE_BUILD',*(['-DWGUI_DLL_PROOF'] if args.win32u_dll_proof else []),*(['-DWGUI_TLS_PROOF'] if args.tls_proof else []),*(['-DWGUI_NATIVE_EVENT_PROOF'] if args.native_event_proof else []),*(['-DWGUI_FONT_PROOF'] if args.font_file else []),'-I'+str(adapter),'-ffreestanding','-fno-stack-protector','-O1',
         '-I'+str(source/'include'),'-I'+str(source/'include/msvcrt'),'-MD','-MF',str(out/'console.d'),
         '-c',str(code),'-o',str(out/'console.obj')],
        [str(dlltool),'-m','arm64','-d',str(exports),'-l',str(out/'kernel32.lib')],
        [str(dlltool),'-m','arm64','-d',str(nt_exports),'-l',str(out/'ntdll.lib')],
        [str(clang),'--target=aarch64-windows','-c',str(assembly),'-o',str(out/'callback.obj')],
        [str(args.linker),'/machine:arm64','/subsystem:console','/entry:mainCRTStartup','/nodefaultlib',
         '/dynamicbase','/nxcompat','/timestamp:0','/out:'+str(out/'console.exe'),str(out/'console.obj'),str(out/'callback.obj'),str(out/'kernel32.lib'),str(out/'ntdll.lib')],
        [str(readobj),'--file-headers','--coff-imports',str(out/'console.exe')]]
    extra = [source/'dlls/ntdll/aros'/name for name in ['server_wire.c','server_client.c','server_guest.c']]
    compile_base=commands[0][:-4]
    for code_extra in extra:
        obj=out/(code_extra.stem+'.obj')
        commands.insert(-2,compile_base+['-MF',str(out/(code_extra.stem+'.d')),'-c',str(code_extra),'-o',str(obj)])
        commands[-2].append(str(obj))
    tls_assembly=[]
    if args.tls_proof:
        tls_assembly=[ROOT/'tests/w-gui/tls-abi-arm64.S']
        obj=out/'tls-abi.obj'
        commands.insert(-2,[str(clang),'--target=aarch64-windows','-c',str(tls_assembly[0]),'-o',str(obj)])
        commands[-2].append(str(obj))
    font_inputs=[]
    if args.font_file:
        font=args.font_file.resolve(strict=True)
        font_inputs=[font,ROOT/'tests/w-gui/font-memory.h']
        if font.with_suffix('.sfd').is_file():font_inputs.append(font.with_suffix('.sfd'))
        font_asm=out/'font-data.S';font_inputs.append(font_asm)
        font_asm.write_text('.section .rdata,"dr"\n.balign 16\n.global FontProbeData,FontProbeDataEnd\nFontProbeData:\n.incbin '+json.dumps(str(font))+'\nFontProbeDataEnd:\n')
        obj=out/'font-data.obj'
        commands.insert(-2,[str(clang),'--target=aarch64-windows','-c',str(font_asm),'-o',str(obj)])
        commands[-2].append(str(obj))
    result = {'result':'FAIL','scope':'Windows PE compilation and import inspection only; not Wine or AROS execution',
              'wine_headers_commit':actual,'win32u_dll_probe':args.win32u_dll_proof,'tls_proof':args.tls_proof,'native_event_proof':args.native_event_proof,'font_proof':bool(args.font_file),'commands':[]}
    try:
        for index, command in enumerate(commands):
            run = subprocess.run(command, capture_output=True, text=True, timeout=60)
            (out/f'step-{index}.log').write_text(run.stdout+run.stderr)
            result['commands'].append({'command':command,'exit':run.returncode})
            if run.returncode: raise RuntimeError(f'command {index} failed')
        report = (out/f'step-{len(commands)-1}.log').read_text()
        if 'IMAGE_FILE_MACHINE_ARM64' not in report or 'IMAGE_SUBSYSTEM_WINDOWS_CUI' not in report:
            raise RuntimeError('wrong binary architecture or subsystem')
        required = exports.read_text().split('EXPORTS\n')[1].split() + nt_exports.read_text().split('EXPORTS\n')[1].split()
        for name in required:
            if 'Symbol: '+name+' (' not in report: raise RuntimeError('missing import '+name)
        inputs = [*font_inputs,*extra,*tls_assembly,code,assembly,exports,nt_exports,base_exports,base_nt_exports,*tls_exports,Path(__file__),clang,dlltool,readobj,args.linker]
        dependencies = []
        for dep in out.glob('*.d'): dependencies += dep.read_text().replace('\\\n','').split(': ',1)[1].split()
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
