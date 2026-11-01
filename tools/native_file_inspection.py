# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Read-only, ELF-bound inspection of a Native file-provider call."""
import hashlib,json,re,struct,subprocess,socket,shutil
from pathlib import Path
from native_input_inspection import capture_native_input

def locate_native_text(out,data,symbols):
    sections=[struct.unpack_from('<IIQQQQIIQQ',data,struct.unpack_from('<Q',data,40)[0]+i*struct.unpack_from('<H',data,58)[0]) for i in range(struct.unpack_from('<H',data,60)[0])]
    names=sections[struct.unpack_from('<H',data,62)[0]];names=data[names[4]:names[4]+names[5]]
    text=next(x for x in sections if names[x[0]:].split(b'\0')[0]==b'.text');body=data[text[4]:text[4]+text[5]]
    signature=body[symbols['main']:symbols['main']+32]
    reloc=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-readobj','--relocations',str(out/'WineBootstrap')],text=True).split('.rela.text {',1)[1].split('\n  }',1)[0]
    entries=[(int(o,16),int(g),int(a,16)) for o,g,a in re.findall(r'0x([0-9A-F]+) R_AARCH64_MOVW_UABS_G([0-3])(?:_NC)? \.text 0x([0-9A-F]+)',reloc)]
    first=entries[0][2];parts={}
    for offset,group,addend in entries:
        if addend==first:parts.setdefault(group,offset)
    assert len(parts)==4
    command=json.loads((out/'runtime/command.json').read_text());endpoint=command[command.index('-qmp')+1].split(',')[0][5:]
    q=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM);q.settimeout(15);q.connect(endpoint);stream=q.makefile('rwb',buffering=0);json.loads(stream.readline())
    def call(name,args=None):
        stream.write((json.dumps({'execute':name,'arguments':args or {}})+'\n').encode())
        while True:
            answer=json.loads(stream.readline())
            if 'error' in answer:raise RuntimeError(answer)
            if 'return' in answer:return answer['return']
    call('qmp_capabilities');temporary=out/'native-physical-search.bin';scanned=0;candidates=[]
    try:
        for address in range(0x40000000,0x80000000,32*1024*1024):
            assert shutil.disk_usage(out).free>96*1024*1024
            call('pmemsave',{'val':address,'size':32*1024*1024,'filename':str(temporary.resolve())})
            block=temporary.read_bytes();temporary.unlink();scanned+=len(block);pos=block.find(signature)
            while pos>=0:
                origin=pos-symbols['main']
                if origin>=0 and origin+max(parts.values())+4<=len(block):
                    value=0;registers=set();valid=True
                    for group,offset in parts.items():
                        instruction=struct.unpack_from('<I',block,origin+offset)[0]
                        valid &= instruction&0xff800000 in (0xd2800000,0xf2800000)
                        value|=((instruction>>5)&65535)<<(16*group);registers.add(instruction&31)
                    base=value-first
                    if valid and len(registers)==1 and 0x400000000000<=base<1<<48:
                        candidates.append({'text_base':base,'physical_text':address+origin})
                pos=block.find(signature,pos+1)
            if candidates:break
    finally:
        if temporary.exists():temporary.unlink()
        stream.close();q.close()
    receipt={'scope':'Stopped VM physical RAM read; relocated instructions derive the Native alias, then live startup frames must validate it','bytes_scanned':scanned,'candidates':candidates,'elf_sha256':hashlib.sha256(data).hexdigest()}
    (out/'native-text-location.json').write_text(json.dumps(receipt,indent=2)+'\n')
    assert len({x['text_base'] for x in candidates})==1,receipt
    return candidates[0]['text_base']

def inspect_native_file(out,memory,reg,cmd,run_to,input_layout,memory_layout):
    elf=out/'WineBootstrap';data=elf.read_bytes()
    nm=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-nm','-n',str(elf)],text=True)
    symbols={n:int(v,16) for v,k,n in re.findall(r'^([0-9a-f]+) ([A-Za-z]) (\S+)$',nm,re.M)}
    hint=locate_native_text(out,data,symbols)
    target=hint+symbols['open_file']
    assert cmd('Hc-1')=='OK'
    run_to(target)
    # The physical locator supplies a breakpoint address. Startup frames and
    # live instructions independently bind this run before interpreting data.
    core={n:reg(n) for n in ['pc','sp','x29','x30','x0','x1','x2','x3']}
    frames=[];fp=core['x29'];seen=set()
    while 0x40000000<=fp<0x80000000 and not fp&15 and fp not in seen and len(frames)<32:
        seen.add(fp);previous,lr=struct.unpack('<QQ',memory(fp,16));frames.append({'fp':fp,'lr':lr});fp=previous
    core['frames']=frames
    native=capture_native_input(out,memory,[core],input_layout)
    assert native['text_base']==hint and core['pc']==target
    offsets=json.loads(Path(memory_layout).read_text())['offsets']
    def u64(p):return int.from_bytes(memory(p,8),'little')
    def snapshot():
        execbase=u64(native['globals']['SysBase']);head=execbase+offsets['exec_memlist'];p=u64(head);seen=set();headers=[]
        while p and u64(p+offsets['mh_next']) and p not in seen and len(headers)<64:
            seen.add(p);lower=u64(p+offsets['mh_lower']);upper=u64(p+offsets['mh_upper']);free=u64(p+offsets['mh_free'])
            assert lower<=upper and free<=upper-lower,(p,lower,upper,free)
            name=u64(p+offsets['mh_name'])
            headers.append({'header':p,'lower':lower,'upper':upper,'free':free,'name':memory(name,96).split(b'\0')[0].decode(errors='replace') if name else ''})
            p=u64(p+offsets['mh_next'])
        regions=sorted((x['lower'],x['upper']) for x in headers)
        assert all(regions[i-1][1]<=regions[i][0] for i in range(1,len(regions)))
        name=u64(execbase+24) if execbase else 0
        return {'execbase':execbase,'exec_name':memory(name,64).split(b'\0')[0].decode(errors='replace') if name else '', 'raw_header':memory(execbase,96).hex(),'raw_memlist':memory(head,32).hex(),'terminated_at':p,'complete_memlist':bool(p and headers and len(headers)<64),'headers':headers,'free_sampled_lower_bound':sum(x['free'] for x in headers)}
    proof={'scope':'Independent Native open_file entry/return, no guest calls or memory writes','elf_sha256':hashlib.sha256(data).hexdigest(),'layout_sha256':hashlib.sha256(Path(memory_layout).read_bytes()).hexdigest(),'validated_text_base':hint,'target':target,'entry':core,'relative_path':memory(core['x1'],128).split(b'\0')[0].decode(),'native_state':native,'before':snapshot()}
    (out/'native-file-inspection.json').write_text(json.dumps(proof,indent=2)+'\n')
    run_to(core['x30'])
    proof['status']=reg('x0')&0xffffffff;proof['after']=snapshot()
    proof['result']='INDEPENDENT_NATIVE_FILE_RETURN'
    (out/'native-file-inspection.json').write_text(json.dumps(proof,indent=2)+'\n')
    return proof
