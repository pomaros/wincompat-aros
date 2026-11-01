#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build the Windows ARM64 GUI diagnostic PE; never an execution verdict."""
import argparse, hashlib, json, subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--wine', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--llvm-bin', type=Path, default=Path('/opt/homebrew/opt/llvm/bin'))
    parser.add_argument('--linker', type=Path, default=Path('/opt/homebrew/bin/lld-link'))
    parser.add_argument('--sent-proof',action='store_true')
    parser.add_argument('--pair-clipboard-proof',action='store_true')
    parser.add_argument('--sent-abort-if-hung',action='store_true')
    parser.add_argument('--foreign-identity-proof',action='store_true')
    parser.add_argument('--pair-proof',action='store_true')
    parser.add_argument('--focus-proof',action='store_true')
    parser.add_argument('--session-proof',action='store_true')
    parser.add_argument('--document-proof',action='store_true')
    parser.add_argument('--native-clipboard-proof',action='store_true')
    parser.add_argument('--clipboard-proof',action='store_true',help='require actual EDIT copy/clear/paste, format visibility and sequence; requires --pointer-proof')
    parser.add_argument('--resize-proof',action='store_true',help='require three real F3 resize cycles, control geometry and preserved EDIT text; requires --dialogue-proof')
    parser.add_argument('--dialogue-proof',action='store_true',help='open a genuine modeless Windows dialogue on F2; require Close button command and destruction; requires --pointer-proof')
    parser.add_argument('--pointer-proof',action='store_true',help='require actual EDIT move/button messages and focus before lifecycle stdout; requires --lifecycle-proof')
    parser.add_argument('--lifecycle-proof',action='store_true',help='require real typed text and system-close, emit checked stdout after message-loop exit; requires --keyboard-proof')
    parser.add_argument('--keyboard-proof',action='store_true',help='observe real EDIT message dispatch/text through an exported diagnostic state')
    parser.add_argument('--font-file',type=Path,help='embed a licensed font using standard Windows memory-font APIs')
    args = parser.parse_args()
    if args.pair_clipboard_proof and not args.sent_proof:parser.error("pair clipboard proof requires sent proof")
    if args.sent_abort_if_hung and not args.sent_proof:parser.error("abort-if-hung requires sent proof")
    if args.sent_proof and not args.foreign_identity_proof:parser.error("sent proof requires foreign identity proof")
    if args.foreign_identity_proof and not args.pair_proof:parser.error("foreign identity proof requires pair proof")
    if args.pair_proof and not (args.session_proof and args.focus_proof and args.pointer_proof):parser.error('pair proof requires session/focus/pointer proof')
    if args.focus_proof and not args.document_proof:parser.error('focus proof requires document proof')
    if args.session_proof and not args.document_proof:parser.error('session proof requires document proof')
    if args.document_proof and ((not args.clipboard_proof and not args.pair_proof) or args.native_clipboard_proof):parser.error('document proof requires ordinary clipboard proof')
    if args.native_clipboard_proof and not args.clipboard_proof:parser.error('--native-clipboard-proof requires --clipboard-proof')
    if args.clipboard_proof and not args.pointer_proof:parser.error('--clipboard-proof requires --pointer-proof')
    if args.resize_proof and not args.dialogue_proof:parser.error('--resize-proof requires --dialogue-proof')
    if args.dialogue_proof and not args.pointer_proof:parser.error('--dialogue-proof requires --pointer-proof')
    if args.pointer_proof and not args.lifecycle_proof:parser.error('--pointer-proof requires --lifecycle-proof')
    if args.lifecycle_proof and not args.keyboard_proof:parser.error('--lifecycle-proof requires --keyboard-proof')
    source, out = args.wine.resolve(), args.out.resolve()
    if out.exists(): parser.error('use a fresh output directory')
    lock = json.loads((ROOT/'sources.lock.json').read_text())
    revision = next(x['commit'] for x in lock['sources'] if x['name']=='wine')
    actual = subprocess.check_output(['git','rev-parse','HEAD'], cwd=source, text=True).strip()
    if actual != revision: parser.error('Wine headers must match the pinned baseline')
    if subprocess.check_output(['git','status','--porcelain'], cwd=source): parser.error('Wine source must be clean')
    out.mkdir(parents=True)
    clang, dlltool, readobj = [args.llvm_bin/name for name in ['clang','llvm-dlltool','llvm-readobj']]
    code = ROOT/'tests/w-gui/window.c'
    definitions = [ROOT/'tests/w-gui'/name for name in ['kernel32.def','user32.def']]
    if args.sent_proof:definitions.append(ROOT/'tests/w-gui/user32-sent.def')
    if args.pair_clipboard_proof:definitions.append(ROOT/'tests/w-gui/user32-pair-owner.def')
    if args.foreign_identity_proof:definitions.append(ROOT/'tests/w-gui/user32-identity.def')
    if args.focus_proof:definitions.append(ROOT/'tests/w-gui/user32-focus.def')
    if args.session_proof:definitions.append(ROOT/'tests/w-gui/kernel32-session.def')
    if args.document_proof:definitions += [ROOT/'tests/w-gui/kernel32-document.def',ROOT/'tests/w-gui/user32-document.def']
    if args.font_file:definitions.append(ROOT/'tests/w-gui/font-gdi32.def')
    if args.clipboard_proof:definitions.append(ROOT/'tests/w-gui/user32-clipboard.def')
    if args.pair_proof:definitions += [ROOT/'tests/w-gui/user32-pair-clipboard.def',ROOT/'tests/w-gui/kernel32-pair-clipboard.def']
    if args.resize_proof:definitions.append(ROOT/'tests/w-gui/user32-resize.def')
    if args.dialogue_proof:definitions.append(ROOT/'tests/w-gui/user32-dialogue.def')
    if args.pointer_proof:definitions.append(ROOT/'tests/w-gui/user32-pointer.def')
    if args.lifecycle_proof:definitions.append(ROOT/'tests/w-gui/kernel32-lifecycle.def')
    if args.keyboard_proof:definitions.append(ROOT/'tests/w-gui/user32-keyboard.def')
    commands = [
        [str(clang),'--target=aarch64-windows-gnu','-fsyntax-only','-Werror',
         '-I'+str(source/'include'),'-I'+str(source/'include/msvcrt'),'-I'+str(source/'dlls/win32u'),
         '-MD','-MF',str(out/'user-layout.d'),str(ROOT/'tests/w-gui/user-layout.c')],
        [str(clang),'--target=aarch64-w64-windows-gnu',*(['-DWGUI_APP_FONT'] if args.font_file else []),*(['-DWGUI_KEYBOARD_PROOF'] if args.keyboard_proof else []),*(['-DWGUI_LIFECYCLE'] if args.lifecycle_proof else []),*(['-DWGUI_POINTER_PROOF'] if args.pointer_proof else []),*(['-DWGUI_DIALOGUE_PROOF'] if args.dialogue_proof else []),*(['-DWGUI_RESIZE_PROOF'] if args.resize_proof else []),*(['-DWGUI_CLIPBOARD_PROOF'] if args.clipboard_proof else []),*(['-DWGUI_NATIVE_CLIPBOARD_PROOF'] if args.native_clipboard_proof else []),*(['-DWGUI_DOCUMENT_PROOF'] if args.document_proof else []),*(['-DWGUI_SESSION_PROOF'] if args.session_proof else []),*(['-DWGUI_FOCUS_PROOF'] if args.focus_proof else []),*(['-DWGUI_PAIR_PROOF'] if args.pair_proof else []),*(['-DWGUI_FOREIGN_IDENTITY_PROOF'] if args.foreign_identity_proof else []),*(['-DWGUI_SENT_PROOF'] if args.sent_proof else []),*(['-DWGUI_PAIR_CLIPBOARD_PROOF'] if args.pair_clipboard_proof else []),*(['-DWGUI_SENT_ABORT_IF_HUNG'] if args.sent_abort_if_hung else []),'-ffreestanding','-fno-stack-protector','-O1',
         '-I'+str(source/'include'),'-I'+str(source/'include/msvcrt'),'-MD','-MF',str(out/'window.d'),
         '-c',str(code),'-o',str(out/'window.obj')],
        *[[str(dlltool),'-m','arm64','-d',str(exports),'-l',str(out/(exports.stem+'.lib'))] for exports in definitions],
        [str(args.linker),'/machine:arm64','/subsystem:windows','/entry:mainCRTStartup','/nodefaultlib',
         '/dynamicbase','/nxcompat','/timestamp:0','/out:'+str(out/'window.exe'),str(out/'window.obj'),str(out/'kernel32.lib'),str(out/'user32.lib')],
        [str(readobj),'--file-headers','--coff-imports',str(out/'window.exe')]]
    if args.clipboard_proof:commands.insert(0,[str(clang),'--target=aarch64-windows-gnu','-fsyntax-only','-Werror','-I'+str(source/'include'),'-I'+str(source/'include/msvcrt'),'-MD','-MF',str(out/'clipboard-layout.d'),str(ROOT/'tests/w-gui/clipboard-layout.c')])
    if args.focus_proof:commands[-2].append(str(out/'user32-focus.lib'))
    if args.session_proof:commands[-2].append(str(out/'kernel32-session.lib'))
    if args.document_proof:commands[-2] += [str(out/'kernel32-document.lib'),str(out/'user32-document.lib')]
    if args.clipboard_proof:commands[-2].append(str(out/'user32-clipboard.lib'))
    if args.sent_proof:commands[-2] += [str(out/'user32-sent.lib')]
    if args.pair_clipboard_proof:commands[-2] += [str(out/'user32-pair-owner.lib')]
    if args.foreign_identity_proof:commands[-2] += [str(out/'user32-identity.lib')]
    if args.pair_proof:commands[-2] += [str(out/'user32-pair-clipboard.lib'),str(out/'kernel32-pair-clipboard.lib')]
    if args.resize_proof:commands[-2].append(str(out/'user32-resize.lib'))
    if args.dialogue_proof:commands[-2].append(str(out/'user32-dialogue.lib'))
    if args.pointer_proof:commands[-2].append(str(out/'user32-pointer.lib'))
    if args.lifecycle_proof:commands[-2].append(str(out/'kernel32-lifecycle.lib'))
    if args.keyboard_proof:commands[-2].append(str(out/'user32-keyboard.lib'))
    font_inputs=[]
    if args.font_file:
        font=args.font_file.resolve(strict=True);font_inputs.append(font)
        if font.with_suffix('.sfd').is_file():font_inputs.append(font.with_suffix('.sfd'))
        assembly=out/'app-font.S';font_inputs.append(assembly)
        assembly.write_text('.section .rdata,"dr"\n.balign 16\n.global AppFontData,AppFontDataEnd\nAppFontData:\n.incbin '+json.dumps(str(font))+'\nAppFontDataEnd:\n')
        obj=out/'app-font.obj'
        commands.insert(-2,[str(clang),'--target=aarch64-windows','-c',str(assembly),'-o',str(obj)])
        commands[-2]+=[str(obj),str(out/'font-gdi32.lib')]
    result = {'result':'FAIL','scope':'Windows PE compilation and import inspection only; not Wine or AROS execution',
              'wine_headers_commit':actual,'font_embedded':bool(args.font_file),'keyboard_proof':args.keyboard_proof,'lifecycle_proof':args.lifecycle_proof,'pointer_proof':args.pointer_proof,'dialogue_proof':args.dialogue_proof,'resize_proof':args.resize_proof,'clipboard_proof':args.clipboard_proof,'native_clipboard_proof':args.native_clipboard_proof,'document_proof':args.document_proof,'session_proof':args.session_proof,'focus_proof':args.focus_proof,'pair_proof':args.pair_proof,'foreign_identity_proof':args.foreign_identity_proof,'pair_clipboard_proof':args.pair_clipboard_proof,'sent_proof':args.sent_proof,'sent_abort_if_hung':args.sent_abort_if_hung,'commands':[]}
    try:
        for index, command in enumerate(commands):
            run = subprocess.run(command, capture_output=True, text=True, timeout=60)
            (out/f'step-{index}.log').write_text(run.stdout+run.stderr)
            result['commands'].append({'command':command,'exit':run.returncode})
            if run.returncode: raise RuntimeError(f'command {index} failed')
        report = (out/f'step-{len(commands)-1}.log').read_text()
        if 'IMAGE_FILE_MACHINE_ARM64' not in report or 'IMAGE_SUBSYSTEM_WINDOWS_GUI' not in report:
            raise RuntimeError('wrong binary architecture or subsystem')
        required = [name for exports in definitions for name in exports.read_text().split('EXPORTS\n')[1].split()]
        for name in required:
            if 'Symbol: '+name+' (' not in report: raise RuntimeError('missing import '+name)
        inputs = [*font_inputs,code,ROOT/'tests/w-gui/user-layout.c',*definitions,Path(__file__),clang,dlltool,readobj,args.linker]
        dependencies = (out/'window.d').read_text().replace('\\\n','').split(': ',1)[1].split()
        inputs += [Path(x) for x in dependencies]
        layout_dependencies = (out/'user-layout.d').read_text().replace('\\\n','').split(': ',1)[1].split()
        inputs += [Path(x) for x in layout_dependencies]
        if args.clipboard_proof:inputs += [Path(x) for x in (out/'clipboard-layout.d').read_text().replace('\\\n','').split(': ',1)[1].split()]
        result['inputs'] = {str(p.resolve()):hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs}
        result['binary_sha256'] = hashlib.sha256((out/'window.exe').read_bytes()).hexdigest()
        result['imports'] = required
        result['result'] = 'PE_BUILD_PASS_NOT_EXECUTED'
    except Exception as error:
        result['error'] = str(error)
    (out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(result['result'],result.get('error',''))
    return int(result['result']!='PE_BUILD_PASS_NOT_EXECUTED')
if __name__ == '__main__': raise SystemExit(main())
