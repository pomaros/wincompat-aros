#!/usr/bin/env python3
# usage: ksym.py NMFILE TEXTBASE ADDR...   symbolize kernel text addresses
import sys
syms=[]
for l in open(sys.argv[1]):
    p=l.split()
    if len(p)==3 and p[1] in 'tT': syms.append((int(p[0],16),p[2]))
syms.sort(); base=int(sys.argv[2],16)
for a in sys.argv[3:]:
    o=int(a,16)-base; best=max((s for s in syms if s[0]<=o), default=(0,'?'))
    print(a, f'{best[1]}+{o-best[0]:#x}')
