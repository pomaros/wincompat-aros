#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build the stage-two payload for the lab from the core's current sources.

build-stage2-delta.py --out DIR [--sdk-build DIR] [--baseline-source DIR] [--core DIR]

The stage-two payload checks the kernel's boot proofs against constants of
the kernel headers (the runtime proof's call counts among them), so a kernel
whose boot contract changed needs the payload of the same core revision.
stage2_loader.c and stage2_main.c, the two sources that include those
headers, and stage2_mmu.c, which builds the native translation tables the
kernel relies on (every leaf not global), are compiled from the core; every
other object comes from the SDK.
The same recipe applied to the baseline sources must reproduce the SDK's
payload byte for byte: that proves it. Result: DIR/aros-apple-stage2.
Install with install-lab-kernel.py KERNELDIR --stage2 DIR/aros-apple-stage2.
"""
import os, argparse, hashlib, json, subprocess
from pathlib import Path

ROOT = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument('--sdk-build', type=Path, default=ROOT / 'Build/w-gfx-main-sdk')
p.add_argument('--baseline-source', type=Path, default=ROOT / 'Build/w-bnet-baseline-core')
p.add_argument('--core', type=Path, default=ROOT / 'aros-core')
p.add_argument('--out', type=Path, required=True)
a = p.parse_args()
sdk, out = a.sdk_build.resolve(), a.out.resolve()
out.mkdir(parents=True, exist_ok=False)
tools = ROOT / 'aros-crosstools/bin'
objects = sdk / 'bin/apple-aarch64/gen/arch/aarch64-apple/bootstrap'
reference = sdk / 'bin/apple-aarch64/AROS/boot/apple/Boot/aros-apple-stage2.bin'
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
REBUILT = ['stage2_loader', 'stage2_main', 'stage2_mmu']
# Link order of arch/aarch64-apple/mmakefile.src for the VM payload.
ORDER = ('stage2_entry early_fdt pci_ecam libfdt_fdt libfdt_fdt_ro libfdt_fdt_check bootinfo_validate '
         'boot_memory_map stage2_loader stage2_module_map stage2_ownership memory_plan_contract '
         'stage2_memory_plan stage2_fdt_map stage2_tags stage2_mmu stage2_prepare stage2_probe stage2_main').split()

def build(source, label):
    boot, fdt = source / 'arch/aarch64-apple/bootstrap', source / 'arch/aarch64-all/boot/fdt'
    flags = ('--target=aarch64-none-elf -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fpie -fno-builtin '
             '-fno-stack-protector -DAROS_VM_GUEST=1 -ffunction-sections -fdata-sections -mgeneral-regs-only '
             '-mstrict-align -mno-outline-atomics -DAROS_FDT_FREESTANDING').split()
    flags += ['-I' + str(d) for d in (source / 'arch/aarch64-apple/include', boot,
                                      source / 'arch/aarch64-apple/native', fdt, fdt / 'libfdt')]
    new = {}
    for name in REBUILT:
        new[name] = out / f'{label}-{name}.o'
        subprocess.run([tools / 'clang', *flags, '-c', boot / (name + '.c'), '-o', new[name]], check=True)
    elf, binary = out / f'{label}.elf', out / f'{label}.bin'
    subprocess.run([tools / 'ld.lld', '-T', boot / 'stage2.ld', '--gc-sections', '-o', elf,
                    *[new.get(n, objects / (n + '.o')) for n in ORDER]], check=True)
    subprocess.run([tools / 'llvm-objcopy', '-O', 'binary', elf, binary], check=True)
    return binary

result = {'result': 'FAIL'}
try:
    baseline = build(a.baseline_source.resolve(), 'baseline')
    assert sha(baseline) == sha(reference), 'the recipe does not reproduce the SDK payload'
    candidate = build(a.core.resolve(), 'candidate')
    final = out / 'aros-apple-stage2'
    final.write_bytes(candidate.read_bytes())
    result = {'result': 'STAGE2_LINKED_NOT_EXECUTED', 'baseline_equivalence': True,
              'reference_sha256': sha(reference), 'candidate_sha256': sha(final),
              'core_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=a.core, text=True).strip()}
except (AssertionError, subprocess.CalledProcessError) as error:
    result['error'] = str(error)
(out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result))
raise SystemExit(result['result'] == 'FAIL')
