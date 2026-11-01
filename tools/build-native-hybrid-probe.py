#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build a Native AROS hybrid loader probe with independent LLVM target/value oracle."""
import argparse,hashlib,json,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
p=argparse.ArgumentParser(description=__doc__)
for name in ('build','source','cross','hybrid','translator','host-proof','imports-proof','out'):p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();out=a.out.resolve()
if out.exists():p.error('fresh output required')
build=a.build.resolve();source=a.source.resolve();cross=a.cross.resolve();hybrid=a.hybrid.resolve();proof=a.host_proof.resolve()
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
host=json.loads((proof/'result.json').read_text());assert host['result']=='HOST_HYBRID_RELOCATION_PASS_NOT_EXECUTED'
for path,digest in {**host['inputs'],**host['outputs']}.items():assert sha(Path(path))==digest,path
assert host['inputs'][str(hybrid)]==sha(hybrid)
translator=a.translator.resolve();imports_receipt=a.imports_proof.resolve()/'result.json'
imports=json.loads(imports_receipt.read_text());assert imports['result']=='HOST_BOX64EC_IMPORT_GRAPH_PASS_NOT_EXECUTED'
for path,digest in {**imports['inputs'],**imports['outputs']}.items():assert sha(Path(path))==digest,path
assert imports['inputs'][str(hybrid)]==sha(hybrid) and imports['inputs'][str(translator)]==sha(translator)
graph=imports['ec_graph']
bitmap_oracle=a.imports_proof.resolve()/'bitmap-2.bin'
assert str(bitmap_oracle) in imports['outputs']

metadata=json.loads((build/'vm-build-environment.json').read_text())
revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=source,text=True).strip()
assert not subprocess.check_output(['git','status','--porcelain'],cwd=source)
assert metadata['source_revision']==revision
sdk=build/'bin/apple-aarch64/AROS/Developer'
alternate=(proof/'independent-relocations.txt').read_text().rsplit('BaseReloc [',1)[1]
targets=sorted(int(x,16) for x in re.findall(r'Type: DIR64\s+Address: (0x[0-9a-fA-F]+)',alternate))
assert targets and len(targets)==len(set(targets))
image=(proof/'preferred.bin').read_bytes()
out.mkdir(parents=True)
header=out/'hybrid-oracle.h'
header.write_text('/* Generated from independent LLVM targets and qualified HOST preferred image. */\n'
 '#define HYBRID_ORACLE_COUNT '+str(len(targets))+'\nstatic const struct {uint32_t rva;uint64_t value;} HybridOracle[]={\n'+
 ''.join('{0x%x,UINT64_C(0x%x)},\n'%(at,int.from_bytes(image[at:at+8],'little')) for at in targets)+'};\n')

with header.open('a') as f:
 f.write('#define EC_ORACLE_IMPORTS '+str(len(graph['iat']))+'\n#define EC_ORACLE_ENTRIES '+str(len(graph['entries']))+'\n')
 f.write('#define EC_BITMAP_LIMIT UINT64_C('+hex(graph['bitmap_limit'])+')\n')
 f.write('#define EC_NTDLL_BASE UINT64_C('+hex(graph['ntdll_base'])+')\n#define EC_TRANSLATOR_BASE UINT64_C('+hex(graph['translator_base'])+')\n')
 f.write('static const struct {uint32_t rva;uint64_t value;} ECOracleIAT[]={\n'+''.join('{0x%x,UINT64_C(0x%x)},\n'%(x['rva'],x['value']) for x in graph['iat'])+'};\n')
 f.write('static const struct {const char *name;uint32_t source,target;} ECOracleEntries[]={\n'+''.join('{%s,0x%x,0x%x},\n'%(json.dumps(x['name']),x['source'],x['target']) for x in graph['entries'])+'};\n')
payload=out/'hybrid-payload.S'
assert '"' not in str(hybrid) and '\n' not in str(hybrid)
assert '"' not in str(translator) and '\n' not in str(translator)
payload.write_text('/* SPDX-License-Identifier: MIT; Copyright (c) 2026 John Knipper */\n.section .rodata\n.balign 16\n.global RawHybrid,RawHybridEnd,RawTranslator,RawTranslatorEnd,RawECBitmap,RawECBitmapEnd\nRawHybrid:\n.incbin "'+str(hybrid)+'"\nRawHybridEnd:\n.balign 16\nRawTranslator:\n.incbin "'+str(translator)+'"\nRawTranslatorEnd:\n.balign 16\nRawECBitmap:\n.incbin "'+str(bitmap_oracle)+'"\nRawECBitmapEnd:\n')
sources=[ROOT/'tests/native/hybrid-loader.c',ROOT/'src/pe/image.c',ROOT/'src/pe/hybrid.c',payload]
common=[str(cross),'--target=aarch64-unknown-aros','-O2','-Wall','-Wextra','-Werror','-mcmodel=large','-fno-pic','-fno-pie','-isystem',str(sdk/'include/aros/stdc'),'-isystem',str(sdk/'include'),'-I'+str(ROOT/'src/pe'),'-I'+str(out)]
libraries=['stdcio','stdc','dos','exec','aros','autoinit','libinit','utility','amiga','arossupport']
files=[Path(__file__).resolve(),hybrid,translator,bitmap_oracle,imports_receipt,proof/'result.json',header,payload,cross,sdk/'lib/startup.o',cross.parents[1]/'lib/generic/libclang_rt.builtins-aarch64.a',*[sdk/'lib'/('lib'+name+'.a') for name in libraries]]
r={'result':'FAIL','scope':__doc__,'source_commit':revision,'sdk_metadata':metadata,'commands':[]}
try:
 objects=[]
 for i,code in enumerate(sources):
  obj=out/f'{i}.o';dep=out/f'{i}.d';cmd=[*common,'-MD','-MF',str(dep),'-c',str(code),'-o',str(obj)]
  run=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/f'compile-{i}.log').write_text(run.stdout+run.stderr)
  r['commands'].append({'argv':cmd,'exit':run.returncode});assert run.returncode==0
  objects.append(obj);files.append(code)
  if dep.exists():files += [Path(x) for x in dep.read_text().replace('\\\n','').split(': ',1)[1].split()]
 cmd=[*common,'-nostartfiles','-nodefaultlibs','-B'+str(build/'bin/darwin-aarch64/tools'),'-L'+str(sdk/'lib'),'-L'+str(cross.parents[1]/'lib/generic'),str(sdk/'lib/startup.o'),*[str(x) for x in objects],'-o',str(out/'hybrid-loader-probe'),'-Wl,--start-group',*['-l'+x for x in libraries],'-Wl,--end-group','-lclang_rt.builtins-aarch64']
 run=subprocess.run(cmd,capture_output=True,text=True,timeout=60);(out/'link.log').write_text(run.stdout+run.stderr)
 r['commands'].append({'argv':cmd,'exit':run.returncode});assert run.returncode==0
 r.update(result='NATIVE_HYBRID_PROBE_COMPILED_NOT_EXECUTED',inputs={str(f):sha(f) for f in files},binary_sha256=sha(out/'hybrid-loader-probe'),oracle_targets=len(targets),oracle_imports=len(graph['iat']),entry_checks=len(graph['entries']))
except Exception as error:r['error']=str(error)
(out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(r['result'],r.get('error',''));raise SystemExit(r['result']=='FAIL')
