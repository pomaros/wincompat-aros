# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Stop on actual Wine loader failure; diagnostic only, never a GUI verdict."""
import ast,hashlib,json,os,re,socket,struct,subprocess,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
PROJECT = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
out=Path(sys.argv[2]);s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
# Reuse the exact local wire helpers without executing the pair workload.
wire=Path(__file__).with_name('inspect-wgui-pair.py');tree=ast.parse(wire.read_text());names={'receive','send','cmd','xml','memory','u64'}
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in names],type_ignores=[]),str(wire),'exec'))
def wide(address):
 value=''
 for _ in range(32):
  data=memory(address,min(32,4096-(address&4095)));part=data.decode('utf-16-le')
  if '\0' in part:return value+part.split('\0')[0]
  value+=part;address+=len(data)
 return value
trace=[];pending={};armed=set()
def store():
 (out/'loader-trace.json').write_text(json.dumps({'scope':__doc__,'wire_sha256':hashlib.sha256(wire.read_bytes()).hexdigest(),'events':trace},indent=2)+'\n')
try:
 cmd('qSupported:multiprocess+;qXfer:features:read+')
 roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
 for child in roots[0]:
  if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
 regs={};index=0
 for root in roots:
  for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
 def reg(name):return int.from_bytes(bytes.fromhex(cmd(f'p{regs[name]:x}')),'little')
 dll=(PROJECT/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll');blob=dll.read_bytes();pe=int.from_bytes(blob[60:64],'little');preferred=struct.unpack_from('<Q',blob,pe+48)[0]
 symbols=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-nm',str(dll)],text=True)
 def address(name):
  m=re.search(r'^([0-9a-fA-F]+) [tT] '+name+r'$',symbols,re.M);assert m,name
  return 0x200000000+int(m[1],16)-preferred
 load=address('load_dll');terminate=address('NtTerminateProcess');sites={load,terminate};deadline=time.monotonic()+180
 while time.monotonic()<deadline:
  for a in sites:assert cmd(f'Z1,{a:x},4')=='OK';armed.add(a)
  s.settimeout(30)
  try:stop=cmd('c')
  except TimeoutError:s.sendall(b'\x03');stop=receive()
  s.settimeout(60)
  for a in armed:assert cmd(f'z1,{a:x},4')=='OK'
  armed.clear()
  if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
  pc=reg('pc')
  if pc not in sites:continue
  peb=u64(reg('x18')+0x60);params=u64(peb+0x20);length=int.from_bytes(memory(params+112,2),'little');assert length<256
  line=memory(u64(params+120),length).decode('utf-16-le');sp=reg('sp');key=(line,sp)
  if pc==load:
   event={'kind':'load','command_line':line,'library':wide(reg('x1')),'return':reg('x30'),'sp':sp};pending[key]=event;trace.append(event);sites.add(event['return'])
  elif pc==terminate:
   failure={'kind':'terminate','command_line':line,'status':hex(reg('x1')&0xffffffff),'pc':pc,'lr':reg('x30'),'sp':sp,'stack':memory(sp,512).hex(),'ntdll_sha256':hashlib.sha256(blob).hexdigest()};trace.append(failure);store();(out/'loader-failure.json').write_text(json.dumps(failure,indent=2)+'\n');raise RuntimeError('actual loader termination captured')
  elif key in pending and pending[key]['return']==pc:
   event=pending.pop(key);event['status']=hex(reg('x0')&0xffffffff)
  store();assert cmd('s').startswith('T')
 raise RuntimeError('loader diagnostic deadline')
finally:
 for a in armed:
  try:cmd(f'z1,{a:x},4')
  except Exception:pass
 s.close()
