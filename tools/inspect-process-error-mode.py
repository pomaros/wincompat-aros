# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Capture actual process hard-error-mode input before its Native NT transport."""
import hashlib,json,os,re,runpy,subprocess,sys
from pathlib import Path
out=Path(sys.argv[2]);native=Path(__file__).resolve().parents[2]/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll'
exports=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(native)],text=True)
target=0x200000000+int(re.search(r'Name: NtSetInformationProcess\s+RVA: (0x[0-9a-fA-F]+)',exports)[1],16)
(out/'process-mode-binding.json').write_text(json.dumps({'scope':__doc__,'native_ntdll_sha256':hashlib.sha256(native.read_bytes()).hexdigest(),'breakpoint':hex(target),'class':12,'value_layout':'ULONG at input x2, length x3'},indent=2)+'\n')
os.environ.update(AROS_BREAK_ADDRESSES=hex(target),AROS_BREAK_MATCH='x1=12',AROS_BREAK_LIMIT='1',AROS_BREAK_SECONDS='240',AROS_BREAK_MEMORY_REG='x2:4')
runpy.run_path(str(Path(__file__).with_name('inspect-call-stack.py')),run_name='__main__')
