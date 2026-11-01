# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Diagnostic-only stage-two reservation delta; preserve every component payload."""
import hashlib,json,runpy,struct,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
BUNDLE=ROOT.parent/'pomaros-native/tools/arosbundle'
SCHEMA=ROOT.parent/'pomaros-native/boot/abi/bundle.json'
GENERATION=ROOT.parent/'pomaros-vm/tools/boot_generation.py'
def inputs():return [Path(__file__).resolve(),BUNDLE,SCHEMA,GENERATION]
def prepare(image,out,mib):
 out.mkdir(parents=True,exist_ok=False);commands=[]
 def run(argv):
  argv=list(map(str,argv));p=subprocess.run(argv,capture_output=True,text=True,timeout=60);commands.append({'argv':argv,'exit':p.returncode})
  if p.returncode:raise RuntimeError('loader budget command failed: '+p.stderr)
 run(['mcopy','-i',image,'-o','::/AROS/GEN0.BND',out/'before.BND'])
 code=runpy.run_path(str(BUNDLE));data=(out/'before.BND').read_bytes();before=code['verify_bundle'](data)
 selected=[i for i,item in enumerate(before) if item['type']==1];assert len(selected)==1
 index=selected[0];fields=code['HEADER'].unpack_from(data);offset=fields[7]+index*fields[6]+16
 changed=bytearray(data);struct.pack_into('<Q',changed,offset,mib*1024*1024)
 changed[64:96]=code['bundle_digest'](changed);after=code['verify_bundle'](changed)
 for i,(old,new) in enumerate(zip(before,after)):
  expected=dict(old)
  if i==index:expected['memory_size']=mib*1024*1024
  assert expected==new,'unexpected component mutation'
 assert all(a==b or offset<=i<offset+8 or 64<=i<96 for i,(a,b) in enumerate(zip(data,changed)))
 bundle=out/'budget.BND';bundle.write_bytes(changed)
 run([sys.executable,GENERATION,'create','--bundle',bundle,'--sequence','1','--slot','0','--state','accepted','--output',out/'BOOT0.ID'])
 run(['mcopy','-i',image,'-o',bundle,'::/AROS/GEN0.BND'])
 run(['mcopy','-i',image,'-o',out/'BOOT0.ID','::/AROS/BOOT0.ID'])
 result={'scope':__doc__,'previous_bytes':before[index]['memory_size'],'selected_bytes':after[index]['memory_size'],'payloads_unchanged':True,'before_sha256':hashlib.sha256(data).hexdigest(),'after_sha256':hashlib.sha256(changed).hexdigest(),'commands':commands}
 (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');return result
