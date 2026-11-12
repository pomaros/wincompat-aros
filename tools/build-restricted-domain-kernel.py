#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build an isolated API32 kernel delta after proving SDK baseline ELF equivalence."""
import argparse,hashlib,json,os,re,shlex,shutil,subprocess
from pathlib import Path
from elf_resource import semantic
p=argparse.ArgumentParser(description=__doc__)
for name in ['sdk-build','baseline-source','core','out']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--gmake',type=Path,default=Path('/opt/homebrew/bin/gmake'))
a=p.parse_args();b=a.sdk_build.resolve();base=a.baseline_source.resolve();core=a.core.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
def git(folder,*args):return subprocess.check_output(['git',*args],cwd=folder,text=True).strip()
r={'result':'FAIL','scope':__doc__,'commands':[],'inputs':{},'core_commit':git(core,'rev-parse','HEAD'),'baseline_commit':git(base,'rev-parse','HEAD')}
def run(argv,label,cwd=None):
 argv=list(map(str,argv));call=subprocess.run(argv,cwd=cwd,capture_output=True,text=True,timeout=60)
 (out/(label+'.log')).write_text(call.stdout+call.stderr);r['commands'].append({'argv':argv,'exit':call.returncode})
 if call.returncode or call.stderr:raise RuntimeError(label+' failed or emitted diagnostics')
 return call
