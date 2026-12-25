# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
# Cohort-specific independent RSP/QMP observer; see docs/desktop/PIXEL-INSPECTION.md.
import socket,sys,json,os,time,hashlib,re,xml.etree.ElementTree as ET
from pathlib import Path
PROJECT = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
if not __debug__: raise SystemExit('Python assertions are required')
code_address=int(os.environ.get('AROS_RESTRICTED_CODE_ADDRESS','0x100000000'),0)
assert 0<code_address<(1<<48) and not code_address&4095
code_key=hex(code_address)
# Preserve the original W-ISO inspector for its earlier fixed layout.
extended_layout=code_address==0x400000000
private_pages=[0x2000001000,0x2000003000]+([0x2000005000,0x2000007000] if extended_layout else [])
guard_pages=[0x100002000,0x100004000]+([0x100006000,0x100008000] if extended_layout else [])
s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
out=Path(sys.argv[2]);records=[]
location_path=os.environ.get('AROS_WIN32U_LOCATION')
location=json.loads(Path(location_path).read_text()) if location_path else {}
if location_path:
 assert hashlib.sha256(Path(location['dll']).read_bytes()).hexdigest()==location['dll_sha256']
 (out/'frontend-location-used.json').write_text(json.dumps(location,indent=2)+'\n')

def byte():
 value=s.recv(1)
 if not value: raise EOFError('debugger connection closed')
 return value
def recv():
 while byte()!=b'$': pass
 b=b''
 while True:
  c=byte()
  if c==b'#':break
  b+=c
 checksum=s.recv(2);assert int(checksum,16)==sum(b)%256
 s.sendall(b'+');return b.decode()
def cmd(v):
 b=v.encode();s.sendall(b'$'+b+b'#'+f'{sum(b)%256:02x}'.encode());answer=recv()
 if v=='c' and 'thread:' in answer:
  thread=answer.split('thread:',1)[1].split(';',1)[0]
  assert cmd('Hg'+thread)=='OK'
 return answer
def xml(name):
 result='';offset=0
 while True:
  data=cmd(f'qXfer:features:read:{name}:{offset:x},1000')
  assert data[:1] in ('m','l'),data
  result+=data[1:];offset+=len(data)-1
  if data[0]=='l':return result
