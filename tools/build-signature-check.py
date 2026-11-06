#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
from pathlib import Path
import subprocess
import argparse
parser=argparse.ArgumentParser(description='Build ARM64 and x86 signature diagnostics using the local Wine headers')
parser.add_argument('--out',type=Path,required=True)
args=parser.parse_args()
base=Path(__file__).resolve().parents[2];p=args.out.resolve();p.mkdir(parents=True,exist_ok=False)
t=base/'aros-crosstools/bin';wine=base/'Build/w-unix-wine-src'
imports={'kernel32':{'WriteFile':20,'GetStdHandle':4,'GetLastError':0,'HeapAlloc':12,'HeapFree':12,'GetProcessHeap':0,'ExitProcess':4},'crypt32':{'CryptQueryObject':44,'CryptMsgGetParam':20,'CertFindCertificateInStore':24,'CertGetNameStringA':24,'CertGetNameStringW':24,'CertGetCertificateChain':32,'CertFreeCertificateChain':4,'CertFreeCertificateContext':4,'CryptMsgClose':4,'CertCloseStore':8},'wintrust':{'WinVerifyTrust':12}}
for arch,machine in [('aarch64','arm64'),('i686','x86')]:
 d=p/arch;d.mkdir(exist_ok=True);libs=[]
 for dll,funcs in imports.items():
  de=d/(dll+'.def');de.write_text('LIBRARY '+dll+'.dll\nEXPORTS\n'+'\n'.join(n+('@'+str(sz) if arch=='i686' else '') for n,sz in funcs.items())+'\n');lib=d/(dll+'.lib');libs.append(str(lib))
  subprocess.run([str(t/'llvm-dlltool'),'-m','i386' if arch=='i686' else 'arm64',*(['-k'] if arch=='i686' else []),'-d',str(de),'-l',str(lib)],check=True)
 subprocess.run(['/opt/homebrew/opt/llvm/bin/clang','--target='+arch+'-w64-windows-gnu','-ffreestanding','-fno-stack-protector','-O1','-I'+str(base/'Build/w-unix-wine-aros/include'),'-I'+str(wine/'include'),'-I'+str(wine/'include/msvcrt'),'-c',str(base/'wincompat-aros/tests/w-con/signature-check.c'),'-o',str(d/'probe.obj')],check=True)
 subprocess.run(['/opt/homebrew/bin/lld-link','/machine:'+machine,'/entry:mainCRTStartup','/subsystem:console','/nodefaultlib','/dynamicbase','/nxcompat','/out:'+str(d/'probe.exe'),str(d/'probe.obj'),*libs],check=True)
