# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Inspect real exception raises/continuations after the installer's first timer."""
import hashlib,json,os,subprocess,sys,time
from pathlib import Path

# Reuse the proven RSP/SMP, loaded-module and QMP helpers without running the
# timer observer. Bind this dependency explicitly in the diagnostic receipt.
helper=Path(__file__).with_name('inspect-bnet-gui-flow.py')
source=helper.read_text();marker='\ntry:\n gate='
assert source.count(marker)==1
dependency_sha=hashlib.sha256(helper.read_bytes()).hexdigest()
exec(compile(source.split(marker)[0],str(helper),'exec'))
native=Path(__file__).resolve().parents[2]/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll'
table=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(native)],text=True)
entries={0x200000000+int(re.search(r'Name: '+name+r'\s+RVA: (0x[0-9a-fA-F]+)',table)[1],16):name for name in ['NtContinue','NtRaiseException']}
native_fault=os.environ.get('AROS_BNET_NATIVE_FAULT')=='1'
if native_fault:
    elf=out/'WineBootstrap';nm=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-nm',str(elf)],text=True)
    symbols={name:int(value,16) for value,kind,name in re.findall(r'^([0-9a-f]+) ([A-Za-z]) (\S+)$',nm,re.M)}
    entries={0x400000000+symbols['__wine_aros_exception_entry']-symbols['WineBootstrap']:'native_fault'}
state={'scope':'Independent MAIN-thread exception raises/continuations after first timer; at most8 worker samples retained separately; exploratory only','helper_sha256':dependency_sha,'native_ntdll_sha256':hashlib.sha256(native.read_bytes()).hexdigest(),'win32u_sha256':hashlib.sha256(dll.read_bytes()).hexdigest(),'events':[],'other_thread_samples':[],'stops':[],'gate':None,'error':None}
state['native_fault_mode']=native_fault
if native_fault:state['bootstrap_sha256']=hashlib.sha256(elf.read_bytes()).hexdigest()
def save():(out/'exception-loop.json').write_text(json.dumps(state,indent=2)+'\n')
def event(name):
    args=[reg('x'+str(i)) for i in range(3)];item={'name':name,'args':[hex(a) for a in args],'snapshot':snapshot(),'native_lr':hex(reg('x30'))}
    ptr=args[1] if name=='NtRaiseException' else args[0]
    try:
        raw=memory(ptr,0x390);item['native_context']=raw.hex();item['native_context_pc']=hex(int.from_bytes(raw[264:272],'little'));item['native_context_sp']=hex(int.from_bytes(raw[256:264],'little'))
        if name=='NtRaiseException':item['exception_record']=memory(args[0],152).hex()
    except Exception as e:item['context_error']=repr(e)
    try:
        teb=reg('x18');area=memory(u64(teb+0x1488),720);item['current_cpu_area']=area.hex();ctx=area[4:];esp=int.from_bytes(ctx[196:200],'little');item['x86_eip']=hex(int.from_bytes(ctx[184:188],'little'));item['x86_esp']=hex(esp);item['current_stack_address']=hex(esp&~4095);item['current_stack']=memory(esp&~4095,4096).hex()
    except Exception as e:item['wow_error']=repr(e)
    return item
try:
    gate=0x200064da0;arm(gate);module=None
    while time.monotonic()<deadline:
        pc=resume()
        if pc!=gate:continue
        items=modules(reg('x18'));candidate=next((m for m in items if m['name']=='win32u.dll'),None)
        if candidate and candidate['base']<=reg('x30')<candidate['base']+candidate['size']:
            module=candidate;state['modules']=items;remove(gate);break
        step(gate)
    if not module:raise RuntimeError('loaded GUI module gate not reached')
    timer=module['base']+rva;arm(timer)
    while time.monotonic()<deadline:
        pc=resume()
        if pc!=timer:continue
        if reg('x1')&0xffffffff==0x113 and reg('x5')&0xffffffff==0x3001:
            state['gate']={'snapshot':snapshot(),'args':[hex(reg('x'+str(i))) for i in range(7)]};state['frame_gate']=frame('exception-gate');save();remove(timer);break
        step(timer)
    if not state['gate']:raise RuntimeError('first timer preparation not reached')
    for address in entries:arm(address)
    while time.monotonic()<deadline and len(state['events'])<(3 if native_fault else 8):
        pc=resume()
        if pc not in entries:
            if len(state['stops'])<8:state['stops'].append(snapshot());save()
            continue
        if native_fault:
            raw=memory(reg('x0'),800);pc_fault=int.from_bytes(raw[256:264],'little');teb_fault=int.from_bytes(raw[144:152],'little')
            owner=next((m for m in state['modules'] if m['base']<=pc_fault<m['base']+m['size']),None)
            if teb_fault!=0x30000000 or not owner or owner['name']=='libwow64fex.dll':step(pc);continue
            item={'name':'native_fault','raw_context':raw.hex(),'pc':hex(pc_fault),'teb':hex(teb_fault),'sp':hex(int.from_bytes(raw[248:256],'little')),'lr':hex(int.from_bytes(raw[240:248],'little')),'esr':hex(reg('x1')),'far':hex(reg('x2')),'module':owner,'snapshot':snapshot(),'frames':[],'pointed':{}}
            try:item['instruction_bytes']=memory(pc_fault,32).hex()
            except Exception as e:item['instruction_error']=repr(e)
            fp=int.from_bytes(raw[232:240],'little')
            for _ in range(24):
                try:previous=u64(fp);ret=u64(fp+8);item['frames'].append({'fp':hex(fp),'return':hex(ret)})
                except ValueError:break
                if previous<=fp:break
                fp=previous
            for i in range(8):
                pointer=int.from_bytes(raw[i*8:i*8+8],'little')
                try:item['pointed'][hex(pointer)]=memory(pointer,64).hex()
                except ValueError:item['pointed'][hex(pointer)]=None
            state['events'].append(item);save();step(pc);continue
        if reg('x18')!=0x30000000:
            if len(state['other_thread_samples'])<8:state['other_thread_samples'].append(event(entries[pc]));save()
            step(pc);continue
        state['events'].append(event(entries[pc]));save();step(pc)
    state['frame_end']=frame('exception-end')
except BaseException as e:state['error']=repr(e);raise
finally:
    state['helper_unchanged']=hashlib.sha256(helper.read_bytes()).hexdigest()==dependency_sha;save()
    for address in list(armed):
        try:remove(address)
        except Exception:pass
    try:send('c')
    except Exception:pass
