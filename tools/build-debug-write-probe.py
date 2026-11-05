#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build a Windows PE for ntdll/GDI host boundaries; not runtime acceptance."""
import argparse,hashlib,json,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--machine',choices=['x86','arm64'],required=True)
p.add_argument('--crypt-query',action='store_true',help='diagnose real PE SIP and embedded signer-query results; not trust acceptance')
p.add_argument('--find-first',action='store_true',help='build real public FindFirstFile/FindNextFile/FindClose workload')
p.add_argument('--directory-create',action='store_true',help='build real directory create/collision/parent/enumeration workload')
p.add_argument('--process-error-mode',action='store_true',help='build public error-mode get/set/previous/refusal workload')
p.add_argument('--registry-class',action='store_true',help='build public NULL/empty/nonempty registry class workload')
p.add_argument('--shell-folders',action='store_true',help='build public environment and shell-folder resolution workload')
p.add_argument('--directory',action='store_true',help='build native NT directory enumeration and full metadata workload')
p.add_argument('--gdi-fonts',action='store_true',help='build public GDI memory-DC/font/Unicode boundary workload')
p.add_argument('--wine',type=Path,required=True)
p.add_argument('--out',type=Path,required=True)
p.add_argument('--llvm-bin',type=Path,required=True)
p.add_argument('--linker',type=Path,default=Path('/opt/homebrew/bin/lld-link'))
a=p.parse_args()
if sum((a.crypt_query,a.find_first,a.gdi_fonts,a.directory,a.shell_folders,a.registry_class,a.process_error_mode,a.directory_create))>1:p.error('choose one workload')
root=Path(__file__).resolve().parents[1];out=a.out.resolve();wine=a.wine.resolve();tools=a.llvm_bin.resolve()
if out.exists():p.error('fresh output required')
lock=json.loads((root/'sources.lock.json').read_text());pin=next(s['commit'] for s in lock['sources'] if s['name']=='wine')
if subprocess.check_output(['git','rev-parse','HEAD'],cwd=wine,text=True).strip()!=pin or subprocess.check_output(['git','status','--porcelain'],cwd=wine):p.error('clean pinned headers required')
out.mkdir(parents=True);x86=a.machine=='x86'
defs={'kernel32':['ExitProcess','GetStdHandle','WriteFile'],'ntdll':['__wine_dbg_write']}
arguments={'ExitProcess':4,'GetStdHandle':4,'WriteFile':20,'__wine_dbg_write':8}
if a.gdi_fonts:
    defs={'kernel32':['ExitProcess','GetStdHandle','WriteFile','GetModuleHandleW'],
          'user32':['RegisterClassW','CreateWindowExW','DefWindowProcW','DestroyWindow','UnregisterClassW','GetDC','ReleaseDC'],
          'gdi32':['CreateCompatibleDC','DeleteDC','GetTextMetricsW','GetTextExtentPoint32W']}
    arguments.update(GetModuleHandleW=4,RegisterClassW=4,CreateWindowExW=48,DefWindowProcW=16,DestroyWindow=4,UnregisterClassW=8,GetDC=4,ReleaseDC=8,CreateCompatibleDC=4,DeleteDC=4,GetTextMetricsW=8,GetTextExtentPoint32W=16)
if a.directory:
    defs={'kernel32':['ExitProcess','GetStdHandle','WriteFile'],
          'ntdll':['NtQueryFullAttributesFile','NtOpenFile','NtQueryDirectoryFile','NtClose']}
    arguments.update(NtQueryFullAttributesFile=8,NtOpenFile=24,NtQueryDirectoryFile=44,NtClose=4)
if a.shell_folders:
    defs={'kernel32':['ExitProcess','GetStdHandle','WriteFile','GetEnvironmentVariableW','GetTempPathW'],
          'shell32':['SHGetFolderPathW']}
    arguments.update(GetEnvironmentVariableW=12,GetTempPathW=8,SHGetFolderPathW=20)
if a.registry_class:
    defs={'kernel32':['ExitProcess','GetStdHandle','WriteFile'],
          'advapi32':['RegCreateKeyExW','RegCreateKeyExA','RegCloseKey','RegOpenKeyExW']}
    arguments.update(RegCreateKeyExW=36,RegCreateKeyExA=36,RegCloseKey=4,RegOpenKeyExW=20)
if a.process_error_mode:
    defs={'kernel32':['ExitProcess','GetStdHandle','WriteFile','GetCurrentProcess','GetErrorMode','SetErrorMode'],
          'ntdll':['NtSetInformationProcess','NtQueryInformationProcess']}
    arguments.update(GetCurrentProcess=0,GetErrorMode=0,SetErrorMode=4,NtSetInformationProcess=16,NtQueryInformationProcess=20)
if a.directory_create:
    defs={'kernel32':['ExitProcess','GetStdHandle','WriteFile','CreateDirectoryW','GetFileAttributesW','GetLastError','CreateFileW','ReadFile','CloseHandle'],
          'ntdll':['NtOpenFile','NtQueryDirectoryFile','NtClose']}
    arguments.update(CreateDirectoryW=8,GetFileAttributesW=4,GetLastError=0,CreateFileW=28,ReadFile=20,CloseHandle=4,NtOpenFile=24,NtQueryDirectoryFile=44,NtClose=4)
