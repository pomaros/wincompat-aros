#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Locked bounded AROS/QEMU execution of the Native hybrid loader helper; not Windows."""
import argparse,fcntl,hashlib,importlib.util,json,os,signal,socket,subprocess,time
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
p=argparse.ArgumentParser(description=__doc__)
for name in ('probe','resources','out'):p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();probe=a.probe.resolve();resources=a.resources.resolve();out=a.out.resolve()
if out.exists():p.error('fresh output required')
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
receipt=probe/'result.json';build=json.loads(receipt.read_text())
assert build['result']=='NATIVE_HYBRID_PROBE_COMPILED_NOT_EXECUTED'
assert sha(probe/'hybrid-loader-probe')==build['binary_sha256']
for path,digest in build['inputs'].items():assert sha(Path(path))==digest,path
package_receipt=resources.parent/'result.json';package=json.loads(package_receipt.read_text())
assert package['result']=='PACKAGED_NOT_EXECUTED' and package['source_revision']==build['source_commit']
for path,digest in package['outputs'].items():assert sha(Path(path))==digest,path
harness=ROOT.parent/'pomaros-native/tools/qemu-product-check'
qmp_tool=ROOT.parent/'pomaros-qemu/tools/qualify.py'
inputs={str(path):sha(path) for path in [Path(__file__).resolve(),receipt,probe/'hybrid-loader-probe',package_receipt,resources/'System.img',resources/'edk2-aarch64-code.fd',harness,qmp_tool]}
spec=importlib.util.spec_from_file_location('hybrid_qmp',qmp_tool);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
out.mkdir(parents=True);runtime=out/'runtime';process=None;monitor=None
r={'result':'FAIL','scope':__doc__,'inputs':inputs,'windows_executed':False,'oracle_targets':build['oracle_targets']}
with (out/'profile.lock').open('w') as lock:
 fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
 try:
  marker=r'\[HYBRIDNATIVE\] PASS projection=1 relocations='+str(build['oracle_targets'])+r' bases=2 unchanged_bytes=1 imports='+str(build['oracle_imports'])+' entry_checks='+str(build['entry_checks'])+r' auxiliary_iat_preserved=1 bitmap=1 buffers_freed=5 windows_executed=0'
  cmd=[str(harness),str(runtime),'--image',str(resources/'System.img'),'--firmware',str(resources/'edk2-aarch64-code.fd'),'--accel','tcg','--cpus','2','--timeout','90','--gdb',str(port),'--gdb-wait','--file','System/C/hybrid-loader-probe='+str(probe/'hybrid-loader-probe'),'--run','VMWORK0:System/C/hybrid-loader-probe','--expect',marker]
  r['argv']=cmd;(out/'command.json').write_text(json.dumps(cmd,indent=2)+'\n')
  with (out/'harness.log').open('w') as log:
   process=subprocess.Popen(cmd,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
   deadline=time.monotonic()+45
   while time.monotonic()<deadline:
    if process.poll() is not None:raise RuntimeError('harness exited before debugger preflight')
    command=runtime/'command.json'
    if command.exists():
     qcmd=json.loads(command.read_text());endpoint=Path(qcmd[qcmd.index('-qmp')+1].split(',')[0][5:])
     if endpoint.exists():break
    time.sleep(.1)
   else:raise RuntimeError('debugger admission deadline')
   monitor=module.QMP(endpoint);status=monitor.execute('query-status');regs=monitor.execute('human-monitor-command',{'command-line':'info registers'})
   assert not status['running'] and 'PC=' in regs
   r['preflight']={'ready_before_guest':True,'status':status,'registers':regs}
   (out/'preflight.json').write_text(json.dumps(r['preflight'],indent=2)+'\n')
   monitor.execute('cont');exit_code=process.wait(timeout=125)
  verdict=json.loads((runtime/'verdict.json').read_text());r['runtime_verdict']=verdict;r['exit']=exit_code
  assert exit_code==0 and verdict['result']=='PASS'
  serial=(runtime/'serial.log').read_text(errors='replace')
  command_output=(runtime/'run-0.log').read_text(errors='replace')
  expected='[HYBRIDNATIVE] PASS projection=1 relocations='+str(build['oracle_targets'])+' bases=2 unchanged_bytes=1 imports='+str(build['oracle_imports'])+' entry_checks='+str(build['entry_checks'])+' auxiliary_iat_preserved=1 bitmap=1 buffers_freed=5 windows_executed=0'
  assert command_output.strip()==expected,'Native command output differs from the exact expected proof'
  assert '[HYBRIDNATIVE] FAIL' not in serial
  r['independent_command_output']=command_output
  r['command_output_sha256']=sha(runtime/'run-0.log')
  assert inputs=={path:sha(Path(path)) for path in inputs}
  for path,digest in build['inputs'].items():assert sha(Path(path))==digest,path
  r['result']='AROS_QEMU_HYBRID_LOADER_PASS_NOT_WINDOWS_EXECUTION'
 except Exception as error:
  r['error']=str(error)
  if process and process.poll() is None:
   try:
    if monitor is None:monitor=module.QMP(endpoint)
    monitor.execute('stop');r['failure_registers']=monitor.execute('human-monitor-command',{'command-line':'info registers'})
   except Exception as capture:r['capture_error']=str(capture)
   os.killpg(process.pid,signal.SIGTERM)
   try:process.wait(timeout=10)
   except subprocess.TimeoutExpired:os.killpg(process.pid,signal.SIGKILL);process.wait()
 finally:
  if monitor:
   try:monitor.close()
   except Exception:pass
  (out/'result.json').write_text(json.dumps(r,indent=2)+'\n')
print(r['result'],r.get('error',''));raise SystemExit(r['result']=='FAIL')
