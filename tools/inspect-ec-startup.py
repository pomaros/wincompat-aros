# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Observe actual hybrid Ldr entry and process termination through independent RSP."""
import ast,hashlib,json,os,socket,struct,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
out=Path(sys.argv[2]);s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
wire=Path(__file__).with_name('inspect-wgui-pair.py');tree=ast.parse(wire.read_text())
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in {'receive','send','cmd','xml','memory','u64'}],type_ignores=[]),str(wire),'exec'))
# An interrupt that crosses a breakpoint leaves a second stop reply queued:
# data reads skip stale stop packets instead of decoding them as values.
def data_cmd(value):
 answer=cmd(value)
 while answer[:1] in ('T','S'):answer=receive()
 return answer
def memory(address,size):return bytes.fromhex(data_cmd(f'm{address:x},{size:x}'))
reference=Path(os.environ['AROS_EC_REFERENCE_IMAGE']);image=reference.read_bytes();base=0x200000000
u32=lambda at:struct.unpack_from('<I',image,at)[0]
nt=u32(60);optional=nt+24;directory=u32(optional+112)
exports={}
for i in range(u32(directory+24)):
 name=u32(u32(directory+32)+i*4);end=image.index(b'\0',name)
 ordinal=struct.unpack_from('<H',image,u32(directory+36)+i*2)[0]
 exports[image[name:end].decode('ascii')]=u32(u32(directory+28)+ordinal*4)
cfg=u32(optional+192);meta=struct.unpack_from('<Q',image,cfg+200)[0]-base
redirects={u32(u32(meta+16)+i*8):u32(u32(meta+16)+i*8+4) for i in range(u32(meta+52))}
address=lambda name:base+redirects.get(exports[name],exports[name])
def stack_bytes(address):
 data=bytearray()
 for offset in range(0,512,16):
  try:chunk=memory(address+offset,16)
  except ValueError:break
  if len(chunk)!=16:break
  data.extend(chunk)
 return bytes(data)
