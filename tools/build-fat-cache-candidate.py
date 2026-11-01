#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Link one isolated generic FAT delta; prove baseline executable sections/relocations equal first."""
import argparse,hashlib,json,struct,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for name in ['sdk-build','core','baseline-source','cross','out']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
build=a.sdk_build.resolve();core=a.core.resolve();base=a.baseline_source.resolve();cross=a.cross.resolve();sdk=build/'bin/apple-aarch64/AROS/Developer';objects=build/'bin/apple-aarch64/gen/rom/filesys/fat/fat';tools=build/'bin/darwin-aarch64/tools'
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
assert not subprocess.check_output(['git','status','--porcelain'],cwd=core)
commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=core,text=True).strip()
# Retained objects must use unchanged production headers/sources except ops.c.
for path in (base/'rom/filesys/fat').iterdir():
 if path.suffix in ('.h','.c') and path.name!='ops.c':assert sha(path)==sha(core/'rom/filesys/fat'/path.name),path
commands=[]
def run(command,label):
 r=subprocess.run(command,capture_output=True,text=True,timeout=60);commands.append(command);(out/(label+'.log')).write_text(r.stdout+r.stderr);assert not r.returncode,r.stderr
common=[str(cross),'--target=aarch64-unknown-aros','-O2','-fno-strict-aliasing','-fno-asynchronous-unwind-tables','-fno-common','-Wno-pointer-sign','-mcmodel=large','-fno-pic','-fno-pie','-D__NOLIBBASE__','-isystem',str(sdk/'include/aros/stdc'),'-isystem',str(sdk/'include')]
for label,source in [('baseline',base),('fixed',core)]:
 run(common+['-I'+str(source/'rom/filesys/fat'),'-c',str(source/'rom/filesys/fat/ops.c'),'-o',str(out/('ops-'+label+'.o'))],label+'-compile')
inputs={};names='fat_start cache direntry date disk fat file lock main names notify ops packet support timer validate volume fat_end'.split()
for label in ['baseline','fixed']:
 selected=[out/('ops-'+label+'.o') if n=='ops' else objects/(n+'.o') for n in names]
 for path in selected:inputs[str(path)]=sha(path)
 run([str(cross),'--target=aarch64-unknown-aros','-mcmodel=large','-nostartfiles','-static','-B'+str(tools),'-L'+str(sdk/'lib'),*[str(x) for x in selected],'-o',str(out/('fat-handler-'+label)),'-lfatbpb'],label+'-link')
def semantic(path):
 data=path.read_bytes();assert data[:4]==b'\x7fELF' and data[4:6]==b'\x02\x01';assert struct.unpack_from('<HH',data,16)==(1,183)
 offset=struct.unpack_from('<Q',data,40)[0];size,count,strings=struct.unpack_from('<HHH',data,58)
 sections=[struct.unpack_from('<IIQQQQIIQQ',data,offset+i*size) for i in range(count)];names=sections[strings];names=data[names[4]:names[4]+names[5]];sn=[names[x[0]:].split(b'\0')[0].decode() for x in sections]
 allocated={sn[i]:(x[1],x[2],x[5],x[8],hashlib.sha256(bytes(x[5]) if x[1]==8 else data[x[4]:x[4]+x[5]]).hexdigest()) for i,x in enumerate(sections) if x[2]&2};relocations=[]
 for section in sections:
  if section[1]!=4:continue
  symbols=sections[section[6]]
  for pos in range(section[4],section[4]+section[5],24):
   at,info,addend=struct.unpack_from('<QQq',data,pos);name,flags,other,index,value,n=struct.unpack_from('<IBBHQQ',data,symbols[4]+(info>>32)*24)
   relocations.append((sn[section[7]],at,info&0xffffffff,sn[index] if index<len(sn) else str(index),value+addend))
 return allocated,sorted(relocations)
reference=build/'bin/apple-aarch64/AROS/L/fat-handler';before=sha(reference);x=semantic(reference);y=semantic(out/'fat-handler-baseline');assert x==y,'baseline executable sections/relocations differ'
assert sha(reference)==before
result={'result':'AROS_COMPONENT_LINKED_NOT_EXECUTED','core_candidate':commit,'baseline_equivalence':True,'relocations_checked':len(x[1]),'reference_sha256':before,'baseline_sha256':sha(out/'fat-handler-baseline'),'fixed_sha256':sha(out/'fat-handler-fixed'),'source_sha256':sha(core/'rom/filesys/fat/ops.c'),'tool_sha256':sha(Path(__file__).resolve()),'cross_sha256':sha(cross),'commands':commands,'object_inputs':inputs,'scope':'Isolated FAT link using retained unchanged objects/headers and a rebuilt ops.c. No SDK/image mutation, full-cohort or Native execution claim.'}
(out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(result['result'],result['fixed_sha256'])