try:
 assert not git(core,'status','--porcelain') and not git(base,'status','--porcelain')
 assert json.loads((b/'vm-build-environment.json').read_text())['source_revision']==r['baseline_commit']
 objects=b/'bin/apple-aarch64/gen/rom/kernel/kernel';reference=b/'bin/apple-aarch64/AROS/boot/apple/Devs/kernel.resource'
 module=b/'arch/aarch64-apple/kernel/mmakefile';obj=objects/'arch/restricted.o'
 recipe=out/'recipe.mk';flags=out/'compile.flags';make_inputs=out/'make.inputs'
 recipe.write_text('include '+str(module)+'\n.PHONY: recipe-force\nrecipe-force:\n'+str(obj)+': recipe-force\n\t@$(file >'+str(flags)+',$(TMP_CMD) $(TMP_CFLAGS) $(TMP_CPPFLAGS) $(TMP_IQUOTE) $(TMP_IQUOTE_END))$(file >'+str(make_inputs)+',$(MAKEFILE_LIST))true\n')
 mapfile=objects/'.map';mapping=mapfile.read_text();original_objects=list(dict.fromkeys(Path(x) for x in re.findall(r'(/[^\s()]+\.o):\(',mapping)))
 archives=list(dict.fromkeys(Path(x) for x in re.findall(r'(/[^\s()]+\.a)\(',mapping)))
 assert len(original_objects)>100 and len(archives)>=4
 protected=[reference,*original_objects,*archives];before={str(f):sha(f) for f in protected}
 run([a.gmake,'--no-print-directory','-f',recipe,obj,'TOP='+str(b),'SRCDIR='+str(base),'CURDIR=arch/aarch64-apple/kernel','AROS_HOST_ARCH=darwin','AROS_HOST_CPU=aarch64','AROS_TARGET_ARCH=apple','AROS_TARGET_CPU=aarch64','AROS_TARGET_VARIANT=smp','TARGET=kernel-kernel-apple-aarch64'],'recipe',out)
 common=shlex.split(flags.read_text());assert common.pop()=='-iquote';compiler=Path(common[0])
 dependencies={Path(__file__).resolve(),Path(__file__).with_name('elf_resource.py').resolve(),compiler,a.gmake.resolve(),mapfile,b/'vm-build-environment.json',*protected}
 dependencies.update(Path(f) for f in make_inputs.read_text().split())
 include=out/'api-include/aros/apple';include.mkdir(parents=True);header=core/'arch/aarch64-apple/include/aros/apple/restricted.h'
 # Every Apple header and kernel source the candidate changes relative to the baseline.
 changed=git(core,'diff','--name-only',r['baseline_commit'],r['core_commit']).split()
 headers=sorted({'arch/aarch64-apple/include/aros/apple/restricted.h',*[f for f in changed if f.startswith('arch/aarch64-apple/include/aros/apple/') and f.endswith('.h')]})
 for f in headers:shutil.copyfile(core/f,include/Path(f).name);dependencies.add(core/f)
 names=sorted({'restricted','restricted_service',*[Path(f).stem for f in changed if f.startswith('arch/aarch64-apple/kernel/') and f.endswith('.c') and '/' not in f[len('arch/aarch64-apple/kernel/'):]]})
 # The platform wrappers include generic AArch64 implementations. A change
 # there must replace the wrapper's object too, not silently reuse the SDK.
 generic={Path(f).stem for f in changed
          if f.startswith('arch/aarch64-native/kernel/') and f.endswith('.c')
          and '/' not in f[len('arch/aarch64-native/kernel/'):]
          and (core/'arch/aarch64-apple/kernel'/Path(f).name).is_file()}
 names=sorted(set(names)|generic)
 # Assembly sources are built by the same driver and flags (proved against the SDK below).
 asm={Path(f).stem for f in changed if f.startswith('arch/aarch64-apple/kernel/') and f.endswith('.S') and '/' not in f[len('arch/aarch64-apple/kernel/'):]}
 names=sorted(set(names)|asm)
 if 'arch/aarch64-apple/include/aros/apple/page_arena.h' in changed:
  names=sorted(set(names)|{'page_allocator'})
 r['headers']=headers;r['objects']=names
 for label,source in [('baseline',base),('candidate',core)]:
  replacements={}
  for name in names:
   folder=source/'arch/aarch64-apple/kernel';cmd=[x.replace(str(base),str(source)) for x in common]
   if label=='candidate':cmd[1:1]=['-I'+str(out/'api-include')]
   target=out/(label+'-'+name+'.o');dep=out/(label+'-'+name+'.d')
   cmd+=['-iquote',str(folder),'-iquote',str(b/'rom/kernel'),'-iquote',str(b/'arch/aarch64-apple/kernel'),'-D__SRCFILENAME__="arch/aarch64-apple/kernel/'+name+'.c"','-MD','-MF',str(dep),'-c',str(folder/(name+('.S' if name in asm else '.c'))),'-o',str(target)]
   run(cmd,label+'-'+name)
   dependencies.update(Path(x) for x in dep.read_text().replace('\\\n','').split(': ',1)[1].split())
   replacements[os.path.realpath(objects/'arch'/(name+'.o'))]=target
   if label=='baseline':assert semantic(target)==semantic(objects/'arch'/(name+'.o')),'baseline object mismatch: '+name
  if label=='candidate':assert len(replacements)==len(names) and all(any(os.path.realpath(x)==k for x in original_objects) for k in replacements),'candidate objects not substituted'
  linked=out/('kernel-'+label+'.resource')
  run([compiler,'--target=aarch64-unknown-aros','--sysroot',b/'bin/apple-aarch64/AROS/Developer','-mcmodel=large','-fno-pic','-fno-pie','-nostartfiles','-B'+str(b/'bin/darwin-aarch64/tools'),'-Wl,--allow-multiple-definition',*[replacements.get(os.path.realpath(x),x) for x in original_objects],'-o',linked,'-Wl,--start-group',*archives,'-Wl,--end-group'],label+'-link')
  if label=='baseline':assert semantic(linked)==semantic(reference),'baseline kernel sections/relocations differ'
 assert before=={str(f):sha(f) for f in protected},'SDK inputs changed'
 r.update(result='AROS_API32_KERNEL_LINKED_NOT_EXECUTED',baseline_equivalence=True,allocated_sections=len(semantic(reference)[0]),relocations_checked=len(semantic(reference)[1]),reference_sha256=sha(reference),candidate_sha256=sha(out/'kernel-candidate.resource'),header_sha256=sha(header),inputs={str(f):sha(f) for f in sorted(dependencies)})
except Exception as error:r['error']=str(error)
(out/'result.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps({'result':r['result'],'error':r.get('error')}));raise SystemExit(r['result']=='FAIL')
