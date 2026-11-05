# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Capture real Native file-open paths, access/options and returned NTSTATUS."""
import hashlib,json,os,re,subprocess,time
from pathlib import Path
helper=Path(__file__).with_name('inspect-bnet-gui-flow.py')
source=helper.read_text();marker='\ntry:\n gate='
assert source.count(marker)==1
helper_sha=hashlib.sha256(helper.read_bytes()).hexdigest()
exec(compile(source.split(marker)[0],str(helper),'exec'))
native=Path(__file__).resolve().parents[2]/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll'
exports=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(native)],text=True)
entries={0x200000000+int(re.search(r'Name: '+name+r'\s+RVA: (0x[0-9a-fA-F]+)',exports)[1],16):name for name in ['NtOpenFile','NtCreateFile']}
read_target=os.environ.get('AROS_READ_TARGET','').casefold();file_handles={}
secondary={0x200000000+int(re.search(r'Name: '+name+r'\s+RVA: (0x[0-9a-fA-F]+)',exports)[1],16):name for name in ['NtReadFile','NtClose']}
state={'scope':__doc__,'native_sha256':hashlib.sha256(native.read_bytes()).hexdigest(),'helper_sha256':helper_sha,'calls':[],'error':None}
prefix=os.environ.get('AROS_FILE_PREFIX','').casefold();limit=int(os.environ.get('AROS_FILE_LIMIT','64'));stop_status=int(os.environ.get('AROS_FILE_STOP_STATUS','0xc00000bb'),0)
def save():(out/'file-opens.json').write_text(json.dumps(state,indent=2)+'\n')
try:
    assert 1<=limit<=256
    deadline=time.monotonic()+int(os.environ.get('AROS_FILE_SECONDS','240'))
    for address in entries:arm(address)
    while time.monotonic()<deadline and len(state['calls'])<limit:
        pc=resume()
        if pc not in entries:continue
        args=[reg('x'+str(i)) for i in range(8)];api=entries[pc]
        if api in ('NtReadFile','NtClose'):
            if args[0] not in file_handles:step(pc);continue
            item={'api':api,'path':file_handles[args[0]],'args':[hex(v) for v in args],'teb':hex(reg('x18')),'caller':hex(reg('x30')),'entry_snapshot':snapshot()}
            if api=='NtReadFile':
                item['requested']=args[6]&0xffffffff;pointer=u64(reg('sp'));item['byte_offset']=hex(u64(pointer)) if pointer else None
            try:
                peb=int.from_bytes(memory(reg('x18')+0x2030,4),'little');ldr=int.from_bytes(memory(peb+12,4),'little');head=ldr+12;entry=int.from_bytes(memory(head,4),'little');seen=set();items=[]
                while entry and entry!=head and entry not in seen and len(seen)<128:
                    seen.add(entry);raw=memory(entry,52);n=int.from_bytes(raw[44:46],'little');ptr=int.from_bytes(raw[48:52],'little');items.append({'name':memory(ptr,n).decode('utf-16-le') if ptr and 0<n<=512 else '', 'base':hex(int.from_bytes(raw[24:28],'little')),'size':int.from_bytes(raw[32:36],'little')});entry=int.from_bytes(raw[:4],'little')
                item['modules32']=items
            except Exception as error:item['modules32_error']=repr(error)
            try:
                area=memory(u64(reg('x18')+0x1488),720);ebp=int.from_bytes(area[184:188],'little');item['frames32']=[]
                for _ in range(32):
                    frame_bytes=memory(ebp,8);prev=int.from_bytes(frame_bytes[:4],'little');ret=int.from_bytes(frame_bytes[4:],'little');item['frames32'].append({'ebp':hex(ebp),'return':hex(ret)})
                    if prev<=ebp:break
                    ebp=prev
            except Exception as error:item['frames32_error']=repr(error)
            state['calls'].append(item);save();caller=reg('x30');teb=reg('x18')
            for address in list(armed):remove(address)
            arm(caller)
            while time.monotonic()<deadline:
                stopped=resume()
                if stopped==caller and reg('x18')==teb:break
                if stopped==caller:step(caller)
            else:raise RuntimeError('captured read/close did not return')
            item['status']=hex(reg('x0')&0xffffffff)
            if api=='NtReadFile':
                item['iosb']=memory(args[4],16).hex();actual=u64(args[4]+8);item['actual']=actual
                if not reg('x0')&0xffffffff:
                    if actual>item['requested']:raise ValueError('read reports too many bytes')
                    item['data']=memory(args[5],min(actual,1024)).hex() if actual else ''
            save();remove(caller);assert cmd('s').startswith('T')
            if api=='NtClose':state['stop_reason']='target DLL file closed after captured reads';break
            for address in entries:arm(address)
            continue
        create=api=='NtCreateFile'
        stack=memory(reg('sp'),24);options=int.from_bytes(stack[:4],'little') if create else args[5]&0xffffffff
        if options&1:step(pc);continue
        obj=memory(args[2],48);desc=memory(int.from_bytes(obj[16:24],'little'),16)
        length=int.from_bytes(desc[:2],'little');maximum=int.from_bytes(desc[2:4],'little');pointer=int.from_bytes(desc[8:16],'little')
        if length>maximum or length>2048 or length%2:raise ValueError('invalid bounded path')
        path=memory(pointer,length).decode('utf-16-le')
        if prefix and not path.casefold().startswith(prefix):step(pc);continue
        item={'api':entries[pc],'path':path,'access':hex(args[1]&0xffffffff),'options':hex(options),'share':hex((args[6] if create else args[4])&0xffffffff),'args':[hex(v) for v in args],'stack':stack.hex(),'object_attributes':obj.hex(),'teb':hex(reg('x18')),'caller':hex(reg('x30'))}
        if create:item.update(disposition=args[7]&0xffffffff,file_attributes=hex(args[5]&0xffffffff))
        item['entry_snapshot']=snapshot()
        try:item['modules']=modules(reg('x18'))
        except Exception as error:item['module_error']=repr(error)
        state['calls'].append(item);save();caller=reg('x30');teb=reg('x18')
        for address in entries:remove(address)
        arm(caller)
        while time.monotonic()<deadline:
            stopped=resume()
            if stopped==caller and reg('x18')==teb:break
            if stopped==caller:step(caller)
        else:raise RuntimeError('captured file call did not return')
        status=reg('x0')&0xffffffff;item['status']=hex(status)
        if not status:item.update(handle=hex(u64(args[0])),iosb=memory(args[3],16).hex())
        save();remove(caller);assert cmd('s').startswith('T')
        if not status and read_target and path.casefold().endswith(read_target):
            file_handles[int(item['handle'],16)]=path;entries.update(secondary)
        if status==stop_status:state['stop_reason']='captured selected refusal status';break
        for address in entries:arm(address)
    state['frame']=frame('file-open-end')
except BaseException as error:state['error']=repr(error);raise
finally:
    state['helper_unchanged']=helper_sha==hashlib.sha256(helper.read_bytes()).hexdigest();save()
    for address in list(armed):
        try:remove(address)
        except Exception:pass
    try:send('c')
    except Exception:pass
