# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Independently capture the first translated null-execute exception and x86 callers."""
import ast,hashlib,json,re,socket,subprocess,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
out=Path(sys.argv[2]);dll=Path(__file__).resolve().parents[2]/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll'
exports=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(dll)],text=True)
address=0x200000000+int(re.search(r'Name: NtRaiseException\s+RVA: (0x[0-9a-fA-F]+)',exports)[1],16)
s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
wire=Path(__file__).with_name('inspect-wgui-pair.py');tree=ast.parse(wire.read_text())
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in {'receive','send','cmd','xml','memory'}],type_ignores=[]),str(wire),'exec'))
cmd('qSupported:multiprocess+;qXfer:features:read+')
roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
for child in roots[0]:
    if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
regs={};index=0
for root in roots:
    for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
reg=lambda n:int.from_bytes(bytes.fromhex(cmd(f'p{regs[n]:x}')),'little')
u32=lambda a:int.from_bytes(memory(a,4),'little')
u64=lambda a:int.from_bytes(memory(a,8),'little')
state={'scope':__doc__,'ntdll_sha256':hashlib.sha256(dll.read_bytes()).hexdigest(),'address':hex(address),'exceptions':[],'capture':None,'error':None}
def save():(out/'null-execute.json').write_text(json.dumps(state,indent=2)+'\n')
assert cmd(f'Z1,{address:x},4')=='OK'
deadline=time.monotonic()+390
try:
    while time.monotonic()<deadline:
        s.settimeout(30)
        try:stop=cmd('c')
        except TimeoutError:s.sendall(b'\x03');stop=receive()
        s.settimeout(60)
        if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
        if reg('pc')!=address:continue
        raw=memory(reg('x0'),152);code=int.from_bytes(raw[:4],'little');site=int.from_bytes(raw[16:24],'little')
        state['exceptions'].append({'code':hex(code),'address':hex(site),'record':raw.hex(),'first_chance':reg('x2'),'teb':hex(reg('x18'))});save()
        if code==0xc0000005 and site==0:
            teb=reg('x18');area=memory(u64(teb+0x1488),720);ctx=area[4:];esp=int.from_bytes(ctx[196:200],'little');ebp=int.from_bytes(ctx[180:184],'little')
            capture={'cpu_area':area.hex(),'eip':hex(int.from_bytes(ctx[184:188],'little')),'esp':hex(esp),'ebp':hex(ebp),'stack_address':hex(esp&~4095),'stack':memory(esp&~4095,4096).hex(),'frames':[],'modules':[]}
            state['capture']=capture;save()
            for _ in range(32):
                try:prev=u32(ebp);ret=u32(ebp+4);capture['frames'].append({'ebp':hex(ebp),'return':hex(ret)})
                except ValueError:break
                if prev<=ebp:break
                ebp=prev
            peb=u32(teb+0x2030);ldr=u32(peb+12);head=ldr+12;entry=u32(head);seen=set()
            while entry and entry!=head and entry not in seen and len(seen)<128:
                seen.add(entry);data=memory(entry,52);length=int.from_bytes(data[44:46],'little');buf=int.from_bytes(data[48:52],'little')
                capture['modules'].append({'name':memory(buf,length).decode('utf-16-le') if buf and 0<length<=512 else '', 'base':hex(int.from_bytes(data[24:28],'little')),'size':int.from_bytes(data[32:36],'little')});entry=int.from_bytes(data[:4],'little')
            save();break
        assert cmd(f'z1,{address:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{address:x},4')=='OK'
except BaseException as e:state['error']=repr(e);raise
finally:
    save()
    try:cmd(f'z1,{address:x},4');send('c')
    except Exception:pass
