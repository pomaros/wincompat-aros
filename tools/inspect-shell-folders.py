# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Capture real Windows shell-folder status/output at Native process termination."""
import hashlib,json,os,re,runpy,subprocess,sys
from pathlib import Path
out=Path(sys.argv[2]);root=Path(__file__).resolve().parents[1]
pe=root/'artifacts/w-bnet-folders-observed-x86-pe/probe.exe';mapping=pe.with_suffix('.map')
address=int(re.search(r'^\s+\S+\s+_folder_observation\s+([0-9a-fA-F]+)\s',mapping.read_text(),re.M)[1],16)
native=root.parent/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll'
exports=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(native)],text=True)
name='NtCreateKey' if os.environ.get('AROS_FOLDER_CREATE_CLASS')=='1' else 'NtTerminateProcess'
target=0x200000000+int(re.search(r'Name: '+name+r'\s+RVA: (0x[0-9a-fA-F]+)',exports)[1],16)
(out/'folder-binding.json').write_text(json.dumps({'scope':__doc__,'pe_sha256':hashlib.sha256(pe.read_bytes()).hexdigest(),'map_sha256':hashlib.sha256(mapping.read_bytes()).hexdigest(),'ntdll_sha256':hashlib.sha256(native.read_bytes()).hexdigest(),'state':hex(address),'layout':'stage ULONG, HRESULT LONG, UTF16[260]','breakpoint':hex(target)},indent=2)+'\n')
os.environ.update(AROS_BREAK_ADDRESSES=hex(target),AROS_BREAK_LIMIT='1',AROS_BREAK_SECONDS='240',AROS_BREAK_MEMORY=hex(address)+':528')
if name=='NtCreateKey':os.environ.update(AROS_BREAK_MATCH='x1=0xf003f',AROS_BREAK_MEMORY_REG='x4:16,x2:128')
runpy.run_path(str(Path(__file__).with_name('inspect-call-stack.py')),run_name='__main__')
