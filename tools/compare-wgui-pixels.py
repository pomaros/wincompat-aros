# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
import struct,zlib,json,argparse,hashlib,re

from pathlib import Path
parser=argparse.ArgumentParser(description='Compare a captured opaque Wine GDI surface with a QEMU display rectangle; not interactive GUI acceptance.')
parser.add_argument('--capture',type=Path,required=True);parser.add_argument('--out',type=Path,required=True)
parser.add_argument('--window-rect',type=int,nargs=4,required=True,metavar=('X','Y','WIDTH','HEIGHT'))
parser.add_argument('--exposure-reference',type=Path,help='desktop screenshot before growth for uncovered-area verification')
parser.add_argument('--exposure-rect',type=int,nargs=4,metavar=('X','Y','WIDTH','HEIGHT'))
parser.add_argument('--reference-capture',type=Path,help='compare a visible text patch with a qualified typed editor source')
parser.add_argument('--text-rect',type=int,nargs=4,default=[16,36,200,20],metavar=('X','Y','WIDTH','HEIGHT'))
parser.add_argument('--snapshot',help='named resize snapshot within the same terminal debugger capture')
args=parser.parse_args();p=args.capture.resolve();out=args.out.resolve()
if out.exists():parser.error('fresh output required')
x0,y0,view_w,view_h=args.window_rect
if min(x0,y0)<0 or min(view_w,view_h)<=0:parser.error('positive in-screen rectangle required')
if bool(args.exposure_reference)!=bool(args.exposure_rect):parser.error('exposure reference and rectangle must be supplied together')
if args.snapshot and not re.fullmatch(r'[A-Za-z0-9_-]+',args.snapshot):parser.error('invalid snapshot name')
prefix=args.snapshot+'-' if args.snapshot else ''
surfaces=p/(prefix+'surface-flushes.json');screen=p/(prefix+'editor-screen.png')
receipt=json.loads((p/'result.json').read_text())
if receipt.get('debugger_exit')!=0:parser.error('successful independent capture required')
out.mkdir(parents=True)
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
inputs={str(path):sha(path) for path in [p/'result.json',surfaces,screen,Path(__file__).resolve()]}

def write_png(path,w,h,rgb):
 def chunk(k,v):return struct.pack('>I',len(v))+k+v+struct.pack('>I',zlib.crc32(k+v))
 raw=b''.join(b'\0'+rgb[y*w*3:(y+1)*w*3] for y in range(h))
 path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>2I5B',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
def read_png(path):
 b=path.read_bytes();assert b[:8]==b'\x89PNG\r\n\x1a\n';pos=8;data=b''
 while pos<len(b):
  size=struct.unpack_from('>I',b,pos)[0];k=b[pos+4:pos+8];v=b[pos+8:pos+8+size];pos+=size+12
  assert zlib.crc32(k+v)==struct.unpack_from('>I',b,pos-4)[0], 'PNG CRC mismatch'
  if k==b'IHDR':w,h,depth,color,_,_,interlace=struct.unpack('>2I5B',v);assert 0<w<=4096 and 0<h<=4096 and depth==8 and color in (2,6) and not interlace
  if k==b'IDAT':data+=v
 bpp=3 if color==2 else 4;stride=w*bpp;expected=h*(stride+1);decoder=zlib.decompressobj();raw=decoder.decompress(data,expected+1);assert len(raw)==expected and decoder.eof and not decoder.unused_data; prev=bytes(stride);rgb=bytearray();at=0
 for _ in range(h):
  mode=raw[at];row=bytearray(raw[at+1:at+1+stride]);at+=stride+1
  for x in range(stride):
   a=row[x-bpp] if x>=bpp else 0;c=prev[x-bpp] if x>=bpp else 0;up=prev[x]
   if mode==0:n=0
   elif mode==1:n=a
   elif mode==2:n=up
   elif mode==3:n=(a+up)//2
   else:
    assert mode==4;t=a+up-c;ds=[abs(t-a),abs(t-up),abs(t-c)];n=[a,up,c][ds.index(min(ds))]
   row[x]=(row[x]+n)&255
  if bpp==3:rgb.extend(row)
  else:
   for x in range(w):rgb.extend(row[x*4:x*4+3])
  prev=row
 return w,h,bytes(rgb)
