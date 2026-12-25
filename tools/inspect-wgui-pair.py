# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Independent RSP/QMP observation of two actual Windows editor domains."""
import hashlib,json,os,re,socket,struct,subprocess,sys,time,xml.etree.ElementTree as ET
from pathlib import Path
PROJECT = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
from png_image import read_png
assert __debug__
out=Path(sys.argv[2]);s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=60)
location=json.loads(Path(os.environ['AROS_WIN32U_LOCATION']).read_text());maps={};live=set();actions=[];armed=False
q=None
identity_proof=os.environ.get("AROS_PAIR_IDENTITY_PROOF")=="1"
sent_proof=os.environ.get("AROS_PAIR_SENT_PROOF")=="1"
assert not sent_proof or identity_proof
foreign_checks=[]
sent_checks=[]
clipboard_proof=os.environ.get("AROS_PAIR_CLIPBOARD_PROOF")=="1"
assert not clipboard_proof or sent_proof
desktop_proof=os.environ.get("AROS_PAIR_DESKTOP_PROOF")=="1"
assert not desktop_proof or clipboard_proof

def receive():
 while True:
  b=s.recv(1)
  if not b:raise EOFError('RSP closed')
  if b==b'$':break
 data=b''
 while True:
  b=s.recv(1)
  if b==b'#':break
  if not b:raise EOFError('RSP packet truncated')
  data+=b
 assert int(s.recv(2),16)==sum(data)%256;s.sendall(b'+');return data.decode()
def send(value):
 data=value.encode();s.sendall(b'$'+data+b'#'+f'{sum(data)%256:02x}'.encode())
def cmd(value):
 send(value);answer=receive()
 if 'thread:' in answer and answer.startswith('T'):
  thread=answer.split('thread:',1)[1].split(';',1)[0];assert cmd('Hg'+thread)=='OK'
 return answer
def xml(name):
 data='';offset=0
 while True:
  part=cmd(f'qXfer:features:read:{name}:{offset:x},1000');assert part[0] in 'ml'
  data+=part[1:];offset+=len(part)-1
  if part[0]=='l':return data
def memory(address,size):return bytes.fromhex(cmd(f'm{address:x},{size:x}'))
def u64(address):return int.from_bytes(memory(address,8),'little')
def qcall(name,args=None):
 stream.write((json.dumps({'execute':name,'arguments':args or {}})+'\n').encode())
 while True:
  answer=json.loads(stream.readline())
  if 'return' in answer:return answer['return']
  if 'error' in answer:raise RuntimeError(answer)
def physical(address):
 text=qcall('human-monitor-command',{'command-line':'gva2gpa '+hex(address)})
 match=re.search(r'(?:0x)?([0-9a-fA-F]{8,16})\s*$',text.strip());assert match,text
 p=int(match[1],16);assert 0x40000000<=p<0x80000000;return p
def read_probe(name):
 assert name in live,'never read a retired process'
 assert cmd('Qqemu.PhyMemMode:1')=='OK'
 try:raw=memory(maps[name]['physical'],536 if clipboard_proof else 528 if sent_proof else 496 if identity_proof else 472)
 finally:assert cmd('Qqemu.PhyMemMode:0')=='OK'
 assert int.from_bytes(raw[:4],'little')==0x57475549
 state={'text':raw[20:148].decode('utf-16-le').split('\0')[0],'length':int.from_bytes(raw[16:20],'little'),'document':struct.unpack_from('<4I',raw,432),'focus':struct.unpack_from('<6I',raw,448),'clipboard':struct.unpack_from('<6I',raw,272),'clipboard_text':raw[296:424].decode('utf-16-le').split('\0')[0],'selection':struct.unpack_from('<2I',raw,424)}
 if identity_proof:state['identity']=struct.unpack_from('<6I',raw,472)
 if sent_proof:state['sent']=struct.unpack_from('<4I2Q',raw,496)
 if clipboard_proof:state['clipboard_owner']=struct.unpack_from('<2I',raw,528)
 if desktop_proof:
  state['dialogue']=struct.unpack_from('<3I',raw,192);state['dialogue_rect']=struct.unpack_from('<4i',raw,204);state['button_rect']=struct.unpack_from('<4i',raw,220)
  state['resize_count']=struct.unpack_from('<I',raw,236)[0];state['resize_rect']=struct.unpack_from('<4i',raw,240);state['metrics']=struct.unpack_from('<4I',raw,256)
 return state
