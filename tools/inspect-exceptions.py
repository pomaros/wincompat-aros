# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exploration: record the first synchronous exceptions delivered to the Wine exception entry (ESR, FAR, PC, SP) through the independent RSP; diagnostic only."""
import ast,json,os,socket,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
out=Path(sys.argv[2]);s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
wire=Path(__file__).with_name('inspect-wgui-pair.py');tree=ast.parse(wire.read_text())
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in {'receive','send','cmd','xml','memory'}],type_ignores=[]),str(wire),'exec'))
entry=int(os.environ['AROS_EXCEPTION_ENTRY'],16);limit=int(os.environ.get('AROS_EXCEPTION_LIMIT','12'))
hits=[]
cmd('qSupported:multiprocess+;qXfer:features:read+')
roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
for child in roots[0]:
 if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
regs={};index=0
for root in roots:
 for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
reg=lambda name:int.from_bytes(bytes.fromhex(cmd(f'p{regs[name]:x}')),'little')
u64=lambda a:int.from_bytes(memory(a,8),'little')
assert cmd(f'Z1,{entry:x},4')=='OK'
deadline=time.monotonic()+float(os.environ.get('AROS_EXCEPTION_SECONDS','150'))
try:
 while len(hits)<limit and time.monotonic()<deadline:
  s.settimeout(40)
  try:stop=cmd('c')
  except TimeoutError:s.sendall(b'\x03');stop=receive()
  s.settimeout(60)
  if reg('pc')!=entry:continue
  record=reg('x0')
  hit={'esr':hex(reg('x1')),'far':hex(reg('x2')),'generation':reg('x3'),'pc':hex(u64(record+256)),'sp':hex(u64(record+248)),'lr':hex(u64(record+240)),'x18':hex(u64(record+144))}
  try:hit['code']=memory(u64(record+256),16).hex()
  except ValueError:pass
  hits.append(hit)
  assert cmd(f'z1,{entry:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{entry:x},4')=='OK'
finally:
 try:cmd(f'z1,{entry:x},4')
 except Exception:pass
 (out/'exceptions.json').write_text(json.dumps({'entry':hex(entry),'hits':hits},indent=1)+'\n')
 try:send('c')
 except Exception:pass
