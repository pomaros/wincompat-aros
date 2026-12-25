#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Sample the lab's vCPUs and name the functions of one disk-loaded module.

module-sample.py MODULE [SAMPLES [INTERVAL_MS]]      (default 400 samples, 5 ms apart)

MODULE is the relocatable ELF the guest loaded (a handler, a library, a
program) with its symbols. Its load address is not known in advance: the
tool reads guest memory at the user-mode addresses sampled most often and
looks for those bytes in the module's .text. Prints the share of samples in
the module, by function, and the share at EL1 and elsewhere at EL0.
BNET_PROFILE selects the lab."""
import bisect, collections, json, os, re, socket, struct, subprocess, sys, tempfile, time
from pathlib import Path

BASE = str(Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])) + '/'
PROFILE = Path(os.environ.get('BNET_PROFILE', BASE + 'Build/w-gdb-lab/profile'))
module = Path(sys.argv[1]).read_bytes()
n = int(sys.argv[2]) if len(sys.argv) > 2 else 400
gap = (int(sys.argv[3]) if len(sys.argv) > 3 else 5) / 1000
# .text of the ELF64 relocatable
shoff, = struct.unpack_from('<Q', module, 40); shentsize, shnum, shstrndx = struct.unpack_from('<HHH', module, 58)
sections = [struct.unpack_from('<IIQQQQ', module, shoff + i * shentsize) for i in range(shnum)]
strings = module[sections[shstrndx][4]:sections[shstrndx][4] + sections[shstrndx][5]]
text_index, text = next((i, module[s[4]:s[4] + s[5]]) for i, s in enumerate(sections)
                        if strings[s[0]:].split(b'\0')[0] == b'.text')
nm = subprocess.run([BASE + 'aros-crosstools/bin/llvm-nm', '-n', '--demangle', sys.argv[1]], capture_output=True, text=True).stdout
syms = [(int(m[1], 16), m[2]) for m in re.finditer(r'^([0-9a-f]+) [tT] (.+)$', nm, re.M)]
starts = [a for a, _ in syms]
s = socket.socket(socket.AF_UNIX); s.connect(str(PROFILE / 'qmp.sock')); f = s.makefile('rw'); f.readline()
def cmd(**c):
    f.write(json.dumps(c) + '\n'); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r:
            return r.get('return')
def hmp(line): return cmd(execute='human-monitor-command', arguments={'command-line': line})
cmd(execute='qmp_capabilities')
samples = []
for _ in range(n):
    reply = hmp('info registers -a')
    for block in re.split(r'\n(?=CPU#)', reply):
        pc = re.search(r'PC=([0-9a-f]+)', block); el = re.search(r'EL(\d)[ht]', block)
        if pc and el: samples.append((int(el[1]), int(pc[1], 16)))
    time.sleep(gap)
user = collections.Counter(pc >> 12 << 12 for el, pc in samples if el == 0)
base = None
for page, _ in user.most_common(12):
    with tempfile.NamedTemporaryFile() as dump:
        cmd(execute='memsave', arguments={'val': page, 'size': 4096, 'filename': dump.name})
        data = Path(dump.name).read_bytes()
    votes = collections.Counter()
    for at in range(0, len(data) - 32, 64):
        found = text.find(data[at:at + 32])
        if found >= 0 and text.find(data[at:at + 32], found + 1) < 0:
            votes[page + at - found] += 1
    if votes and votes.most_common(1)[0][1] >= 8:
        base = votes.most_common(1)[0][0]; break
if base is None:
    print('EL0 pages sampled most:', ' '.join(f'{p:#x}:{c}' for p, c in user.most_common(8)), '; EL1 samples', sum(1 for el, _ in samples if el))
    sys.exit('module not found at the sampled user addresses')
names = collections.Counter(); kinds = collections.Counter()
for el, pc in samples:
    if el: kinds['EL1'] += 1
    elif base <= pc < base + len(text):
        kinds['module'] += 1
        names[syms[bisect.bisect_right(starts, pc - base) - 1][1] if starts and pc - base >= starts[0] else '?'] += 1
    else: kinds['other EL0'] += 1
total = len(samples)
print(f'module .text at {base:#x}; ' + ', '.join(f'{k} {100 * v / total:.0f}%' for k, v in kinds.most_common()))
for name, count in names.most_common(40):
    print(f'{100 * count / total:5.1f}%  {name[:150]}')