def input_event(command,args,label,seconds=.5):
 assert cmd('Hc-1')=='OK';send('vCont;c')
 assert qcall('query-status')['running'];reply=qcall(command,args)
 s.settimeout(seconds)
 try:raise RuntimeError(('unexpected stop',receive()))
 except TimeoutError:
  s.sendall(b'\x03');s.settimeout(10);stop=receive()
 s.settimeout(60)
 states={name:read_probe(name) for name in sorted(live)}
 actions.append({'label':label,'command':command,'reply':reply,'stop':stop,'states':states})
 (out/'pair-actions.json').write_text(json.dumps(actions,indent=2)+'\n');return states

def key(key,label,mods=()):return input_event('send-key',{'keys':[{'type':'qcode','data':x} for x in [*mods,key]],'hold-time':80},label)
def tick(label):return input_event('query-status',{},label)
def click(name):
 x,y=(50,120) if name=='alpha' else (550,260)
 input_event('input-send-event',{'events':[{'type':'abs','data':{'axis':'x','value':round(x*32767/1023)}},{'type':'abs','data':{'axis':'y','value':round(y*32767/767)}}]},name+'-pointer')
 for down in (True,False):input_event('input-send-event',{'events':[{'type':'btn','data':{'button':'left','down':down}}]},name+('-down' if down else '-up'))
 for attempt in range(20):
  states={n:read_probe(n) for n in live}
  if all(states[name]['focus'][2:5]) and all(not any(v['focus'][2:5]) for n,v in states.items() if n!=name):return states
  tick(name+'-focus-'+str(attempt))
 raise RuntimeError(('pair focus did not settle',states))
def document(name,char):
 key('f4',name+'-open')
 for attempt in range(20):
  if read_probe(name)['document'][0]==1:break
  tick(name+'-open-wait-'+str(attempt))
 assert read_probe(name)['text']=='Wine on AROS'
 key('home',name+'-home');key(char,name+'-type');assert read_probe(name)['text']==char+'Wine on AROS'
 save_reload(name,1,char+'Wine on AROS')
def save_reload(name,count,expected):
 key('f5',name+'-save-'+str(count))
 for attempt in range(20):
  if read_probe(name)['document'][1]==count:break
  tick(name+'-save-wait-'+str(attempt))
 key('home',name+'-erase-start',('ctrl',));key('end',name+'-erase-select',('ctrl','shift'));key('backspace',name+'-erase')
 assert read_probe(name)['text']==''
 key('f6',name+'-reload-'+str(count))
 for attempt in range(20):
  state=read_probe(name)
  if state['document'][2]==count:break
  tick(name+'-reload-wait-'+str(attempt))
 assert state['document']==(1,count,count,26) and state['text']==expected,state

