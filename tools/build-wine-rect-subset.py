#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build source-exact Wine rectangle tests ahead of the accepted GUI workload.

Generated source retains Wine's LGPL notice. This is a selected assertion
adapter, not the complete upstream winetest runner.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    out = args.out.resolve()
    if out.exists():
        parser.error('use a fresh output directory')
    old = ROOT / 'artifacts/w-final-combined-pair-ready-pe'
    source = ROOT.parent / 'references/wine-wincompat/dlls/user32/tests/uitools.c'
    text = source.read_text()
    subset = text[text.index('static void test_SubtractRect'):text.index('START_TEST(uitools)')]
    names = ['SubtractRect', 'EqualRect', 'IsRectEmpty', 'SetRect']
    out.mkdir(parents=True)
    for path in old.iterdir():
        if path.suffix in ('.S', '.ttf', '.bin'):
            shutil.copy2(path, out / path.name)
    app = (ROOT / 'tests/w-gui/window.c').read_text()
    app = '#define WINE_NO_INLINE_RECT\n' + app
    pos = app.index('void mainCRTStartup(void)')
    adapter = '''
/* Source-exact Wine tests below; original LGPL notice follows. */
'''+text[:text.index('#define WINE_NO_INLINE_RECT')]+'''
static unsigned upstream_checks;
#define ok(condition, ...) do { upstream_checks++; if (!(condition)) ExitProcess(240); } while (0)
#ifndef ARRAY_SIZE
#define ARRAY_SIZE(array) (sizeof(array)/sizeof((array)[0]))
#endif
'''+subset+'\n#undef ok\n'
    app = app[:pos] + adapter + app[pos:]
    start = app.index('{', app.index('void mainCRTStartup(void)')) + 1
    app = app[:start] + '\n' + ''.join('    test_'+n+'();\n' for n in names) + '    if (upstream_checks != 36) ExitProcess(241);\n' + app[start:]
    generated = out / 'wine-rect-window.c'
    generated.write_text(app)
    receipt = {'result': 'FAIL', 'scope': 'Compilation only; source-exact upstream assertions with fail-fast adapter, not full winetest', 'upstream_source': str(source), 'upstream_sha256': hashlib.sha256(source.read_bytes()).hexdigest(), 'functions': names, 'commands': []}
    try:
        seed = json.loads((old / 'result.json').read_text())
        for item in seed['commands']:
            argv = [x.replace(str(old), str(out)) for x in item['command']]
            argv = [str(generated) if x == str(ROOT / 'tests/w-gui/window.c') else x for x in argv]
            if str(generated) in argv:
                argv += ['-I'+str(ROOT/'tests/w-gui')]
            if 'lld-link' in argv[0]:
                exports = out / 'rect.def'
                exports.write_text('LIBRARY user32.dll\nEXPORTS\nSetRect\nSubtractRect\nEqualRect\nIsRectEmpty\n')
                subprocess.run(['/opt/homebrew/opt/llvm/bin/llvm-dlltool','-m','arm64','-d',str(exports),'-l',str(out/'rect.lib')],check=True)
                argv.append(str(out/'rect.lib'))
            run = subprocess.run(argv,capture_output=True,text=True)
            receipt['commands'].append({'command':argv,'exit':run.returncode})
            (out/('subset-step-'+str(len(receipt['commands']))+'.log')).write_text(run.stdout+run.stderr)
            if run.returncode:
                raise RuntimeError(run.stderr[-2500:])
        receipt['result']='PE_BUILD_PASS_NOT_EXECUTED'
        receipt['pe_sha256']=hashlib.sha256((out/'window.exe').read_bytes()).hexdigest()
    finally:
        (out/'subset-result.json').write_text(json.dumps(receipt,indent=2)+'\n')
    print(receipt['result'])


if __name__ == '__main__':
    main()
