# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Capture the real WoW64 ntdll debug-write boundary without changing the guest."""
import hashlib,json,os,re,runpy,subprocess,sys
from pathlib import Path

out=Path(sys.argv[2]);elf=out/'WineBootstrap'
nm=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-nm',str(elf)],text=True)
symbols={name:int(value,16) for value,kind,name in re.findall(r'^([0-9a-f]+) ([A-Za-z]) (\S+)$',nm,re.M)}
address=0x400000000+symbols['__wine_aros_unix_call']-symbols['WineBootstrap']
(out/'debug-write-binding.json').write_text(json.dumps({
    'scope':__doc__,'elf_sha256':hashlib.sha256(elf.read_bytes()).hexdigest(),
    'guest_address':hex(address),'symbol':'__wine_aros_unix_call',
    'filter':'x1=2; inspect x0 independently for the null ntdll handle',
    'main_teb32':'0x30002000'},indent=2)+'\n')
os.environ.update(AROS_BREAK_ADDRESSES=hex(address),AROS_BREAK_MATCH='x1=2',
    AROS_BREAK_LIMIT='1',AROS_BREAK_SECONDS='330',
    AROS_BREAK_MEMORY_REG='x2:32',
    AROS_BREAK_MEMORY='0x30003004:4,0x30003404:1024,0x30101000:64,0x30005000:720')
runpy.run_path(str(Path(__file__).with_name('inspect-call-stack.py')),run_name='__main__')
