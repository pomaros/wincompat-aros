#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exercise the actual process_vm handler with modeled process memories."""
import argparse,hashlib,json,subprocess
from pathlib import Path
here=Path(__file__).resolve().parent;root=here.parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--out',required=True,type=Path);a=p.parse_args();out=a.out.resolve();out.mkdir(exist_ok=False,parents=True)
s=(root/'src/linux/host.c').read_text();body='static long sys_process_vm'+s.split('static long sys_process_vm',1)[1].split('static struct mm *mm_create',1)[0]
mutations=[('reverse-direction','write ? la : ra','write ? ra : la'),('ignore-flags','if (a[5])','if (0)'),('ignore-target','proc_find((int)a[0])','proc_find(c->p->pid)'),('lose-partial','return done ? (long)done : -14;','return -14;'),('accept-overflow','if (len > INT64_MAX - totals[side])','if (0)'),('accept-zombie','target->zombie','0'),('ignore-thread-id','if (!target) {','if (0) {')]
rows=[]
for name,code in [('actual',body)]+[(n,body.replace(old,new)) for n,old,new in mutations]:
 d=out/name;d.mkdir();(d/'actual.inc').write_text(code)
 r=subprocess.run(['clang','-Wall','-Wextra','-Werror','-Wno-unused-but-set-variable','-g','-fsanitize=address,undefined','-I'+str(d),str(here/'test.c'),'-o',str(d/'test')],capture_output=True,text=True);(d/'build.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stderr
 r=subprocess.run([str(d/'test')],capture_output=True,text=True,timeout=10);(d/'output.txt').write_text(r.stdout+r.stderr);rows.append({'case':name,'exit':r.returncode});assert (r.returncode==0)==(name=='actual'),rows
(out/'result.json').write_text(json.dumps({'result':'HOST_PASS','scope':'actual handler with modeled memories; not Native process access','source_sha256':hashlib.sha256(s.encode()).hexdigest(),'cases':rows},indent=2)+'\n');print('HOST_PASS actual + seven rejected semantic controls')
