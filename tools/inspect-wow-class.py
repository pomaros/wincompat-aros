# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Independent Native Win32u class entry/return capture for the x86 timer probe."""
import os, ast,hashlib,json,re,socket,subprocess,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
PROJECT = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
out=Path(sys.argv[2]);dll=Path(__file__).resolve().parents[1]/'artifacts/wv-4-link/win32u.dll'
table=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(dll)],text=True)
match=re.search(r'Name: NtUserRegisterClassExWOW\s+RVA: (0x[0-9a-fA-F]+)',table);assert match
rva=int(match[1],16)
image=dll.read_bytes();sig=bytes.fromhex('f353bda9f57b01a9f25b02a9f50300aa54be41f9');assert image.count(sig)==1
fo=image.index(sig);pe=int.from_bytes(image[60:64],'little');sections=int.from_bytes(image[pe+6:pe+8],'little');opt=int.from_bytes(image[pe+20:pe+22],'little');packet_rva=None
for i in range(sections):
 sec=image[pe+24+opt+40*i:pe+24+opt+40*(i+1)];raw=int.from_bytes(sec[20:24],'little');size=int.from_bytes(sec[16:20],'little')
 if raw<=fo<raw+size:packet_rva=int.from_bytes(sec[12:16],'little')+fo-raw
assert packet_rva is not None
crt=(PROJECT/'Build/w-con-wine-tools/dlls/ucrtbase/aarch64-windows/ucrtbase.dll')
crt_exports=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(crt)],text=True)
calloc_rva=int(re.search(r'Name: calloc\s+RVA: (0x[0-9a-fA-F]+)',crt_exports)[1],16)
s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
wire=Path(__file__).with_name('inspect-wgui-pair.py');tree=ast.parse(wire.read_text());exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in {'receive','send','cmd','xml','memory'}],type_ignores=[]),str(wire),'exec'))
cmd('qSupported:multiprocess+;qXfer:features:read+')
roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
for child in roots[0]:
 if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
regs={};index=0
for root in roots:
 for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
reg=lambda name:int.from_bytes(bytes.fromhex(cmd(f'p{regs[name]:x}')),'little')
u64=lambda a:int.from_bytes(memory(a,8),'little')
state={'scope':__doc__,'dll_sha256':hashlib.sha256(dll.read_bytes()).hexdigest(),'register_rva':hex(rva),'queries':[],'classes':[],'error':None}
armed=set();deadline=time.monotonic()+390

def save():(out/'wow-class-capture.json').write_text(json.dumps(state,indent=2)+'\n')
def arm(a):
 assert cmd(f'Z1,{a:x},4')=='OK';armed.add(a)
def remove(a):
 assert cmd(f'z1,{a:x},4')=='OK';armed.discard(a)
def resume():
 s.settimeout(30)
 try:stop=cmd('c')
 except TimeoutError:s.sendall(b'\x03');stop=receive()
 s.settimeout(60)
 if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
 return reg('pc')
def step(a):
 remove(a);assert cmd('s').startswith('T');arm(a)
def modules(teb):
 peb=u64(teb+0x60);ldr=u64(peb+0x18);head=ldr+0x10;entry=u64(head);seen=set();items=[]
 while entry and entry!=head and entry not in seen and len(seen)<128:
  seen.add(entry);raw=memory(entry,0x68);n=int.from_bytes(raw[0x58:0x5a],'little');p=int.from_bytes(raw[0x60:0x68],'little')
  name=memory(p,n).decode('utf-16-le').lower() if p and 0<n<=512 else ''
  items.append({'name':name,'base':int.from_bytes(raw[0x30:0x38],'little'),'size':int.from_bytes(raw[0x40:0x44],'little')});entry=int.from_bytes(raw[:8],'little')
 return items
try:
 cmd('qSupported:multiprocess+;qXfer:features:read+')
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
  item={'teb':hex(reg('x18')),'args':[hex(reg('x'+str(i))) for i in range(7)],'caller':hex(reg('x30'))}
  name=memory(reg('x1'),16);n=int.from_bytes(name[:2],'little');p=int.from_bytes(name[8:],'little')
  item['name']=memory(p,n).decode('utf-16-le') if 0<n<=512 else ''
  item['wndclassex']=memory(reg('x0'),80).hex();state['classes'].append(item);save()
  if item['name']!='PomTimerProbe':step(address);continue
  ret=reg('x30');teb=reg('x18');remove(address);arm(ret)
  packet=module['base']+packet_rva;assert memory(packet,len(sig))==sig;arm(packet)
  crtmod=next(m for m in state['modules'] if m['name']=='ucrtbase.dll');allocator=crtmod['base']+calloc_rva;arm(allocator)
  state['packet_rva']=hex(packet_rva);state['crt_sha256']=hashlib.sha256(crt.read_bytes()).hexdigest();state['packets']=[];state['allocations']=[];save()
  while time.monotonic()<deadline:
   pc=resume()
   if pc==ret:
    item['return']=hex(reg('x0'));item['last_error64']=int.from_bytes(memory(teb+0x68,4),'little');item['last_error32']=int.from_bytes(memory(teb+0x2034,4),'little');item['native_stack']=memory(reg('sp'),1024).hex();save();break
   if pc not in (packet,allocator):continue
   caller=reg('x30');event={'caller':hex(caller),'teb':hex(reg('x18'))}
   if pc==packet:
    ptr=reg('x0');event['request']=memory(ptr,256).hex()
   else:event['count']=reg('x0');event['size']=reg('x1')
   remove(pc);arm(caller)
   while time.monotonic()<deadline:
    stopped=resume()
    if stopped==caller:break
    if stopped==ret:raise RuntimeError('class returned before inner call')
   else:raise RuntimeError('inner call did not return')
   event['return']=hex(reg('x0'))
   if pc==packet:event['reply']=memory(ptr,256).hex();state['packets'].append(event)
   else:state['allocations'].append(event)
   if len(state['packets'])+len(state['allocations'])>256:raise RuntimeError('bounded inner-call capture full')
   save();remove(caller);assert cmd('s').startswith('T');arm(pc)
  break
except BaseException as exc:
 state['error']=repr(exc);raise
finally:
 save()
 for a in list(armed):
  try:remove(a)
  except Exception:pass
 try:send('c')
 except Exception:pass
