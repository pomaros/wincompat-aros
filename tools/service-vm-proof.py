#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build and supervise a trusted-task service proof on a matching retained SDK/image."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import signal
import socket
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT.parent


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--build', type=Path, default=BASE/'Build/pomaros-vm-common-reference')
    p.add_argument('--resources', type=Path, default=BASE/'pomaros-qemu/artifacts/consolidation-common-reference/PomAROS QEMU.app/Contents/Resources')
    a = p.parse_args()
    out = a.out.resolve(); build = a.build.resolve(); res = a.resources.resolve()
    if out.exists(): p.error('use a fresh output directory')
    core = BASE/'aros-core'; source = core/'developer/debug/test/kernel/service_vm'
    mapping = core/'rom/kernel/mapping'; cross = BASE/'aros-crosstools'
    sdk = build/'bin/apple-aarch64/AROS/Developer'; host = build/'bin/darwin-aarch64/tools'
    harness = BASE/'pomaros-native/tools/qemu-product-check'
    qmp_tool = BASE/'pomaros-qemu/tools/qualify.py'
    meta = json.loads((build/'vm-build-environment.json').read_text())
    provenance = json.loads((res/'provenance.json').read_text())
    if (build/'DEVELOPMENT-DELTA.json').exists(): p.error('SDK contains a development delta')
    if meta['source_revision'] != provenance['guest']['source_revision']: p.error('SDK/image core mismatch')
    if meta['source_lock']['CORE_X18_POLICY'] != 'unrestricted': p.error('guest x18 ABI required')
    if subprocess.check_output(['git','status','--porcelain','--','rom/kernel/mapping','developer/debug/test/kernel/service_vm'],cwd=core):
        p.error('commit core inputs first')
    out.mkdir(parents=True)
    result = {'result':'FAIL', 'scope':'single-CPU AROS trusted task service integration; not restricted isolation or full W2',
        'probe_source_commit':subprocess.check_output(['git','rev-parse','HEAD'],cwd=core,text=True).strip(),
        'sdk_core_commit':meta['source_revision'], 'sdk_metadata':meta, 'accel':'tcg', 'cpus':1}
    libraries = ['pthread','posixc','stdcio','stdc','dos','exec','aros','autoinit','libinit','utility','amiga','arossupport']
    inputs = [source/'ServiceCoordinator.c',source/'ServiceRun.c',mapping/'service.c',mapping/'service.h',mapping/'domain.c',mapping/'domain.h',
        sdk/'lib/startup.o',cross/'bin/clang',cross/'lib/generic/libclang_rt.builtins-aarch64.a',host/'collect-aros',
        build/'vm-build-environment.json',res/'provenance.json',res/'System.img',res/'edk2-aarch64-code.fd',harness,qmp_tool,Path(__file__).resolve()]
    inputs += [sdk/'lib'/('lib'+x+'.a') for x in libraries]
    # Include every SDK header: the receipt binds the compile interface, not only archives.
    inputs += sorted(x for x in (sdk/'include').rglob('*') if x.is_file())
    process = None; monitor = None; log = None
    try:
        frozen = {str(x):sha(x) for x in inputs}
        result['input_hashes'] = frozen
        result['compiler_version'] = subprocess.check_output([str(cross/'bin/clang'),'--version'],text=True).splitlines()[0]
        result['qemu_version'] = subprocess.check_output(['/opt/homebrew/bin/qemu-system-aarch64','--version'],text=True).splitlines()[0]
        result['builds'] = []
        for name in ['ServiceCoordinator','ServiceRun']:
            sources = [str(source/(name+'.c'))]
            if name == 'ServiceCoordinator': sources += [str(mapping/'service.c'),str(mapping/'domain.c')]
            cmd = [str(cross/'bin/clang'),'--target=aarch64-unknown-aros','-O2','-Wall','-Wextra','-Werror','-mcmodel=large','-fno-pic','-fno-pie',
                '-isystem',str(sdk/'include/aros/stdc'),'-isystem',str(sdk/'include'),'-I'+str(mapping),'-nostartfiles','-nodefaultlibs',
                '-B'+str(host),'-L'+str(sdk/'lib'),'-L'+str(cross/'lib/generic'),str(sdk/'lib/startup.o'),*sources,'-o',str(out/name),
                '-Wl,--start-group',*['-l'+x for x in libraries],'-Wl,--end-group','-lclang_rt.builtins-aarch64']
            b = subprocess.run(cmd,capture_output=True,text=True,timeout=60)
            (out/(name+'-build.log')).write_text(b.stdout+b.stderr)
            if b.returncode: raise RuntimeError(name+' build failed')
            result['builds'].append({'command':cmd,'binary_sha256':sha(out/name)})
        spec = importlib.util.spec_from_file_location('qmp_qualify',qmp_tool)
        module = importlib.util.module_from_spec(spec); spec.loader.exec_module(module)
        with socket.socket() as s:
            s.bind(('127.0.0.1',0)); port = s.getsockname()[1]
        runtime = out/'runtime'
        expected = r'\[SERVICEVM\] PASS clients=2 replies=200 cancelled=4 worker_ack=2 heartbeat=[0-9]+ drained=1 joined=4 distinct_tasks=4'
        cmd = [str(harness),str(runtime),'--image',str(res/'System.img'),'--firmware',str(res/'edk2-aarch64-code.fd'),
            '--accel','tcg','--timeout','90','--gdb',str(port),'--gdb-wait',
            '--file','System/C/ServiceCoordinator='+str(out/'ServiceCoordinator'),
            '--file','System/C/ServiceRun='+str(out/'ServiceRun'),
            '--run','VMWORK0:System/C/ServiceRun','--expect',expected,'--expect',r'\[SERVICEVM\] observed-command-rc=0']
        result['runtime_command'] = cmd
        log = (out/'harness.log').open('w')
        process = subprocess.Popen(cmd,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
        deadline = time.monotonic()+45
        while time.monotonic()<deadline:
            if process.poll() is not None: raise RuntimeError('harness exited before QMP admission')
            cp = runtime/'command.json'
            if cp.exists():
                qcmd = json.loads(cp.read_text()); endpoint = Path(qcmd[qcmd.index('-qmp')+1].split(',')[0][5:])
                if endpoint.exists(): break
            time.sleep(.1)
        else: raise RuntimeError('QMP setup deadline')
        monitor = module.QMP(endpoint)
        status = monitor.execute('query-status')
        regs = monitor.execute('human-monitor-command',{'command-line':'info registers'})
        if status['running'] or 'PC=' not in regs: raise RuntimeError('stopped debugger preflight failed')
        result['independent_preflight'] = {'status':status,'registers':regs,'ready_before_guest':True}
        (out/'preflight.json').write_text(json.dumps(result['independent_preflight'],indent=2)+'\n')
        monitor.execute('cont'); monitor.close(); monitor = None
        if process.wait(timeout=120): raise RuntimeError('runtime harness failed; inspect stopped-guest capture')
        verdict = json.loads((runtime/'verdict.json').read_text())
        result['runtime_verdict'] = verdict
        serial = (runtime/'serial.log').read_text(errors='replace')
        matches = re.findall(expected,serial)
        if verdict['result']!='PASS' or len(matches)!=1 or serial.count('[SERVICEVM] observed-command-rc=0')!=1:
            raise RuntimeError('runtime verdict or unique serial result mismatch')
        if '[SERVICEVM] FAIL' in serial: raise RuntimeError('guest assertion failed')
        result['guest_result'] = matches[0]
        if frozen != {str(x):sha(x) for x in inputs}: raise RuntimeError('inputs changed during proof')
        result['result'] = 'PASS'
    except Exception as e:
        result['error'] = str(e)
        # The underlying harness captures a stopped guest on semantic failure.
        # Capture independently if our outer deadline/preflight fails first.
        if process is not None and process.poll() is None:
            try:
                if monitor is None: monitor = module.QMP(endpoint)
                monitor.execute('stop')
                result['failure_registers'] = monitor.execute('human-monitor-command',{'command-line':'info registers'})
            except Exception as capture:
                result['capture_error'] = str(capture)
    finally:
        if monitor is not None:
            try: monitor.close()
            except Exception: pass
        if process is not None and process.poll() is None:
            os.killpg(process.pid,signal.SIGTERM)
            try: process.wait(timeout=15)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid,signal.SIGKILL); process.wait(timeout=5)
        if log is not None: log.close()
        (out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:result[k] for k in ('result','error','guest_result') if k in result}))
    return int(result['result']!='PASS')


if __name__ == '__main__':
    raise SystemExit(main())
