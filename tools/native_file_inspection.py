# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Read-only, ELF-bound inspection of a Native file-provider call."""
import hashlib,json,re,struct,subprocess,socket,shutil,os,time
from pathlib import Path
from native_input_inspection import capture_native_input

def locate_native_text(out,data,symbols,qmp_call=None):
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
    q=None;stream=None
    if qmp_call is None:
        q=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM);q.settimeout(15);q.connect(endpoint);stream=q.makefile('rwb',buffering=0);json.loads(stream.readline())
        def call(name,args=None):
            stream.write((json.dumps({'execute':name,'arguments':args or {}})+'\n').encode())
            while True:
                answer=json.loads(stream.readline())
                if 'error' in answer:raise RuntimeError(answer)
                if 'return' in answer:return answer['return']
        call('qmp_capabilities')
    else:call=qmp_call
    temporary=out/'native-physical-search.bin';scanned=0;candidates=[]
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
        if stream is not None:stream.close()
        if q is not None:q.close()
    receipt={'scope':'Stopped VM physical RAM read; relocated instructions derive the Native alias, then live startup frames must validate it','bytes_scanned':scanned,'candidates':candidates,'elf_sha256':hashlib.sha256(data).hexdigest()}
    (out/'native-text-location.json').write_text(json.dumps(receipt,indent=2)+'\n')
    assert len({x['text_base'] for x in candidates})==1,receipt
    return candidates[0]['text_base']

def inspect_native_file(out,memory,reg,cmd,run_to,input_layout,memory_layout,run_any):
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
    native=capture_native_input(out,memory,[core],input_layout,extra_globals=('DOSBase',))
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
    if os.environ.get('AROS_NATIVE_ALLOC_TRACE')=='1':
        execbase=u64(native['globals']['SysBase']);dosbase=u64(native['globals']['DOSBase'])
        assert memory(u64(dosbase+24),32).split(b'\0')[0]==b'dos.library'
        slots=json.loads(Path(memory_layout).read_text())['vectors']
        points={u64((execbase if lib=='exec' else dosbase)+offset):name for name,lib,offset in slots}
        assert all(address and memory(address,4) for address in points)
        fat_path=os.environ.get('AROS_NATIVE_FAT_ELF');fat_bound=False
        if fat_path:
            fat=Path(fat_path).read_bytes();shoff=struct.unpack_from('<Q',fat,40)[0];size,count,names_index=struct.unpack_from('<HHH',fat,58)
            sections=[struct.unpack_from('<IIQQQQIIQQ',fat,shoff+i*size) for i in range(count)];names=sections[names_index];names=fat[names[4]:names[4]+names[5]]
            section=next(x for x in sections if names[x[0]:].split(b'\0')[0]==b'.text');fat_text=fat[section[4]:section[4]+section[5]]
            nm=subprocess.check_output(['/opt/homebrew/opt/llvm/bin/llvm-nm','-n',fat_path],text=True);fat_symbols={n:int(v,16) for v,k,n in re.findall(r'^([0-9a-f]+) ([A-Za-z]) (\S+)$',nm,re.M)}
        def cache_state(pointer):
            offsets=json.loads(Path(memory_layout).read_text())['fat_offsets'];count=int.from_bytes(memory(pointer+offsets['count'],4),'little');assert 0<count<=512
            blocks=u64(pointer+offsets['blocks']);rows=[]
            for i in range(count):
                b=u64(blocks+i*8);rows.append({'address':b,'use_count':int.from_bytes(memory(b+offsets['use_count'],4),'little'),'state':int.from_bytes(memory(b+offsets['state'],2),'little'),'number':int.from_bytes(memory(b+offsets['number'],4),'little')})
            free_head=u64(pointer+offsets['free_list'])
            return {'cache':pointer,'block_count':count,'free_list_empty':free_head==pointer+offsets['free_list']+8,'blocks':rows}
        events=[];pending=[];deadline=time.monotonic()+15
        for _ in range(256):
            pc,stop=run_any(set(points)|{x['caller'] for x in pending}|{core['x30']})
            if pc==core['x30']:break
            if pc in points:
                event={'kind':'entry','name':points[pc],'pc':pc,'caller':reg('x30'),'sp':reg('sp'),'args':[reg('x'+str(i)) for i in range(4)]}
                if event['name']=='AllocVecPooled' and 0x40000000<=event['args'][0]<0x80000000:
                    event['pool_header']=memory(event['args'][0],128).hex()
                if fat_path and not fat_bound and event['name']=='AllocVecPooled' and event['args'][1]==136:
                    # This exact frozen handler returns from its136-byte LockFile
                    # allocation at0x37e8. Both call instruction and cache code
                    # must match before interpreting a derived loaded address.
                    base=event['caller']-0x37e8
                    try:
                        match=memory(base+0x37d0,28)==fat_text[0x37d0:0x37ec] and memory(base+fat_symbols['Cache_GetBlock'],32)==fat_text[fat_symbols['Cache_GetBlock']:fat_symbols['Cache_GetBlock']+32]
                    except Exception:match=False
                    if match:
                        points[base+fat_symbols['Cache_GetBlock']]='Cache_GetBlock';fat_bound=True
                        proof['fat_binding']={'text_base':base,'elf_sha256':hashlib.sha256(fat).hexdigest(),'path':fat_path,'validated_call_return':event['caller']}
                if event['name']=='Cache_GetBlock':event['cache_state']=cache_state(event['args'][0])
                pending.append(event);events.append(event)
            else:
                previous=next((x for x in reversed(pending) if x['caller']==pc and x['sp']==reg('sp')),None)
                if not previous:
                    events.append({'kind':'bounded-stop','pc':pc,'stop':stop});break
                events.append({'kind':'return','name':previous['name'],'caller':pc,'sp':reg('sp'),'result':reg('x0')});pending.remove(previous)
            (out/'native-allocation-trace.json').write_text(json.dumps(events,indent=2)+'\n')
            if time.monotonic()>deadline:break
            assert cmd('s').startswith('T')
        (out/'native-allocation-trace.json').write_text(json.dumps(events,indent=2)+'\n')
        if reg('pc')!=core['x30']:
            proof['result']='BOUNDED_NATIVE_ALLOCATION_TRACE';proof['trace_events']=len(events)
            (out/'native-file-inspection.json').write_text(json.dumps(proof,indent=2)+'\n')
            raise RuntimeError(('bounded native allocation trace',len(events)))
    else:run_to(core['x30'])
    proof['status']=reg('x0')&0xffffffff;proof['after']=snapshot()
    proof['result']='INDEPENDENT_NATIVE_FILE_RETURN'
    (out/'native-file-inspection.json').write_text(json.dumps(proof,indent=2)+'\n')
    return proof
