# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
import socket,sys,json,os,xml.etree.ElementTree as ET
from pathlib import Path
if not __debug__: raise SystemExit('Python assertions are required')
code_address=int(os.environ.get('AROS_RESTRICTED_CODE_ADDRESS','0x100000000'),0)
assert 0<code_address<(1<<48) and not code_address&4095
code_key=hex(code_address)
# Preserve the original W-ISO inspector for its earlier fixed layout.
extended_layout=code_address==0x400000000
private_pages=[0x2000001000,0x2000003000]+([0x2000005000,0x2000007000] if extended_layout else [])
guard_pages=[0x100002000,0x100004000]+([0x100006000,0x100008000] if extended_layout else [])
s=socket.create_connection(('127.0.0.1',int(sys.argv[1])),timeout=50)
out=Path(sys.argv[2]);records=[]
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
 b=v.encode();s.sendall(b'$'+b+b'#'+f'{sum(b)%256:02x}'.encode());return recv()
def xml(name):
 result='';offset=0
 while True:
  data=cmd(f'qXfer:features:read:{name}:{offset:x},1000')
  assert data[:1] in ('m','l'),data
  result+=data[1:];offset+=len(data)-1
  if data[0]=='l':return result
try:
 print(cmd('qSupported:multiprocess+;qXfer:features:read+'),flush=True)
 target=xml('target.xml');(out/'gdb-target.xml').write_text(target)
 roots=[ET.fromstring(target.replace('xi:include','include'))]
 for child in roots[0]:
  if child.tag.endswith('include'):
   name=child.attrib['href'];data=xml(name);(out/name).write_text(data);roots.append(ET.fromstring(data))
 regs={};index=0
 for root in roots:
  for reg in root.iter('reg'):
   index=int(reg.attrib.get('regnum',index));regs[reg.attrib['name']]=index;index+=1
 (out/'gdb-register-map.json').write_text(json.dumps(regs,indent=2))
 assert 'TTBR0_EL1' in regs and 'TCR_EL1' in regs, list(regs)
 def reg(name):return int.from_bytes(bytes.fromhex(cmd(f'p{regs[name]:x}')),'little')
 assert cmd(f'Z1,{code_address:x},4')=='OK'
 for iteration in range(3):
  try: stop=cmd('c')
  except TimeoutError:
   # Preserve all CPUs before the outer harness terminates the exploratory run.
   capture={'reason':'entry breakpoint timeout','cpus':[]}
   try:
    s.settimeout(5);s.sendall(b'\x03');capture['stop']=recv()
    page=cmd('qfThreadInfo');threads=[]
    while page.startswith('m'):
     threads.extend(page[1:].split(','));page=cmd('qsThreadInfo')
    assert page=='l',page
    for thread in threads:
     assert cmd('Hg'+thread)=='OK'
     capture['cpus'].append({'thread':thread,'registers':{
      name:reg(name) for name in ['pc','sp','x29','x30','TTBR0_EL1','TCR_EL1','cpsr']}})
     (out/'layout-interruption.json').write_text(json.dumps(capture,indent=2)+'\n')
   except Exception as error:capture['capture_error']=str(error)
   (out/'layout-interruption.json').write_text(json.dumps(capture,indent=2)+'\n')
   raise
  r={name:reg(name) for name in ['x0','pc','TTBR0_EL1','TCR_EL1','cpsr']}
  assert r['pc']==code_address,r
  assert cmd('Qqemu.PhyMemMode:1')=='OK'
  def read(address,size):return bytes.fromhex(cmd(f'm{address:x},{size:x}'))
  def walk(va):
   bits=64-(r['TCR_EL1']&63);level=4-(bits-12+8)//9;table=r['TTBR0_EL1']&0x0000fffffffff000;path=[]
   for lev in range(level,4):
    shift=12+9*(3-lev);pa=table+((va>>shift)&511)*8;entry=int.from_bytes(read(pa,8),'little');path.append({'level':lev,'entry_pa':pa,'entry':entry})
    if not entry&1:return {'valid':False,'path':path}
    if lev==3 or not entry&2:return {'valid':True,'physical':(entry&0x0000fffffffff000&~((1<<shift)-1))+(va&((1<<shift)-1)),'user':bool(entry&64),'readonly':bool(entry&128),'uxn':bool(entry&(1<<54)),'path':path}
    table=entry&0x0000fffffffff000
   raise RuntimeError('walk')
  pages={hex(va):walk(va) for va in [code_address,*private_pages,*guard_pages,0x40080000]}
  data=pages['0x2000001000'];r['data_value']=int.from_bytes(read(data['physical'],8),'little');r['pages']=pages;records.append(r)
  (out/'layout-capture.json').write_text(json.dumps(records,indent=2)+'\n')
  assert cmd('Qqemu.PhyMemMode:0')=='OK'
  assert cmd(f'z1,{code_address:x},4')=='OK'
  cmd('s');assert cmd(f'Z1,{code_address:x},4')=='OK'
 clients={r['x0']:r for r in records if r['x0'] in (4096,8192)}
 assert set(clients)=={4096,8192}
 for seed,r in clients.items():
  assert r['cpsr']&15==0 and ((r['TCR_EL1']>>14)&3)==0
  assert r['data_value']==seed
  pages=r['pages'];code=pages[code_key]
  assert code['valid'] and code['user'] and code['readonly'] and not code['uxn']
  for va in map(hex,private_pages):
   p=pages[va];assert p['valid'] and p['user'] and not p['readonly'] and p['uxn']
  for va in map(hex,guard_pages):
   assert not pages[va]['valid']
  assert pages['0x40080000']['valid'] and not pages['0x40080000']['user']
 assert clients[4096]['TTBR0_EL1']!=clients[8192]['TTBR0_EL1']
 for va in [code_key,*map(hex,private_pages)]:
  assert clients[4096]['pages'][va]['physical']!=clients[8192]['pages'][va]['physical']
 (out/'layout-verdict.json').write_text(json.dumps({'result':'PASS_LAYOUT_ONLY','code_address':code_address,'extended_layout':extended_layout,'clients':sorted(clients),'scope':'Independent stopped EL0 entry and physical table walk; not a completed runtime workload'},indent=2)+'\n')
 print('PASS_LAYOUT_ONLY',flush=True)
finally:s.close()