try:
 print(cmd('qSupported:multiprocess+;qXfer:features:read+'),flush=True)
 target=xml('target.xml')
 roots=[ET.fromstring(target.replace('xi:include','include'))]
 for child in roots[0]:
  if child.tag.endswith('include'): roots.append(ET.fromstring(xml(child.attrib['href'])))
 regs={};index=0
 for root in roots:
  for r in root.iter('reg'):
   index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
 def reg(name):return int.from_bytes(bytes.fromhex(cmd(f'p{regs[name]:x}')),'little')
 def memory(p,n):return bytes.fromhex(cmd(f'm{p:x},{n:x}'))
 def run_to(address):
  assert cmd(f'Z1,{address:x},4')=='OK'
  s.settimeout(20)
  try:stop=cmd('c')
  except TimeoutError:
   s.sendall(b'\x03');stop=recv()
   sample={k:reg(k) for k in ['pc','sp','x29','x30','x0','x1','x19','x20']}
   sample['code']=memory(sample['pc'],64).hex();sample['stack']=memory(sample['sp'],128).hex()
   (out/'boot-interruption.json').write_text(json.dumps(sample,indent=2)+'\n')
   s.settimeout(35);stop=cmd('c')
  s.settimeout(60)
  assert reg('pc')==address,(stop,hex(reg('pc')),hex(address))
  assert cmd(f'z1,{address:x},4')=='OK'
  return stop
 def run_native_any(addresses):
  for address in addresses:assert cmd(f'Z1,{address:x},4')=='OK'
  assert cmd('Hc-1')=='OK';s.settimeout(5)
  try:stop=cmd('c')
  except TimeoutError:
   s.sendall(b'\x03');s.settimeout(10);stop=recv()
  finally:
   for address in addresses:assert cmd(f'z1,{address:x},4')=='OK'
   s.settimeout(60)
  if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
  return reg('pc'),stop
 def u64(p):return int.from_bytes(memory(p,8),'little')
 def find_module(teb):
  peb=u64(teb+0x60);ldr=u64(peb+0x18)
  if not ldr:return None
  head=ldr+0x10;entry=u64(head);visited=set();modules=[];selected=None
  while entry and entry!=head and entry not in visited and len(visited)<128:
   visited.add(entry)
   length=int.from_bytes(memory(entry+0x58,2),'little');buffer=u64(entry+0x60)
   if buffer and length and length<=512:
    name=memory(buffer,length).decode('utf-16-le').lower()
    module={'name':name,'base':u64(entry+0x30),'size':int.from_bytes(memory(entry+0x40,4),'little')};modules.append(module)
    if name=='win32u.dll':selected=module
   entry=u64(entry)
  (out/'loaded-modules.json').write_text(json.dumps(modules,indent=2)+'\n')
  return selected
 queries=[]
 for call in range(64):
  stop=run_to(0x200064da0)
  args=[reg('x'+str(i)) for i in range(4)]
  module=find_module(reg('x18'));lr=reg('x30')
  queries.append({'args':args,'lr':lr,'module':module})
  (out/'direct-init-queries.json').write_text(json.dumps(queries,indent=2)+'\n')
  if args[0]==0 and module and module['base']<=lr<module['base']+module['size']:
   capture={'result':'REAL_WIN32U_INIT_USER_SYSTEM_BASIC_QUERY','stop':stop,'pc':reg('pc'),'lr':lr,'sp':reg('sp'),'teb':reg('x18'),'module':module,'args':args,'prior_queries':call}
   capture['peb']=u64(capture['teb']+0x60);capture['loader_lock']=u64(capture['peb']+0x110)
   run_to(lr)
   capture['status']=reg('x0')&0xffffffff
   capture['basic_bytes']=memory(args[1],64).hex()
   assert capture['status']==0,capture
   capture['result']='REAL_WIN32U_SYSTEM_BASIC_RETURN_SUCCESS'
   (out/'direct-init-capture.json').write_text(json.dumps(capture,indent=2)+'\n');print(json.dumps(capture),flush=True)
   dispatcher=u64(0x2000b0b98);trace=[]
   server_address=module['base']+location.get('packet_rva',1036144)
   assert memory(server_address,32)==bytes.fromhex(location.get('packet_signature','f353bda9f57b01a9f25b02a9f50300aa54be41f9540300b4350300b4090080d2'))
   peb=u64(reg('x18')+0x60);ldr=u64(peb+0x18);head=ldr+0x10;entry=u64(head);crtbase=0
   for depth in range(64):
    if entry==head or not entry:break
    raw=memory(entry,0x68);length=int.from_bytes(raw[0x58:0x5a],'little');ptr=int.from_bytes(raw[0x60:0x68],'little')
    name=memory(ptr,length).decode('utf-16-le') if ptr and length and length<=512 else ''
    if name.lower()=='ucrtbase.dll':crtbase=int.from_bytes(raw[0x30:0x38],'little');break
    entry=int.from_bytes(raw[:8],'little')
   assert crtbase
   crtpath=(PROJECT/'Build/w-con-wine-tools/dlls/ucrtbase/aarch64-windows/ucrtbase.dll');crt=crtpath.read_bytes()
   import struct,hashlib
   pe=int.from_bytes(crt[60:64],'little');sections=int.from_bytes(crt[pe+6:pe+8],'little');opt=int.from_bytes(crt[pe+20:pe+22],'little');table=pe+24+opt
   entries=[('_assert',0x43580),('_wassert',0x431a8),('abort',0x430d8)];assert_addresses={}
   for name,rva in entries:
    expected=None
    for i in range(sections):
     sec=crt[table+i*40:table+(i+1)*40];va=int.from_bytes(sec[12:16],'little');size=int.from_bytes(sec[16:20],'little');fo=int.from_bytes(sec[20:24],'little')
     if va<=rva<va+size:expected=crt[fo+rva-va:fo+rva-va+32];break
    assert expected and memory(crtbase+rva,32)==expected
    assert_addresses[crtbase+rva]=name
   (out/'assert-breakpoints.json').write_text(json.dumps({'base':crtbase,'dll_sha256':hashlib.sha256(crt).hexdigest(),'entries':entries,'live_text_bytes_match':True},indent=2)+'\n')
   server_trace=[];server_op=None;surface_trace=[]
   flush_address=module['base']+location.get('flush_rva',0x5e5a8)
   assert memory(flush_address,24)==bytes.fromhex(location.get('flush_signature','ff0302d1f35302a9f55b03a9f76304a9f96b05a9fb7306a9'))
   frontend=Path(location.get('dll',str(PROJECT/'wincompat-aros/artifacts/w-gui-surface-link/win32u.dll')))
   assert hashlib.sha256(frontend.read_bytes()).hexdigest()==location.get('dll_sha256','c14cc238bc4ce37492190dd84f144efca1b251fdf2ac4764e786cf8c6f4bb957')
   def run_to_either():
    for address in (dispatcher,flush_address,*assert_addresses):assert cmd(f'Z1,{address:x},4')=='OK'
    stop=cmd('c');pc=reg('pc')
    for address in (dispatcher,flush_address,*assert_addresses):assert cmd(f'z1,{address:x},4')=='OK'
    assert pc in (dispatcher,flush_address,*assert_addresses),(stop,hex(pc))
    return pc
   for step in range(65536):
    pc=run_to_either()
    if pc in assert_addresses:
     kind=assert_addresses[pc];capture={'result':'REAL_WINE_CRT_ASSERT_OR_ABORT','function':kind,'pc':pc,'caller':reg('x30'),'args':[reg('x'+str(i)) for i in range(4)]}
     if kind in ('_assert','_wassert'):
      for label,pointer in [('expression',reg('x0')),('file',reg('x1'))]:
       data=memory(pointer,512)
       if kind=='_wassert':value=data.decode('utf-16-le').split('\0')[0]
       else:value=data.split(b'\0')[0].decode('utf-8',errors='replace')
       capture[label]=value
      capture['line']=reg('x2')&0xffffffff
     (out/'crt-assert.json').write_text(json.dumps(capture,indent=2)+'\n');break
    if pc==flush_address:
     args=[reg('x'+str(i)) for i in range(8)];header=memory(args[0],208);info=memory(args[3],40)
     event={'hwnd':int.from_bytes(header[32:36],'little'),'base':args[0],'bits':args[4],'width':int.from_bytes(info[4:8],'little',signed=True),'height':-int.from_bytes(info[8:12],'little',signed=True),'rect':memory(args[1],16).hex(),'dirty':memory(args[2],16).hex()}
     surface_trace.append(event);assert cmd('s').startswith('T');continue
    if pc==server_address:
     packet=reg('x0');raw=memory(packet,256);words=[int.from_bytes(raw[i:i+8],'little') for i in range(0,48,8)]
     if words[2]==2 and words[4]==0:server_op=int.from_bytes(raw[64:68],'little')
     event={'words':words,'request_opcode':server_op,'packet':raw.hex(),'caller':reg('x30')}
     run_to(event['caller']);event['status']=reg('x0')&0xffffffff;event['reply']=memory(packet,256).hex()
     server_trace.append(event);(out/'server-services.json').write_text(json.dumps(server_trace,indent=2)+'\n')
     if event['status'] in (0xc00000bb,0xc0000002):print(json.dumps(event),flush=True);break
     continue
    item={'service':reg('x8'),'caller':reg('x9'),'args':[reg('x'+str(i)) for i in range(8)]}
    trace.append(item);(out/'next-services.json').write_text(json.dumps(trace,indent=2)+'\n')
    if item['service']==0x5b:
     count=item['args'][0];assert 0<count<=64
     item['handles']=[u64(item['args'][1]+8*i) for i in range(count)]
     item['timeout']=u64(item['args'][4]) if item['args'][4] else None
     item['result']='REAL_EDITOR_WAIT_ENTRY_NOT_WAKE_ACCEPTANCE'
     (out/'message-wait-entry.json').write_text(json.dumps(item,indent=2)+'\n')
     assert surface_trace
     event=surface_trace[-1];width=event['width'];height=event['height'];assert 0<width<=4096 and 0<height<=4096 and width*height*4<=2097152
     length=width*height*4;pixels=b''.join(memory(event['bits']+i,min(2048,length-i)) for i in range(0,length,2048))
     name='source-surface-0.bgra';(out/name).write_bytes(pixels);event['pixels']=name
     event['header_at_wait']=memory(event['base'],208).hex()
     event['bounds_at_wait']=memory(event['base']+112,16).hex()
     (out/'surface-flushes.json').write_text(json.dumps([event],indent=2)+'\n')
     (out/'flush-timing.json').write_text(json.dumps({'entries':surface_trace},indent=2)+'\n')
     qcmd=json.loads((out/'runtime/command.json').read_text())
     endpoint=qcmd[qcmd.index('-qmp')+1].split(',')[0][5:]
     q=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM);q.settimeout(10);q.connect(endpoint)
     stream=q.makefile('rwb',buffering=0);json.loads(stream.readline())
     def qcall(name,args=None):
      stream.write((json.dumps({'execute':name,'arguments':args or {}})+'\n').encode())
      while True:
       reply=json.loads(stream.readline())
       if 'return' in reply:return reply['return']
       if 'error' in reply:raise RuntimeError(reply)
     qcall('qmp_capabilities')
     if os.environ.get('AROS_NATIVE_KEY_INJECT')=='a':
      assert location.get('editor_probe_rva') and hashlib.sha256(Path(location['editor']).read_bytes()).hexdigest()==location['editor_sha256']
      modules=json.loads((out/'loaded-modules.json').read_text());app=next(m for m in modules if m['name']=='console.exe')
      probe=app['base']+location['editor_probe_rva'];assert probe+148<=app['base']+app['size']
      ntdll_base=next(m for m in modules if m['name']=='ntdll.dll')['base']
      raise_address=ntdll_base+0x381d8
      exception_stops={ntdll_base+0x66810:'KiUserExceptionDispatcher',ntdll_base+0x66950:'RtlRaiseException'}
      # The pinned ntdll export is checked against its actual local section bytes.
      ntdll_path=(PROJECT/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll');ntdll=ntdll_path.read_bytes()
      pe=int.from_bytes(ntdll[60:64],'little');num=int.from_bytes(ntdll[pe+6:pe+8],'little');opt=int.from_bytes(ntdll[pe+20:pe+22],'little');expected=None
      for n in range(num):
       sec=ntdll[pe+24+opt+n*40:pe+24+opt+(n+1)*40];va=int.from_bytes(sec[12:16],'little');size=int.from_bytes(sec[16:20],'little');pos=int.from_bytes(sec[20:24],'little')
       if va<=0x381d8<va+size:expected=ntdll[pos+0x381d8-va:pos+0x381d8-va+32]
      assert expected and memory(raise_address,32)==expected
      for address in exception_stops:
       rva=address-ntdll_base;expected=None
       for n in range(num):
        sec=ntdll[pe+24+opt+n*40:pe+24+opt+(n+1)*40];va=int.from_bytes(sec[12:16],'little');size=int.from_bytes(sec[16:20],'little');pos=int.from_bytes(sec[20:24],'little')
        if va<=rva<va+size:expected=ntdll[pos+rva-va:pos+rva-va+32]
       assert expected and memory(address,32)==expected
      close_api_stops={}
      if os.environ.get('AROS_TRACE_NATIVE_CLOSE') in ('1','parents'):
       assert location['dll_sha256']=='78dbd7292a4be26b857e61c3cafe607a9af8a5897b07015b874db10bd3d0193b'
       image=Path(location['dll']).read_bytes();header=int.from_bytes(image[60:64],'little')
       count=int.from_bytes(image[header+6:header+8],'little');optional=int.from_bytes(image[header+20:header+22],'little')
       base=next(m for m in modules if m['name']=='win32u.dll')['base']
       for name,rva in [('NtUserGetAncestor',0xc0958),('NtUserPostMessage',0x922a0),*([('get_win_ptr',0xbfb8c)] if os.environ.get('AROS_TRACE_NATIVE_CLOSE')=='parents' else [])]:
        expected=None
        for n in range(count):
         sec=image[header+24+optional+n*40:header+24+optional+(n+1)*40]
         va,size,offset=struct.unpack_from('<III',sec,12)
         if va<=rva<va+size:expected=image[offset+rva-va:offset+rva-va+32]
        assert expected and memory(base+rva,32)==expected
        close_api_stops[base+rva]=name
      thread=cmd('qC');cpu=int(thread.rsplit('.',1)[1],16)-1;assert 0<=cpu<2
      qcall('human-monitor-command',{'command-line':'cpu '+str(cpu)})
      def physical(address):
       answer=qcall('human-monitor-command',{'command-line':'gva2gpa '+hex(address)})
       match=re.search(r'(?:0x)?([0-9a-fA-F]{8,16})\s*$',answer.strip());assert match,answer
       value=int(match[1],16);assert 0x40000000<=value<0x80000000;return value
      probe_physical=physical(probe)
      bitmap_map=[];offset=0;bitmap_bytes=width*height*4
      while offset<bitmap_bytes:
       virtual=event['bits']+offset;size=min(4096-(virtual&4095),bitmap_bytes-offset)
       bitmap_map.append({'offset':offset,'physical':physical(virtual),'size':size});offset+=size
      def read_physical(address,size):
       assert cmd('Qqemu.PhyMemMode:1')=='OK'
       try:return b''.join(memory(address+i,min(2048,size-i)) for i in range(0,size,2048))
       finally:assert cmd('Qqemu.PhyMemMode:0')=='OK'
      assert read_physical(probe_physical,148)==memory(probe,148)
      (out/'keyboard-physical-mapping.json').write_text(json.dumps({'cpu':cpu,'thread':thread,'probe_virtual':probe,'probe_physical':probe_physical,'bitmap':bitmap_map,'probe_bytes_match_virtual':True},indent=2)+'\n')
     # Let the queued NT wait and Native display publication execute. This is
     # bounded observation, not a product-side delay or fabricated input.
     s.settimeout(0.5)
     try:
      unexpected=cmd('c');raise RuntimeError(('unexpected spontaneous stop',unexpected))
     except TimeoutError:
      s.sendall(b'\x03');s.settimeout(10);stopped=recv()
     s.settimeout(60)
     observed={'result':'INDEPENDENT_INTERRUPT_AFTER_NATIVE_WAIT_EXECUTION','stop':stopped,'pc':reg('pc'),'sp':reg('sp'),'x29':reg('x29'),'x30':reg('x30'),'host_observation_seconds':0.5}
     (out/'parked-observation.json').write_text(json.dumps(observed,indent=2)+'\n')
     if os.environ.get('AROS_NATIVE_KEY_INJECT')=='a':
      resize_surface_events=[];main_surface_hwnd=event['hwnd']
      discard_address=None
      if os.environ.get('AROS_NATIVE_DISCARD_INSPECT')=='1':
       from native_file_inspection import locate_native_text
       import subprocess
       elf=out/'WineBootstrap';elf_data=elf.read_bytes()
       nm=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-nm','-n',str(elf)],text=True)
       symbols={n:int(v,16) for v,k,n in re.findall(r'^([0-9a-f]+) ([A-Za-z]) (\S+)$',nm,re.M)}
       native_base=locate_native_text(out,elf_data,symbols,qcall)
       shoff=struct.unpack_from('<Q',elf_data,40)[0];esize,nsections,strings=struct.unpack_from('<HHH',elf_data,58)
       sections=[struct.unpack_from('<IIQQQQIIQQ',elf_data,shoff+i*esize) for i in range(nsections)]
       names=sections[strings];names=elf_data[names[4]:names[4]+names[5]]
       text=next(x for x in sections if names[x[0]:].split(b'\0')[0]==b'.text')
       offset=symbols['hardware_remove'];signature=elf_data[text[4]+offset:text[4]+offset+32]
       discard_address=native_base+offset;selected=cmd('qC')[2:];matches=[];samples=[]
       # Native text is virtually contiguous; physical pages need not be.
       # Read through each stopped CPU's actual translation context.
       for cpu_id in (1,2):
        assert cmd('Hg'+f'p01.{cpu_id:02x}')=='OK'
        try:
         observed=memory(discard_address,32);samples.append({'cpu':cpu_id,'bytes':observed.hex()})
         if observed==signature:matches.append(cpu_id)
        except Exception as error:samples.append({'cpu':cpu_id,'error':str(error)})
       assert cmd('Hg'+selected)=='OK'
       binding={'address':discard_address,'elf_sha256':hashlib.sha256(elf_data).hexdigest(),'signature':signature.hex(),'matching_cpus':matches,'samples':samples,'scope':'Independent stopped RAM relocation locator plus exact live Native function prologue through stopped CPU translation'}
       (out/'hardware-remove-binding.json').write_text(json.dumps(binding,indent=2)+'\n')
       assert matches,binding
      def native_input(command,arguments,label):
       # QMP input-send-event requires running vCPUs; no breakpoint may stop
       # them between event injection and the bounded observation interval.
       trace_mode=os.environ.get('AROS_TRACE_NATIVE_ACTIVATION')
       trace_close=os.environ.get('AROS_TRACE_NATIVE_CLOSE') in ('1','parents') and label=='native-close-injection'
       trace_discard=discard_address is not None and 'dialogue' in label
       trace_resize=os.environ.get('AROS_NATIVE_RESIZE_PROOF')=='1' and label.startswith('native-resize')
       trace_clipboard=os.environ.get('AROS_NATIVE_CLIPBOARD_TRACE')=='1' and label in ('native-clipboard-copy','native-clipboard-paste')
       trace_enabled=(trace_mode in ('1','exceptions') and label=='native-activation-down') or trace_close or trace_discard or trace_resize or trace_clipboard
       trace_file=out/(('clipboard-services-'+label+'.json') if trace_clipboard else (('resize-flush-'+label+'.json') if trace_resize else (('hardware-removal-'+label+'.json') if trace_discard else ('close-services.json' if trace_close else 'activation-services.json'))))
       trace=[];trace_stops=[];clipboard_request=None;trace_armed=False
       if trace_enabled:
        trace_stops=[raise_address,*exception_stops,*assert_addresses]
        if trace_mode=='1':trace_stops=[server_address,dispatcher,*trace_stops]
        if trace_close:trace_stops=[*close_api_stops,*trace_stops]
        if trace_close and os.environ.get('AROS_TRACE_NATIVE_CLOSE')!='parents':trace_stops.insert(0,server_address)
        if trace_discard:trace_stops=[discard_address]
        if trace_resize:trace_stops=[flush_address,*exception_stops,*assert_addresses]
        if trace_clipboard:trace_stops=[server_address,*exception_stops,*assert_addresses]
        for address in trace_stops:assert cmd(f'Z1,{address:x},4')=='OK'
        trace_armed=True
       actions=cmd('vCont?');assert 'c' in actions.split(';'),actions
       assert cmd('Hc-1')=='OK'
       resume=b'vCont;c';s.sendall(b'$'+resume+b'#'+f'{sum(resume)%256:02x}'.encode())
       running=qcall('query-status');assert running['running'],running
       reply=qcall(command,arguments)
       if trace_enabled:
        deadline=time.monotonic()+(2 if trace_discard or trace_resize or trace_clipboard else 12);s.settimeout(0.5 if trace_discard or trace_resize or trace_clipboard else (10 if trace_mode=='exceptions' else 3))
        for index in range(512):
         # run_to() restores its general 60-second socket timeout. Reapply the
         # bounded trace wait before every resume observation, including after
         # the final successful clipboard call when the editor goes idle.
         s.settimeout(0.5 if trace_discard or trace_resize or trace_clipboard else (10 if trace_mode=='exceptions' else 3))
         try:stop=recv()
         except TimeoutError:
          s.sendall(b'\x03');s.settimeout(10);stop=recv();trace.append({'kind':'bounded-interruption','pc':reg('pc'),'lr':reg('x30'),'sp':reg('sp')});break
         if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
         pc=reg('pc')
         for address in trace_stops:assert cmd(f'z1,{address:x},4')=='OK'
         trace_armed=False
         if trace_resize and pc==flush_address:
          args=[reg('x'+str(i)) for i in range(5)];header=memory(args[0],208);info=memory(args[3],40)
          record={'hwnd':int.from_bytes(header[32:36],'little'),'base':args[0],'bits':args[4],'width':int.from_bytes(info[4:8],'little',signed=True),'height':-int.from_bytes(info[8:12],'little',signed=True),'rect':memory(args[1],16).hex(),'dirty':memory(args[2],16).hex()}
          if record['hwnd']==main_surface_hwnd:
           assert 0<record['width']<=4096 and 0<record['height']<=4096 and record['width']*record['height']*4<=2097152
           current_cpu=int(cmd('qC').rsplit('.',1)[1],16)-1;assert 0<=current_cpu<2
           qcall('human-monitor-command',{'command-line':'cpu '+str(current_cpu)})
           mapping=[];offset=0;length=record['width']*record['height']*4
           while offset<length:
            virtual=record['bits']+offset;size=min(4096-(virtual&4095),length-offset)
            mapping.append({'offset':offset,'physical':physical(virtual),'size':size});offset+=size
           record['mapping']=mapping;resize_surface_events.append(record)
          trace.append(record);assert cmd('s').startswith('T')
         elif trace_discard and pc==discard_address:
          pointer=reg('x1');raw=memory(pointer,72)
          fields=struct.unpack_from('<13I',raw,8)
          item=dict(zip(['win','msg','wparam','lparam','x','y','time','id','flags','origin','mouse','button','up'],fields))
          item.update({'kind':'hardware_remove','queue':reg('x0'),'message':pointer,'accepted':reg('x2'),'caller':reg('x30'),'raw':raw.hex(),'extra_info':int.from_bytes(raw[64:72],'little')})
          trace.append(item);assert cmd('s').startswith('T')
         elif pc==server_address:
          pointer=reg('x0');request=memory(pointer,256);caller=reg('x30')
          words=struct.unpack_from('<6Q',request)
          if trace_clipboard and words[0]==30 and words[2]==1:clipboard_request=None
          if trace_clipboard and words[0]==30 and words[2]==2 and not words[4]:clipboard_request=int.from_bytes(request[64:68],'little')
          if not trace_clipboard or (words[0]==30 and words[2]==3 and clipboard_request is not None and 207<=clipboard_request<=218):
           run_to(caller);status=reg('x0')&0xffffffff;response=memory(pointer,256)
          else:
           status=None;response=b'';assert cmd('s').startswith('T')
          trace.append({'kind':'packet','caller':caller,'status':status,'request':request.hex(),'response':response.hex(),'request_opcode':clipboard_request if trace_clipboard else None})
          if trace_clipboard and status in (0xc00000bb,0xc0000002):break
         elif pc in close_api_stops:
          call={'kind':close_api_stops[pc],'args':[reg('x'+str(i)) for i in range(4)],'caller':reg('x30')}
          if call['kind']=='NtUserGetAncestor' and os.environ.get('AROS_TRACE_NATIVE_CLOSE')=='parents':
           assert cmd('s').startswith('T')
          else:
           run_to(call['caller']);call['result']=reg('x0')
           if call['kind']=='get_win_ptr' and call['result']>2:
            call['window_header']=memory(call['result'],32).hex()
          trace.append(call)
         elif pc==dispatcher:
          call={'kind':'nt','service':reg('x8'),'caller':reg('x9'),'args':[reg('x'+str(i)) for i in range(8)],'saved_regs':{name:reg(name) for name in ['x19','x20','x21','x22','x23','x24','x25','x26','x27','x28','x29','x30','sp']}}
          if call['service']==5:
           frame=u64(reg('x18')+0x368);call['callback_frame']=frame
           if frame:call['callback_saved_state']=memory(frame,224).hex()
          trace.append(call)
          if call['service']==0x5b and not call['args'][0]:break
          assert cmd('s').startswith('T')
         else:
          failure={'kind':exception_stops.get(pc,'RtlRaiseStatus' if pc==raise_address else 'assert'),'pc':pc,'lr':reg('x30'),'x0':reg('x0'),'x1':reg('x1'),'x2':reg('x2'),'sp':reg('sp')}
          if pc in exception_stops:
           record=reg('sp')+0x3b0 if exception_stops[pc]=='KiUserExceptionDispatcher' else reg('x0')
           failure['record_pointer']=record;failure['record']=memory(record,152).hex()
           record_bytes=bytes.fromhex(failure['record'])
           if int.from_bytes(record_bytes[:4],'little')==0x80000100:
            dll_pointer,name_pointer=struct.unpack_from('<QQ',record_bytes,32)
            failure['stub_dll']=memory(dll_pointer,128).split(b'\0')[0].decode(errors='replace')
            failure['stub_name']=memory(name_pointer,256).split(b'\0')[0].decode(errors='replace') if name_pointer>=65536 else str(name_pointer)

           if exception_stops[pc]=='KiUserExceptionDispatcher':failure['context']=memory(reg('sp'),0x390).hex()
          trace.append(failure);break
         trace_file.write_text(json.dumps(trace,indent=2)+'\n')
         if time.monotonic()>deadline or index==511:break
         for address in trace_stops:assert cmd(f'Z1,{address:x},4')=='OK'
         trace_armed=True
         resume=b'vCont;c';s.sendall(b'$'+resume+b'#'+f'{sum(resume)%256:02x}'.encode())
        trace_file.write_text(json.dumps(trace,indent=2)+'\n')
        if trace_armed:
         for address in trace_stops:assert cmd(f'z1,{address:x},4')=='OK'
       observation_seconds=float(os.environ.get('AROS_NATIVE_ACTIVATION_SECONDS','0.5')) if label=='native-activation-down' else (5 if label=='native-close-injection' else 0.5)
       assert 0.5<=observation_seconds<=15
       s.settimeout(observation_seconds)
       try:
        if trace_enabled:raise TimeoutError()
        unexpected=recv();raise RuntimeError(('unexpected input stop',unexpected))
       except TimeoutError:
        if not trace_enabled:s.sendall(b'\x03');s.settimeout(10);stop=recv()
       s.settimeout(60)
       observation={'command':command,'arguments':arguments,'reply':reply,'running_before':running,'stop':stop,'pc':reg('pc'),'lr':reg('x30')}
       observation['resume']='vCont;c all vCPUs'
       observation['host_observation_seconds']=observation_seconds
       selected=cmd('qC')[2:];cores=[]
       for cpu_id in (1,2):
        assert cmd('Hg'+f'p01.{cpu_id:02x}')=='OK'
        core={name:reg(name) for name in ['pc','sp','x29','x30','x0','x1','x19','x20','x21','x22']}
        frames=[];fp=core['x29'];seen=set()
        for depth in range(16):
         if fp in seen or not 0x40000000<=fp<0x80000000 or fp&15:break
         seen.add(fp)
         try:frame=memory(fp,16)
         except Exception as error:core['frame_error']=str(error);break
         previous,lr=struct.unpack('<QQ',frame);frames.append({'fp':fp,'lr':lr});fp=previous
        core['frames']=frames;cores.append(core)
       assert cmd('Hg'+selected)=='OK';observation['cores']=cores
       if os.environ.get('AROS_NATIVE_LAYOUT'):
        from native_input_inspection import capture_native_input
        assert cmd('Hgp01.01')=='OK'
        try:observation['native_input']=capture_native_input(out,memory,cores,os.environ['AROS_NATIVE_LAYOUT'])
        except Exception as error:observation['native_input_error']=str(error)
        assert cmd('Hg'+selected)=='OK'


       (out/(label+'.json')).write_text(json.dumps(observation,indent=2)+'\n')
       if trace_enabled and not trace_discard and not trace_resize and not trace_clipboard:
        qcall('screendump',{'filename':str((out/'activation-failure.png').resolve()),'format':'png'})
        raise RuntimeError(('activation inspected',trace[-1] if trace else None))
       return observation
      qcall('screendump',{'filename':str((out/'editor-before-activation.png').resolve()),'format':'png'})
      native_input('input-send-event',{'events':[
       {'type':'abs','data':{'axis':'x','value':round(100*32767/1023)}},
       {'type':'abs','data':{'axis':'y','value':round(100*32767/767)}}]},'native-pointer-position')
      native_input('input-send-event',{'events':[{'type':'btn','data':{'down':True,'button':'left'}}]},'native-activation-down')
      native_input('input-send-event',{'events':[{'type':'btn','data':{'down':False,'button':'left'}}]},'native-activation-up')
      qcall('screendump',{'filename':str((out/'editor-before-key.png').resolve()),'format':'png'})
      if os.environ.get('AROS_NATIVE_POINTER_PROOF')=='1':
       native_input('send-key',{'keys':[{'type':'qcode','data':'home'}],'hold-time':80},'native-home-key')
      native_input('send-key',{'keys':[{'type':'qcode','data':'a'}],'hold-time':80},'native-key-injection')
      raw=read_physical(probe_physical,148);magic,down,up,chars,length=struct.unpack_from('<IIIII',raw);assert magic==0x57475549
      text=raw[20:].decode('utf-16-le').split('\0')[0];complete=bool(down and up and chars)
      proof={'result':'REAL_NATIVE_KEY_REACHED_EDIT' if complete else 'INPUT_NOT_YET_QUALIFIED','app':app,'probe':probe,'keydown':down,'keyup':up,'chars':chars,'length':length,'text':text,'physical_observation':True}
      (out/'native-keyboard-proof.json').write_text(json.dumps(proof,indent=2)+'\n')
      if complete and os.environ.get('AROS_NATIVE_POINTER_PROOF')=='1':
       native_input('input-send-event',{'events':[
        {'type':'abs','data':{'axis':'x','value':round(200*32767/1023)}},
        {'type':'abs','data':{'axis':'y','value':round(140*32767/767)}}]},'native-edit-pointer')
       native_input('input-send-event',{'events':[{'type':'btn','data':{'down':True,'button':'left'}}]},'native-edit-button-down')
       native_input('input-send-event',{'events':[{'type':'btn','data':{'down':False,'button':'left'}}]},'native-edit-button-up')
       raw_pointer=read_physical(probe_physical,192);assert int.from_bytes(raw_pointer[:4],'little')==0x57475549
       values=struct.unpack_from('<4I',raw_pointer,176)
       pointer_proof=dict(zip(['mousemove','leftdown','leftup','mousefocus'],values))
       pointer_proof['physical_observation']=True
       (out/'native-pointer-proof.json').write_text(json.dumps(pointer_proof,indent=2)+'\n')
       assert all(values),pointer_proof
      if complete and os.environ.get('AROS_NATIVE_CLIPBOARD_PROOF')=='1':
       native_input('send-key',{'keys':[{'type':'qcode','data':'ctrl'},{'type':'qcode','data':'home'}],'hold-time':80},'native-clipboard-start')
       native_input('send-key',{'keys':[{'type':'qcode','data':'ctrl'},{'type':'qcode','data':'shift'},{'type':'qcode','data':'end'}],'hold-time':80},'native-clipboard-select-all')
       selected_text=read_physical(probe_physical,432);selection=struct.unpack_from('<2I',selected_text,424)
       (out/'native-clipboard-selection-proof.json').write_text(json.dumps({'start':selection[0],'end':selection[1],'physical_observation':True},indent=2)+'\n')
       assert selection==(0,13),selection
       native_input('send-key',{'keys':[{'type':'qcode','data':'ctrl'},{'type':'qcode','data':'c'}],'hold-time':80},'native-clipboard-copy')
       for attempt in range(12):
        raw_clip=read_physical(probe_physical,424);assert int.from_bytes(raw_clip[:4],'little')==0x57475549
        if int.from_bytes(raw_clip[272:276],'little')==1:break
        native_input('query-status',{},'native-clipboard-copy-completion-'+str(attempt))
       values=struct.unpack_from('<6I',raw_clip,272)
       clipboard_proof=dict(zip(['copy','available','sequence','clear','paste','length'],values))
       clipboard_proof['text']=raw_clip[296:424].decode('utf-16-le').split('\0')[0];clipboard_proof['physical_observation']=True
       (out/'native-clipboard-copy-proof.json').write_text(json.dumps(clipboard_proof,indent=2)+'\n')
       assert clipboard_proof['copy']==1 and clipboard_proof['available'] and clipboard_proof['sequence'],clipboard_proof
       if os.environ.get('AROS_NATIVE_CLIPBOARD_ROUNDTRIP')=='1':
        for attempt in range(30):
         serial=(out/'runtime/serial.log').read_text(errors='replace')
         if '[WGUICLIPFEED] published=1 text=Natif_on_AROS' in serial:break
         native_input('query-status',{},'native-clipboard-native-publication-'+str(attempt))
        else:raise RuntimeError('independent Native publication did not arrive')
       native_input('send-key',{'keys':[{'type':'qcode','data':'delete'}],'hold-time':80},'native-clipboard-clear')
       raw_clip=read_physical(probe_physical,424);assert int.from_bytes(raw_clip[284:288],'little')==1
       native_input('send-key',{'keys':[{'type':'qcode','data':'ctrl'},{'type':'qcode','data':'v'}],'hold-time':80},'native-clipboard-paste')
       raw_clip=read_physical(probe_physical,424);values=struct.unpack_from('<6I',raw_clip,272)
       clipboard_proof=dict(zip(['copy','available','sequence','clear','paste','length'],values));clipboard_proof['text']=raw_clip[296:424].decode('utf-16-le').split('\0')[0]
       (out/'native-clipboard-paste-proof.json').write_text(json.dumps(clipboard_proof,indent=2)+'\n')
       assert clipboard_proof['clear']==clipboard_proof['paste']==1 and clipboard_proof['length']==13 and clipboard_proof['text']==('Natif on AROS' if os.environ.get('AROS_NATIVE_CLIPBOARD_ROUNDTRIP')=='1' else 'aWine on AROS'),clipboard_proof
      if complete and os.environ.get('AROS_NATIVE_DIALOGUE_PROOF')=='1':
       native_input('send-key',{'keys':[{'type':'qcode','data':'f2'}],'hold-time':80},'native-dialogue-open')
       for attempt in range(12):
        raw_dialogue=read_physical(probe_physical,236)
        created,command,destroyed=struct.unpack_from('<3I',raw_dialogue,192)
        rect=struct.unpack_from('<4i',raw_dialogue,204);button_rect=struct.unpack_from('<4i',raw_dialogue,220)
        if created and button_rect[2]>button_rect[0] and button_rect[3]>button_rect[1]:break
        native_input('query-status',{},'native-dialogue-observation')
       dialogue_proof={'created':created,'command':command,'destroyed':destroyed,'rect':rect,'button_rect':button_rect,'physical_observation':True}
       (out/'native-dialogue-open-proof.json').write_text(json.dumps(dialogue_proof,indent=2)+'\n')
       qcall('screendump',{'filename':str((out/'dialogue-open.png').resolve()),'format':'png'})
       assert created==1 and button_rect[2]>button_rect[0] and button_rect[3]>button_rect[1],dialogue_proof
       x=(button_rect[0]+button_rect[2])//2;y=(button_rect[1]+button_rect[3])//2
       assert 0<=x<1024 and 0<=y<768,(x,y)
       native_input('input-send-event',{'events':[
        {'type':'abs','data':{'axis':'x','value':round(x*32767/1023)}},
        {'type':'abs','data':{'axis':'y','value':round(y*32767/767)}}]},'native-dialogue-button-position')
       native_input('input-send-event',{'events':[{'type':'btn','data':{'down':True,'button':'left'}}]},'native-dialogue-button-down')
       native_input('input-send-event',{'events':[{'type':'btn','data':{'down':False,'button':'left'}}]},'native-dialogue-button-up')
       for attempt in range(12):
        raw_dialogue=read_physical(probe_physical,236)
        values=struct.unpack_from('<3I',raw_dialogue,192)
        if values==(1,1,1):break
        native_input('query-status',{},'native-dialogue-close-observation-'+str(attempt))
       (out/'native-dialogue-close-proof.json').write_text(json.dumps(dict(zip(['created','command','destroyed'],values)),indent=2)+'\n')
       qcall('screendump',{'filename':str((out/'dialogue-closed.png').resolve()),'format':'png'})
       assert values==(1,1,1),values
      if complete and os.environ.get('AROS_NATIVE_RESIZE_PROOF')=='1':
       resize_proofs=[]
       for index,(view_w,view_h) in enumerate([(640,400),(360,240),(480,320)]):
        first_resize_event=len(resize_surface_events)
        native_input('send-key',{'keys':[{'type':'qcode','data':'f3'}],'hold-time':80},'native-resize-key-'+str(index))
        for attempt in range(12):
         state=read_physical(probe_physical,272);count=int.from_bytes(state[236:240],'little')
         if count==index+1 and len(resize_surface_events)>first_resize_event and resize_surface_events[-1]['width']>=view_w and resize_surface_events[-1]['height']>=view_h:break
         native_input('query-status',{},'native-resize-observation-'+str(index)+'-'+str(attempt))
        state=read_physical(probe_physical,272);count=int.from_bytes(state[236:240],'little');rect=struct.unpack_from('<4i',state,240);metrics=struct.unpack_from('<4I',state,256)
        proof_resize={'count':count,'rect':rect,'main_client':metrics[:2],'edit_outer':metrics[2:],'expected':[view_w,view_h]}
        resize_proofs.append(proof_resize);(out/'native-resize-proof.json').write_text(json.dumps(resize_proofs,indent=2)+'\n')
        assert count==index+1 and rect==(80,60,80+view_w,60+view_h),proof_resize
        assert metrics[2:]==(metrics[0]-16,metrics[1]-16),proof_resize
        assert len(resize_surface_events)>first_resize_event and resize_surface_events[-1]['width']>=view_w and resize_surface_events[-1]['height']>=view_h,[(e['width'],e['height']) for e in resize_surface_events[-1:]]
        record=resize_surface_events[-1];name='resize-'+str(index);record['pixels']=name+'.bgra'
        (out/record['pixels']).write_bytes(b''.join(read_physical(m['physical'],m['size']) for m in record['mapping']))
        (out/(name+'-surface-flushes.json')).write_text(json.dumps([record],indent=2)+'\n')
        qcall('screendump',{'filename':str((out/(name+'-editor-screen.png')).resolve()),'format':'png'})
       bitmap_map=resize_surface_events[-1]['mapping']
       final=dict(resize_surface_events[-1]);final['pixels']='source-surface-0.bgra'
       (out/'surface-flushes.json').write_text(json.dumps([final],indent=2)+'\n')
      if complete and os.environ.get('AROS_NATIVE_DOCUMENT_PROOF')=='1':
       def document_key(key,label):
        native_input('send-key',{'keys':[{'type':'qcode','data':key}],'hold-time':80},label)
       def document_observe(field,label):
        for attempt in range(15):
         raw=read_physical(probe_physical,448)
         values=struct.unpack_from('<4I',raw,432)
         if values[field]==1:return raw,values
         native_input('query-status',{},label+'-'+str(attempt))
        raise RuntimeError('document action did not complete: '+label)
       document_key('f4','native-document-open')
       raw,values=document_observe(0,'native-document-open-completion')
       assert int.from_bytes(raw[16:20],'little')==12 and raw[20:148].decode('utf-16-le').split('\0')[0]=='Wine on AROS'
       document_key('home','native-document-home');document_key('a','native-document-edit')
       raw=read_physical(probe_physical,448)
       assert int.from_bytes(raw[16:20],'little')==13 and raw[20:148].decode('utf-16-le').split('\0')[0]=='aWine on AROS'
       document_key('f5','native-document-save');document_observe(1,'native-document-save-completion')
       native_input('send-key',{'keys':[{'type':'qcode','data':'ctrl'},{'type':'qcode','data':'home'}],'hold-time':80},'native-document-reload-start')
       native_input('send-key',{'keys':[{'type':'qcode','data':'ctrl'},{'type':'qcode','data':'shift'},{'type':'qcode','data':'end'}],'hold-time':80},'native-document-reload-select')
       document_key('backspace','native-document-erase-before-reload')
       assert int.from_bytes(read_physical(probe_physical,448)[16:20],'little')==0
       document_key('f6','native-document-reload');raw,values=document_observe(2,'native-document-reload-completion')
       text=raw[20:148].decode('utf-16-le').split('\0')[0];length=int.from_bytes(raw[16:20],'little')
       assert values==(1,1,1,26) and text=='aWine on AROS' and length==13,(values,text,length)
       (out/'native-document-proof.json').write_text(json.dumps({'open':values[0],'save':values[1],'reload':values[2],'bytes':values[3],'text':text,'physical_input':True,'empty_before_reload':True},indent=2)+'\n')
      if complete and os.environ.get('AROS_NATIVE_FOCUS_PROOF')=='1':
       def focus_state():return struct.unpack_from('<6I',read_physical(probe_physical,472),448)
       def focus_click(x,y,label):
        native_input('input-send-event',{'events':[
         {'type':'abs','data':{'axis':'x','value':round(x*32767/1023)}},
         {'type':'abs','data':{'axis':'y','value':round(y*32767/767)}}]},label+'-position')
        for down in (True,False):
         native_input('input-send-event',{'events':[{'type':'btn','data':{'down':down,'button':'left'}}]},label+('-down' if down else '-up'))
       before=focus_state();assert before[1] and all(before[2:5]),before
       focus_click(900,80,'native-focus-out')
       for attempt in range(20):
        lost=focus_state()
        if lost[0]>before[0] and lost[5]>before[5] and lost[2:5]==(0,0,0):break
        native_input('query-status',{},'native-focus-out-completion-'+str(attempt))
       else:raise RuntimeError(('deactivation did not clear Windows focus',before,lost))
       focus_click(110,110,'native-focus-return')
       for attempt in range(20):
        restored=focus_state()
        if restored[1]>before[1] and restored[5]>lost[5] and all(restored[2:5]):break
        native_input('query-status',{},'native-focus-return-completion-'+str(attempt))
       else:raise RuntimeError(('reactivation did not restore Windows focus',lost,restored))
       assert restored[2]==before[2] and restored[3]==restored[4]==before[3],(before,restored)
       current=read_physical(probe_physical,472)
       assert current[20:148].decode('utf-16-le').split('\0')[0]=='aWine on AROS'
       (out/'native-focus-proof.json').write_text(json.dumps({'before':before,'lost':lost,'restored':restored,'physical_clicks':True,'text_preserved':True},indent=2)+'\n')
      if complete:
       native_input('input-send-event',{'events':[
        {'type':'abs','data':{'axis':'x','value':round(700*32767/1023)}},
        {'type':'abs','data':{'axis':'y','value':round(500*32767/767)}}]},'native-pointer-away')
       assert text in ('aWine on AROS','Wine on AROSa') and length==13
       (out/'source-surface-0.bgra').write_bytes(b''.join(read_physical(m['physical'],m['size']) for m in bitmap_map))
      qcall('screendump',{'filename':str((out/'editor-screen.png').resolve()),'format':'png'})
      assert complete,proof
      if os.environ.get('AROS_NATIVE_CLOSE')=='1':
       native_input('send-key',{'keys':[{'type':'qcode','data':'alt'},{'type':'qcode','data':'f4'}],'hold-time':80},'native-close-injection')
       if os.environ.get('AROS_CLOSE_PROBE')=='1':
        raw=read_physical(probe_physical,176);assert struct.unpack_from('<I',raw)[0]==0x57475549
        values=struct.unpack_from('<7I',raw,148)
        (out/'close-message-probe.json').write_text(json.dumps(dict(zip(['sysdown','sysup','lastsysvk','lastsyslp','syscommand','close','destroy'],values)),indent=2)+'\n')
     else:
      qcall('screendump',{'filename':str((out/'editor-screen.png').resolve()),'format':'png'})
     stream.close();q.close();print(json.dumps(item),flush=True);break
    if item['service'] in (0xb0,0x1d):
     oa=item['args'][2];raw=memory(oa,48);ustr=int.from_bytes(raw[16:24],'little');us=memory(ustr,16)
     item['object_attributes']={'raw':raw.hex(),'length':int.from_bytes(raw[:4],'little'),'root':int.from_bytes(raw[8:16],'little'),'attributes':int.from_bytes(raw[24:28],'little'),'name':memory(int.from_bytes(us[8:16],'little'),int.from_bytes(us[:2],'little')).decode('utf-16-le'),'options':item['args'][3 if item['service']==0xb0 else 5]}
     (out/'next-services.json').write_text(json.dumps(trace,indent=2)+'\n');print(json.dumps(item),flush=True)
    if item['service'] in (0x33,0x55,0x3d):
     raw=memory(item['args'][0 if item['service']==0x3d else 2],48);us=memory(int.from_bytes(raw[16:24],'little'),16)
     item['file_name']=memory(int.from_bytes(us[8:16],'little'),int.from_bytes(us[:2],'little')).decode('utf-16-le')
    if item['service']==0x33 and item.get('file_name')=='\\??\\C:\\windows\\system32\\coml2.dll' and os.environ.get('AROS_NATIVE_FILE_INSPECT'):
     from native_file_inspection import inspect_native_file
     observed=inspect_native_file(out,memory,reg,cmd,run_to,os.environ['AROS_NATIVE_LAYOUT'],os.environ['AROS_NATIVE_MEMORY_LAYOUT'],run_native_any)
     raise RuntimeError(('native file inspected',observed['status'],observed['before']['free_sampled_lower_bound'],observed['after']['free_sampled_lower_bound']))
    if item['service']==0x60:
     us=memory(item['args'][1],16);length=int.from_bytes(us[:2],'little');buffer=int.from_bytes(us[8:16],'little')
     item['value']={'name':memory(buffer,length).decode('utf-16-le'),'type':item['args'][3],'length':item['args'][5],'data':memory(item['args'][4],item['args'][5]).hex()}
    if item['service']==0x7e:
     raw=memory(item['args'][2],48);us=memory(int.from_bytes(raw[16:24],'little'),16)
     item['mutant_attributes']={'root':int.from_bytes(raw[8:16],'little'),'flags':int.from_bytes(raw[24:28],'little'),'length':int.from_bytes(raw[:4],'little'),'name':memory(int.from_bytes(us[8:16],'little'),int.from_bytes(us[:2],'little')).decode('utf-16-le'),'initial_owner':item['args'][3]&255,'access':item['args'][1]&0xffffffff}
     (out/'mutant-request.json').write_text(json.dumps(item,indent=2)+'\n')
    if item['service']==0x89:
     stack=reg('sp');parameters=u64(stack)
     item['stack_args']=[u64(stack+8*i) for i in range(3)];item['parameters']=parameters
     if parameters:
      item['parameters_flags']=int.from_bytes(memory(parameters+8,4),'little')
      for label,offset in [('image_path',0x60),('command_line',0x70)]:
       us=memory(parameters+offset,16);length=int.from_bytes(us[:2],'little');pointer=int.from_bytes(us[8:16],'little')
       if not item['parameters_flags']&1:pointer+=parameters
       if length and length<=4096:item[label]=memory(pointer,length).decode('utf-16-le')
     (out/'create-user-process.json').write_text(json.dumps(item,indent=2)+'\n')
    if item['service']==5:
     # NtCallbackReturn transfers to the saved callback frame; its caller is
     # not a return breakpoint. Resume to the next independently watched entry.
     frame=u64(reg('x18')+0x368)
     item['callback_frame']=frame
     target=u64(frame+88) if frame else item['caller']
     run_to(target)
     item['callback_resume_pc']=reg('pc');item['callback_return_status']=reg('x0')&0xffffffff
     (out/'next-services.json').write_text(json.dumps(trace,indent=2)+'\n');continue
    if item['service'] not in (0x31,0xd,0x18,0x1e,0x23,0x50,4,0x5b,0x2c,0x53,0x25,0x85,0x52,0x48,0xe,0x43,6,8,0x11,0x27,0x33,0x55,0x49,0xf,0x39,0x6c,0x28,0x2a,0x9e,0x9b,0x15,0x4a,0x51,0x19,0x21,0x5a,0x36,0x17,0x60,0xb0,0x12,0x1d,0x58,0x37,0x89,0xbf,0x7e,0xb4,0x20,0xc5,0x16,0x32,0x13,0x68,0x8f,0x3d):
     if item['service']==0x1d:
      oa=item['args'][2];raw=memory(oa,48);us=memory(int.from_bytes(raw[16:24],'little'),16)
      item['object_attributes']={'root':int.from_bytes(raw[8:16],'little'),'attributes':int.from_bytes(raw[24:28],'little'),'name':memory(int.from_bytes(us[8:16],'little'),int.from_bytes(us[:2],'little')).decode('utf-16-le'),'options':item['args'][5]}
     (out/'next-services.json').write_text(json.dumps(trace,indent=2)+'\n');print(json.dumps(item),flush=True);break
    if item['service']==0x43:
     context=item['args'][0];target=u64(context+264);entry=u64(context+8)
     run_to(target)
     if reg('pc')!=entry:run_to(entry)
     item['context_restored']=True;item['target_pc']=target;item['entry_pc']=reg('pc')
     (out/'application-entry.json').write_text(json.dumps({'result':'REAL_WINDOWS_APPLICATION_ENTRY','pc':reg('pc'),'context_target':target,'teb':reg('x18')},indent=2)+'\n')
     (out/'next-services.json').write_text(json.dumps(trace,indent=2)+'\n');continue
    run_to(item['caller']);item['status']=reg('x0')&0xffffffff
    if item['service']==0x68 and not item['status']:item['luid']=u64(item['args'][0])
    (out/'next-services.json').write_text(json.dumps(trace,indent=2)+'\n')
    if item['status'] in (0xc00000bb,0xc0000002) and not ((item['service']==0x89 and item.get('image_path')=='C:\\windows\\system32\\explorer.exe') or (item['service']==0x39 and item['args'][5]==0x9009c) or (item['service']==0x19 and item['args'][1]==7 and item['caller']==0x200043fc0)):break
   else:(out/'trace-limit.json').write_text(json.dumps({'result':'DEBUGGER_TRACE_LIMIT','iterations':4096})+'\n')
   break
  assert cmd('s').startswith('T')
 else:raise RuntimeError('did not reach direct Win32u initialization query')
finally:s.close()
