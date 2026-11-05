#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build the Windows ARM64, x64 or x86 acceptance PE; never an execution verdict."""
import argparse, hashlib, json, subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--machine', choices=('arm64','x64','x86'), default='arm64')
    parser.add_argument('--wine', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--llvm-bin', type=Path, default=Path('/opt/homebrew/opt/llvm/bin'))
    parser.add_argument('--linker', type=Path, default=Path('/opt/homebrew/bin/lld-link'))
    parser.add_argument('--window-timers',action='store_true',help='x86 public window/thread timer and blocking message workload')
    parser.add_argument('--dynamic-critical',action='store_true',help='x86 runtime kernel32/ntdll forwarded export and recursive critical-section workload')
    parser.add_argument('--query-token',action='store_true',help='x86 query-only token handle lifecycle workload')
    parser.add_argument('--named-events',action='store_true',help='x86 public named-event lifetime/rights/fragmentation workload')
    parser.add_argument('--smoke', action='store_true', help='minimal x86 entry/stdout/exit probe without worker threads')
    parser.add_argument('--exceptions', action='store_true', help='vectored-handler access violation and breakpoint continuation workload')
    parser.add_argument('--cpu', action='store_true', help='W-CPU workload (atomics, JIT, callback, SIMD, vector threads); implies --exceptions')
    args = parser.parse_args()
    if args.dynamic_critical and (args.machine!='x86' or any([args.window_timers,args.query_token,args.named_events,args.smoke,args.exceptions,args.cpu])):parser.error('--dynamic-critical requires x86 and excludes other workloads')
    if args.window_timers and (args.machine!='x86' or args.query_token or args.named_events or args.smoke or args.exceptions or args.cpu):parser.error('--window-timers requires x86 and excludes other workloads')
    if args.query_token and (args.machine!='x86' or args.named_events or args.smoke or args.exceptions or args.cpu):parser.error('--query-token requires x86 and excludes other workloads')
    if args.named_events and (args.machine!='x86' or args.smoke or args.exceptions or args.cpu):parser.error('--named-events requires x86 and excludes other workloads')
    if args.smoke and (args.machine!='x86' or args.exceptions or args.cpu):parser.error('--smoke requires x86 and excludes exceptions/cpu')
    if args.machine=='x86' and (args.exceptions or args.cpu):parser.error('x86 profile builds the console/threads fixture; exception and CPU workloads need separate x86 implementations')
    if args.cpu: args.exceptions = True
    source, out = args.wine.resolve(), args.out.resolve()
    if out.exists(): parser.error('use a fresh output directory')
    lock = json.loads((ROOT/'sources.lock.json').read_text())
    revision = next(x['commit'] for x in lock['sources'] if x['name']=='wine')
    actual = subprocess.check_output(['git','rev-parse','HEAD'], cwd=source, text=True).strip()
    if actual != revision: parser.error('Wine headers must match the pinned baseline')
    if subprocess.check_output(['git','status','--porcelain'], cwd=source): parser.error('Wine source must be clean')
    out.mkdir(parents=True)
    clang, dlltool, readobj = [args.llvm_bin/name for name in ['clang','llvm-dlltool','llvm-readobj']]
    code, exports = ROOT/'tests/w-con/console.c', ROOT/('tests/w-con/kernel32-x86.def' if args.machine=='x86' else 'tests/w-con/kernel32-cpu.def' if args.cpu else 'tests/w-con/kernel32-exception.def' if args.exceptions else 'tests/w-con/kernel32.def')
    if args.smoke:code,exports=ROOT/'tests/w-con/wow64-smoke.c',ROOT/'tests/w-con/kernel32-wow64-smoke.def'
    if args.named_events:code,exports=ROOT/'tests/w-con/named-events.c',ROOT/'tests/w-con/kernel32-named-events.def'
    if args.query_token:code,exports=ROOT/'tests/w-con/query-token.c',ROOT/'tests/w-con/kernel32-wow64-smoke.def'
    if args.window_timers:code,exports=ROOT/'tests/w-con/window-timers.c',ROOT/'tests/w-con/kernel32-timers.def'
    if args.dynamic_critical:code,exports=ROOT/'tests/w-con/dynamic-critical.c',ROOT/'tests/w-con/kernel32-dynamic-x86.def'
    user32_exports = ROOT/'tests/w-con/user32-timers.def'
    ntdll_exports = ROOT/('tests/w-con/ntdll-token.def' if args.query_token else 'tests/w-con/ntdll-cpu.def')
    triple, dll_machine, pe_machine = {
        'arm64': ('aarch64-w64-windows-gnu','arm64','IMAGE_FILE_MACHINE_ARM64'),
        'x64': ('x86_64-w64-windows-gnu','i386:x86-64','IMAGE_FILE_MACHINE_AMD64'),
        'x86': ('i686-w64-windows-gnu','i386','IMAGE_FILE_MACHINE_I386'),
    }[args.machine]
    commands = [
        [str(clang),'--target='+triple,'-ffreestanding','-fno-stack-protector','-O1',*(['-DPROBE_EXCEPTIONS'] if args.exceptions else []),*(['-DPROBE_CPU'] if args.cpu else []),*(['-mcx16'] if args.cpu and args.machine=='x64' else []),
         '-I'+str(source/'include'),'-I'+str(source/'include/msvcrt'),'-MD','-MF',str(out/'console.d'),
         '-c',str(code),'-o',str(out/'console.obj')],
        [str(dlltool),'-m',dll_machine,*(['-k'] if args.machine=='x86' else []),'-d',str(exports),'-l',str(out/'kernel32.lib')],
        *([[str(dlltool),'-m',dll_machine,*(['-k'] if args.machine=='x86' else []),'-d',str(ntdll_exports),'-l',str(out/'ntdll.lib')]] if args.cpu or args.query_token else []),
        *([[str(dlltool),'-m',dll_machine,'-k','-d',str(user32_exports),'-l',str(out/'user32.lib')]] if args.window_timers else []),
        [str(args.linker),'/machine:'+args.machine,'/subsystem:console','/entry:mainCRTStartup','/nodefaultlib',
         '/dynamicbase','/nxcompat','/timestamp:0','/out:'+str(out/'console.exe'),str(out/'console.obj'),str(out/'kernel32.lib'),*([str(out/'ntdll.lib')] if args.cpu or args.query_token else []),*([str(out/'user32.lib')] if args.window_timers else [])],
        [str(readobj),'--file-headers','--coff-imports',str(out/'console.exe')]]
    result = {'result':'FAIL','scope':'Windows PE compilation and import inspection only; not Wine or AROS execution',
              'machine':args.machine,'wine_headers_commit':actual,'commands':[]}
    try:
        for index, command in enumerate(commands):
            run = subprocess.run(command, capture_output=True, text=True, timeout=60)
            (out/f'step-{index}.log').write_text(run.stdout+run.stderr)
            result['commands'].append({'command':command,'exit':run.returncode})
            if run.returncode: raise RuntimeError(f'command {index} failed')
        report = (out/f'step-{len(commands)-1}.log').read_text()
        if pe_machine not in report or 'IMAGE_SUBSYSTEM_WINDOWS_CUI' not in report:
            raise RuntimeError('wrong binary architecture or subsystem')
        required = exports.read_text().split('EXPORTS\n')[1].split()+(ntdll_exports.read_text().split('EXPORTS\n')[1].split() if args.cpu or args.query_token else [])
        if args.window_timers:required+=user32_exports.read_text().split('EXPORTS\n')[1].split()
        if args.machine=='x86':required=[name.split('@')[0] for name in required]
        for name in required:
            if 'Symbol: '+name+' (' not in report: raise RuntimeError('missing import '+name)
        inputs = [code,exports,*([ntdll_exports] if args.cpu or args.query_token else []),Path(__file__),clang,dlltool,readobj,args.linker]
        if args.window_timers:inputs.append(user32_exports)
        dependencies = (out/'console.d').read_text().replace('\\\n','').split(': ',1)[1].split()
        inputs += [Path(x) for x in dependencies]
        result['inputs'] = {str(p.resolve()):hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs}
        result['binary_sha256'] = hashlib.sha256((out/'console.exe').read_bytes()).hexdigest()
        result['imports'] = required
        result['window_timers'] = args.window_timers
        result['dynamic_critical'] = args.dynamic_critical
        result['query_token'] = args.query_token
        result['named_events'] = args.named_events
        result['smoke'] = args.smoke
        result['exceptions'] = args.exceptions
        result['cpu'] = args.cpu
        result['result'] = 'PE_BUILD_PASS_NOT_EXECUTED'
    except Exception as error:
        result['error'] = str(error)
    (out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(result['result'],result.get('error',''))
    return int(result['result']!='PE_BUILD_PASS_NOT_EXECUTED')
if __name__ == '__main__': raise SystemExit(main())
