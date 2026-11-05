# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exploratory main installer QPC wait capture, bound to the actual payload."""
import hashlib,json,os,re,runpy,subprocess,sys
from pathlib import Path
out=Path(sys.argv[2]);elf=out/'WineBootstrap'
nm=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-nm','-n',str(elf)],text=True)
symbols={n:int(v,16) for v,k,n in re.findall(r'^([0-9a-f]+) ([A-Za-z]) (\S+)$',nm,re.M)}
lines=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-objdump','-D','--section=.rodata',
    '--start-address='+hex(symbols['__wine_aros_dispatcher']),
    '--stop-address='+hex(symbols['__wine_aros_unix_call']),str(elf)],text=True).splitlines()
entries=[]
for i,line in enumerate(lines):
    if re.search(r'cmp\s+x8, #0x31\b',line):
        for j in range(i+1,min(i+8,len(lines)-2)):
            if re.search(r'mov\s+x10, #0x20\b',lines[j]) and re.search(r'str\s+x10, \[x20, #0x10\]',lines[j+1]):
                entries.append(int(lines[j+2].split(':',1)[0].strip(),16))
if len(entries)!=1:raise RuntimeError('QPC transport not uniquely identified: '+str(entries))
address=0x400000000+entries[0]-symbols['WineBootstrap']
match=os.environ.get('AROS_BNET_COUNTER_ADDRESS','0x1000424d8')
(out/'wait-breakpoint.json').write_text(json.dumps({'scope':__doc__,'elf_sha256':hashlib.sha256(elf.read_bytes()).hexdigest(),
    'guest_address':hex(address),'counter_output_match':match,'scope_limit':'Observed isolated installer profile address; no portable application acceptance'},indent=2)+'\n')
os.environ.update(AROS_BREAK_ADDRESSES=hex(address),AROS_BREAK_MATCH='x0='+match,
    AROS_BREAK_LIMIT='1',AROS_BREAK_MEMORY='0x30005000:720,0x1120000:4096')
os.environ.pop('AROS_BREAK_EXCLUDE',None)
runpy.run_path(str(Path(__file__).with_name('inspect-call-stack.py')),run_name='__main__')