def desktop(name):
 expected=read_probe(name)['text'];px,py=(20,60) if name=='alpha' else (520,200)
 def shot(label):
  input_event('input-send-event',{'events':[{'type':'abs','data':{'axis':'x','value':round(1010*32767/1023)}},{'type':'abs','data':{'axis':'y','value':round(740*32767/767)}}]},name+'-'+label+'-park-pointer')
  path=out/(name+'-'+label+'.png');qcall('screendump',{'filename':str(path.resolve()),'format':'png'});return path
 def pixels(path,rect):
  width,height,rgb=read_png(path);x0,y0,x1,y1=rect
  assert 0<=x0<x1<=width and 0<=y0<y1<=height
  return b''.join(rgb[(y*width+x0)*3:(y*width+x1)*3] for y in range(y0,y1))
 def difference(a,b,rect):
  left,right=pixels(a,rect),pixels(b,rect)
  return sum(left[i:i+3]!=right[i:i+3] for i in range(0,len(left),3))
 before=shot('dialogue-before');key('f2',name+'-dialogue-open')
 for attempt in range(20):
  state=read_probe(name)
  if state['dialogue']==(1,0,0) and state['dialogue_rect'][2]>state['dialogue_rect'][0] and state['button_rect'][2]>state['button_rect'][0] and state['button_rect'][3]>state['button_rect'][1]:break
  tick(name+'-dialogue-open-wait-'+str(attempt))
 assert state['dialogue']==(1,0,0) and state['dialogue_rect'][2]>state['dialogue_rect'][0] and state['button_rect'][2]>state['button_rect'][0] and state['button_rect'][3]>state['button_rect'][1],state
 opened=shot('dialogue-open');rect=state['dialogue_rect'];button=state['button_rect']
 overlap=(max(px+8,rect[0]),max(py+32,rect[1]),min(px+472,rect[2],1024),min(py+312,rect[3],768))
 obscured=difference(before,opened,overlap);assert obscured>=200,('dialogue must visibly cover parent',obscured,overlap)
 x,y=(button[0]+button[2])//2,(button[1]+button[3])//2
 assert 0<=x<1024 and 0<=y<768
 input_event('input-send-event',{'events':[{'type':'abs','data':{'axis':'x','value':round(x*32767/1023)}},{'type':'abs','data':{'axis':'y','value':round(y*32767/767)}}]},name+'-dialogue-close-position')
 for down in (True,False):input_event('input-send-event',{'events':[{'type':'btn','data':{'button':'left','down':down}}]},name+'-dialogue-close-'+str(down))
 for attempt in range(20):
  state=read_probe(name)
  if state['dialogue']==(1,1,1):break
  tick(name+'-dialogue-close-wait-'+str(attempt))
 assert state['dialogue']==(1,1,1) and state['text']==expected,state
 closed=shot('dialogue-closed');uncovered=difference(before,closed,overlap)
 assert uncovered<=32,('parent pixels must return after uncover; allow one caret',uncovered)
 resize=[]
 for count,(width,height) in enumerate([(640,400),(360,240),(480,320)],1):
  key('f3',name+'-resize-'+str(count))
  for attempt in range(20):
   state=read_probe(name)
   if state['resize_count']==count:break
   tick(name+'-resize-wait-'+str(count)+'-'+str(attempt))
  r=state['resize_rect'];m=state['metrics']
  rx=360 if name=='beta' and count==1 else px
  assert state['resize_count']==count and r==(rx,py,rx+width,py+height),state
  assert m[2]==m[0]-16 and m[3]==m[1]-16 and state['text']==expected,state
  image=shot('resize-'+str(count));resize.append({'state':state,'image':str(image)})
  if count==2:
   exposure=(px+500,py+50,px+600,py+200) if name=='alpha' else (460,250,500,350)
   assert difference(closed,Path(resize[0]['image']),exposure)>=200
   assert difference(closed,image,exposure)==0,('desktop/peer pixels must return after shrink',exposure)
 proof={'dialogue':state['dialogue'],'visible_overlap_pixels':obscured,'uncover_mismatches':uncovered,'caret_tolerance_pixels':32,'overlap_rect':overlap,'resize':resize,'physical_input':True,'independent_qemu_framebuffer':True}
 (out/(name+'-desktop-proof.json')).write_text(json.dumps(proof,indent=2)+'\n')

def foreign_identity(handle,count,pid,tid):
 before=read_probe('beta')['text']
 key('f8','beta-identity-save-'+str(count))
 key('home','beta-identity-start-'+str(count),('ctrl',))
 key('end','beta-identity-select-'+str(count),('ctrl','shift'))
 key('backspace','beta-identity-clear-'+str(count))
 for i,char in enumerate(format(handle,'x')):key(char,'beta-identity-digit-'+str(count)+'-'+str(i))
 key('f7','beta-identity-query-'+str(count))
 state=read_probe('beta')
 assert state['identity'][:4]==(count,handle,pid,tid),state
 assert state['text']==before,('identity diagnostic must restore actual EDIT text',state)
 foreign_checks.append({'state':state,'expected_pid':pid,'expected_tid':tid,'canonical_handle':handle,'physical_key_input':True})
 (out/'pair-foreign-identity.json').write_text(json.dumps(foreign_checks,indent=2)+'\n')

