# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exploration: stop at guest addresses (AROS_BREAK_ADDRESSES, comma-separated hex) through the independent RSP and record the arguments, LR and frame-pointer chain of the first hits; diagnostic only."""
import ast,json,os,socket,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
out=Path(sys.argv[2]);s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
wire=Path(__file__).with_name('inspect-wgui-pair.py');tree=ast.parse(wire.read_text())
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in {'receive','send','cmd','xml','memory'}],type_ignores=[]),str(wire),'exec'))
# A previous RSP client can leave an asynchronous stop notification queued.
# Consume it before the actual command reply; it is not an Hg response.
def cmd(value):
 send(value)
 while True:
  answer=receive()
  if answer.startswith('T') and value not in ('c','s'):continue
  if answer.startswith('T') and 'thread:' in answer:
   assert cmd('Hg'+answer.split('thread:',1)[1].split(';',1)[0])=='OK'
  return answer
addresses=[int(x,16) for x in os.environ['AROS_BREAK_ADDRESSES'].split(',')];limit=int(os.environ.get('AROS_BREAK_LIMIT','4'))
hits=[];error=None;active=set(addresses);counts={a:0 for a in addresses};per_address=int(os.environ.get('AROS_BREAK_PER_ADDRESS','1000000'))
cmd('qSupported:multiprocess+;qXfer:features:read+')
roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
for child in roots[0]:
 if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
regs={};index=0
for root in roots:
 for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
reg=lambda name:int.from_bytes(bytes.fromhex(cmd(f'p{regs[name]:x}')),'little')
u64=lambda a:int.from_bytes(memory(a,8),'little')
if os.environ.get('AROS_WINE_LOADER_TRACE')=='1':
 # Configure Wine's real shared PEB debug-options page before loader entry.
 # This changes diagnostics only; no loader status or application code changes.
 entry=int(os.environ['AROS_WINE_LOADER_ENTRY'],16)
 assert cmd(f'Z1,{entry:x},4')=='OK'
 end=time.monotonic()+90
 while True:
  if time.monotonic()>=end:raise TimeoutError('Wine loader entry not reached')
  s.settimeout(40)
  try:stop=cmd('c')
  except TimeoutError:s.sendall(b'\x03');stop=receive()
  if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
  if reg('pc')==entry:break
 s.settimeout(60)
 teb=reg('x18');peb=u64(teb+0x60)
 peb32=int.from_bytes(memory(teb+0x2000+0x30,4),'little')
 assert peb and peb32 and peb+0x2000==peb32+0x1000
 address=peb+0x2000
 records=b''.join(bytes([10])+name.encode().ljust(15,b'\0') for name in ['loaddll','module'])+bytes([2])+bytes(15)
 before=memory(address,len(records))
 assert not any(before),'preserve an already configured debug-options page'
 assert cmd(f'M{address:x},{len(records):x}:'+records.hex())=='OK'
 assert memory(address,len(records))==records
 (out/'wine-loader-trace.json').write_text(json.dumps({'entry':hex(entry),'teb':hex(teb),'peb':hex(peb),'peb32':hex(peb32),'options':hex(address),'before':before.hex(),'after':records.hex(),'scope':'Enable real Wine ERR and module/loaddll TRACE diagnostics only'},indent=2)+'\n')
 assert cmd(f'z1,{entry:x},4')=='OK'
def capture_frame(label):
 argv=json.loads((out/'runtime/command.json').read_text());q=socket.socket(socket.AF_UNIX);q.settimeout(10);q.connect(argv[argv.index('-qmp')+1].split(',')[0][5:]);f=q.makefile('rwb',buffering=0);json.loads(f.readline())
 def call(name,args=None):
  v={'execute':name}
  if args:v['arguments']=args
  f.write((json.dumps(v)+'\n').encode())
  while True:
   r=json.loads(f.readline())
   if 'return' in r or 'error' in r:return r
 call('qmp_capabilities');result={'status':call('query-status'),'screendump':call('screendump',{'filename':str((out/(label+'.ppm')).resolve())})};f.close();q.close();return result
