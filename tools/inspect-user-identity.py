#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Capture the actual IME context lookup before its observed fault, through RSP."""
import ast,hashlib,json,os,socket,struct,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
out=Path(sys.argv[2]);s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
wire=Path(__file__).with_name('inspect-wgui-pair.py');tree=ast.parse(wire.read_text())
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in {'receive','send','cmd','xml','memory','u64'}],type_ignores=[]),str(wire),'exec'))
dll=Path(os.environ['AROS_IDENTITY_IMM32']);raw=dll.read_bytes();nt=struct.unpack_from('<I',raw,60)[0];sections=nt+24+struct.unpack_from('<H',raw,nt+20)[0]
rva=0x152b8;base=0x241aa0000;site=base+rva;signature=None
for i in range(struct.unpack_from('<H',raw,nt+6)[0]):
 at=sections+40*i;size,va,stored,offset=struct.unpack_from('<IIII',raw,at+8)
 if va<=rva and rva-va+16<=stored:signature=raw[offset+rva-va:offset+rva-va+16]
assert signature and signature[:4]==bytes.fromhex('61ba40f9')
armed=False
try:
 cmd('qSupported:multiprocess+;qXfer:features:read+')
 roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
 for child in roots[0]:
  if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
 regs={};index=0
 for root in roots:
  for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
 def reg(name):return int.from_bytes(bytes.fromhex(cmd(f'p{regs[name]:x}')),'little')
 assert cmd(f'Z1,{site:x},4')=='OK';armed=True;deadline=time.monotonic()+120
 while time.monotonic()<deadline:
  s.settimeout(30)
  try:stop=cmd('c')
  except TimeoutError:s.sendall(b'\x03');stop=receive()
  s.settimeout(60)
  if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
  if reg('pc')!=site:continue
  state={name:reg(name) for name in ('pc','sp','x0','x1','x18','x19','x30','cpsr')}
  assert memory(site,16)==signature
  state.update(result='ACTUAL_IME_CONTEXT_LOOKUP',process_id=u64(state['x18']+0x40),thread_id=u64(state['x18']+0x48),imc=state['x19'],dll_sha256=hashlib.sha256(raw).hexdigest(),code_signature=signature.hex(),wire_sha256=hashlib.sha256(wire.read_bytes()).hexdigest())
  (out/'user-identity-imc.json').write_text(json.dumps(state,indent=2)+'\n');break
 else:raise RuntimeError('identity fault site not observed')
finally:
 if armed:
  try:cmd(f'z1,{site:x},4')
  except Exception:pass
 try:cmd('D')
 except Exception:pass
 s.close()