def foreign_sent(handle,count,success):
 before=read_probe('beta')['text']
 key('f8','beta-sent-save-'+str(count))
 key('home','beta-sent-start-'+str(count),('ctrl',))
 key('end','beta-sent-select-'+str(count),('ctrl','shift'))
 key('backspace','beta-sent-clear-'+str(count))
 for i,char in enumerate(format(handle,'x')):key(char,'beta-sent-digit-'+str(count)+'-'+str(i))
 key('f9','beta-sent-query-'+str(count))
 for attempt in range(20):
  state=read_probe('beta')
  if state['sent'][0]==count:break
  tick('beta-sent-wait-'+str(count)+'-'+str(attempt))
 expected=0x123456789abcdef0
 assert state['sent']==(count,success,0,1,expected if success else 0,expected),state
 assert state['text']==before,('sent diagnostic must restore EDIT text',state)
 if success:assert read_probe('alpha')['sent'][2]==1
 sent_checks.append({'state':state,'canonical_handle':handle,'expected_success':success,'physical_key_input':True})
 (out/'pair-sent.json').write_text(json.dumps(sent_checks,indent=2)+'\n')

def wait_marker(marker,label):
 for attempt in range(30):
  if marker in (out/'runtime/serial.log').read_text(errors='replace'):return
  tick(label+'-'+str(attempt))
 raise RuntimeError('missing '+marker)