if a.find_first:
    defs={'kernel32':['ExitProcess','GetStdHandle','WriteFile','CreateDirectoryW','CreateFileW','CloseHandle','GetLastError','FindFirstFileW','FindFirstFileExW','FindNextFileW','FindClose']}
    arguments.update(CreateDirectoryW=8,CreateFileW=28,CloseHandle=4,GetLastError=0,FindFirstFileW=8,FindFirstFileExW=24,FindNextFileW=8,FindClose=4)
if a.crypt_query:
    defs={'kernel32':['ExitProcess','GetStdHandle','WriteFile','GetLastError','SetLastError','HeapAlloc','HeapFree','GetProcessHeap'],
          'ntdll':['__wine_dbg_write'],
          'crypt32':['CryptSIPLoad','CryptQueryObject','CryptMsgGetParam','CryptMsgClose','CertCloseStore','CertFindCertificateInStore','CertGetNameStringA','CertFreeCertificateContext']}
    arguments.update(GetLastError=0,SetLastError=4,HeapAlloc=12,HeapFree=12,GetProcessHeap=0,CryptSIPLoad=12,CryptQueryObject=44,CryptMsgGetParam=20,CryptMsgClose=4,CertCloseStore=8,CertFindCertificateInStore=24,CertGetNameStringA=24,CertFreeCertificateContext=4)
for dll,names in defs.items():
    if x86:names=[n+'@'+str(arguments[n]) for n in names]
    (out/(dll+'.def')).write_text('LIBRARY '+dll+'.dll\nEXPORTS\n'+'\n'.join(names)+'\n')
src=root/('tests/w-con/crypt-query.c' if a.crypt_query else 'tests/w-con/find-first.c' if a.find_first else 'tests/w-con/directory-create.c' if a.directory_create else 'tests/w-con/process-error-mode.c' if a.process_error_mode else 'tests/w-con/registry-class.c' if a.registry_class else 'tests/w-con/shell-folders.c' if a.shell_folders else 'tests/w-con/directory.c' if a.directory else 'tests/w-con/gdi-fonts.c' if a.gdi_fonts else 'tests/w-con/debug-write.c')
(out/'source-at-build.c').write_bytes(src.read_bytes())
(out/'builder-at-build.py').write_bytes(Path(__file__).resolve().read_bytes())
commands=[[str(tools/'clang'),'--target='+('i686' if x86 else 'aarch64')+'-w64-windows-gnu','-ffreestanding','-fno-stack-protector',*(['-Wall','-Wextra','-Werror'] if (a.find_first or a.crypt_query) else []),'-O1','-I'+str(wine/'include'),'-I'+str(wine/'include/msvcrt'),'-MD','-MF',str(out/'probe.d'),'-c',str(src),'-o',str(out/'probe.obj')]]
for dll in defs:commands.append([str(tools/'llvm-dlltool'),'-m','i386' if x86 else 'arm64',*(['-k'] if x86 else []),'-d',str(out/(dll+'.def')),'-l',str(out/(dll+'.lib'))])
commands.extend([[str(a.linker.absolute()),'/machine:'+a.machine,'/entry:mainCRTStartup','/subsystem:console','/nodefaultlib','/dynamicbase','/nxcompat','/timestamp:0','/map:'+str(out/'probe.map'),'/out:'+str(out/'probe.exe'),str(out/'probe.obj'),*[str(out/(dll+'.lib')) for dll in defs]],[str(tools/'llvm-readobj'),'--file-headers','--coff-imports',str(out/'probe.exe')]])
receipt={'result':'FAIL','scope':__doc__,'workload':'crypt-query' if a.crypt_query else 'find-first' if a.find_first else 'directory-create' if a.directory_create else 'process-error-mode' if a.process_error_mode else 'registry-class' if a.registry_class else 'shell-folders' if a.shell_folders else 'directory' if a.directory else 'gdi-fonts' if a.gdi_fonts else 'debug-write','machine':a.machine,'commands':[]}
try:
    for i,c in enumerate(commands):
        r=subprocess.run(c,capture_output=True,text=True,timeout=60);(out/f'step-{i}.log').write_text(r.stdout+r.stderr);receipt['commands'].append({'argv':c,'exit':r.returncode})
        if r.returncode:raise RuntimeError(f'step{i} failed')
    report=(out/f'step-{len(commands)-1}.log').read_text()
    for name in [n.split('@')[0] for names in defs.values() for n in names]:
        if 'Symbol: '+name+' (' not in report:raise RuntimeError('missing import '+name)
    deps=(out/'probe.d').read_text().replace('\\\n','').split(': ',1)[1].split()
    inputs=[src,Path(__file__).resolve(),*[out/(d+'.def') for d in defs],*[Path(d) for d in deps]]
    receipt.update(result='PE_BUILD_PASS_NOT_EXECUTED',binary_sha256=hashlib.sha256((out/'probe.exe').read_bytes()).hexdigest(),inputs={str(f):hashlib.sha256(f.read_bytes()).hexdigest() for f in inputs})
except Exception as e:receipt['error']=str(e)
(out/'result.json').write_text(json.dumps(receipt,indent=2)+'\n');print(receipt['result'],receipt.get('error',''));raise SystemExit(receipt['result']=='FAIL')
