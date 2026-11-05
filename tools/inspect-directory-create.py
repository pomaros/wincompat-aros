# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Independently capture actual Native NtCreateFile directory arguments and names."""
import hashlib,json,os,re,subprocess,sys,time
from pathlib import Path
helper=Path(__file__).with_name('inspect-bnet-gui-flow.py')
source=helper.read_text();marker='\ntry:\n gate='
assert source.count(marker)==1
helper_sha=hashlib.sha256(helper.read_bytes()).hexdigest()
exec(compile(source.split(marker)[0],str(helper),'exec'))
native=Path(__file__).resolve().parents[2]/'Build/w-con-wine-tools/dlls/ntdll/aarch64-windows/ntdll.dll'
exports=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--coff-exports',str(native)],text=True)
target=0x200000000+int(re.search(r'Name: NtCreateFile\s+RVA: (0x[0-9a-fA-F]+)',exports)[1],16)
state={'scope':__doc__,'ntdll_sha256':hashlib.sha256(native.read_bytes()).hexdigest(),
       'helper_sha256':helper_sha,'target':hex(target),'calls':[],'error':None}
def save():(out/'directory-create.json').write_text(json.dumps(state,indent=2)+'\n')
try:
    arm(target);deadline=time.monotonic()+int(os.environ.get('AROS_CREATE_SECONDS','180'))
    limit=int(os.environ.get('AROS_DIRECTORY_CREATE_LIMIT','4'));assert 1<=limit<=32
    while len(state['calls'])<limit and time.monotonic()<deadline:
        pc=resume()
        if pc!=target:continue
        stack=memory(reg('sp'),24);options=int.from_bytes(stack[:4],'little')
        args=[reg('x'+str(i)) for i in range(8)]
        kind=os.environ.get('AROS_CREATE_KIND','directory');assert kind in ('directory','create','any')
        if (kind=='directory' and not options&1) or (kind=='create' and (args[7]&0xffffffff)==1):step(pc);continue
        item={'args':[hex(x) for x in args],'options':hex(options),'disposition':args[7]&0xffffffff,
              'access':hex(args[1]&0xffffffff),'file_attributes':hex(args[5]&0xffffffff),'share':hex(args[6]&0xffffffff),
              'stack':stack.hex(),'teb':hex(reg('x18')),'caller':hex(reg('x30'))}
        try:
            obj=memory(args[2],48);desc=memory(int.from_bytes(obj[16:24],'little'),16)
            length=int.from_bytes(desc[:2],'little');pointer=int.from_bytes(desc[8:16],'little')
            if length>1024 or length&1:raise ValueError('invalid bounded name')
            item.update(path=memory(pointer,length).decode('utf-16-le'),attributes=obj.hex(),unicode_string=desc.hex())
            sd=int.from_bytes(obj[32:40],'little')
            if sd:
                header=memory(sd,20);control=int.from_bytes(header[2:4],'little');relative=bool(control&0x8000)
                raw=header if relative else memory(sd,40)
                acl=(sd+int.from_bytes(header[16:20],'little')) if relative and int.from_bytes(header[16:20],'little') else (0 if relative else int.from_bytes(raw[32:40],'little'))
                item['security']={'header':raw.hex(),'revision':raw[0],'control':hex(control),'self_relative':relative,'dacl_present':bool(control&4),'null_dacl':bool(control&4) and not acl}
                if acl:
                    acl_header=memory(acl,8);size=int.from_bytes(acl_header[2:4],'little')
                    if not 8<=size<=4096:raise ValueError('invalid bounded DACL')
                    item['security']['dacl']=memory(acl,size).hex()
            else:item['security']=None
        except Exception as error:item['name_error']=repr(error)
        state['calls'].append(item);save()
        if os.environ.get('AROS_CREATE_RETURNS')=='1':
            caller=reg('x30');teb=reg('x18');remove(pc);arm(caller)
            while time.monotonic()<deadline:
                stopped=resume()
                if stopped==caller and reg('x18')==teb:break
                if stopped==caller:step(caller)
            else:raise RuntimeError('captured file create did not return')
            item['status']=hex(reg('x0')&0xffffffff)
            if not reg('x0')&0xffffffff:
                try:item['handle']=hex(u64(args[0]));item['iosb']=memory(args[3],16).hex()
                except Exception as error:item['output_error']=repr(error)
            save();remove(caller);assert cmd('s').startswith('T');arm(pc)
        else:step(pc)
    state['frame']=frame('directory-create-end')
except BaseException as error:state['error']=repr(error);raise
finally:
    state['helper_unchanged']=helper_sha==hashlib.sha256(helper.read_bytes()).hexdigest();save()
    for address in list(armed):
        try:remove(address)
        except Exception:pass
    try:send('c')
    except Exception:pass