ldr=address('LdrInitializeThunk');terminate=address('NtTerminateProcess');allocate=address('NtAllocateVirtualMemory');section=address('NtCreateSection');thread_context=0x240001358;read_file=address('NtReadFile');query_object=address('NtQueryObject');armed=set();entered=False
try:
 cmd('qSupported:multiprocess+;qXfer:features:read+')
 roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
 for child in roots[0]:
  if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
 regs={};index=0
 for root in roots:
  for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
 def reg(name):return int.from_bytes(bytes.fromhex(data_cmd(f'p{regs[name]:x}')),'little')
 for site in (ldr,terminate,allocate,section,thread_context,read_file):assert cmd(f'Z1,{site:x},4')=='OK';armed.add(site)
 # Translators that JIT under TCG start slowly: AROS_EC_OBSERVER_SECONDS
 # extends the overall deadline. The guest is never interrupted: an interrupt
 # crossing a breakpoint queues two stop replies. Each continue waits for the
 # next armed site until the deadline.
 deadline=time.monotonic()+float(os.environ.get('AROS_EC_OBSERVER_SECONDS','100'))
 while time.monotonic()<deadline:
  s.settimeout(max(1.0,deadline-time.monotonic()));interrupted=False
  try:stop=cmd('c')
  except TimeoutError:raise RuntimeError('hybrid startup observation deadline')
  s.settimeout(60)
  if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
  state={name:reg(name) for name in ('pc','sp','x0','x1','x2','x3','x16','x18','x30','cpsr')}
  if interrupted and state['pc'] not in armed:continue
  # Every armed site is Windows code at EL0; a stop reported at EL1 (firmware
  # or kernel, e.g. a stop packet left by an interrupt race) is spurious.
  if state['cpsr']&0xc:continue
  if state['pc']==ldr:
   teb=state['x18'];peb=u64(teb+0x60);cpu=u64(teb+0x1788);bitmap=u64(peb+0x368)
   assert teb==0x201000000 and peb==0x201010000 and cpu==teb+0x5000
   assert bitmap==0x206000000 and u64(cpu+0x18)==teb+0x5100
   stack_base,stack_limit=u64(cpu+8),u64(cpu+16);assert stack_base>stack_limit and stack_base-stack_limit>=1<<20
   code=memory(ldr,32);assert code==image[ldr-base:ldr-base+32]
   page=ldr//4096;assert memory(bitmap+page//8,1)[0]&(1<<(page%8))
   exe=u64(peb+0x10);assert exe==0x204000000
   exe_nt=int.from_bytes(memory(exe+60,4),'little');assert int.from_bytes(memory(exe+exe_nt+4,2),'little')==0x8664
   state.update(result='ACTUAL_HYBRID_LDR_ENTRY',process_id=u64(teb+0x40),thread_id=u64(teb+0x48),teb=teb,peb=peb,cpu_area=cpu,bitmap=bitmap,emulator_stack=[stack_limit,stack_base],context_amd64=u64(cpu+0x18),entry_signature=code.hex(),reference_sha256=hashlib.sha256(image).hexdigest(),wire_sha256=hashlib.sha256(wire.read_bytes()).hexdigest())
   (out/'ec-loader-entry.json').write_text(json.dumps(state,indent=2)+'\n');entered=True
   assert cmd(f'z1,{ldr:x},4')=='OK';armed.remove(ldr);assert cmd('s').startswith('T');continue
  if state['pc']==allocate:
   state.update(allocation_type=reg('x4'),protection=reg('x5'),base_pointer=reg('x1'),size_pointer=reg('x3'))
   if state['protection']==0x40:
    state['requested_base']=u64(state['base_pointer']);state['requested_size']=u64(state['size_pointer'])
    state['stack']=stack_bytes(state['sp']).hex()
    (out/'ec-rwx-allocation.json').write_text(json.dumps(state,indent=2)+'\n')
    assert cmd(f'z1,{allocate:x},4')=='OK';armed.remove(allocate)
   else:
    assert cmd(f'z1,{allocate:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{allocate:x},4')=='OK';continue
   assert cmd('s').startswith('T');continue
  if state['pc']==section:
   state.update(access=reg('x1'),attributes=reg('x2'),size_pointer=reg('x3'),protection=reg('x4'),section_flags=reg('x5'),file=reg('x6'))
   if not state['file'] and state['section_flags']==0x8000000:
    state['requested_size']=u64(state['size_pointer']);state['stack']=stack_bytes(state['sp']).hex()
    (out/'ec-anonymous-section.json').write_text(json.dumps(state,indent=2)+'\n')
    assert cmd(f'z1,{section:x},4')=='OK';armed.remove(section)
   else:
    assert cmd(f'z1,{section:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{section:x},4')=='OK';continue
   assert cmd('s').startswith('T');continue
  if state['pc']==thread_context:
   assert memory(thread_context,4)==bytes.fromhex('09714079')
   state.update(cpu_area=reg('x21'),context_pointer=reg('x8'),emu=reg('x19'),teb_cpu_area=u64(state['x18']+0x1788))
   state['cpu_area_bytes']=memory(state['cpu_area'],128).hex()
   state['initial_cpu_area_bytes']=memory(state['x18']+0x5000,128).hex()
   (out/'ec-thread-context.json').write_text(json.dumps(state,indent=2)+'\n')
   assert cmd(f'z1,{thread_context:x},4')=='OK';armed.remove(thread_context)
   assert cmd('s').startswith('T');continue
  if state['pc']==read_file:
   if reg('x6')>128:
    state.update(handle=reg('x0'),buffer=reg('x5'),length=reg('x6'),byte_offset_pointer=reg('x7'))
    if state['byte_offset_pointer']:state['byte_offset']=u64(state['byte_offset_pointer'])
    (out/'ec-large-read.json').write_text(json.dumps(state,indent=2)+'\n')
    assert cmd(f'z1,{read_file:x},4')=='OK';armed.remove(read_file)
    assert cmd(f'Z1,{query_object:x},4')=='OK';armed.add(query_object)
   else:
    assert cmd(f'z1,{read_file:x},4')=='OK';assert cmd('s').startswith('T');assert cmd(f'Z1,{read_file:x},4')=='OK';continue
   assert cmd('s').startswith('T');continue
  if state['pc']==query_object:
   state.update(handle=reg('x0'),information_class=reg('x1'),buffer=reg('x2'),length=reg('x3'),return_length_pointer=reg('x4'))
   state['entry_signature']=memory(query_object,16).hex()
   (out/'ec-thread-object-query.json').write_text(json.dumps(state,indent=2)+'\n')
   assert cmd(f'z1,{query_object:x},4')=='OK';armed.remove(query_object)
   assert cmd('s').startswith('T');continue
  if state['pc']==terminate:
   state['status']=hex(state['x1']&0xffffffff);state['stack']=stack_bytes(state['sp']).hex();state['entered_loader']=entered
   (out/'ec-loader-termination.json').write_text(json.dumps(state,indent=2)+'\n')
   assert entered and not (state['x1']&0xffffffff),'real hybrid process terminates with '+state['status']
   break
  state['wine_debug_info']=memory(state['x18']+0x3000,2048).hex()
  (out/'ec-startup-interrupted.json').write_text(json.dumps(state,indent=2)+'\n')
  raise RuntimeError('guest stopped away from hybrid entry/termination; inspect registers')
 else:raise RuntimeError('hybrid startup observation deadline')
finally:
 for site in armed:
  try:cmd(f'z1,{site:x},4')
  except Exception:pass
 try:cmd('D')
 except Exception:pass
 s.close()
