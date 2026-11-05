# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Independently capture actual Native NtCreateFile directory arguments and names."""
import hashlib,json,re,subprocess,sys,time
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
    arm(target);deadline=time.monotonic()+180
    while len(state['calls'])<4 and time.monotonic()<deadline:
        pc=resume()
        if pc!=target:continue
        stack=memory(reg('sp'),24);options=int.from_bytes(stack[:4],'little')
        if not options&1:step(pc);continue
        args=[reg('x'+str(i)) for i in range(8)]
        item={'args':[hex(x) for x in args],'options':hex(options),'disposition':args[7],
              'stack':stack.hex(),'teb':hex(reg('x18')),'caller':hex(reg('x30'))}
        try:
            obj=memory(args[2],48);desc=memory(int.from_bytes(obj[16:24],'little'),16)
            length=int.from_bytes(desc[:2],'little');pointer=int.from_bytes(desc[8:16],'little')
            if length>1024 or length&1:raise ValueError('invalid bounded name')
            item.update(path=memory(pointer,length).decode('utf-16-le'),attributes=obj.hex(),unicode_string=desc.hex())
        except Exception as error:item['name_error']=repr(error)
        state['calls'].append(item);save();step(pc)
    state['frame']=frame('directory-create-end')
except BaseException as error:state['error']=repr(error);raise
finally:
    state['helper_unchanged']=helper_sha==hashlib.sha256(helper.read_bytes()).hexdigest();save()
    for address in list(armed):
        try:remove(address)
        except Exception:pass
    try:send('c')
    except Exception:pass
