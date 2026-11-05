# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Capture the real Native NtQueryDirectoryFile used by Wine font discovery."""
import hashlib,json,os,re,runpy,subprocess,sys
from pathlib import Path
out=Path(sys.argv[2]);dll=Path(__file__).resolve().parents[2]/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll'
table=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(dll)],text=True)
address=0x200000000+int(re.search(r'Name: NtQueryDirectoryFile\s+RVA: (0x[0-9a-fA-F]+)',table)[1],16)
(out/'directory-binding.json').write_text(json.dumps({'scope':__doc__,'ntdll_sha256':hashlib.sha256(dll.read_bytes()).hexdigest(),'address':hex(address),'filter':'FileBothDirectoryInformation3','fixed_memory_scope':'Main WoW64 native PEB NLS pointers, actual native uppercase/lowercase table slots and main CPUArea'},indent=2)+'\n')
os.environ.update(AROS_BREAK_ADDRESSES=hex(address),AROS_BREAK_MATCH='x7=3',AROS_BREAK_LIMIT='1',AROS_BREAK_SECONDS='210',
    AROS_BREAK_MEMORY_REG='sp:32,x4:16,x5:128',AROS_BREAK_MEMORY='0x301000a0:24,0x2000b0500:16,0x30005000:720')
runpy.run_path(str(Path(__file__).with_name('inspect-call-stack.py')),run_name='__main__')