try:
 cmd('qSupported:multiprocess+;qXfer:features:read+')
 roots=[ET.fromstring(xml('target.xml').replace('xi:include','include'))]
 for child in roots[0]:
  if child.tag.endswith('include'):roots.append(ET.fromstring(xml(child.attrib['href'])))
 regs={};index=0
 for root in roots:
  for r in root.iter('reg'):index=int(r.attrib.get('regnum',index));regs[r.attrib['name']]=index;index+=1
 def reg(name):return int.from_bytes(bytes.fromhex(cmd(f'p{regs[name]:x}')),'little')
 command=json.loads((out/'runtime/command.json').read_text());endpoint=command[command.index('-qmp')+1].split(',')[0][5:]
 q=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM);q.settimeout(10);q.connect(endpoint);stream=q.makefile('rwb',buffering=0);json.loads(stream.readline());qcall('qmp_capabilities')
 dll=(PROJECT/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll')
 report=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(dll)],text=True)
 match=re.search(r'Name: NtWaitForMultipleObjects\s+RVA: (0x[0-9A-Fa-f]+)',report);assert match
 address=0x200000000+int(match[1],16)
 app=Path(location['editor']).read_bytes();assert hashlib.sha256(app).hexdigest()==location['editor_sha256']
 pe=int.from_bytes(app[60:64],'little');entry=struct.unpack_from('<I',app,pe+40)[0]
 entry_offset=None
 for i in range(struct.unpack_from('<H',app,pe+6)[0]):
  sec=pe+24+struct.unpack_from('<H',app,pe+20)[0]+i*40;va,size,offset=struct.unpack_from('<III',app,sec+12)
  if va<=entry<va+size:entry_offset=offset+entry-va
 assert entry_offset is not None
 deadline=time.monotonic()+160
 while len(maps)<2:
  assert time.monotonic()<deadline,'two Windows waits not reached'
  assert cmd(f'Z1,{address:x},4')=='OK';armed=True
  s.settimeout(30)
  try:stop=cmd('c')
  except TimeoutError:
   s.sendall(b'\x03');stop=receive()
  s.settimeout(60);assert cmd(f'z1,{address:x},4')=='OK';armed=False
  if 'thread:' in stop:assert cmd('Hg'+stop.split('thread:',1)[1].split(';',1)[0])=='OK'
  if reg('pc')!=address:continue
  try:
   teb=reg('x18');peb=u64(teb+0x60);params=u64(peb+0x20);length=int.from_bytes(memory(params+112,2),'little');assert length<256
   line=memory(u64(params+120),length).decode('utf-16-le');identity=re.fullmatch(r'C:\\console\.exe (alpha|beta)',line)
   if identity:
    name=identity[1];base=u64(peb+0x10);probe=base+location['editor_probe_rva'];raw=memory(probe,472)
    if name not in maps and int.from_bytes(raw[468:472],'little'):
     assert memory(base+entry,32)==app[entry_offset:entry_offset+32]
     cpu=int(cmd('qC').rsplit('.',1)[1],16)-1;qcall('human-monitor-command',{'command-line':'cpu '+str(cpu)})
     maps[name]={'command_line':line,'process_id':u64(teb+0x40),'thread_id':u64(teb+0x48),'teb':teb,'peb':peb,'base':base,'probe':probe,'physical':physical(probe),'cpu':cpu,'entry_signature':app[entry_offset:entry_offset+32].hex()};live.add(name)
     (out/'pair-domains.json').write_text(json.dumps(maps,indent=2)+'\n')
  except (ValueError,AssertionError):raise
  assert cmd('s').startswith('T')
 assert maps['alpha']['probe']==maps['beta']['probe'] and maps['alpha']['physical']!=maps['beta']['physical']
 assert 0<maps['alpha']['process_id']<=0xffffffff and 0<maps['beta']['process_id']<=0xffffffff
 assert maps['alpha']['process_id']!=maps['beta']['process_id'], 'Windows processes must not alias the same PID'
 assert 0<maps['alpha']['thread_id']<=0xffffffff and 0<maps['beta']['thread_id']<=0xffffffff
 assert maps['alpha']['thread_id']!=maps['beta']['thread_id'], 'Windows threads must not alias the same TID'
 # Activate both once before requiring loss of foreground in the peer domain.
 for name in ('alpha','beta','alpha'):
  if name=='alpha' and len(actions)==0:
   # The unactivated peer may still hold its initial Windows-only selection.
   x,y=50,120
   input_event('input-send-event',{'events':[{'type':'abs','data':{'axis':'x','value':round(x*32767/1023)}},{'type':'abs','data':{'axis':'y','value':round(y*32767/767)}}]},'initial-alpha-position')
   for down in (True,False):input_event('input-send-event',{'events':[{'type':'btn','data':{'button':'left','down':down}}]},'initial-alpha-click')
  else:click(name)
 document('alpha','a');
 if desktop_proof:desktop('alpha')
 alpha=read_probe('alpha');assert read_probe('beta')['text']=='Wine on AROS'
 if identity_proof:
  click('beta');foreign_identity(alpha['focus'][3],1,maps['alpha']['process_id'],maps['alpha']['thread_id'])
 if sent_proof:foreign_sent(alpha['focus'][3],1,1)
 if clipboard_proof:
  click('alpha')
  key('home','alpha-copy-start',('ctrl',));key('end','alpha-copy-select',('ctrl','shift'));key('c','alpha-copy',('ctrl',))
  copied=read_probe('alpha');assert copied['clipboard'][0:2]==(1,1) and copied['clipboard_text']=='aWine on AROS' and copied['selection']==(0,13),copied
  click('beta');key('home','beta-paste-start',('ctrl',));key('end','beta-paste-select',('ctrl','shift'));key('v','beta-paste-from-alpha',('ctrl',))
  received=read_probe('beta')
  assert copied['clipboard_owner']==(0,copied['focus'][2]),copied
  (out/'pair-clipboard.json').write_text(json.dumps({'source':read_probe('alpha'),'destination':received,'expected':'aWine on AROS','physical_copy_paste':True},indent=2)+'\n')
  assert received['text']=='aWine on AROS',('cross-instance clipboard transfer failed',received)
 else:
  click('beta');assert read_probe('beta')['text']=='Wine on AROS'
 document('beta','b');assert read_probe('alpha')['text']==alpha['text']
 if desktop_proof:desktop('beta')
 if clipboard_proof:
  key('home','beta-copy-start',('ctrl',));key('end','beta-copy-select',('ctrl','shift'));key('c','beta-copy-ownership',('ctrl',))
  for attempt in range(20):
   source=read_probe('alpha');destination=read_probe('beta')
   if source['clipboard_owner'][0]==1 and destination['clipboard'][0]==1:break
   tick('beta-owner-transfer-wait-'+str(attempt))
  assert source['clipboard_owner'][0]==1,('old EDIT owner must receive WM_DESTROYCLIPBOARD',source)
  assert destination['clipboard_owner']==(0,destination['focus'][2]),destination
  assert destination['clipboard_text']=='bWine on AROS',destination
  (out/'pair-clipboard-owner.json').write_text(json.dumps({'old_owner':source,'new_owner':destination,'notification':'WM_DESTROYCLIPBOARD','physical_copy':True,'canonical_owner_is_edit':True},indent=2)+'\n')
  click('alpha');key('home','alpha-reverse-start',('ctrl',));key('end','alpha-reverse-select',('ctrl','shift'));key('v','alpha-reverse-paste',('ctrl',))
  reverse=read_probe('alpha')
  assert reverse['text']=='bWine on AROS' and reverse['clipboard_text']=='bWine on AROS',reverse
  assert reverse['clipboard'][4]==1 and reverse['clipboard_owner']==(1,destination['focus'][2]),reverse
  (out/'pair-clipboard-reverse.json').write_text(json.dumps({'former_owner':reverse,'expected':'bWine on AROS','actual_owner':destination['focus'][2],'physical_paste':True,'cache_refreshed_after_owner_notification':True},indent=2)+'\n')
  key('home','alpha-restore-home',('ctrl',));key('delete','alpha-restore-remove');key('a','alpha-restore-text')
  assert read_probe('alpha')['text']=='aWine on AROS'
  click('beta')
 beta=read_probe('beta')
 assert alpha['focus'][2] and alpha['focus'][3] and beta['focus'][2] and beta['focus'][3]
 assert alpha['focus'][2]!=beta['focus'][2] and alpha['focus'][3]!=beta['focus'][3], 'Windows USER handles must be canonical across processes'
 canonical_windows={'alpha':{'edit':alpha['focus'][2],'main':alpha['focus'][3]},'beta':{'edit':beta['focus'][2],'main':beta['focus'][3]}}

 qcall('screendump',{'filename':str((out/'pair-both.png').resolve()),'format':'png'})
 click('alpha');assert read_probe('alpha')['text']=='aWine on AROS'
 assert read_probe('beta')['text']=='bWine on AROS'
 # Retire the mapping before close: do not read freed pages during observation.
 live.remove('alpha');key('f4','alpha-close',('alt',));wait_marker('[WGUISESSION] PASS name=alpha','alpha-exit')
 assert '[WGUISESSION] PASS name=beta' not in (out/'runtime/serial.log').read_text(errors='replace')
 click('beta');assert read_probe('beta')['text']=='bWine on AROS'
 if identity_proof:foreign_identity(alpha['focus'][3],2,0,0)
 if sent_proof:foreign_sent(alpha['focus'][3],2,0)
 key('home','beta-survivor-home');key('delete','beta-survivor-remove');key('c','beta-survivor-edit');assert read_probe('beta')['text']=='cWine on AROS'
 save_reload('beta',2,'cWine on AROS');survivor=read_probe('beta')
 qcall('screendump',{'filename':str((out/'pair-survivor.png').resolve()),'format':'png'})
 live.remove('beta');key('f4','beta-close',('alt',));wait_marker('[WGUIPAIR] PASS launched=2 joined=2','pair-exit')
 (out/'pair-proof.json').write_text(json.dumps({'result':'ACTUAL_TWO_WINDOWS_EDITORS_AND_SURVIVOR','domains':maps,'canonical_windows':canonical_windows,'foreign_identity':foreign_checks,'synchronous_messages':sent_checks,'alpha_saved':alpha,'beta_after_peer_exit':survivor,'physical_input':True,'separate_documents':True,'retired_mappings_not_read':True},indent=2)+'\n')
 print('ACTUAL_TWO_WINDOWS_EDITORS_AND_SURVIVOR',flush=True)
except Exception:
 try:(out/'pair-failure.json').write_text(json.dumps({'maps':maps,'live':sorted(live),'registers':qcall('human-monitor-command',{'command-line':'info registers'})},indent=2)+'\n')
 except Exception:pass
 raise
finally:
 try:
  if armed:cmd(f'z1,{address:x},4')
  cmd('D')
 except Exception:pass
 s.close()
 if q:q.close()
