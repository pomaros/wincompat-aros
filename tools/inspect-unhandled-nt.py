# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exploratory first unknown generic NT call, bound to the actual guest payload."""
import hashlib,json,os,re,runpy,subprocess,sys
from pathlib import Path

out=Path(sys.argv[2]);elf=out/'WineBootstrap'
nm=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-nm','-n',str(elf)],text=True)
symbols={name:int(value,16) for value,kind,name in re.findall(r'^([0-9a-f]+) ([A-Za-z]) (\S+)$',nm,re.M)}
start=symbols['__wine_aros_dispatcher'];end=symbols['__wine_aros_unix_call']
lines=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-objdump','-D','--section=.rodata',
    '--start-address='+hex(start),'--stop-address='+hex(end),str(elf)],text=True).splitlines()
candidates=[];terminations=[]
for i,line in enumerate(lines[:-2]):
    if re.search(r'cmp\s+x8, #0x1e\b',line) and 'b.ne' in lines[i+1] and re.search(r'mov\s+x3, x2\b',lines[i+2]):
        candidates.append(int(lines[i+1].split(':',1)[0].strip(),16))
    if re.search(r'cmp\s+x8, #0x2c\b',line) and 'b.eq' in lines[i+1] and re.search(r'cmp\s+x8, #0x53\b',lines[i+2]):
        target=re.search(r'b.eq\s+0x([0-9a-f]+)',lines[i+1])
        if target:terminations.append(int(target.group(1),16))
if len(terminations)!=1:raise RuntimeError('termination branch is not uniquely identified: '+str(terminations))
if len(candidates)!=1:raise RuntimeError('generic fallthrough is not uniquely identified: '+str(candidates))
address=0x400000000+candidates[0]-symbols['WineBootstrap']
mode=os.environ.get('AROS_INSPECT_MODE','unknown')
if mode=='create-thread':
    entries=[]
    for i,line in enumerate(lines):
        if re.search(r'cmp\s+x8, #0x85\b',line) and i+1<len(lines) and 'b.ne' in lines[i+1]:
            for j in range(i+2,min(i+150,len(lines)-2)):
                if re.search(r'mov\s+x10, #0x12\b',lines[j]) and re.search(r'str\s+x10, \[x20, #0x10\]',lines[j+1]):
                    entries.append(int(lines[j+2].split(':',1)[0].strip(),16));break
    if len(entries)!=1:raise RuntimeError('thread transport is not uniquely identified: '+str(entries))
    address=0x400000000+entries[0]-symbols['WineBootstrap']
    os.environ['AROS_BREAK_MEMORY_REG']='x20:256'
elif mode!='unknown':raise ValueError('unknown inspection mode')
termination=0x400000000+terminations[0]-symbols['WineBootstrap']
# Bind known protocol1 operations to the actual controller source as well.
# NtFreeVirtualMemory executes this branch without taking it; it has its own
# VM marshalling. Main-process termination is intentionally observed, whereas
# ordinary worker termination remains a supported operation.
controller=Path(__file__).resolve().parents[1]/'src/aros/WineProcess.c'
known=set()
for line in controller.read_text().splitlines():
    if re.search(r'words\[2\]==1(?![0-9])',line):
        known.update(int(x,0) for x in re.findall(r'words\[1\]==(0x[0-9a-f]+|[0-9]+)',line))
known.add(0x1e);known.discard(0x2c)
if not {0x1e,0xf,0x39,0x46,0x6c,0xf8,0x53}.issubset(known):raise RuntimeError('controller generic-service binding incomplete')
excluded=[hex(x) for x in sorted(known)]
(out/'unhandled-breakpoint.json').write_text(json.dumps({'scope':__doc__,'mode':mode,
    'elf_sha256':hashlib.sha256(elf.read_bytes()).hexdigest(),'controller_sha256':hashlib.sha256(controller.read_bytes()).hexdigest(),'payload_symbol':hex(symbols['WineBootstrap']),
    'section_offset':hex(candidates[0]),'guest_address':hex(address),'termination_address':hex(termination),'excluded_native_ids':excluded},indent=2)+'\n')
os.environ.update(AROS_BREAK_ADDRESSES=hex(address)+','+hex(termination),AROS_BREAK_EXCLUDE=','.join(excluded),
    AROS_BREAK_LIMIT='1',AROS_BREAK_OBJECT_ATTRIBUTES='1',
    AROS_BREAK_MEMORY='0x30005000:720,0x1120000:4096,0x1130000:4096')
os.environ.pop('AROS_BREAK_MATCH',None)
runpy.run_path(str(Path(__file__).with_name('inspect-call-stack.py')),run_name='__main__')
