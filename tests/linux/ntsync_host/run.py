#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Sanitized production-helper checks against the pinned Linux v6.14 UAPI."""
import argparse, hashlib, json, os, subprocess
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--uapi',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
root=Path(__file__).resolve().parents[3];out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
uapi=a.uapi.resolve()
pins={'linux/ntsync.h':'006437ee52a3e04f921df77081eb5c21c44c71f598b10ac534c6ef9e78296262','asm-generic/ioctl.h':'8629514cdd724a7100fc6eea84d93db5fbc3285431a1631a77c7f8006b70bce0'}
for name,sha in pins.items():
 if hashlib.sha256((uapi/name).read_bytes()).hexdigest()!=sha:raise SystemExit('UAPI identity differs: '+name)
source=(root/'src/linux/ntsync.c').read_text();fixture=Path(__file__).with_name('test.c').read_text()
controls={
 'actual':None,
 'semaphore-overflow':('if (args[0] > o->maximum - o->count) return -75;','if (0) return -75;'),
 'awarded-wake':('if (w->complete) return;','if (0) return;'),
 'manual-pulse':('for (struct nt_wait *w = waiters; w; w = w->next) try_wait(w);','if (waiters) try_wait(waiters);'),
 'all-atomicity':('if (i == w->count) {','if (w->count) {'),
 'device-isolation':('o->context != device->nt || ','0 || '),
 'retained-file':('w->objects[w->count++] = file_get(f);','w->objects[w->count++] = f;'),
 'expired-wait':('if (w->queued && w->call->deadline','if (0 && w->queued && w->call->deadline'),
 'duplicate-all':('if (w->all) for (unsigned j = 0; j < i; ++j)','if (0) for (unsigned j = 0; j < i; ++j)'),
 'retry-notification':('return !w || w->complete || (c->deadline && now >= c->deadline);','return !w || (c->deadline && now >= c->deadline);'),
 'retry-deadline':('return !w || w->complete || (c->deadline && now >= c->deadline);','(void)now; return !w || w->complete;'),
}
results={}
for name,edit in controls.items():
 text=source
 if edit:
  if text.count(edit[0])!=1:raise SystemExit('control anchor differs: '+name)
  text=text.replace(*edit)
 candidate=out/(name+'.c');candidate.write_text(text)
 test=out/(name+'-test.c');test.write_text(fixture.replace('#include "../../../src/linux/ntsync.c"','#include "'+str(candidate)+'"'))
 binary=out/name
 command=['clang','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I'+str(uapi),'-I'+str(root/'src/linux'),str(test),'-o',str(binary)]
 build=subprocess.run(command,capture_output=True,text=True);(out/(name+'-build.txt')).write_text(build.stdout+build.stderr)
 if build.returncode:raise SystemExit('compile failed: '+name)
 result=subprocess.run([str(binary)],capture_output=True,text=True,timeout=15,env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'})
 (out/(name+'.stdout')).write_text(result.stdout);(out/(name+'.stderr')).write_text(result.stderr)
 passed=result.returncode==0 and 'NTSYNC_HOST PASS' in result.stdout
 results[name]={'exit':result.returncode,'accepted':passed}
 if passed!=(name=='actual'):raise SystemExit('unexpected result: '+name)
receipt={'verdict':'HOST_PASS','scope':'Production ioctl logic with modeled protected memory and file descriptions; not Native/Wine acceptance','source_sha256':hashlib.sha256(source.encode()).hexdigest(),'uapi':pins,'results':results}
(out/'result.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt))
