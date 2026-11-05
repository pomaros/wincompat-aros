# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Declare an owned qualification loader reservation before final disk assembly."""
import hashlib,json,runpy,shutil,struct,subprocess,sys
from pathlib import Path
BASE=Path(__file__).resolve().parents[2]
BUNDLE=BASE/'pomaros-vm/tools/arosbundle'
GENERATION=BASE/'pomaros-vm/tools/boot_generation.py'
SCHEMA=BASE/'pomaros-vm/boot/abi/bundle.json'
def sha(path):
    with path.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
def inputs():return [Path(__file__).resolve(),BUNDLE,GENERATION,SCHEMA]
def configure_bundle(data,mib):
    if mib not in (128,256,384,512,1024,2048):raise ValueError('unsupported qualification reservation')
    code=runpy.run_path(str(BUNDLE));before=code['verify_bundle'](data)
    kernels=[i for i,e in enumerate(before) if e['type']==code['TYPE']['kernel']]
    if len(kernels)!=1:raise ValueError('exactly one loader reservation required')
    index=kernels[0];header=code['HEADER'].unpack_from(data)
    offset=header[7]+index*header[6]+16
    changed=bytearray(data);struct.pack_into('<Q',changed,offset,mib*1024*1024)
    changed[64:96]=code['bundle_digest'](changed);changed=bytes(changed)
    after=code['verify_bundle'](changed)
    assert len(before)==len(after) and offset>=96
    for i,(old,new) in enumerate(zip(before,after)):
        expected=dict(old)
        if i==index:expected['memory_size']=mib*1024*1024
        assert new==expected,'unexpected component metadata change'
    assert data[:64]==changed[:64] and data[96:offset]==changed[96:offset]
    assert data[offset+8:]==changed[offset+8:],'component payload changed'
    return changed,{'stage2_memory_mib':mib,'previous_memory_bytes':before[index]['memory_size'],
        'payloads_unchanged':True,'before_sha256':hashlib.sha256(data).hexdigest(),
        'bundle_sha256':hashlib.sha256(changed).hexdigest()}
def prepare(esp,out,mib):
    esp=esp.resolve();out=out.resolve();out.mkdir(exist_ok=False)
    path=esp/'AROS/GEN0.BND';provenance=esp/'provenance.json'
    guest=json.loads(provenance.read_text());data=path.read_bytes()
    assert guest['bundle_sha256']==hashlib.sha256(data).hexdigest()
    changed,profile=configure_bundle(data,mib)
    frozen={str(p):sha(p) for p in inputs()}
    path.write_bytes(changed)
    command=[sys.executable,str(GENERATION),'create','--bundle',str(path),'--sequence','1',
        '--slot','0','--state','accepted','--output',str(out/'BOOT0.ID')]
    result=subprocess.run(command,capture_output=True,text=True,timeout=60)
    (out/'generation.log').write_text(result.stdout+result.stderr);result.check_returncode()
    shutil.copy2(out/'BOOT0.ID',esp/'AROS/BOOT0.ID')
    assert frozen=={str(p):sha(p) for p in inputs()}
    receipt=out/'profile.json';receipt.write_text(json.dumps({'result':'PROFILE_PACKAGED_NOT_EXECUTED',
        **profile,'inputs':frozen,'generation_command':command},indent=2)+'\n')
    guest['bundle_sha256']=profile['bundle_sha256']
    guest['qualification_profile']={**profile,'receipt':str(receipt),'receipt_sha256':sha(receipt)}
    guest['inputs'].update(frozen);guest['inputs'][str(receipt)]=sha(receipt)
    provenance.write_text(json.dumps(guest,indent=2)+'\n')
    return guest['qualification_profile']
