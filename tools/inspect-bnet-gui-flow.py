# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Independent bounded installer timer/window-data/message flow and framebuffer capture."""
import ast,hashlib,json,os,re,socket,subprocess,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
out=Path(sys.argv[2]);dll=Path(os.environ.get('AROS_WIN32U_DLL',str(Path(__file__).resolve().parents[1]/'artifacts/wv-4-link/win32u.dll')))
table=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(dll)],text=True)
rva=int(re.search(r'Name: NtUserMessageCall\s+RVA: (0x[0-9a-fA-F]+)',table)[1],16)
targets={name:int(re.search(r'Name: '+name+r'\s+RVA: (0x[0-9a-fA-F]+)',table)[1],16) for name in
 ['NtUserMessageCall','NtUserSetTimer','NtUserCallHwndParam','NtUserSetWindowLong','NtUserSetWindowLongPtr']}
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
state={'scope':__doc__,'dll_sha256':hashlib.sha256(dll.read_bytes()).hexdigest(),'message_call_rva':hex(rva),'dispatch_kind':'0x3001','other_dispatch_messages':{},'queries':[],'dispatches':[],'calls':[],'stops':[],'error':None};armed=set();deadline=time.monotonic()+390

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

state['target_rvas']={n:hex(v) for n,v in targets.items()}
def snapshot():
 record={'pc':hex(reg('pc')),'sp':hex(reg('sp')),'teb':hex(reg('x18'))}
 try:
  teb=0x30000000;record['main_cid64']=memory(teb+0x40,16).hex();record['main_cid32']=memory(teb+0x2020,8).hex()
  cpu=u64(teb+0x1488);area=memory(cpu,720);record['cpu_area']=area.hex();esp=int.from_bytes(area[4+0xc4:4+0xc8],'little');record['stack_address']=hex(esp&~4095);record['stack']=memory(esp&~4095,4096).hex()
 except Exception as e:record['memory_error']=repr(e)
 return record
try:
 gate=0x200064da0;arm(gate);module=None
 while time.monotonic()<deadline:
  pc=resume()
  if pc!=gate:continue
  items=modules(reg('x18'));candidate=next((m for m in items if m['name']=='win32u.dll'),None)
  state['queries'].append({'class':hex(reg('x0')),'caller':hex(reg('x30')),'win32u':candidate});save()
  if candidate and candidate['base']<=reg('x30')<candidate['base']+candidate['size']:
   module=candidate;state['modules']=items;remove(gate);break
  step(gate)
 if not module:raise RuntimeError('loaded GUI gate not reached')
 addresses={module['base']+v:n for n,v in targets.items()}
 for a in addresses:arm(a)
 while time.monotonic()<deadline:
  pc=resume()
  if pc not in addresses:
   if len(state['stops'])<16:state['stops'].append(snapshot());save()
   continue
  name=addresses[pc];args=[reg('x'+str(i)) for i in range(7)]
  if ('WindowLong' in name and args[1]&0xffffffff!=0xffffffeb) or (name=='NtUserCallHwndParam' and not(args[1]&0xffffffff==0xffffffeb and args[2]&0xffffffff in (9,10,11,12))) or (name=='NtUserMessageCall' and not(args[1]&0xffffffff==0x113 and args[5]&0xffffffff==0x3001)):
   step(pc);continue
  item={'name':name,'args':[hex(a) for a in args],'teb':hex(reg('x18')),'caller':hex(reg('x30')),'entry':snapshot()};state['calls'].append(item)
  timer=name=='NtUserMessageCall'
  if timer:state['dispatches'].append(item);item['frame_entry']=frame('timer-flow-entry-'+str(len(state['dispatches'])))
  save();caller=reg('x30');remove(pc);arm(caller)
  while time.monotonic()<deadline:
   stopped=resume()
   if stopped==caller:break
   if stopped in addresses:step(stopped)
   elif len(state['stops'])<16:state['stops'].append(snapshot());save()
  else:raise RuntimeError('observed GUI call did not return')
  item['return']=hex(reg('x0'));item['last_error64']=int.from_bytes(memory(int(item['teb'],16)+0x68,4),'little');item['last_error32']=int.from_bytes(memory(int(item['teb'],16)+0x2034,4),'little')
  if name=='NtUserCallHwndParam' and reg('x0'):
   try:item['object_pointer']=hex(reg('x0'));item['object_bytes']=memory(reg('x0'),1024).hex()
   except Exception as e:item['object_error']=repr(e)
  if timer:
   item['params']=memory(args[4],72).hex();item['frame_return']=frame('timer-flow-return-'+str(len(state['dispatches'])))
  save();remove(caller);assert cmd('s').startswith('T');arm(pc)
  if len(state['calls'])>=64 or len(state['dispatches'])>=3:break
except BaseException as e:state['error']=repr(e);raise
finally:
 save()
 for a in list(armed):
  try:remove(a)
  except Exception:pass
 try:send('c')
 except Exception:pass
