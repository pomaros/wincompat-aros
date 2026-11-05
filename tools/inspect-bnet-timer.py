# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Independent WM_TIMER GetDispatchParams preparation and framebuffer observation."""
import ast,hashlib,json,re,socket,subprocess,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
out=Path(sys.argv[2]);dll=Path(__file__).resolve().parents[1]/'artifacts/wv-4-link/win32u.dll'
table=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(dll)],text=True)
rva=int(re.search(r'Name: NtUserMessageCall\s+RVA: (0x[0-9a-fA-F]+)',table)[1],16)
s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
wire=Path(__file__).with_name('inspect-wgui-pair.py');tree=ast.parse(wire.read_text());exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in {'receive','send','cmd','xml','memory'}],type_ignores=[]),str(wire),'exec'))
cmd('qSupported:multiprocess+;qXfer:features:read+')
roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
for child in roots[0]:
 if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
regs={};index=0
for root in roots:
 for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
reg=lambda n:int.from_bytes(bytes.fromhex(cmd(f'p{regs[n]:x}')),'little')
u64=lambda a:int.from_bytes(memory(a,8),'little')
state={'scope':__doc__,'dll_sha256':hashlib.sha256(dll.read_bytes()).hexdigest(),'message_call_rva':hex(rva),'dispatch_kind':'0x3001','other_dispatch_messages':{},'queries':[],'dispatches':[],'error':None};armed=set();deadline=time.monotonic()+390

def save():(out/'timer-dispatch.json').write_text(json.dumps(state,indent=2)+'\n')
def arm(a):assert cmd(f'Z1,{a:x},4')=='OK';armed.add(a)
def remove(a):assert cmd(f'z1,{a:x},4')=='OK';armed.discard(a)
def resume():
 s.settimeout(30)
 try:stop=cmd('c')
 except TimeoutError:s.sendall(b'\x03');stop=receive()
 s.settimeout(60)
 if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
 return reg('pc')
def step(a):remove(a);assert cmd('s').startswith('T');arm(a)
def modules(teb):
 peb=u64(teb+0x60);ldr=u64(peb+0x18);head=ldr+0x10;entry=u64(head);seen=set();items=[]
 while entry and entry!=head and entry not in seen and len(seen)<128:
  seen.add(entry);raw=memory(entry,0x68);n=int.from_bytes(raw[0x58:0x5a],'little');p=int.from_bytes(raw[0x60:0x68],'little')
  name=memory(p,n).decode('utf-16-le').lower() if p and 0<n<=512 else ''
  items.append({'name':name,'base':int.from_bytes(raw[0x30:0x38],'little'),'size':int.from_bytes(raw[0x40:0x44],'little')});entry=int.from_bytes(raw[:8],'little')
 return items
def frame(label):
 a=json.loads((out/'runtime/command.json').read_text());q=socket.socket(socket.AF_UNIX);q.settimeout(10);q.connect(a[a.index('-qmp')+1].split(',')[0][5:]);f=q.makefile('rwb',buffering=0);json.loads(f.readline())
 def call(name,args=None):
  v={'execute':name}
  if args:v['arguments']=args
  f.write((json.dumps(v)+'\n').encode())
  while True:
   r=json.loads(f.readline())
   if 'return' in r or 'error' in r:return r
 call('qmp_capabilities');record={'status':call('query-status'),'screendump':call('screendump',{'filename':str((out/(label+'.ppm')).resolve())})};q.close();return record
try:
 gate=0x200064da0;arm(gate);address=None
 while time.monotonic()<deadline:
  pc=resume()
  if pc!=gate:continue
  items=modules(reg('x18'));module=next((m for m in items if m['name']=='win32u.dll'),None)
  state['queries'].append({'class':hex(reg('x0')),'caller':hex(reg('x30')),'win32u':module});save()
  if module and module['base']<=reg('x30')<module['base']+module['size']:
   state['modules']=items;address=module['base']+rva;remove(gate);arm(address);save();break
  step(gate)
 if not address:raise RuntimeError('loaded Win32u gate not reached')
 while time.monotonic()<deadline:
  pc=resume()
  if pc!=address:continue
  msg=reg('x1')&0xffffffff;kind=reg('x5')&0xffffffff
  if kind!=0x3001 or msg!=0x113:
   if kind==0x3001:
    key=hex(msg);state['other_dispatch_messages'][key]=state['other_dispatch_messages'].get(key,0)+1
    if state['other_dispatch_messages'][key]<=4:save()
   step(address);continue
  teb=reg('x18');ret=reg('x30');params=reg('x4');sequence=len(state['dispatches'])+1
  item={'teb':hex(teb),'caller':hex(ret),'msg':hex(msg),'kind':hex(kind),'hwnd':hex(reg('x0')),'id':hex(reg('x2')),'lparam':hex(reg('x3')),'params_address':hex(params),'frame_entry':frame('timer-prepare-entry-'+str(sequence))};state['dispatches'].append(item)
  try:
   cpu=u64(teb+0x1488);context=memory(cpu,720);item['cpu_area']=context.hex();esp=int.from_bytes(context[4+0xc4:4+0xc8],'little');item['x86_stack_address']=hex(esp&~4095);item['x86_stack']=memory(esp&~4095,4096).hex()
  except Exception as e:item['stack_error']=repr(e)
  save();remove(address);arm(ret)
  while time.monotonic()<deadline:
   if resume()==ret:
    item['prepare_return']=hex(reg('x0'));item['params']=memory(params,72).hex();item['last_error64']=int.from_bytes(memory(teb+0x68,4),'little');item['last_error32']=int.from_bytes(memory(teb+0x2034,4),'little');item['frame_return']=frame('timer-prepare-return-'+str(sequence));save();break
   item['intermediate_stop']={'pc':hex(reg('pc')),'sp':hex(reg('sp')),'teb':hex(reg('x18'))};save()
  if 'prepare_return' not in item or item['prepare_return']=='0x0' or sequence>=2:break
  remove(ret);assert cmd('s').startswith('T');arm(address)
except BaseException as e:state['error']=repr(e);raise
finally:
 save()
 for a in list(armed):
  try:remove(a)
  except Exception:pass
 try:send('c')
 except Exception:pass
