#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Capture the QEMU framebuffer during a real Vulkan/D3D12 present."""
import argparse,json,re,socket,time,hashlib
from pathlib import Path
from png_image import read_png
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--run',type=Path,required=True);p.add_argument('--timeout',type=int,default=1000);a=p.parse_args();start=time.monotonic();result={'result':'FAIL','scope':__doc__};attempts=0

def qcall(path,command,arguments=None):
 with socket.socket(socket.AF_UNIX,socket.SOCK_STREAM) as s:
  s.settimeout(8);s.connect(path);f=s.makefile('rwb',buffering=0);json.loads(f.readline())
  def send(name,args=None):
   f.write((json.dumps({'execute':name,**({'arguments':args} if args else {})})+'\n').encode())
   while True:
    v=json.loads(f.readline())
    if 'error' in v:raise RuntimeError(v['error'])
    if 'return' in v:return v['return']
  send('qmp_capabilities');return send(command,arguments)

try:
 while time.monotonic()-start<a.timeout:
  runtime=a.run/'runtime';log=runtime/'serial.log';cmd=runtime/'command.json'
  text=log.read_text(errors='replace') if log.exists() else ''
  if '[WGFXWINDOW] source=vulkan' not in text or not cmd.exists():
   if (a.run/'result.json').exists():raise RuntimeError('run ended before a present was captured')
   time.sleep(.1);continue
  argv=json.loads(cmd.read_text());argv=argv if isinstance(argv,list) else argv['command'];endpoint=argv[argv.index('-qmp')+1].split(',',1)[0].removeprefix('unix:')
  windows=re.findall(r'\[WGUIWINDOW\] native-open hwnd=([0-9a-f]+) rect=(-?\d+),(-?\d+),(\d+),(\d+)',text)
  candidates=[(int(x),int(y)) for _,x,y,w,h in windows if int(w)==64 and int(h)==64]
  if not candidates:raise RuntimeError('no 64x64 native window geometry in the actual log')
  attempts+=1;shot=(a.run/('triangle-frame-'+str(attempts)+'.png')).resolve()
  qcall(endpoint,'screendump',{'filename':str(shot),'format':'png'})
  width,height,rgb=read_png(shot)
  checks=[]
  for left,top in candidates:
   if not (0<=left and 0<=top and left+64<=width and top+64<=height):continue
   delta=0
   for y in range(64):
    for x in range(64):
     offset=((top+y)*width+left+x)*3;expected=b'\xff\x00\x00' if x>=8 and y>=8 and x+y<=63 else b'\x00\x00\xff'
     if rgb[offset:offset+3]!=expected:delta+=1
   checks.append({'rect':[left,top,left+64,top+64],'pixels':4096,'mismatches':delta})
  if any(c['mismatches']==0 for c in checks):
   result.update(result='FRAMEBUFFER_TRIANGLE_MATCH',image=str(shot),image_sha256=hashlib.sha256(shot.read_bytes()).hexdigest(),checks=checks,attempts=attempts);break
  if attempts>=30:raise RuntimeError('framebuffer did not match the real triangle after 30 captures')
  time.sleep(.05)
 else:raise TimeoutError('no framebuffer triangle before deadline')
except Exception as error:result['error']=repr(error)
a.run.mkdir(parents=True,exist_ok=True);(a.run/'triangle-capture.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result));raise SystemExit(result['result']!='FRAMEBUFFER_TRIANGLE_MATCH')
