#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Check real main-window text and dialogue button ink in a completed GUI pair."""
import argparse,hashlib,json
from pathlib import Path
from png_image import read_png
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--capture',type=Path,required=True)
p.add_argument('--reference',type=Path,required=True)
p.add_argument('--out',type=Path,required=True)
a=p.parse_args();capture=a.capture.resolve();reference=a.reference.resolve();out=a.out.resolve();out.mkdir(exist_ok=False)
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
inputs={};cache={};checks=[];result={'result':'FAIL','scope':__doc__}
def load(path):
 path=path.resolve();inputs[str(path)]=sha(path)
 if path not in cache:cache[path]=read_png(path)
 return cache[path]
def crop(path,rect):
 w,h,rgb=load(path);x0,y0,x1,y1=rect
 assert 0<=x0<x1<=w and 0<=y0<y1<=h,(path,rect,w,h)
 return b''.join(rgb[(y*w+x0)*3:(y*w+x1)*3] for y in range(y0,y1))
def dark(rgb):return sum(max(rgb[i:i+3])<96 for i in range(0,len(rgb),3))
def record(path):
 inputs[str(path)]=sha(path);return json.loads(path.read_text())
try:
 receipt=record(capture/'result.json');assert receipt['result']=='PASS_COHERENT_AROS' and receipt['debugger_exit']==0
 actions=record(capture/'pair-actions.json')
 for name,(x,y) in [('alpha',(20,60)),('beta',(520,200))]:
  expected=crop(reference,(x+16,y+36,x+216,y+56));assert dark(expected)>=200
  proof=record(capture/(name+'-desktop-proof.json'));assert len(proof['resize'])==3
  samples=[(capture/(name+'-dialogue-before.png'),x,y)]
  for entry in proof['resize']:
   rect=entry['state']['resize_rect'];samples.append((Path(entry['image']),rect[0],rect[1]))
  for image,x,y in samples:
   actual=crop(image,(x+16,y+36,x+216,y+56));delta=[]
   for i in range(0,len(expected),3):
    if actual[i:i+3]!=expected[i:i+3]:delta.append((i//3%200,i//3//200,actual[i:i+3]==bytes(255-v for v in expected[i:i+3])))
   # Wine's blinking caret inverts one complete 1x14 pixel column. Nothing
   # else may differ from the matching alpha/beta accepted text reference.
   caret=bool(delta) and len(delta)==14 and len({v[0] for v in delta})==1 and all(v[2] for v in delta) and sorted(v[1] for v in delta)==list(range(min(v[1] for v in delta),min(v[1] for v in delta)+14))
   checks.append({'kind':'main_text','image':str(image),'pixels':len(actual)//3,'mismatched':0 if caret else len(delta),'caret_inversion_pixels':len(delta) if caret else 0,'reference_dark_pixels':dark(expected)})
  opened=next(item['states'][name] for item in actions if item['label']==name+'-dialogue-open-park-pointer')
  left,top,right,bottom=opened['button_rect'];cx,cy=(left+right)//2,(top+bottom)//2
  # A central patch excludes the 3D border and focus outline of the button.
  rect=(max(left+6,cx-30),max(top+6,cy-7),min(right-6,cx+30),min(bottom-6,cy+7))
  image=capture/(name+'-dialogue-open.png');ink=dark(crop(image,rect))
  checks.append({'kind':'dialogue_button_text','image':str(image),'rect':rect,'dark_pixels':ink,'minimum':40})
 result.update(result='MATCH' if all(c.get('mismatched',0)==0 and c.get('dark_pixels',40)>=40 for c in checks) else 'DIFFERENCE',checks=checks,limits='Matched alpha/beta text equality (excluding only a verified inverted 1x14 caret) and button ink supplement actual control/message/geometry/uncover checks; not general rendering qualification')
except Exception as e:result['error']=repr(e)
inputs[str(Path(__file__).resolve())]=sha(Path(__file__).resolve());inputs[str(Path(__file__).with_name('png_image.py').resolve())]=sha(Path(__file__).with_name('png_image.py'))
assert all(sha(Path(path))==digest for path,digest in inputs.items())
result['inputs']=inputs;(out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(result['result']);raise SystemExit(result['result']!='MATCH')
