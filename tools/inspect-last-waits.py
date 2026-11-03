# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exploration: stop at the guest syscall dispatcher (AROS_BREAK_ADDRESSES) through the independent RSP and keep, per Windows thread, its last entry into a waiting call with arguments and stack words; rewritten on every quiet period. Diagnostic only."""
import ast,json,os,socket,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
out=Path(sys.argv[2]);s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
wire=Path(__file__).with_name('inspect-wgui-pair.py');tree=ast.parse(wire.read_text())
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in {'receive','send','cmd','xml','memory'}],type_ignores=[]),str(wire),'exec'))
address=int(os.environ['AROS_BREAK_ADDRESSES'],16);waits={4,0x5b,0xff,0x34}
cmd('qSupported:multiprocess+;qXfer:features:read+')
roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
for child in roots[0]:
 if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
regs={};index=0
for root in roots:
 for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
reg=lambda name:int.from_bytes(bytes.fromhex(cmd(f'p{regs[name]:x}')),'little')
last={};hits=0
def save():(out/'last-waits.json').write_text(json.dumps({'hits':hits,'threads':last},indent=1)+'\n')
assert cmd(f'Z1,{address:x},4')=='OK'
deadline=time.monotonic()+float(os.environ.get('AROS_BREAK_SECONDS','1400'))
try:
 while time.monotonic()<deadline:
  s.settimeout(20)
  try:cmd('c')
  except TimeoutError:
   save();s.sendall(b'\x03');receive();s.settimeout(60);continue
  s.settimeout(60)
  if reg('pc')==address and reg('x8') in waits:
   hits+=1;sp=reg('sp');words=[]
   try:
    raw=memory(sp,1024)
    words=[hex(int.from_bytes(raw[i:i+8],'little')) for i in range(0,len(raw),8)]
   except ValueError:pass
   last[hex(reg('x18'))]={'number':hex(reg('x8')),'args':[hex(reg(f'x{i}')) for i in range(4)],'lr':hex(reg('x30')),'x9':hex(reg('x9')),'sp':hex(sp),'stack':[w for w in words if 0x200000000<=int(w,16)<0x260000000]}
  assert cmd(f'z1,{address:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{address:x},4')=='OK'
finally:
 save()
 try:cmd(f'z1,{address:x},4')
 except Exception:pass
 try:send('c')
 except Exception:pass
