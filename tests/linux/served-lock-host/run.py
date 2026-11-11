#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exercise production admission code with POSIX threads and modeled host jobs."""
import argparse, hashlib, json, subprocess
from pathlib import Path
here=Path(__file__).resolve().parent
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--out',type=Path,required=True)
out=p.parse_args().out.resolve();out.mkdir(exist_ok=False)
s=(here.parents[2]/'src/linux/host.c').read_text()
a=s[s.index('static volatile int big_lock_word'):s.index('/* Jobs for the first task')]
a='\n'.join(x for x in a.splitlines() if 'static struct thread *serving' not in x)+'\n'
b=s[s.index('static void big_lock_first(void)'):s.index('static int complete_work')]
(out/'actual.inc').write_text(a+b)
cmd=['clang','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-pthread','-I'+str(out),str(here/'test.c'),'-o',str(out/'test')]
subprocess.run(cmd,check=True)
r=subprocess.run([str(out/'test')],capture_output=True,text=True,timeout=35)
(out/'output.txt').write_text(r.stdout+r.stderr);print(r.stdout+r.stderr,end='')
negative=False
if r.returncode==0:
    mutant=out/'no-priority';mutant.mkdir()
    bad=(a+b).replace('!__atomic_load_n(&first_task_waits, __ATOMIC_RELAXED) &&', '1 &&')
    assert bad!=a+b
    (mutant/'actual.inc').write_text(bad)
    mcmd=[('-I'+str(mutant)) if x=='-I'+str(out) else str(mutant/'test') if x==str(out/'test') else x for x in cmd]
    subprocess.run(mcmd,check=True)
    mr=subprocess.run([str(mutant/'test')],capture_output=True,text=True,timeout=35)
    (mutant/'output.txt').write_text(mr.stdout+mr.stderr)
    negative=mr.returncode!=0 and 'contender_entered' in mr.stderr
    assert negative,'priority control did not reject the broken implementation'
(out/'result.json').write_text(json.dumps({'state':'HOST_PASS' if r.returncode==0 else 'HOST_FAIL','scope':'production admission; host pthread and modeled first-task I/O, not AROS','priority_negative_control_rejected':negative,'source_sha256':hashlib.sha256(s.encode()).hexdigest()},indent=2)+'\n')
raise SystemExit(r.returncode)
