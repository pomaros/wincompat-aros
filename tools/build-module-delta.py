#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build one disk module for the lab from the core's current sources.

build-module-delta.py MODULE --out DIR [--sdk-build DIR] [--baseline-source DIR] [--core DIR]

MODULE is posixc (Libs/posixc.library) or fat (L/fat-handler). Every object
of the module whose sources or headers differ between the SDK's baseline
revision and the core checkout is recompiled; all other objects and the
archives come from the SDK. Each recompiled object is also compiled from the
baseline and must match the SDK's object, and the baseline link must match
the SDK's module (allocated sections and relocations): that proves the
recipe. The core's public headers (compiler/include) come before the SDK's,
so a changed public header reaches the module. Result: DIR/MODULE-candidate.
Install with install-lab-kernel.py DIR --keep-kernel --sys-file PATH=FILE.
build-exec-delta.py does the same for exec.library.
"""
import argparse, hashlib, json, os, re, shlex, subprocess
from pathlib import Path
from elf_resource import semantic

ROOT = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument('module', choices=['posixc', 'fat'])
p.add_argument('--sdk-build', type=Path, default=ROOT / 'Build/w-gfx-main-sdk')
p.add_argument('--baseline-source', type=Path, default=ROOT / 'Build/w-bnet-baseline-core')
p.add_argument('--core', type=Path, default=ROOT / 'aros-core')
p.add_argument('--out', type=Path, required=True)
p.add_argument('--gmake', type=Path, default=Path('/opt/homebrew/bin/gmake'))
a = p.parse_args()
M = {'posixc': ('compiler/crt/posixc', 'compiler/crt/posixc/posixc', 'Libs/posixc.library', 'compiler-posixc'),
     'fat': ('rom/filesys/fat', 'rom/filesys/fat/fat', 'L/fat-handler', 'kernel-fs-fat')}[a.module]
sdk, base, core, out = a.sdk_build.resolve(), a.baseline_source.resolve(), a.core.resolve(), a.out.resolve()
out.mkdir(parents=True, exist_ok=False)
sha = lambda f: hashlib.sha256(Path(f).read_bytes()).hexdigest()
def git(folder, *args): return subprocess.check_output(['git', *args], cwd=folder, text=True).strip()
r = {'result': 'FAIL', 'commands': [], 'core_commit': git(core, 'rev-parse', 'HEAD'), 'baseline_commit': git(base, 'rev-parse', 'HEAD')}
def run(argv, label, quiet=True):
    argv = list(map(str, argv))
    call = subprocess.run(argv, cwd=out, capture_output=True, text=True, timeout=120)
    (out / (label + '.log')).write_text(call.stdout + call.stderr)
    r['commands'].append({'label': label, 'exit': call.returncode})
    if call.returncode or (quiet and call.stderr):
        raise RuntimeError(label + ' failed or emitted diagnostics: ' + call.stderr[:400])
try:
    assert not git(core, 'status', '--porcelain', '--', M[0], 'compiler/include'), 'core module sources have uncommitted changes'
    assert not git(base, 'status', '--porcelain'), 'baseline checkout is not clean'
    assert json.loads((sdk / 'vm-build-environment.json').read_text())['source_revision'] == r['baseline_commit']
    objects = sdk / 'bin/apple-aarch64/gen' / M[1]
    reference = sdk / 'bin/apple-aarch64/AROS' / M[2]
    mapping = (objects / '.map').read_text()
    original = list(dict.fromkeys(Path(x) for x in re.findall(r'(/[^\s()]+\.o):\(', mapping)))
    archives = list(dict.fromkeys(Path(x) for x in re.findall(r'(/[^\s()]+\.a)\(', mapping)))
    assert len(original) > 10
    protected = {str(f): sha(f) for f in [reference, *original, *archives]}
    changed = set(git(core, 'diff', '--name-only', r['baseline_commit'], r['core_commit']).split())
    # The compiler command of an Exec object, as the SDK's makefile of its
    # source directory gives it. Generic sources (rom/exec) and the
    # architecture directories use different variables.
    make_args = ['TOP=' + str(sdk), 'SRCDIR=' + str(base), 'AROS_HOST_ARCH=darwin', 'AROS_HOST_CPU=aarch64',
                 'AROS_TARGET_ARCH=apple', 'AROS_TARGET_CPU=aarch64', 'AROS_TARGET_VARIANT=smp']
    flag_sets = {}
    def flags_for(obj, src):
        folder = str(Path(src).parent)
        if folder not in flag_sets:
            tag = folder.replace('/', '-')
            flags_file = out / f'compile-{tag}.flags'
            variables = f'$(CMD) $(strip $(CFLAGS) $(CPPFLAGS)) $({M[3]}_IQUOTE)'
            recipe = out / f'recipe-{tag}.mk'
            recipe.write_text(f'include {sdk}/{folder}/mmakefile\n.PHONY: capture-force\ncapture-force:\n{obj}: capture-force\n'
                              f'\t@$(file >{flags_file},{variables})true\n')
            target = M[3]
            # make warns that the probe rule is overridden
            run([a.gmake, '--no-print-directory', '-f', recipe, obj, *make_args, 'CURDIR=' + folder, 'TARGET=' + target],
                'recipe-' + tag, quiet=False)
            flags = shlex.split(flags_file.read_text())
            assert flags.pop() == '-iquote'
            flag_sets[folder] = flags
        return flag_sets[folder]
    # Which objects does the change reach? Each object's dependency file names
    # its source first and every header after it.
    def relative(path):
        text = os.path.realpath(path)
        for prefix in (str(base), str(core)):
            if text.startswith(prefix + '/'):
                return text[len(prefix) + 1:]
        return None
    todo = []
    for obj in original:
        dep = obj.with_suffix('.d')
        if not dep.exists():
            continue
        text = dep.read_text().replace('\\\n', ' ')
        if ':' not in text:
            continue
        names = shlex.split(text.split(':', 1)[1])
        deps = [relative(n) for n in names]
        if deps and deps[0] and any(d in changed for d in deps if d):
            todo.append((obj, deps[0]))
    assert todo, 'no object of the module depends on a changed file'
    rel = lambda o: os.path.relpath(os.path.realpath(o), os.path.realpath(objects))
    r['objects'] = [rel(o) for o, _ in todo]
    # Compile each reached object from both revisions. One that comes out the
    # same (a header changed without changing its code) keeps the SDK's
    # object; one that differs replaces it, after its baseline build has
    # reproduced the SDK's object and so proved the recipe.
    replaced, same = {}, []
    for obj, src in todo:
        name = rel(obj).replace('/', '-')[:-2]
        built = {}
        for label, source in (('baseline', base), ('candidate', core)):
            target = out / f'{label}-{name}.o'
            folder = (source / src).parent
            flags = flags_for(objects / rel(obj), src)   # spelled as the makefile spells it
            cmd = [t.replace(str(base), str(source)) for t in flags]
            cmd[1:1] = ['-I', source / 'compiler/include']
            cmd += ['-iquote', folder, '-iquote', objects, '-iquote', source / M[0], '-iquote', sdk / M[0],
                    f'-D__SRCFILENAME__="{src}"', '-c', source / src, '-o', target]
            run(cmd, f'{label}-{name}', quiet=False)   # some sources warn; the log keeps it
            built[label] = target
        if semantic(built['baseline']) == semantic(built['candidate']):
            same.append(rel(obj))
            continue
        assert semantic(built['baseline']) == semantic(obj), f'baseline object differs from the SDK: {src}'
        replaced[os.path.realpath(obj)] = built['candidate']
    assert replaced, 'the change alters no object of the module'
    r['replaced'] = sorted(os.path.relpath(k, os.path.realpath(objects)) for k in replaced)
    r['unchanged_objects'] = len(same)
    linker = next(iter(flag_sets.values()))[0]
    for label in ('baseline', 'candidate'):
        linked = out / f'{a.module}-{label}'
        run([linker, '--target=aarch64-unknown-aros', '--sysroot', sdk / 'bin/apple-aarch64/AROS/Developer', '-mcmodel=large',
             '-fno-pic', '-fno-pie', '-nostartfiles', '-B' + str(sdk / 'bin/darwin-aarch64/tools'), '-Wl,--allow-multiple-definition',
             *[(replaced.get(os.path.realpath(x), x) if label == 'candidate' else x) for x in original], '-o', linked,
             '-Wl,--start-group', *archives, '-Wl,--end-group'], label + '-link')
        if label == 'baseline':
            assert semantic(linked) == semantic(reference), 'baseline module differs from the SDK'
    assert protected == {f: sha(f) for f in protected}, 'SDK binaries changed'
    r.update(result='LINKED_NOT_EXECUTED', reference_sha256=sha(reference), candidate_sha256=sha(out / f'{a.module}-candidate'))
except Exception as error:
    r['error'] = str(error)
(out / 'result.json').write_text(json.dumps(r, indent=2) + '\n')
print(json.dumps({k: r.get(k) for k in ('result', 'error', 'replaced', 'unchanged_objects')}))
raise SystemExit(r['result'] == 'FAIL')
