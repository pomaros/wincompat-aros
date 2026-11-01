# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Read-only Native input inspection, bound to loaded ELF instructions and SDK offsets."""
import hashlib,json,re,struct,subprocess
from pathlib import Path

def capture_native_input(out,memory,cores,layout_path,extra_globals=()):
 elf=out/'WineBootstrap';data=elf.read_bytes();offsets=json.loads(Path(layout_path).read_text())['offsets']
 shoff=struct.unpack_from('<Q',data,40)[0];entry,n,strings=struct.unpack_from('<HHH',data,58)
 sections=[struct.unpack_from('<IIQQQQIIQQ',data,shoff+i*entry) for i in range(n)]
 names=sections[strings];names=data[names[4]:names[4]+names[5]]
 text=next(s for s in sections if names[s[0]:].split(b'\0')[0]==b'.text');body=data[text[4]:text[4]+text[5]]
 nm=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-nm','-n',str(elf)],text=True)
 symbols={name:int(value,16) for value,kind,name in re.findall(r'^([0-9a-f]+) ([A-Za-z]) (\S+)$',nm,re.M)}
 start=symbols['__startup_main'];end=symbols['__startup_latehook_dispatcher']
 resume=max(i+4 for i in range(start,end,4) if struct.unpack_from('<I',body,i)[0]&0xfffffc1f==0xd63f0000)
 main=symbols['main'];signature=body[main:main+32];bases=set()
 for core in cores:
  for frame in core['frames']:
   base=frame['lr']-resume
   if not 0x400000000000<=base<1<<48:continue
   try:
    if memory(base+main,32)==signature:bases.add(base)
   except Exception:pass
 assert len(bases)==1,bases
 base=bases.pop();relocs=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--relocations',str(elf)],text=True)
 relocs=relocs.split('.rela.text {',1)[1].split('\n  }',1)[0]
 entries=[(int(o,16),int(g),s,int(a,16)) for o,g,s,a in re.findall(r'0x([0-9A-F]+) R_AARCH64_MOVW_UABS_G([0-3])(?:_NC)? (\S+) 0x([0-9A-F]+)',relocs)]
 globals={}
 for name in ['native_windows','native_events','server_queues','waits','IntuitionBase','SysBase',*extra_globals]:
  by_register={}
  for offset,group,symbol,addend in entries:
   if symbol==name and addend==0 or symbol=='.bss' and addend==symbols[name]:
    register=struct.unpack_from('<I',body,offset)[0]&31
    by_register.setdefault(register,{}).setdefault(group,offset)
  selected=next((parts for parts in by_register.values() if len(parts)==4),None)
  assert selected,(name,by_register)
  value=0;registers=set()
  for group,offset in selected.items():
   instruction=int.from_bytes(memory(base+offset,4),'little');assert instruction&0xff800000 in (0xd2800000,0xf2800000)
   assert (instruction>>21)&3==group
   value|=((instruction>>5)&65535)<<(16*group);registers.add(instruction&31)
  assert len(registers)==1 and 0x400000000000<=value<1<<48,(name,value,registers)
  globals[name]=value
 (out/'native-input-bindings.json').write_text(json.dumps({'text_base':base,'globals':globals,'elf_sha256':hashlib.sha256(data).hexdigest()},indent=2)+'\n')
 def u64(p):return int.from_bytes(memory(p,8),'little')
 def u32(p):return int.from_bytes(memory(p,4),'little')
 events=memory(globals['native_events'],80);event_head=int.from_bytes(events[:8],'little')
 event_state=dict(zip(['live','pushed','acked','retired','failed'],struct.unpack_from('<IIIII',events,56)))
 event_state['head']=event_head
 if event_head:event_state['first']=memory(event_head+8,48).hex()
 intuition=u64(globals['IntuitionBase']);active=u64(intuition+offsets['ib_active']) if intuition else 0
 windows=[];w=u64(globals['native_windows']);seen=set()
 while w and w not in seen and len(seen)<128:
  seen.add(w);raw=memory(w,48);nextw,hwnd,channel,shown,enabled,native,title=struct.unpack('<QI4xQIIQQ',raw)
  record={'record':w,'hwnd':hwnd,'channel':channel,'shown':shown,'events_enabled':enabled,'window':native,'active':native==active}
  if native:
   if 'w_left' in offsets:
    record['rect']=[int.from_bytes(memory(native+offsets[k],2),'little',signed=True) for k in ['w_left','w_top','w_width','w_height']]
    layer=u64(native+offsets['w_layer']);record['layer']=layer;front=[];visited=set()
    while layer and layer not in visited and len(front)<32:
     visited.add(layer);front.append({'layer':layer,'window':u64(layer+offsets['l_window']),'visible':memory(layer+offsets['l_visible'],1)[0],'bounds':list(struct.unpack('<hhhh',memory(layer+offsets['l_bounds'],8)))})
     layer=u64(layer)
    record['layers_to_front']=front
   record['flags']=u32(native+offsets['w_flags']);record['idcmp']=u32(native+offsets['w_idcmp']);port=u64(native+offsets['w_port']);record['port']=port
   if port:
    task=u64(port+offsets['p_task']);bit=memory(port+offsets['p_sigbit'],1)[0];head=u64(port+offsets['p_list']);empty=head==port+offsets['p_list']+offsets['list_tail']
    record.update({'signal_task':task,'signal_bit':bit,'port_empty':empty,'port_head':head})
    if task:
     name=u64(task+offsets['t_name']);record['task_name']=memory(name,96).split(b'\0')[0].decode(errors='replace') if name else ''
     record['task_state']=memory(task+offsets['t_state'],1)[0]
     record['priority']=int.from_bytes(memory(task+offsets['t_pri'],1),'little',signed=True)
     record['tdnest']=int.from_bytes(memory(task+offsets['t_tdnest'],1),'little',signed=True)
     record['idnest']=int.from_bytes(memory(task+offsets['t_idnest'],1),'little',signed=True)
     record['signals_received']=u32(task+offsets['t_signals'])
    if not empty:record['first_message']={'class':u32(head+offsets['m_class']),'code':int.from_bytes(memory(head+offsets['m_code'],2),'little'),'window':u64(head+offsets['m_window'])}
  windows.append(record);w=nextw
 manager=memory(globals['server_queues'],104);queue=u64(globals['server_queues']+8)
 queue_data={'manager':manager.hex(),'head':queue}
 if queue:
  raw=memory(queue,236);queue_data.update({'channel':int.from_bytes(raw[48:56],'little'),'driver_source':int.from_bytes(raw[76:80],'little'),'driver_ready':int.from_bytes(raw[80:84],'little'),'wake':int.from_bytes(raw[152:156],'little'),'changed':int.from_bytes(raw[160:164],'little'),'internal':int.from_bytes(raw[164:168],'little')})
 return {'scope':'read-only Native ELF-bound debugger state; no guest calls or event fabrication','elf_sha256':hashlib.sha256(data).hexdigest(),'layout_sha256':hashlib.sha256(Path(layout_path).read_bytes()).hexdigest(),'text_base':base,'startup_resume_offset':resume,'main_signature':signature.hex(),'globals':globals,'events':event_state,'active_window':active,'mouse':([int.from_bytes(memory(intuition+offsets[k],2),'little',signed=True) for k in ['ib_mousex','ib_mousey']] if 'ib_mousex' in offsets else None),'windows':windows,'queue':queue_data,'waits_bytes':memory(globals['waits'],96).hex()}