for address in addresses:assert cmd(f'Z1,{address:x},4')=='OK'
deadline=time.monotonic()+float(os.environ.get('AROS_BREAK_SECONDS','150'))
try:
 while len(hits)<limit and time.monotonic()<deadline:
  s.settimeout(40)
  try:stop=cmd('c')
  except TimeoutError:s.sendall(b'\x03');stop=receive()
  s.settimeout(60)
  if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
  pc=reg('pc')
  breakpoint=pc in active
  if not breakpoint and os.environ.get('AROS_CAPTURE_STOPS')!='1':continue
  excluded={int(x,0) for x in filter(None,os.environ.get('AROS_BREAK_EXCLUDE','').split(','))}
  if breakpoint and reg('x8') in excluded:
   assert cmd(f'z1,{pc:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{pc:x},4')=='OK'
   continue
  match=os.environ.get('AROS_BREAK_MATCH')
  if breakpoint and match:
   name,value=match.split('=',1)
   if name not in regs:raise ValueError('unknown match register')
   if reg(name)!=int(value,0):
    assert cmd(f'z1,{pc:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{pc:x},4')=='OK'
    continue
  arg2=os.environ.get('AROS_BREAK_ARG2')
  if breakpoint and arg2 is not None and reg('x2')!=int(arg2,0):
   assert cmd(f'z1,{pc:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{pc:x},4')=='OK'
   continue
  object_match=os.environ.get('AROS_BREAK_OBJECT_NAME')
  if breakpoint and object_match:
   oa=reg('x2');us=u64(oa+16);length=int.from_bytes(memory(us,2),'little');buffer=u64(us+8)
   name=memory(buffer,length).decode('utf-16-le') if length else ''
   if name.casefold()!=object_match.casefold():
    assert cmd(f'z1,{pc:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{pc:x},4')=='OK'
    continue
  hit={'syscall':hex(reg('x8')),'teb':hex(reg('x18')),'pc':hex(pc),'lr':hex(reg('x30')),'args':[hex(reg(f'x{i}')) for i in range(8)],'frames':[]}
  fp=reg('x29')
  for _ in range(24):
   try:previous,ret=u64(fp),u64(fp+8)
   except ValueError:break
   hit['frames'].append(hex(ret))
   if not previous or previous<=fp:break
   fp=previous
  sp=reg('sp');hit['sp']=hex(sp);hit['fp']=hex(reg('x29'));hit['stack']=[]
  hit['pointed']={}
  for i in range(2):
   address=int(hit['args'][i],16);words=[]
   for offset in range(0,512,8):
    try:words.append(hex(u64(address+offset)))
    except ValueError:break
   hit['pointed'][hit['args'][i]]=words
  for offset in range(0,4096,8):
   try:hit['stack'].append(hex(u64(sp+offset)))
   except ValueError:break
  hit['memory']={}
  hit['register_regions']={}
  for spec in filter(None,os.environ.get('AROS_BREAK_MEMORY_REG','').split(',')):
   name,length=spec.split(':');length=int(length,0)
   if name not in regs or not 0<length<=4096:raise ValueError('invalid register memory region')
   address=reg(name)
   try:hit['register_regions'][name]={'address':hex(address),'hex':memory(address,length).hex()}
   except ValueError:hit['register_regions'][name]={'address':hex(address),'hex':None}
  for spec in filter(None,os.environ.get('AROS_BREAK_MEMORY','').split(',')):
   address,length=(int(x,0) for x in spec.split(':'))
   if not 0<length<=4096:raise ValueError('debug memory length must be in1..4096')
   try:hit['memory'][hex(address)]=memory(address,length).hex()
   except ValueError:hit['memory'][hex(address)]=None
  hit['breakpoint']=breakpoint
  if os.environ.get('AROS_BREAK_OBJECT_ATTRIBUTES')=='1':
   try:
    oa=reg('x2');raw=memory(oa,48)
    if int.from_bytes(raw[:4],'little')!=48:raise ValueError('not OBJECT_ATTRIBUTES64')
    us=u64(oa+16);name=memory(us,16);length=int.from_bytes(name[:2],'little');buffer=int.from_bytes(name[8:16],'little')
    if length>1024 or length%2:raise ValueError('invalid counted UTF16 length')
    hit['object_attributes']={'address':hex(oa),'root':hex(u64(oa+8)),'attributes':hex(int.from_bytes(raw[24:28],'little')),'security_descriptor':hex(u64(oa+32)),'unicode_string':hex(us),'length':length,'buffer':hex(buffer),'name':memory(buffer,length).decode('utf-16-le') if length else ''}
    if u64(oa+32):
     sd=u64(oa+32);descriptor=memory(sd,40);control=int.from_bytes(descriptor[2:4],'little')
     hit['security_descriptor_bytes']=descriptor.hex()
     dacl=int.from_bytes(descriptor[16:20],'little')+sd if control&0x8000 else int.from_bytes(descriptor[32:40],'little')
     if dacl and control&4:
      acl=memory(dacl,8);size=int.from_bytes(acl[2:4],'little')
      if not 8<=size<=4096:raise ValueError('invalid captured ACL size')
      hit['dacl']={'address':hex(dacl),'hex':memory(dacl,size).hex()}

   except Exception as failure:hit['object_attributes_error']=repr(failure)
  if breakpoint and os.environ.get('AROS_BREAK_PROCESS_PARAMS')=='1':
   try:
    pointer=u64(sp);raw=memory(pointer,0x80);item={'address':hex(pointer),'header':raw.hex()}
    for label,offset in [('current_directory',0x38),('image_path',0x60),('command_line',0x70)]:
     desc=raw[offset:offset+16];length=int.from_bytes(desc[:2],'little');maximum=int.from_bytes(desc[2:4],'little');buffer=int.from_bytes(desc[8:16],'little')
     if length>maximum or length>2048 or length%2:raise ValueError('invalid process string length')
     item[label]={'descriptor':desc.hex(),'text':memory(buffer,length).decode('utf-16-le') if length else ''}
    hit['process_parameters']=item
   except Exception as failure:hit['process_parameters_error']=repr(failure)
  if breakpoint and os.environ.get('AROS_BREAK_DIRECTORY_MASK')=='1':
   try:
    pointer=u64(sp+8);hit['directory_mask_pointer']=hex(pointer)
    if pointer:
     raw=memory(pointer,16);length=int.from_bytes(raw[:2],'little');maximum=int.from_bytes(raw[2:4],'little');buffer=int.from_bytes(raw[8:16],'little')
     if length>maximum or length>2048 or length%2:raise ValueError('invalid directory mask length')
     hit['directory_mask']={'descriptor':raw.hex(),'text':memory(buffer,length).decode('utf-16-le') if length else ''}
    else:hit['directory_mask']=None
   except Exception as failure:hit['directory_mask_error']=repr(failure)
  if os.environ.get('AROS_BREAK_MODULES32')=='1':
   try:
    peb=int.from_bytes(memory(0x30002030,4),'little');ldr=int.from_bytes(memory(peb+12,4),'little');head=ldr+12;entry=int.from_bytes(memory(head,4),'little');seen=set();items=[]
    while entry and entry!=head and entry not in seen and len(seen)<128:
     seen.add(entry);raw=memory(entry,52);length=int.from_bytes(raw[44:46],'little');pointer=int.from_bytes(raw[48:52],'little')
     if length>512 or length%2:raise ValueError('invalid module name')
     items.append({'name':memory(pointer,length).decode('utf-16-le') if length else '', 'base':hex(int.from_bytes(raw[24:28],'little')), 'size':int.from_bytes(raw[32:36],'little')});entry=int.from_bytes(raw[:4],'little')
    hit['main_modules32']=items
   except Exception as failure:hit['main_modules32_error']=repr(failure)
  if os.environ.get('AROS_BREAK_FRAME')=='1':
   try:
    label='application-'+str(len(hits));hit['frame']=capture_frame(label)
   except Exception as failure:hit['frame_error']=repr(failure)
  hits.append(hit)
  (out/'call-stacks.json').write_text(json.dumps({'addresses':[hex(a) for a in addresses],'hits':hits,'error':None,'scope':'Exploratory debugger capture; no application acceptance verdict'},indent=1)+'\n')
  if not breakpoint:continue
  assert cmd(f'z1,{pc:x},4')=='OK';assert cmd('s').startswith('T');counts[pc]+=1
  if counts[pc]<per_address:assert cmd(f'Z1,{pc:x},4')=='OK'
  else:active.discard(pc)
except Exception as failure:
 error=repr(failure);raise
finally:
 for address in addresses:
  try:cmd(f'z1,{address:x},4')
  except Exception:pass
 (out/'call-stacks.json').write_text(json.dumps({'addresses':[hex(a) for a in addresses],'hits':hits,'error':error,'scope':'Exploratory debugger capture; no application acceptance verdict'},indent=1)+'\n')
 # QEMU negotiated multiprocess mode: detach process1 explicitly and wait
 # for its acknowledgement before closing, so the guest resumes reliably.
 try:cmd('D;1')
 except Exception:pass
 s.close()
