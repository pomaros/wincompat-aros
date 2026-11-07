#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Check the production Native directory snapshot with modeled DOS responses."""
import argparse, hashlib, json, subprocess
from pathlib import Path
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[2]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--out',required=True,type=Path);a=p.parse_args();out=a.out.resolve()
 if out.exists() or ROOT==out or ROOT in out.parents:p.error('use a fresh output outside source')
 out.mkdir(parents=True);s=(ROOT/'src/linux/fs.c').read_text();body='static long disk_dir_snapshot'+s.split('static long disk_dir_snapshot',1)[1].split('static long dir_snapshot',1)[0]
 mutations=[('lose-final-batch','struct ExAllData *entry = buffer;','if (!more) break; struct ExAllData *entry = buffer;'),('ignore-io-error','if (error != ERROR_NO_MORE_ENTRIES)','if (0)'),('directory-as-file','entry->ed_Type > 0 ? 4 : 8','8'),('link-as-file','type = 10;','type = 8;'),('leak-lock','UnLock(lock);','(void)lock;'),('leak-control','if (control) FreeDosObject(DOS_EXALLCONTROL, control);','(void)control;'),('leak-enumeration','if (more) ExAllEnd(lock, buffer, BYTES, ED_TYPE, control);','(void)more;')]
 variants=[('actual',body)]
 for name,old,new in mutations:
  assert old in body,name
  variants.append((name,body.replace(old,new)))
 rows=[]
 for name,code in variants:
  d=out/name;d.mkdir();(d/'actual.inc').write_text(code);r=subprocess.run(['clang','-g','-fsanitize=address,undefined','-I'+str(d),str(HERE/'test.c'),'-o',str(d/'test')],capture_output=True,text=True,timeout=30);(d/'build.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stderr
  r=subprocess.run([str(d/'test')],capture_output=True,text=True,timeout=10);(d/'output.txt').write_text(r.stdout+r.stderr);rows.append({'case':name,'exit':r.returncode});assert (r.returncode==0)==(name=='actual'),rows
 (out/'result.json').write_text(json.dumps({'result':'HOST_PASS','scope':'production helper with modeled DOS buffers/failures, not mounted Native execution','fs_source_sha256':hashlib.sha256(s.encode()).hexdigest(),'cases':rows},indent=2)+'\n');print('HOST_PASS actual + seven semantic negative controls')
if __name__=='__main__':main()