a=json.loads(surfaces.read_text())
for e in a:
 if 'pixels' not in e:continue
 source=(p/e['pixels']).resolve();assert source.parent==p;inputs[str(source)]=sha(source);bits=source.read_bytes();assert len(bits)==e['width']*e['height']*4; rgb=b''.join(bytes((bits[i+2],bits[i+1],bits[i])) for i in range(0,len(bits),4));e['rgb']=rgb
 write_png(out/(e['pixels']+'.png'),e['width'],e['height'],rgb)
 assert struct.unpack('<4i',bytes.fromhex(e['rect']))==(0,0,e['width'],e['height'])
w,h,dst=read_png(screen);src=a[-1]['rgb'];sw=a[-1]['width'];mismatch=0
assert x0+view_w<=w and y0+view_h<=h and view_w<=sw and view_h<=a[-1]['height']
for y in range(view_h):
 for x in range(view_w):
  i=(y*sw+x)*3;j=((y+y0)*w+x+x0)*3;mismatch+=src[i:i+3]!=dst[j:j+3]
text_check=None;text_failed=False
if args.reference_capture:
 reference=args.reference_capture.resolve();ref_result=reference/'result.json';ref_layout=reference/'surface-flushes.json'
 ref_key=reference/'native-keyboard-proof.json';current_key=p/'native-keyboard-proof.json'
 assert json.loads(ref_result.read_text()).get('debugger_exit')==0
 logical=json.loads(ref_key.read_text());current=json.loads(current_key.read_text())
 assert logical['result']==current['result']=='REAL_NATIVE_KEY_REACHED_EDIT' and logical['text']==current['text']=='aWine on AROS'
 ref=json.loads(ref_layout.read_text())[-1];ref_pixels=(reference/ref['pixels']).resolve();assert ref_pixels.parent==reference
 raw=ref_pixels.read_bytes();rw,rh=ref['width'],ref['height'];assert len(raw)==rw*rh*4
 rr=b''.join(bytes((raw[i+2],raw[i+1],raw[i])) for i in range(0,len(raw),4))
 tx,ty,tw,th=args.text_rect;assert min(tx,ty)>=0 and min(tw,th)>0 and tx+tw<=min(view_w,rw) and ty+th<=min(view_h,rh)
 expected=b''.join(rr[((ty+y)*rw+tx)*3:((ty+y)*rw+tx+tw)*3] for y in range(th))
 actual=b''.join(src[((ty+y)*sw+tx)*3:((ty+y)*sw+tx+tw)*3] for y in range(th))
 ink=sum(max(expected[i:i+3])<96 for i in range(0,len(expected),3));assert ink>50,'reference patch has no proven text ink'
 different=sum(expected[i:i+3]!=actual[i:i+3] for i in range(0,len(expected),3))
 text_check={'text':logical['text'],'rect':[tx,ty,tw,th],'pixels':tw*th,'dark_reference_pixels':ink,'mismatched':different,'reference':str(reference)}
 for f in [ref_result,ref_layout,ref_key,current_key,ref_pixels]:inputs[str(f)]=sha(f)
 if different:text_failed=True
exposure_check=None;exposure_failed=False
if args.exposure_reference:
 reference_screen=args.exposure_reference.resolve();ew,eh,background=read_png(reference_screen);assert (ew,eh)==(w,h)
 ex,ey,exw,exh=args.exposure_rect;assert min(ex,ey)>=0 and min(exw,exh)>0 and ex+exw<=w and ey+exh<=h
 different=sum(dst[((ey+yy)*w+ex+xx)*3:((ey+yy)*w+ex+xx)*3+3]!=background[((ey+yy)*w+ex+xx)*3:((ey+yy)*w+ex+xx)*3+3] for yy in range(exh) for xx in range(exw))
 exposure_check={'reference':str(reference_screen),'rect':[ex,ey,exw,exh],'pixels':exw*exh,'mismatched':different};exposure_failed=bool(different)
 inputs[str(reference_screen)]=sha(reference_screen)
r={'result':'MATCH' if not (mismatch or text_failed or exposure_failed) else 'DIFFERENCE','mismatched':mismatch,'pixels':view_w*view_h,'source':a[-1]['pixels'],'destination':screen.name,'destination_rect':[x0,y0,x0+view_w,y0+view_h],'inputs':inputs,'scope':'Snapshot pixel equality only; input, lifecycle, resize and exposure acceptance are separate','text_reference':text_check,'exposure_reference':exposure_check};assert all(sha(Path(path))==value for path,value in inputs.items());(out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps({'result':r['result'],'mismatched':mismatch,'pixels':view_w*view_h}))

raise SystemExit(bool(mismatch or text_failed or exposure_failed))
