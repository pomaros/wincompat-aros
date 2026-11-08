#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
import argparse,hashlib,json,subprocess
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
here=Path(__file__).resolve().parent;root=here.parents[2];source=(root/'src/linux/mem.c').read_text();body='int mm_fault'+source.split('int mm_fault',1)[1]
allowed='return write ? !!(s & 2) : !!(s & 5);'
variants=[('actual',body),('reference',body.replace(allowed,'return 0;')),('ignore-protection',body.replace(allowed,'return 1;')),('replace-backing',body.replace(allowed,'return commit_page(mm,r,a,3);'))]
rows=[]
for name,code in variants:
 d=out/name;d.mkdir();(d/'actual.inc').write_text(code)
 c=['clang','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(d),str(here/'test.c'),'-o',str(d/'test')];r=subprocess.run(c,capture_output=True,text=True);(d/'build.txt').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stderr
 r=subprocess.run([str(d/'test')],capture_output=True,text=True,timeout=10);(d/'output.txt').write_text(r.stdout+r.stderr);rows.append({'case':name,'exit':r.returncode});assert (r.returncode==0)==(name=='actual'),rows
(out/'result.json').write_text(json.dumps({'verdict':'HOST_PASS','scope':'actual controller handler with modeled backing; kernel generation admission and Native execution separate','source_sha256':hashlib.sha256(source.encode()).hexdigest(),'cases':rows},indent=2)+'\n');print('HOST_PASS; reference, weakened permissions and destructive retry rejected')
