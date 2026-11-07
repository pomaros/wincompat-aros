#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Build and supervise restricted-task proofs with explicit coherent or mixed inputs."""
import sys
import argparse
import fcntl
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import signal
import shutil
import socket
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT.parent


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--wine-native-keyboard',action='store_true',help='experimental keyboard-only Native source for actual Wine consumer; no mouse or deactivation qualification')
    p.add_argument('--wine-native-events',action='store_true',help='experimental owned native IDCMP source/driver wake proof; no hardware translation qualification')
    p.add_argument('--wine-nls-dir',type=Path,help='inject pinned Wine locale/case/1252/437 data for the initial en-US profile')
    p.add_argument('--wine-nls-codepage',type=int,action='append',default=[],help='stage an additional pinned c_NNN.nls codepage; repeat for the application profile')
    p.add_argument('--wine-argument',action='append',default=[],help='one Windows command-line argument; repeat for the actual application')
    p.add_argument('--wine-image-path',help='absolute C: image identity for an actual application')
    p.add_argument('--wine-build-only',action='store_true',help='compile WineBootstrap/WineRun for delivery to an existing development VM; no disk or VM creation')
    p.add_argument('--wine-debug-loader',action='store_true',help='enable real Wine ERR and module/loaddll TRACE in the shared PEB debug-options page')
    p.add_argument('--wine-application-dir',type=Path,help='regular application tree staged beside --wine-image-path in the private WORK image')
    p.add_argument('--wine-prefix-profile',type=Path,help='explicit isolated Windows environment/directories and owned Software registry keys')
    p.add_argument('--wine-font',action='append',default=[],metavar='NAME.ttf',help='install/register an unmodified font and corresponding source/license from the selected Wine tree')
    p.add_argument('--wine-server-refusals',action='store_true',help='bounded diagnostic of copied server NOT_SUPPORTED/NOT_IMPLEMENTED/INVALID_PARAMETER replies')
    p.add_argument('--wine-named-events',action='store_true',help='experimental controller-local named events and owned counted names')
    p.add_argument('--wine-unix-helpers',action='store_true',help='experimental typed host helpers; no general Unix library execution')
    p.add_argument('--wine-network-bsp',type=Path,help='explicit experimental native CPU0 network probe/configuration directory; requires typed helpers')
    p.add_argument('--wine-ca-bundle',type=Path,help='explicit public CA PEM bundle for the typed crypt32 root provider')
    p.add_argument('--wine-wow64-dll',type=Path,action='append',default=[],help='inject a pinned I386 DLL into disposable windows/syswow64; requires WoW64')
    p.add_argument('--wine-system-dll',type=Path,action='append',default=[],help='inject a pinned DLL into the disposable C:windows/system32 directory; repeat per DLL')
    p.add_argument('--wine-wow64-ntdll',type=Path,help='experimental x86 WoW64 startup with this PE32 ntdll; does not establish launcher compatibility')
    p.add_argument('--build', type=Path, default=BASE/'Build/pomaros-vm-common-reference')
    p.add_argument('--resources', type=Path, required=True)
    p.add_argument('--source', type=Path, required=True)
    p.add_argument('--probe-source', type=Path, help='clean test-only revision; production tree must match --source exactly')
    p.add_argument('--kernel', type=Path, required=True)
    p.add_argument('--stage2', type=Path, required=True)
    p.add_argument('--runtime-library',action='append',default=[],metavar='NAME.library=PATH',help='stage a native demand-loaded library in isolated LIBS; diagnostic delta only')
    p.add_argument('--diagnostic-component',action='append',default=[],metavar='NAME=PATH',help='explicit component delta over a verified base; never a coherent verdict')
    p.add_argument('--coherent', action='store_true', help='require a coherent SDK and matching packaged image')
    p.add_argument('--remote-retire-proof', action='store_true', help='two-CPU native removal prerequisite; does not exercise restricted admission')
    p.add_argument('--stack-proof', action='store_true', help='require invalid-stack recovery through all three scheduling SVCs')
    p.add_argument('--reserved-fault-proof', action='store_true', help='require API v25 first-commit fault repair and stale reservation refusal')
    p.add_argument('--wait-proof', action='store_true', help='require API v26 native/peer wait wake, parked cancellation and context preservation')
    p.add_argument('--suspend-proof', action='store_true', help='require API v27 CPU-bound counted suspension and independent wait ordering')
    p.add_argument('--timeout-proof', action='store_true', help='require API v28 timed waits, suspended expiration and cancellation')
    p.add_argument('--combined-proof', action='store_true', help='require combined domains, shared/private mappings, repaired faults, waits and close under worker leases')
    p.add_argument('--context-proof', action='store_true', help='require full saved-register comparisons across yields, callbacks and fault resumption')
    p.add_argument('--shared-code-proof', action='store_true', help='require API v24 shared execution, rewriting, alias conflicts and SMP migration')
    p.add_argument('--continuation-proof', action='store_true', help='require API v23 dynamic fault/callback continuations and stale-code refusals')
    p.add_argument('--dynamic-code-proof', action='store_true', help='require API v22 private code publication, rewrite and SMP execution')
    p.add_argument('--large-code-proof', action='store_true', help='require API v21 multi-page immutable code and cross-page fault handler')
    p.add_argument('--large-stack-proof', action='store_true', help='require API v20 explicit stack sizes, repair and guards')
    p.add_argument('--task-list-proof', action='store_true', help='require SMP task-list iteration during 128 native thread lifetimes')
    p.add_argument('--dynamic-table-proof', action='store_true', help='require API v19 sparse mappings with table replenishment')
    p.add_argument('--dynamic-thread-proof', action='store_true', help='require API v18 thirty-two concurrent contexts and held workers')
    p.add_argument('--keep-runtime-image',action='store_true',help='retain our isolated runtime disk for read-only artifact extraction; caller cleans under its profile lock')
    p.add_argument('--dynamic-domain-proof', action='store_true', help='require API v17 twelve-domain allocation and cleanup')
    p.add_argument('--region-fault-proof', action='store_true', help='require API v16 dynamic-region guard/write fault repair')
    p.add_argument('--exception-proof', action='store_true', help='require API33 synchronous exception delivery, denial while active and restore continuation')
    p.add_argument('--jit-proof', action='store_true', help='require API34 JIT pages: written, flushed and executed, data/code transitions, RWX mode on the VM')
    p.add_argument('--venus-sdk',type=Path,help='AROS tree of a build with venusrenderer.library, vulkan.hidd and lavapipe.hidd: the controller serves Venus (API35)')
    p.add_argument('--wine-console-text',help='exact console line the Windows process prints (without newline), verified in place of the W-CON line')
    p.add_argument('--wine-env',action='append',default=[],metavar='KEY=VALUE',help='environment variable of the Windows process (exploration)')
    p.add_argument('--wine-window-reference',action='store_true',help='with --venus-sdk: the AROS window must match the exact image of tests/w-gfx/d3d12tri_reference.h, pixel by pixel, after each of three frames the Wine driver presents')
    p.add_argument('--wine-window-reference-diagonal',type=int,choices=[62,63],default=63,help='native expected triangle diagonal;62 is an explicit negative control, leaving the Windows executable unchanged')
    p.add_argument('--wine-console-class-cache',choices=['present','absent','observe'],default='present',help='require full/absent fixture cache, or record custom workload cache before strict zero-resource teardown')
    p.add_argument('--wine-console-threads',type=int,help='worker threads the Windows process joins, in place of the W-CON count')
    p.add_argument('--shared-view-proof', action='store_true', help='require API35 native views of shared objects: both directions, one view, refusals, orphan reaping')
    p.add_argument('--shared-memory-proof', action='store_true', help='require API v15 shared backing, views and orphan reclamation')
    p.add_argument('--shared-copy-proof', action='store_true', help='require API31 controller copies, read-only guest visibility and owner/executable refusals')
    p.add_argument('--memory-proof', action='store_true', help='require API v14 private memory lifecycle and guard workload')
    p.add_argument('--domain-proof', action='store_true', help='require API v13 shared domains, migration, CPU-bound cancellation and controller retirement')
    p.add_argument('--fault-stack-proof', action='store_true', help='require API v10+ alternate fault stack, guards, nested fault and handler lifetime workload')
    p.add_argument('--lifecycle-proof', action='store_true', help='require denial of native slot lifecycle SVCs with the owner/stack workload')
    p.add_argument('--smp-restricted', action='store_true', help='require actual two-CPU restricted migration and full service/lifetime workload')
    p.add_argument('--owner-proof', action='store_true', help='require external owner retirement and retained backing reclamation')
    p.add_argument('--retirement-proof', action='store_true', help='require external native worker removal and lease reclamation')
    p.add_argument('--lifetime-proof', action='store_true', help='require cancellation and close-drain results')
    p.add_argument('--fault-proof', action='store_true', help='require validated fault resumption within callbacks')
    p.add_argument('--callback-proof', action='store_true', help='require worker callback and reentry results')
    p.add_argument('--service-proof', action='store_true', help='require native worker and owned-buffer results')
    p.add_argument('--debugger-script', type=Path, help='bounded exploratory GDB script; receives port and output path')
    p.add_argument('--suspend-context-proof', action='store_true', help='require complete stable context across asynchronous CPU-bound suspension')
    p.add_argument('--native-context-proof', action='store_true', help='require native caller ABI preservation on normal and cancelled returns')
    p.add_argument('--restore-context-proof', action='store_true', help='require API30 complete caller-supplied ARM64 context restoration and refusal')
    p.add_argument('--wine-bootstrap-dll', type=Path, help='coherent two-CPU diagnostic executing RtlCompareMemory in a relocated Wine ARM64 ntdll PE')
    p.add_argument('--wine-dispatcher', type=Path, help='Wine AROS ARM64 dispatcher source; extends the DLL diagnostic with NT transport')
    p.add_argument('--low-address-proof', action='store_true', help='require API29 low fixed-address isolation, protection and lifecycle coverage')
    p.add_argument('--wine-virtual', type=Path, help='Wine AROS virtual.c backend; requires dispatcher and exercises real NT VM calls')
    p.add_argument('--wine-server-atoms', action='store_true', help='enable native global and user atom operations; requires server transport and pinned NLS data')
    p.add_argument('--wine-shared-session', action='store_true', help='provision the real named session backing; requires API31 and a Wine process')
    p.add_argument('--wine-server-transport', action='store_true', help='enable copied Wine server transactions; no server provider yet')
    p.add_argument('--wine-heap', action='store_true', help='execute real Wine heap create/zero allocation/free; requires virtual backend')
    p.add_argument('--wine-query', action='store_true', help='query actual Wine image and heap via NtQueryVirtualMemory; requires heap diagnostic')
    p.add_argument('--wine-clipboard-device',type=Path,help='explicit cancellable Native clipboard device for asynchronous publication')
    p.add_argument('--wine-clipboard-device-receipt',type=Path,help='isolated device build receipt; requires clipboard device')
    p.add_argument('--wine-loader-memory',type=int,choices=[128,256,384,512],help='diagnostic-only stage-two reservation MiB; original image/pins preserved')
    p.add_argument('--wine-native-api',type=int,choices=[31,32,33,34,35],default=31,help='explicit SDK Native API selection;32 uses domain-owned work without a kernel override;33 requires a receipted --kernel-delta and registers the exception entry;34 adds JIT pages (PAGE_EXECUTE_READWRITE) when the kernel has a JIT mode;35 adds native views of shared objects')
    p.add_argument('--wine-cpu',metavar='MASK',help='console fixture built with --cpu: W-CPU workload; MASK is the four-digit hex SIMD set the pinned translator advertises and the fixture verifies (0000 on ARM64)')
    p.add_argument('--wine-exceptions',action='store_true',help='console fixture built with --exceptions: vectored access-violation and breakpoint continuation; requires Native API33')
    p.add_argument('--wine-native-clipboard',action='store_true',help='use the exact clipboard device already supplied by the coherent SDK/distribution')
    p.add_argument('--wine-domain-work',type=Path,help='receipted API32 kernel build; select owned-domain work with matching header')
    p.add_argument('--kernel-delta',type=Path,help='receipted kernel build from tools/build-restricted-domain-kernel.py; the restricted workload compiles against its header')
    p.add_argument('--wine-pair',action='store_true',help='two simultaneous session-qualified Windows document instances')
    p.add_argument('--wine-session',help='bounded lowercase session identity passed through Native launcher to Windows parameters')
    p.add_argument('--wine-document',action='store_true',help='strict physical editor document roundtrip and independent Native verification')
    p.add_argument('--wine-clipboard-roundtrip',action='store_true',help='independent Native publication during real EDIT session')
    p.add_argument('--wine-clipboard-native-proof',action='store_true',help='strict GUI fixture Native unit0 reread after Windows producer exits')
    p.add_argument('--wine-clipboard-library',type=Path,help='resident shared clipboard library with matching build receipt; requires server classes')
    p.add_argument('--wine-native-pointer',action='store_true',help='enable Native movement/buttons for the real Wine mouse consumer; requires keyboard profile')
    p.add_argument('--wine-gui-lifecycle',action='store_true',help='strict typed editor/system-close output and generic zero-resource rundown; preserves console profile')
    p.add_argument('--wine-process', type=Path, help='exploratory real Wine loader startup with this console PE; unsupported calls stop for debugger')
    p.add_argument('--wine-arm64ec',action='store_true',help='explicit hybrid Wine/Box64EC x64 console profile; no ARM64 fallback')
    p.add_argument('--x64-translator',choices=['box64ec','fex'],default='box64ec',help='ARM64EC emulator DLL registered as the amd64 translator')
    p.add_argument('--fex-evidence',type=Path,default=ROOT/'docs/desktop/fex-build-evidence.json',help='build evidence binding libarm64ecfex.dll to the pinned FEX source')
    p.add_argument('--box64ec-evidence',type=Path,default=ROOT/'docs/desktop/box64ec-build-evidence.json',help='build evidence binding the box64ec.dll hash to the pinned upstream source (and downstream queue)')
    p.add_argument('--wine-server-classes',action='store_true',help='native session classes; requires atoms and shared session')
    p.add_argument('--wine-tls-proof',action='store_true',help='require real process-wide TLS clear and complete transaction drain')
    a = p.parse_args()
    if (a.wine_build_only or a.wine_debug_loader) and not a.wine_process:p.error('Wine development options require --wine-process')
    if a.wine_console_class_cache=='observe' and not (a.wine_process and a.wine_console_text is not None):p.error('observed cache mode requires a custom console process and exact stdout contract')
    if a.wine_console_class_cache=='observe' and (a.wine_exceptions or a.wine_arm64ec or a.venus_sdk):p.error('selected exception/translator/graphics fixture has its own cache contract')
    application_files={};application_directories=[];application_identity={}
    if a.wine_argument and not a.wine_image_path:p.error('application arguments require --wine-image-path')
    if a.wine_application_dir and not (a.wine_process and a.wine_image_path):p.error('application tree requires process and image identity')
    if a.wine_image_path:
        value=a.wine_image_path
        if not a.wine_process or not value.startswith('C:\\') or len(value)>240 or any(ord(c)<32 or ord(c)>126 or c in ':*?<>|"/' for c in value[2:]) or any(x in ('','.','..') for x in value[3:].split('\\')):p.error('invalid absolute C: application image path')
        directory=value.rsplit('\\',1)[0]+'\\'
        if any(len(x)>1024 or any(ord(c)<32 for c in x) for x in a.wine_argument):p.error('invalid application argument')
        application_identity={'image_path':value,'current_directory':directory,'command_line':subprocess.list2cmdline([value,*a.wine_argument])}
    if a.wine_application_dir:
        app=a.wine_application_dir.resolve(strict=True)
        if not app.is_dir():p.error('application source is not a directory')
        entry=app/a.wine_image_path.rsplit('\\',1)[1]
        if not entry.is_file() or entry.resolve()!=a.wine_process.resolve():p.error('application entry does not match selected PE')
        destination=application_identity['current_directory'][3:].replace('\\','/').rstrip('/')
        if not destination:p.error('application tree requires a private directory below C:')
        folded=set();total=0
        for source in sorted(app.rglob('*')):
            if source.is_symlink() or not (source.is_file() or source.is_dir()):p.error('application tree contains a link or special file')
            name=source.relative_to(app).as_posix()
            if any(ord(c)<32 or ord(c)>126 or c in ':\\*?<>|"=' for c in name) or any(x in ('','.','..') for x in name.split('/')):p.error('invalid application relative name')
            dest=destination+'/'+name
            if dest.casefold() in folded:p.error('case-colliding application paths')
            folded.add(dest.casefold())
            if len(folded)>8192:p.error('application tree exceeds8192 entries')
            if source.is_dir():application_directories.append(dest)
            else:
                total+=source.stat().st_size
                if total>1024**3:p.error('application tree exceeds1GiB')
                application_files[dest]=source
        parts=destination.split('/')
        application_directories=['/'.join(parts[:n]) for n in range(1,len(parts)+1)]+application_directories
    prefix_profile={};prefix_directories=[];prefix_keys=[];prefix_values=[];prefix_path=None
    if a.wine_prefix_profile:
        if not a.wine_process:p.error('--wine-prefix-profile requires a Windows process')
        prefix_path=a.wine_prefix_profile.resolve(strict=True)
        prefix_profile=json.loads(prefix_path.read_text())
        if not isinstance(prefix_profile,dict) or set(prefix_profile)!={'schema_version','name','environment','directories','registry_owned_keys','registry_values'} or prefix_profile['schema_version']!=2:
            p.error('invalid prefix profile schema')
        if not isinstance(prefix_profile['name'],str) or not re.fullmatch('[a-z][a-z0-9-]{0,31}',prefix_profile['name']):p.error('invalid prefix profile name')
        environment=prefix_profile['environment']
        if not isinstance(environment,dict) or len(environment)>64:p.error('invalid prefix environment')
        merged={}
        for key,value in [*environment.items(),*(tuple(x.partition('=')[::2]) for x in a.wine_env)]:
            if not isinstance(key,str) or not re.fullmatch(r'[A-Za-z_][A-Za-z0-9_()]*',key) or not isinstance(value,str) or any(ord(c)<32 or ord(c)>126 or c=='|' for c in value):p.error('invalid prefix environment pair')
            merged[key.casefold()]=(key,value)
        a.wine_env=[key+'='+value for key,value in merged.values()]
        if sum(len(x)+1 for x in a.wine_env)+1>1024:p.error('prefix environment exceeds native buffer')
        directories=prefix_profile['directories'];prefix_keys=prefix_profile['registry_owned_keys']
        if not isinstance(directories,list) or len(directories)>128:p.error('invalid prefix directory list')
        for directory in directories:
            if not isinstance(directory,str) or len(directory)>240 or any(ord(c)<32 or ord(c)>126 or c in ':\\|' for c in directory) or any(part in ('','.','..') for part in directory.split('/')):p.error('invalid relative prefix directory')
            parts=directory.split('/')
            for count in range(1,len(parts)+1):
                item='/'.join(parts[:count])
                if item not in prefix_directories:prefix_directories.append(item)
        if not isinstance(prefix_keys,list) or not 1<=len(prefix_keys)<=64:p.error('invalid prefix owned-key list')
        for key in prefix_keys:
            if not isinstance(key,str) or not key.startswith('\\Registry\\Machine\\Software\\') or len(key)>1024 or key.endswith('\\') or '\\\\' in key or any(ord(c)<32 or ord(c)>126 or c=='/' for c in key):p.error('prefix ownership is limited to explicit Software keys')
        prefix_values=prefix_profile['registry_values']
        if not isinstance(prefix_values,list) or len(prefix_values)>128:p.error('invalid prefix registry values')
        seen_values=set()
        for value in prefix_values:
            if not isinstance(value,dict) or set(value)!={'key','name','type','data'}:p.error('invalid prefix registry value fields')
            key=value['key'];name=value['name'];kind=value['type'];data=value['data'];separator=chr(92)
            if not isinstance(key,str) or len(key)>1024 or key.endswith(separator) or separator*2 in key or any(ord(c)<32 or ord(c)>126 or c=='/' for c in key):p.error('invalid prefix registry value key')
            if not any(key.casefold()==root.casefold() or key.casefold().startswith(root.casefold()+separator) for root in prefix_keys):p.error('prefix registry value is outside owned keys')
            if not isinstance(name,str) or len(name)>255 or any(ord(c)<32 or ord(c)>126 for c in name):p.error('invalid prefix registry value name')
            identity=(key.casefold(),name.casefold())
            if identity in seen_values:p.error('duplicate prefix registry value')
            seen_values.add(identity)
            if kind=='REG_SZ':
                if not isinstance(data,str) or len(data)>2048 or any(ord(c)<32 or ord(c)>126 for c in data):p.error('invalid prefix registry string')
            elif kind=='REG_DWORD':
                if type(data) is not int or not 0<=data<=0xffffffff:p.error('invalid prefix registry DWORD')
            else:p.error('unsupported prefix registry value type')
    if a.wine_wow64_ntdll and (not a.wine_process or a.wine_arm64ec or a.wine_pair or a.wine_gui_lifecycle):p.error('WoW64 exploration requires one x86 process and excludes ARM64EC/GUI fixture modes')
    if a.wine_window_reference_diagonal!=63 and not a.wine_window_reference:p.error('negative diagonal requires --wine-window-reference')
    gui_output=json.loads((ROOT/'tests/w-gui/lifecycle-output.h').read_text().split('#define WGUI_LIFECYCLE_OUTPUT ',1)[1].splitlines()[0])
    gui_bytes=len(gui_output.encode('ascii'))
    console_output=('[W-XLT] x64 file=roundtrip threads=2 synchronized=1 joined=2' if a.wine_arm64ec else '[W-CON] ARM64 file=roundtrip threads=2 synchronized=1 joined=2')+(' av=1 brk=1' if a.wine_exceptions else '')+((' cpu=1 order=1'+(' x87=1' if a.wine_arm64ec else '')+f' simd=0x{a.wine_cpu}') if a.wine_cpu is not None else '')+' PASS\n'
    if a.wine_console_text is not None:console_output=a.wine_console_text+'\n'
    console_bytes=len(console_output.encode('ascii'))
    console_threads=2+(8 if a.wine_cpu is not None else 0)
    if a.wine_console_threads is not None:console_threads=a.wine_console_threads
    if a.venus_sdk and (a.wine_native_api<35 or not a.kernel_delta):p.error('--venus-sdk requires --wine-native-api 35 and its --kernel-delta')
    if a.wine_native_api!=31 and not a.wine_process:p.error('Native API selection requires a Windows process profile')
    if a.wine_arm64ec and (not a.wine_process or a.wine_gui_lifecycle or a.wine_pair):p.error('ARM64EC requires a console process and excludes ARM64 GUI/pair profiles')
    if a.wine_gui_lifecycle and not (a.wine_process and a.wine_native_keyboard and a.wine_server_classes and a.debugger_script):
        p.error('--wine-gui-lifecycle requires a process, native keyboard, classes and an input observer')
    if a.wine_gui_lifecycle and os.environ.get('AROS_CLOSE_PROBE'):
        p.error('GUI lifecycle cannot inspect application pages after process teardown')
    if bool(a.wine_clipboard_device)!=bool(a.wine_clipboard_device_receipt):p.error('clipboard device and receipt must be supplied together')
    if a.wine_native_clipboard and (not a.coherent or not a.wine_clipboard_library or a.wine_clipboard_device):p.error('packaged Native clipboard requires coherent distribution/library and excludes component override')
    if a.wine_clipboard_device and not a.wine_clipboard_library:p.error('clipboard device requires resident clipboard library')
    if a.wine_clipboard_native_proof and not ((a.wine_clipboard_device or a.wine_native_clipboard) and a.wine_gui_lifecycle and os.environ.get('AROS_NATIVE_CLIPBOARD_PROOF')=='1'):
        p.error('Native clipboard reread requires the strict clipboard GUI fixture and device')
    if a.wine_loader_memory and not a.wine_domain_work:p.error('loader memory diagnostic requires the explicit domain-work kernel profile')
    if a.exception_proof and not a.kernel_delta:p.error('--exception-proof requires a receipted --kernel-delta supplying API33')
    if a.jit_proof and not a.kernel_delta:p.error('--jit-proof requires a receipted --kernel-delta supplying API34')
    if a.shared_view_proof and not a.kernel_delta:p.error('--shared-view-proof requires a receipted --kernel-delta supplying API35')
    if a.wine_native_api>=33 and not (a.kernel_delta and a.wine_process):p.error('Native API33 and later require a receipted --kernel-delta and a Windows process')
    if a.wine_cpu is not None and (not a.wine_exceptions or not re.fullmatch('[0-9a-f]{4}',a.wine_cpu)):p.error('--wine-cpu requires --wine-exceptions and a four-digit lowercase hex mask')
    if a.wine_exceptions and (a.wine_native_api<33 or a.wine_gui_lifecycle or a.wine_pair):p.error('--wine-exceptions requires Native API33 or later and the console process profile')
    if a.kernel_delta and (a.wine_domain_work or not a.coherent):p.error('--kernel-delta requires a verified coherent base and excludes --wine-domain-work')
    if a.wine_pair and (not a.wine_document or a.wine_session or a.wine_clipboard_native_proof):p.error('pair requires documents and its own session/observer profile')
    if a.wine_session and (not a.wine_document or not re.fullmatch('[a-z]{1,32}',a.wine_session)):p.error('session requires document fixture and1..32 lowercase letters')
    if a.wine_document and not (a.wine_gui_lifecycle and os.environ.get('AROS_NATIVE_DOCUMENT_PROOF')=='1' and not a.wine_clipboard_roundtrip):p.error('document fixture requires strict GUI observer and separate inbound clipboard profile')
    if a.wine_clipboard_roundtrip and not (a.wine_clipboard_native_proof and os.environ.get('AROS_NATIVE_CLIPBOARD_ROUNDTRIP')=='1'):p.error('roundtrip requires Native verification and matching observer mode')
    if a.wine_clipboard_library and not a.wine_server_classes:p.error('--wine-clipboard-library requires --wine-server-classes')
    if a.wine_native_pointer and not a.wine_native_keyboard:p.error('--wine-native-pointer requires --wine-native-keyboard')
    diagnostic_components={}
    for spec in a.diagnostic_component:
        name,separator,path=spec.partition('=')
        if not separator or not re.fullmatch(r'[A-Za-z0-9_.-]+',name) or name in diagnostic_components:
            p.error('diagnostic component requires a unique bundle NAME=PATH')
        diagnostic_components[name]=Path(path).resolve(strict=True)
        if not diagnostic_components[name].is_file():p.error('diagnostic component must be a file')
    if diagnostic_components and not a.coherent:p.error('diagnostic component deltas require a verified coherent base')
    if a.runtime_library and not a.coherent:p.error('runtime library deltas require a verified coherent base')
    runtime_libraries={}
    if len(a.runtime_library)>16:p.error('runtime library list exceeds16')
    for spec in a.runtime_library:
        name,separator,path=spec.partition('=')
        if not separator or not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_.-]*\.library',name) or name.casefold() in {n.casefold() for n in runtime_libraries} or name.casefold()=='pomclipboard.library':
            p.error('runtime library requires a unique non-reserved NAME.library=PATH')
        library=Path(path).resolve(strict=True)
        if not library.is_file():p.error('runtime library must be a file')
        header=library.read_bytes()[:20]
        if len(header)!=20 or header[:7]!=b'\x7fELF\x02\x01\x01' or int.from_bytes(header[18:20],'little')!=183:
            p.error('runtime library must be native little-endian AArch64 ELF')
        runtime_libraries[name]=library

    if a.wine_native_keyboard and a.wine_native_events:p.error('choose keyboard consumer or raw source proof')
    if a.wine_native_keyboard and not a.wine_server_classes:p.error('--wine-native-keyboard requires --wine-server-classes')
    if a.wine_native_events and not a.wine_server_classes:p.error('--wine-native-events requires --wine-server-classes')
    if a.wine_tls_proof and not a.wine_process:p.error('--wine-tls-proof requires --wine-process')
    if a.wine_server_refusals and not (a.wine_process and a.wine_server_classes):p.error('--wine-server-refusals requires a process and GUI server classes')
    if a.wine_named_events and not a.wine_process:p.error('--wine-named-events requires --wine-process')
    if a.wine_unix_helpers and not a.wine_process:p.error('--wine-unix-helpers requires --wine-process')
    if a.wine_network_bsp and not (a.wine_unix_helpers and a.wine_process):p.error('--wine-network-bsp requires --wine-process and --wine-unix-helpers')
    if a.wine_ca_bundle and not (a.wine_unix_helpers and a.wine_nls_dir):p.error('--wine-ca-bundle requires --wine-unix-helpers and --wine-nls-dir')
    wine_modules={}
    wow_modules={}
    wine_data={}
    wine_fonts={};wine_font_sources={};wine_font_names={}
    if a.wine_font and not (a.wine_process and a.wine_nls_dir and a.wine_server_classes):p.error('--wine-font requires process/NLS/GUI classes')
    if len(a.wine_font)>32 or len({name.casefold() for name in a.wine_font})!=len(a.wine_font):p.error('font list must be unique and bounded to32')
    if a.wine_server_classes and (not a.wine_server_atoms or not a.wine_shared_session):p.error('--wine-server-classes requires --wine-server-atoms and --wine-shared-session')
    if a.wine_shared_session and not a.wine_process:p.error('--wine-shared-session requires --wine-process')
    if a.wine_server_atoms and (not a.wine_server_transport or not a.wine_nls_dir):p.error('--wine-server-atoms requires --wine-server-transport and --wine-nls-dir')
    if a.wine_server_transport and not a.wine_process:p.error('--wine-server-transport requires --wine-process')
    if a.wine_nls_dir and not a.wine_process:p.error('--wine-nls-dir requires --wine-process')
    if a.wine_nls_codepage and not a.wine_nls_dir:p.error('--wine-nls-codepage requires --wine-nls-dir')
    if any(cp<1 or cp>65535 for cp in a.wine_nls_codepage):p.error('NLS codepages must be in 1..65535')
    if a.wine_system_dll and not a.wine_process:p.error('--wine-system-dll requires --wine-process')
    for item in a.wine_system_dll:
        module=item.resolve(strict=True);name=module.name.lower()
        if not re.fullmatch(r'[a-z0-9_.-]+\.dll',name) or name in wine_modules:p.error('invalid or duplicate system DLL name')
        if module.read_bytes()[:2]!=b'MZ':p.error('system DLL must be a PE file')
        wine_modules[name]=module
    if a.wine_wow64_dll and not a.wine_wow64_ntdll:p.error('--wine-wow64-dll requires --wine-wow64-ntdll')
    for item in a.wine_wow64_dll:
        module=item.resolve(strict=True);name=module.name.lower();data=module.read_bytes()
        if not re.fullmatch(r'[a-z0-9_.-]+\.(dll|drv)',name) or name in wow_modules:p.error('invalid or duplicate WoW64 DLL name')
        offset=int.from_bytes(data[60:64],'little') if len(data)>=64 else len(data)
        if data[:2]!=b'MZ' or data[offset:offset+6]!=b'PE\0\0\x4c\x01':p.error('WoW64 DLL must be I386 PE')
        wow_modules[name]=module
    translator_dll={'box64ec':'box64ec.dll','fex':'libarm64ecfex.dll'}[a.x64_translator]
    translator_evidence=(a.box64ec_evidence if a.x64_translator=='box64ec' else a.fex_evidence).resolve()
    if a.wine_arm64ec:
        interpreter=json.loads(translator_evidence.read_text())
        pinned=next(x for x in json.loads((ROOT/'sources.lock.json').read_text())['sources'] if x['name']==('box64' if a.x64_translator=='box64ec' else 'fex'))
        if interpreter['source_commit']!=pinned['commit'] or translator_dll not in wine_modules or sha(wine_modules[translator_dll])!=interpreter['binary']['sha256']:p.error('ARM64EC requires the pinned and evidenced translator build')

    if a.wine_process and (not a.wine_virtual or not a.wine_heap or a.wine_query): p.error('--wine-process requires virtual/heap layout checks and excludes query diagnostic')
    if a.wine_query and not a.wine_heap: p.error('--wine-query requires --wine-heap')
    if a.wine_heap and not a.wine_virtual: p.error('--wine-heap requires --wine-virtual')
    if a.wine_virtual and not a.wine_dispatcher: p.error('--wine-virtual requires --wine-dispatcher')
    if a.low_address_proof and not a.memory_proof: p.error('--low-address-proof requires --memory-proof')
    if a.wine_dispatcher and not a.wine_bootstrap_dll: p.error('--wine-dispatcher requires --wine-bootstrap-dll')
    if a.wine_bootstrap_dll and (not a.coherent or a.probe_source or a.smp_restricted or any(value for key,value in vars(a).items() if key.endswith('_proof') and key not in ('wine_tls_proof','wine_clipboard_native_proof'))):
        p.error('--wine-bootstrap-dll requires coherent mode and is separate from restricted proof flags')
    if a.restore_context_proof and not a.native_context_proof:
        p.error('--restore-context-proof requires --native-context-proof')
    if a.native_context_proof and not a.suspend_context_proof:
        p.error('--native-context-proof requires --suspend-context-proof')
    if a.suspend_context_proof and not a.context_proof:
        p.error('--suspend-context-proof requires --context-proof')
    if a.smp_restricted and (not a.lifecycle_proof or a.remote_retire_proof):
        p.error('--smp-restricted requires the restricted lifecycle workload')
    smp = a.remote_retire_proof or a.smp_restricted or bool(a.wine_bootstrap_dll)
    if a.context_proof and not a.combined_proof:
        p.error('--context-proof requires --combined-proof')
    if a.combined_proof and not a.timeout_proof:
        p.error('--combined-proof requires --timeout-proof')
    if a.timeout_proof and not a.suspend_proof:
        p.error('--timeout-proof requires --suspend-proof')
    if a.suspend_proof and not a.wait_proof:
        p.error('--suspend-proof requires --wait-proof')
    if a.wait_proof and not a.reserved_fault_proof:
        p.error('--wait-proof requires --reserved-fault-proof')
    if a.reserved_fault_proof and not a.shared_code_proof:
        p.error('--reserved-fault-proof requires --shared-code-proof')
    if a.shared_code_proof and not a.continuation_proof:
        p.error('--shared-code-proof requires --continuation-proof')
    if a.continuation_proof and not a.dynamic_code_proof:
        p.error('--continuation-proof requires --dynamic-code-proof')
    if a.dynamic_code_proof and not (a.large_code_proof and a.smp_restricted):
        p.error('--dynamic-code-proof requires --large-code-proof --smp-restricted')
    if a.large_code_proof and not a.large_stack_proof:
        p.error('--large-code-proof requires --large-stack-proof')
    if a.large_stack_proof and not a.dynamic_table_proof:
        p.error('--large-stack-proof requires --dynamic-table-proof')
    if a.task_list_proof and not (a.dynamic_table_proof and a.smp_restricted):
        p.error('--task-list-proof requires --dynamic-table-proof --smp-restricted')
    if a.dynamic_table_proof and not a.dynamic_thread_proof:
        p.error('--dynamic-table-proof requires --dynamic-thread-proof')
    if a.dynamic_thread_proof and not a.dynamic_domain_proof:
        p.error('--dynamic-thread-proof requires --dynamic-domain-proof')
    if a.dynamic_domain_proof and not a.region_fault_proof:
        p.error('--dynamic-domain-proof requires --region-fault-proof')
    if a.region_fault_proof and not a.shared_memory_proof:
        p.error('--region-fault-proof requires --shared-memory-proof')
    if a.shared_copy_proof and not a.shared_memory_proof:
        p.error('--shared-copy-proof requires --shared-memory-proof')
    if a.shared_memory_proof and not a.memory_proof:
        p.error('--shared-memory-proof requires --memory-proof')
    if a.memory_proof and not a.domain_proof:
        p.error('--memory-proof requires --domain-proof')
    if a.domain_proof and not a.fault_stack_proof:
        p.error('--domain-proof requires --fault-stack-proof and the full lifecycle workload')
    if a.fault_stack_proof and not a.lifecycle_proof:
        p.error('--fault-stack-proof requires --lifecycle-proof --stack-proof --owner-proof')
    if a.lifecycle_proof and not a.stack_proof:
        p.error('--lifecycle-proof requires --stack-proof --owner-proof')
    if a.stack_proof and (not a.owner_proof or a.remote_retire_proof):
        p.error('--stack-proof extends the restricted --owner-proof workload')
    if a.remote_retire_proof and any((a.owner_proof, a.retirement_proof, a.lifetime_proof, a.fault_proof, a.callback_proof, a.service_proof)):
        p.error('native remote retirement is a separate workload')
    out = a.out.resolve(); build = a.build.resolve(); res = a.resources.resolve()
    if out.exists(): p.error('use a fresh output directory')
    core = a.source.resolve(); probe_core = (a.probe_source or a.source).resolve()
    probe_relative = 'developer/debug/test/kernel/'+('remote_retire_vm' if a.remote_retire_proof else 'restricted_vm')
    source = probe_core/probe_relative
    probe, runner = ('RemoteRetire','RemoteRun') if a.remote_retire_proof else ('RestrictedTasks','RestrictedRun')
    if a.wine_bootstrap_dll:
        source=ROOT/'src/aros';probe,runner='WineBootstrap','WineRun'
        wine_dll=a.wine_bootstrap_dll.resolve(strict=True)
        wine_process=a.wine_process.resolve(strict=True) if a.wine_process else None
        wine_dispatcher=a.wine_dispatcher.resolve(strict=True) if a.wine_dispatcher else None
        wine_virtual=a.wine_virtual.resolve(strict=True) if a.wine_virtual else None
        wow64_ntdll=a.wine_wow64_ntdll.resolve(strict=True) if a.wine_wow64_ntdll else None
        if a.wine_process:
            wine_root=wine_virtual.parents[3]
            if subprocess.check_output(['git','status','--porcelain'],cwd=wine_root): p.error('commit Wine backend before process exploration')
            wine_backend_commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=wine_root,text=True).strip()
            version_match=re.fullmatch(r'Wine version ([0-9A-Za-z.+~-]+)',(wine_root/'VERSION').read_text().strip())
            if not version_match: p.error('unrecognized Wine VERSION')
            if a.wine_nls_dir:
                if a.wine_nls_dir.resolve(strict=True)!=(wine_root/'nls').resolve():p.error('NLS inputs must come from the clean pinned Wine tree')
                nls_names=['locale.nls','l_intl.nls','sortdefault.nls','normnfc.nls','normnfd.nls','normnfkc.nls','normnfkd.nls','normidna.nls']+[f'c_{cp:03d}.nls' for cp in sorted({1252,437,*a.wine_nls_codepage})]
                wine_data={name:(wine_root/'nls'/name).resolve(strict=True) for name in nls_names}
                if a.wine_ca_bundle:wine_data['cacert.pem']=a.wine_ca_bundle.resolve(strict=True)
            wine_version=version_match[1]
            wine_build='wine-'+wine_version+'-aros-'+wine_backend_commit[:12]
            for name in a.wine_font:
                if not re.fullmatch(r'[A-Za-z0-9_.-]{1,64}\.ttf',name):p.error('font must be a simple Wine TTF filename')
                font=(wine_root/'fonts'/name).resolve(strict=True);notice=font.with_suffix('.sfd').resolve(strict=True)
                if not 0<font.stat().st_size<=16*1024*1024:p.error('font size outside profile bound')
                match=re.search(r'^FullName: (.+)$',notice.read_text(),re.M)
                if not match or not re.fullmatch(r'[ -~]{1,100}',match[1]):p.error('font requires an ASCII FullName in its corresponding Wine source')
                wine_fonts[name]=font;wine_font_names[name]=match[1]+' (TrueType)'
                wine_font_sources['windows/fonts/source/'+notice.name]=notice
            if wine_fonts:wine_font_sources['windows/fonts/source/COPYING.LIB']=(wine_root/'COPYING.LIB').resolve(strict=True)
    cpus = 2 if smp else 1
    mapping = core/'rom/kernel/mapping'; cross = BASE/'aros-crosstools'
    sdk = build/'bin/apple-aarch64/AROS/Developer'; host = build/'bin/darwin-aarch64/tools'
    harness = BASE/'pomaros-native/tools/qemu-product-check'
    qmp_tool = BASE/'pomaros-qemu/tools/qualify.py'
    meta = json.loads((build/'vm-build-environment.json').read_text())
    configure = json.loads((build/'vm-configure-command.json').read_text())
    if ('--enable-target-variant=smp' in configure) != smp:
        p.error('workload and configured Exec ABI differ')
    provenance = json.loads((res/'provenance.json').read_text())
    revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=core,text=True).strip()
    probe_revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=probe_core,text=True).strip()
    if a.probe_source:
        if subprocess.check_output(['git','status','--porcelain'],cwd=probe_core):
            p.error('separate probe source must be clean')
        changed=subprocess.check_output(['git','diff','--name-only',revision,probe_revision],cwd=probe_core,text=True).splitlines()
        if any(not path.startswith(probe_relative+'/') for path in changed):
            p.error('separate probe revision changes production inputs')
    if meta['source_revision'] != revision: p.error('SDK source identity mismatch')
    delta_path=build/'DEVELOPMENT-DELTA.json'
    if a.coherent:
        if delta_path.exists(): p.error('coherent proof refuses a diagnostic SDK')
        if provenance['guest']['source_revision'] != revision:
            p.error('coherent image and SDK source mismatch')
        if subprocess.check_output(['git','status','--porcelain'],cwd=core):
            p.error('coherent source must be clean')
        delta=None
    else:
        if not delta_path.exists(): p.error('diagnostic mode requires DEVELOPMENT-DELTA.json')
        delta=json.loads(delta_path.read_text())
        if delta['source_revision'] != revision or delta.get('kernel_build_exit') != 0:
            p.error('diagnostic source identity or build result mismatch')
    kernel=a.kernel.resolve(strict=True)
    if kernel != (build/'bin/apple-aarch64/AROS/boot/apple/Devs/kernel.resource').resolve():
        p.error('kernel override must be the rebuilt diagnostic kernel')
    stage2=a.stage2.resolve(strict=True)
    if stage2 != (build/'bin/apple-aarch64/gen/arch/aarch64-apple/bootstrap/aros-apple-stage2-test.bin').resolve():
        p.error('stage2 must match the diagnostic kernel build')
    if not a.wine_build_only:
        if a.coherent:
            package_inputs={}
            for recorded,digest in provenance['guest']['inputs'].items():
                identity=str(Path(recorded).resolve(strict=True))
                if identity in package_inputs and package_inputs[identity]!=digest:
                    p.error('conflicting packaged input aliases: '+recorded)
                package_inputs[identity]=digest
            for component in [kernel,stage2]:
                if package_inputs.get(str(component)) != sha(component):
                    p.error('coherent image component differs from SDK: '+str(component))
            for path,digest in package_inputs.items():
                if sha(Path(path)) != digest: p.error('packaged input changed: '+path)
        elif sha(kernel) != delta.get('kernel_sha256') or sha(stage2) != delta.get('stage2_sha256'):
            p.error('rebuilt component identities differ from the diagnostic receipt')
    qualification_profile=provenance['guest'].get('qualification_profile')
    if qualification_profile:
        profile_receipt=Path(qualification_profile['receipt']).resolve(strict=True)
        if sha(profile_receipt)!=qualification_profile['receipt_sha256']:
            p.error('qualification profile receipt differs from packaged provenance')
        profile_data=json.loads(profile_receipt.read_text())
        if profile_data.get('result')!='PROFILE_PACKAGED_NOT_EXECUTED' or not profile_data.get('payloads_unchanged') or profile_data.get('stage2_memory_mib') not in (128,256,384,512,1024,2048):
            p.error('unsupported packaged qualification profile')
        for key in ('stage2_memory_mib','previous_memory_bytes','payloads_unchanged','before_sha256','bundle_sha256'):
            if profile_data[key]!=qualification_profile[key]:p.error('qualification profile metadata mismatch: '+key)
        if qualification_profile['bundle_sha256']!=provenance['guest']['bundle_sha256']:
            p.error('qualification profile bundle identity mismatch')
    paired = {}
    if smp and not a.coherent:
        for name, relative, key in [('exec.library','boot/apple/Libs/exec.library','exec_sha256'),
                                    ('task.resource','Devs/task.resource','task_sha256')]:
            component = build/'bin/apple-aarch64/AROS'/relative
            if sha(component) != delta.get(key): p.error('paired bridge component mismatch: '+name)
            paired[name] = component
    if meta['source_lock']['CORE_X18_POLICY'] != 'unrestricted': p.error('guest x18 ABI required')
    if subprocess.check_output(['git','status','--porcelain','--','arch/aarch64-apple','developer/debug/test/kernel/restricted_vm'],cwd=core):
        p.error('commit core inputs first')
    out.mkdir(parents=True)
    profile_lock=(out/'profile.lock').open('x')
    fcntl.flock(profile_lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
    font_header=None
    if wine_fonts:
        font_header=out/'wine-font-profile.h'
        rows=[('{'+json.dumps(wine_font_names[name])+','+json.dumps('C:\\windows\\fonts\\'+name)+'}') for name in wine_fonts]
        font_header.write_text('/* SPDX-License-Identifier: MIT\n * Copyright (c) 2026 John Knipper */\n#define WCON_SYSTEM_FONT_COUNT '+str(len(rows))+'\nstatic const char *const wcon_system_fonts[][2]={'+','.join(rows)+'};\n')
    result = {'result':'FAIL', 'scope':('single-CPU coherent AROS integration; not full W-ISO acceptance' if a.coherent else 'single-CPU mixed-build restricted admission diagnostic; not coherent W-ISO qualification'),
        'coherent':a.coherent,
        'probe_source_commit':probe_revision,
        'production_source_commit':revision,
        'base_image_commit':provenance['guest']['source_revision'], 'kernel_override':None if a.coherent else str(kernel), 'stage2_override':None if a.coherent else str(stage2),
        'sdk_core_commit':meta['source_revision'], 'sdk_metadata':meta, 'development_delta':delta, 'accel':'tcg', 'cpus':cpus}
    if qualification_profile:result['qualification_profile']=qualification_profile
    if a.remote_retire_proof:
        result['scope'] = 'two-CPU native remote retirement prerequisite; restricted SMP not exercised'
    if a.smp_restricted:
        result['scope'] = ('coherent two-CPU AROS restricted migration and service/lifetime integration'
            if a.coherent else 'two-CPU restricted migration and service/lifetime diagnostic; not coherent qualification')
    if a.wine_bootstrap_dll:
        result['scope']='coherent AROS execution of relocated Wine ntdll pure function; not Windows console or full W-CON acceptance'
        result['wine_dll_sha256']=sha(wine_dll)
        if wine_dispatcher:
            result['scope']='coherent AROS Wine ntdll NT scalar transport and scheduler yield; not Windows console or full W-CON acceptance'
            result['wine_dispatcher_sha256']=sha(wine_dispatcher)
        if wine_virtual:
            result['scope']='coherent AROS Wine NT virtual-memory allocation/decommit/recommit/release with guest stack parameters; not full W-CON'
            result['wine_virtual_sha256']=sha(wine_virtual)
    if a.wine_process:
        result['scope']=('EXPLORATORY real Wine Windows console; debugger capture requires review' if a.debugger_script else 'coherent AROS execution of genuine Windows ARM64 console through Wine: file, two threads, independently reread stdout and drained shutdown')
        if a.wine_wow64_ntdll:result['scope']='EXPLORATORY WoW64 startup; no Battle.net UI or native hardware acceptance'
        result['wine_metadata']={'version':wine_version,'build':wine_build,'backend_commit':wine_backend_commit}
        result['wine_nls_data']={name:{'path':str(path),'sha256':sha(path)} for name,path in wine_data.items() if name.endswith('.nls')}
        if a.wine_ca_bundle:result['wine_ca_bundle']={'path':str(a.wine_ca_bundle.resolve()),'sha256':sha(a.wine_ca_bundle),'scope':'public-root snapshots only; not X.509 or HTTPS acceptance'}
        result['wine_wow64_dlls']={name:{'path':str(path),'sha256':sha(path)} for name,path in wow_modules.items()}
        result['wine_system_dlls']={name:{'path':str(path),'sha256':sha(path)} for name,path in wine_modules.items()}
    prefix_header=None
    if prefix_path:
        prefix_header=out/'windows-prefix-profile.h'
        prefix_header.write_text('#define WCON_PREFIX_PROFILE_COUNT '+str(len(prefix_keys))+'\nstatic const char *const wcon_prefix_profile_keys[]={'+','.join(json.dumps(x) for x in prefix_keys)+'};\n')
        header=prefix_header.read_text()+'#define WCON_PREFIX_VALUE_COUNT '+str(len(prefix_values))+'\n'
        if prefix_values:
            rows=[]
            for value in prefix_values:
                text=json.dumps(value['data']) if value['type']=='REG_SZ' else '0';number=0 if value['type']=='REG_SZ' else value['data'];kind=1 if value['type']=='REG_SZ' else 4
                rows.append('{'+','.join([json.dumps(value['key']),json.dumps(value['name']),text,str(kind),str(number)+'u'])+'}')
            header+='struct wcon_prefix_value {const char *key,*name,*text;unsigned type,number;};\nstatic const struct wcon_prefix_value wcon_prefix_values[]={'+','.join(rows)+'};\n'
        prefix_header.write_text(header)
        (out/'windows-prefix-profile.json').write_bytes(prefix_path.read_bytes())
        result['wine_prefix_profile']={'name':prefix_profile['name'],'path':str(prefix_path),'sha256':sha(prefix_path),'directories':prefix_directories,'registry_owned_keys':prefix_keys,'registry_values':prefix_values,'scope':'Owned isolated Windows profile configuration; no installation/login or persistent hive qualification'}
    libraries = ['pthread','posixc','stdcio','stdc','dos','dos64','exec','aros','autoinit','libinit','utility','amiga','arossupport']
    inputs = [kernel,stage2,source/(probe+'.c'),source/(runner+'.c'),
        sdk/'lib/startup.o',cross/'bin/clang',cross/'lib/generic/libclang_rt.builtins-aarch64.a',host/'collect-aros',
        build/'vm-build-environment.json',res/'provenance.json',res/'System.img',res/'edk2-aarch64-code.fd',harness,qmp_tool,Path(__file__).resolve()]
    if application_identity:result['application_identity']=application_identity
    if application_files:result['application_files']={name:{'source':str(path),'bytes':path.stat().st_size,'sha256':sha(path)} for name,path in application_files.items()}
    inputs += list(application_files.values())
    inputs += list(paired.values())+list(wine_modules.values())+list(wow_modules.values())+list(wine_data.values())
    if prefix_path:inputs += [prefix_path,prefix_header,out/'windows-prefix-profile.json']
    inputs += list(wine_fonts.values())+list(wine_font_sources.values())+([font_header] if font_header else [])
    if wine_fonts:result['wine_fonts']={name:{'path':str(path),'sha256':sha(path),'registry_name':wine_font_names[name],'source_sha256':sha(path.with_suffix('.sfd'))} for name,path in wine_fonts.items()}
    if not a.remote_retire_proof: inputs += [source/'payload.S']
    if a.wine_bootstrap_dll: inputs += [wine_dll,ROOT/'src/pe/image.c',ROOT/'src/pe/image.h']
    if a.wine_wow64_ntdll:
        inputs += [wow64_ntdll,wine_virtual.parent/'wow64_teb.c',wine_virtual.parent/'wow64_teb.h']
        result['wow64_ntdll']={'path':str(wow64_ntdll),'sha256':sha(wow64_ntdll),'scope':'experimental PE32 startup, not accepted application execution'}
    if a.wine_arm64ec:inputs += [ROOT/'src/pe/hybrid.c',ROOT/'tests/w-con/ec-layout.c',ROOT/'sources.lock.json',translator_evidence]
    if a.wine_unix_helpers:inputs += [wine_virtual.parent/'unixlib.c',wine_virtual.parent/'unixlib.h',ROOT/'src/certs/store.c',ROOT/'src/certs/store.h']
    if a.wine_arm64ec and a.debugger_script:inputs += [ROOT/'tools/inspect-wgui-pair.py']
    if a.wine_dispatcher: inputs += [wine_dispatcher]
    if a.wine_virtual: inputs += [wine_virtual,wine_virtual.parent/'virtual.h']
    if a.wine_heap:
        wine_include=wine_virtual.parents[3]/'include'
        inputs += [ROOT/'tests/w-con/wine-layout.c']
        inputs += sorted(x for x in wine_include.rglob('*') if x.is_file())
    if a.wine_process:
        inputs += [wine_process,source/'WineProcess.c',source/'session.h',*([source/'native-window.h',source/'native-surface.h',source/'native-input.h',ROOT/'src/surface/store.c',ROOT/'src/surface/store.h',ROOT/'src/input/events.c',ROOT/'src/input/events.h'] if a.wine_server_classes else []),source/'process-payload.S',wine_virtual.parent/'process.c',wine_virtual.parent/'process.h',wine_virtual.parent/'tests/process-layout.c',wine_virtual.parent/'file.c',wine_virtual.parent/'file.h',wine_virtual.parent/'tests/file-layout.c']
    if a.wine_process:
        inputs += [wine_virtual.parent/x for x in ['object.c','object.h','name.c','name.h','registry.c','registry.h','tests/registry-layout.c','system.c','system.h','tests/system-layout.c','token.c','token.h','tests/token-layout.c','namespace.c','namespace.h','tests/namespace-layout.c','image_info.c','image_info.h','tests/image-info-layout.c','process_info.c','process_info.h','section.c','section.h','view.c','view.h','tests/nls-layout.c','context.c','context.h','tests/context-layout.c','event.c','event.h','tests/event-layout.c','thread.c','thread.h','tests/thread-layout.c','tls.c','tls.h','tests/tls-layout.c','wait.c','wait.h','waitable.h','tests/wait-layout.c','exit.c','exit.h','realtime.c','realtime.h','kuser.c','kuser.h','tests/kuser-layout.c','luid.c','luid.h','tests/luid-layout.c']]
        if a.wine_server_transport:inputs += [wine_virtual.parent/x for x in ['server_channel.c','server_channel.h']]
        if a.wine_server_atoms:inputs += [wine_virtual.parent/x for x in ['server_atoms.c','server_atoms.h','tests/server-atoms-layout.c','semaphore.c','semaphore.h','tests/semaphore.c','atom_query.c','atom_query.h','tests/atom-query-layout.c','mutant.c','mutant.h','tests/mutant-layout.c']]
        if a.wine_server_classes:inputs += [wine_virtual.parent/x for x in ['server_classes.c','server_classes.h','tests/server-classes-layout.c','server_winstation.c','server_winstation.h','tests/server-winstation-layout.c','server_shared.c','server_shared.h','tests/server-shared-layout.c','server_desktop.c','server_desktop.h','server_region.h','server_region.c','tests/server-desktop-layout.c','server_user.c','server_user.h','tests/server-user-layout.c','server_queue.c','server_queue.h','tests/server-queue-layout.c','server_properties.c','server_properties.h','tests/server-properties-layout.c']]
        if a.wine_shared_session:inputs += [wine_virtual.parent/x for x in ['server_session.h','tests/server-session-layout.c']]
        inputs += [wine_root/'VERSION']
    if not a.wine_build_only:
        if a.coherent: inputs += [Path(x) for x in package_inputs]
        else: inputs += [delta_path]
    inputs += list(diagnostic_components.values())+list(runtime_libraries.values())
    if runtime_libraries:result['runtime_libraries']={name:{'path':str(path),'sha256':sha(path)} for name,path in runtime_libraries.items()}
    if a.debugger_script:
        inputs += [a.debugger_script.resolve(strict=True),ROOT/'tools/inspect-call-stack.py',ROOT/'tools/native_input_inspection.py',ROOT/'tools/native_file_inspection.py',ROOT/'tools/png_image.py']
        if os.environ.get('AROS_NATIVE_LAYOUT'):inputs += [Path(os.environ['AROS_NATIVE_LAYOUT']).resolve(strict=True)]
        for key in ['AROS_NATIVE_MEMORY_LAYOUT','AROS_NATIVE_FAT_ELF','AROS_EC_REFERENCE_IMAGE']:
            if os.environ.get(key):inputs += [Path(os.environ[key]).resolve(strict=True)]
    inputs += [sdk/'lib'/('lib'+x+'.a') for x in libraries]
    # Include every SDK header: the receipt binds the compile interface, not only archives.
    inputs += sorted(x for x in (sdk/'include').rglob('*') if x.is_file())
    if a.wine_process:
        inputs += [wine_virtual.parent/'alert_many.c',wine_virtual.parent/'alert_many.h']
    if a.wine_named_events:
        inputs += [wine_virtual.parent/'event_named.c']
        result['named_events']={'scope':'Controller-local ASCII named events in the fixed session-zero namespace; Local alias and per-handle rights, no cross-process/global broker or inherited handles'}
    network_files={}
    if a.wine_network_bsp:
        net=a.wine_network_bsp.resolve(strict=True);receipt=net/'build-result.json'
        evidence=json.loads(receipt.read_text())
        if evidence['result']!='NATIVE_NETWORK_PROBES_BUILT_NOT_EXECUTED' or evidence['source_revision']!=meta['source_revision']:raise RuntimeError('network SDK/source cohort mismatch')
        for name,digest in evidence['binaries'].items():
            if sha(net/name)!=digest:raise RuntimeError('network binary changed: '+name)
        for path,digest in evidence['inputs'].items():
            if sha(Path(path))!=digest:raise RuntimeError('network source/configuration changed: '+path)
        network_files={**{'System/C/'+n:net/n for n in ['WNet-Start','WNet-SMP-Run','WNet-Probe']},**{'System/System/Network/AROSTCP/db/'+n:net/n for n in ['general.config','interfaces','netdb']},'System/DNS.REQ':net/'DNS.REQ'}
        inputs += [receipt,*network_files.values(),*[Path(x) for x in evidence['inputs']],ROOT/'src/aros/native-net.h',ROOT/'src/net/dns-wire.c',ROOT/'src/net/dns-wire.h']
        result['network_bsp']={'scope':'Experimental CPU0-only native BSD and Windows IPv4 resolver; no AFD sockets, reverse/nameinfo, IPv6, TLS or unpinned SMP acceptance','source_commit':evidence['source_revision'],'receipt_sha256':sha(receipt),'files':{name:sha(path) for name,path in network_files.items()}}
    clipboard_library=None
    if a.wine_clipboard_library:
        clipboard_library=a.wine_clipboard_library.resolve(strict=True)
        receipt=clipboard_library.parent/'result.json'
        evidence=json.loads(receipt.read_text())
        if evidence['result']!='NATIVE_LIBRARY_LINKED_NOT_EXECUTED' or evidence['source_commit']!=meta['source_revision'] or evidence['binary_sha256']!=sha(clipboard_library):
            raise RuntimeError('clipboard library/source cohort mismatch')
        for name,digest in evidence['inputs'].items():
            if sha(Path(name))!=digest:raise RuntimeError('clipboard library input changed: '+name)
        inputs += [clipboard_library,receipt,*[Path(x) for x in evidence['inputs']],ROOT/'src/clipboard/service.h',wine_virtual.parent/'server_clipboard.c',wine_virtual.parent/'server_clipboard.h',wine_virtual.parent/'server_sent.c',wine_virtual.parent/'server_sent.h',wine_virtual.parent/'tests/server-sent-layout.c']
        result['clipboard_library']={'path':str(clipboard_library),'sha256':sha(clipboard_library),'receipt_sha256':sha(receipt)}
    clipboard_device=None
    if a.wine_clipboard_device:
        clipboard_device=a.wine_clipboard_device.resolve(strict=True)
        device_receipt=a.wine_clipboard_device_receipt.resolve(strict=True)
        device_evidence=json.loads(device_receipt.read_text())
        if device_evidence['result']!='AROS_CLIPBOARD_COMPONENT_LINKED_NOT_EXECUTED' or not device_evidence['baseline_equivalence'] or device_evidence['source_revision']!=meta['source_revision'] or device_evidence['binary_sha256']!=sha(clipboard_device):
            raise RuntimeError('Native clipboard component/source mismatch')
        for path,digest in device_evidence['inputs'].items():
            if sha(Path(path))!=digest:raise RuntimeError('Native clipboard component input changed: '+path)
        inputs += [clipboard_device,device_receipt,*[Path(x) for x in device_evidence['inputs']],*[ROOT/'src/clipboard'/x for x in ['worker.c','worker.h','text.c','text.h']]]
        result['clipboard_device']={'path':str(clipboard_device),'sha256':sha(clipboard_device),'receipt_sha256':sha(device_receipt),'core_candidate':device_evidence['core_candidate']}
        result['base_coherent']=bool(a.coherent);result['coherent']=False
    if a.wine_loader_memory:
        import loader_budget
        inputs += loader_budget.inputs()
    if a.wine_native_clipboard:
        clipboard_device=sdk.parent/'Devs/clipboard.device'
        manifest=provenance['guest']['distribution_files'].get('Devs/clipboard.device')
        if manifest!={'bytes':clipboard_device.stat().st_size,'sha256':sha(clipboard_device)}:
            raise RuntimeError('packaged Native clipboard differs from selected coherent SDK')
        inputs += [clipboard_device,*[ROOT/'src/clipboard'/x for x in ['worker.c','worker.h','text.c','text.h']]]
        result['clipboard_device']={'path':str(clipboard_device),'sha256':sha(clipboard_device),'kind':'coherent_distribution'}
    native_api=32 if a.wine_domain_work else a.wine_native_api
    if native_api==32 and not a.wine_domain_work:
        api_source=core/'arch/aarch64-apple/kernel/restricted.c'
        api_header=sdk/'include/aros/apple/restricted.h'
        if not re.search(r'AROSRestrictedAPI\s*=\s*\{32\s*,',api_source.read_text()) or 'take_domain' not in api_header.read_text():
            raise RuntimeError('selected source/SDK does not supply Native API32')
        inputs += [api_source,api_header]
    if native_api>=33:
        delta_header=a.kernel_delta.resolve(strict=True)/'api-include/aros/apple/restricted.h'
        if 'AROS_RESTRICTED_EXCEPTION_HANDLER' not in delta_header.read_text():raise RuntimeError('receipted kernel delta does not supply Native API33')
        if native_api==34 and "version 34's JIT pages" not in delta_header.read_text():raise RuntimeError('receipted kernel delta does not supply Native API34')
    result['native_restricted_api']=native_api
    domain_header=None;delta_include=None
    if a.wine_domain_work or a.kernel_delta:
        if a.wine_domain_work and (not a.wine_process or not a.coherent):raise RuntimeError('domain work requires a process and verified base')
        package=(a.wine_domain_work or a.kernel_delta).resolve(strict=True);receipt=package/'result.json';evidence=json.loads(receipt.read_text())
        candidate=package/'kernel-candidate.resource';domain_header=package/'api-include/aros/apple/restricted.h'
        if evidence['result']!='AROS_API32_KERNEL_LINKED_NOT_EXECUTED' or not evidence['baseline_equivalence'] or evidence['baseline_commit']!=meta['source_revision'] or evidence['reference_sha256']!=sha(kernel) or evidence['candidate_sha256']!=sha(candidate) or evidence['header_sha256']!=sha(domain_header):raise RuntimeError('domain kernel/header/cohort mismatch')
        for name,digest in evidence['inputs'].items():
            if sha(Path(name))!=digest:raise RuntimeError('domain kernel input changed: '+name)
        if 'kernel.resource' in diagnostic_components:raise RuntimeError('duplicate domain kernel override')
        diagnostic_components['kernel.resource']=candidate
        inputs += [receipt,candidate,domain_header,*[Path(x) for x in evidence['inputs']]]
        record={'receipt_sha256':sha(receipt),'kernel_sha256':sha(candidate),'header_sha256':sha(domain_header),'core_commit':evidence['core_commit']}
        if a.wine_domain_work:result['domain_work']={'version':32,**record}
        else:delta_include=package/'api-include';result['kernel_delta']=record
    if a.wine_gui_lifecycle:inputs += [ROOT/'tests/w-gui/lifecycle-output.h']
    process = None; monitor = None; log = None
    if diagnostic_components or runtime_libraries:
        result['base_coherent']=True
        result['coherent']=False
        result['scope']='Explicit component-delta diagnostic over verified base; not coherent qualification'
        result['diagnostic_components']={name:{'path':str(path),'sha256':sha(path)} for name,path in diagnostic_components.items()}
    staged_image = out/'workload-System.img'
    try:
        frozen = {str(x):sha(x) for x in inputs}
        result['input_hashes'] = frozen
        result['compiler_version'] = subprocess.check_output([str(cross/'bin/clang'),'--version'],text=True).splitlines()[0]
        result['qemu_version'] = subprocess.check_output(['/opt/homebrew/bin/qemu-system-aarch64','--version'],text=True).splitlines()[0]
        result['builds'] = []
        if a.wine_heap:
            layout_cmd=[str(cross/'bin/clang'),'--target=aarch64-windows-gnu','-fsyntax-only','-Werror','-I'+str(wine_include),'-I'+str(wine_include/'msvcrt'),str(ROOT/'tests/w-con/wine-layout.c')]
            layout=subprocess.run(layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'wine-layout-check.log').write_text(layout.stdout+layout.stderr)
            result['wine_layout_check']={'command':layout_cmd,'exit':layout.returncode}
            if layout.returncode or layout.stderr: raise RuntimeError('Wine layout check failed')
        if a.wine_process:
            tls_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/tls-layout.c')]
            tls_layout=subprocess.run(tls_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'tls-layout-check.log').write_text(tls_layout.stdout+tls_layout.stderr)
            result['tls_layout_check']={'command':tls_layout_cmd,'exit':tls_layout.returncode}
            if tls_layout.returncode or tls_layout.stderr:raise RuntimeError('TLS layout check failed')
            event_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/event-layout.c')]
            event_layout=subprocess.run(event_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'event-layout-check.log').write_text(event_layout.stdout+event_layout.stderr)
            result['event_layout_check']={'command':event_layout_cmd,'exit':event_layout.returncode}
            if event_layout.returncode or event_layout.stderr:raise RuntimeError('event layout check failed')
            wait_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/wait-layout.c')]
            wait_layout=subprocess.run(wait_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'wait-layout-check.log').write_text(wait_layout.stdout+wait_layout.stderr)
            result['wait_layout_check']={'command':wait_layout_cmd,'exit':wait_layout.returncode}
            if wait_layout.returncode or wait_layout.stderr:raise RuntimeError('wait layout check failed')
            thread_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/thread-layout.c')]
            thread_layout=subprocess.run(thread_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'thread-layout-check.log').write_text(thread_layout.stdout+thread_layout.stderr)
            result['thread_layout_check']={'command':thread_layout_cmd,'exit':thread_layout.returncode}
            if thread_layout.returncode or thread_layout.stderr:raise RuntimeError('thread layout check failed')
            context_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/context-layout.c')]
            context_layout=subprocess.run(context_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'context-layout-check.log').write_text(context_layout.stdout+context_layout.stderr)
            result['context_layout_check']={'command':context_layout_cmd,'exit':context_layout.returncode}
            if context_layout.returncode or context_layout.stderr:raise RuntimeError('context layout check failed')
            if a.wine_server_classes:
                class_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-classes-layout.c')]
                class_layout=subprocess.run(class_layout_cmd,capture_output=True,text=True,timeout=60)
                (out/'class-layout-check.log').write_text(class_layout.stdout+class_layout.stderr)
                station_command=class_layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-winstation-layout.c')]
                station_layout=subprocess.run(station_command,capture_output=True,text=True,timeout=60)
                (out/'winstation-layout-check.log').write_text(station_layout.stdout+station_layout.stderr)
                result['station_layout_check']={'command':station_command,'exit':station_layout.returncode}
                if station_layout.returncode or station_layout.stderr:raise RuntimeError('station layout failed')
                shared_command=class_layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-shared-layout.c')]
                shared_layout=subprocess.run(shared_command,capture_output=True,text=True,timeout=60)
                (out/'shared-object-layout-check.log').write_text(shared_layout.stdout+shared_layout.stderr)
                result['shared_object_layout_check']={'command':shared_command,'exit':shared_layout.returncode}
                if shared_layout.returncode or shared_layout.stderr:raise RuntimeError('shared object layout failed')
                mutant_command=class_layout_cmd[:-1]+[str(wine_virtual.parent/'tests/mutant-layout.c')]
                mutant_layout=subprocess.run(mutant_command,capture_output=True,text=True,timeout=60)
                (out/'mutant-layout-check.log').write_text(mutant_layout.stdout+mutant_layout.stderr)
                result['mutant_layout_check']={'command':mutant_command,'exit':mutant_layout.returncode}
                if mutant_layout.returncode or mutant_layout.stderr:raise RuntimeError('mutant layout failed')
                atom_query_command=class_layout_cmd[:-1]+[str(wine_virtual.parent/'tests/atom-query-layout.c')]
                atom_query_layout=subprocess.run(atom_query_command,capture_output=True,text=True,timeout=60)
                (out/'atom-query-layout-check.log').write_text(atom_query_layout.stdout+atom_query_layout.stderr)
                result['atom_query_layout_check']={'command':atom_query_command,'exit':atom_query_layout.returncode}
                if atom_query_layout.returncode or atom_query_layout.stderr:raise RuntimeError('atom query layout failed')
                property_command=class_layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-properties-layout.c')]
                property_layout=subprocess.run(property_command,capture_output=True,text=True,timeout=60)
                (out/'property-layout-check.log').write_text(property_layout.stdout+property_layout.stderr)
                result['property_layout_check']={'command':property_command,'exit':property_layout.returncode}
                if property_layout.returncode or property_layout.stderr:raise RuntimeError('property layout failed')
                queue_command=class_layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-queue-layout.c')]
                queue_layout=subprocess.run(queue_command,capture_output=True,text=True,timeout=60)
                (out/'queue-layout-check.log').write_text(queue_layout.stdout+queue_layout.stderr)
                result['queue_layout_check']={'command':queue_command,'exit':queue_layout.returncode}
                if queue_layout.returncode or queue_layout.stderr:raise RuntimeError('queue layout failed')
                if clipboard_library:
                    sent_command=class_layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-sent-layout.c')]
                    sent_layout=subprocess.run(sent_command,capture_output=True,text=True,timeout=60)
                    (out/'sent-layout-check.log').write_text(sent_layout.stdout+sent_layout.stderr)
                    result['sent_layout_check']={'command':sent_command,'exit':sent_layout.returncode}
                    if sent_layout.returncode or sent_layout.stderr:raise RuntimeError('sent layout failed')
                user_command=class_layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-user-layout.c')]
                user_layout=subprocess.run(user_command,capture_output=True,text=True,timeout=60)
                (out/'user-layout-check.log').write_text(user_layout.stdout+user_layout.stderr)
                result['user_layout_check']={'command':user_command,'exit':user_layout.returncode}
                if user_layout.returncode or user_layout.stderr:raise RuntimeError('USER layout failed')
                desktop_command=class_layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-desktop-layout.c')]
                desktop_layout=subprocess.run(desktop_command,capture_output=True,text=True,timeout=60)
                (out/'desktop-layout-check.log').write_text(desktop_layout.stdout+desktop_layout.stderr)
                result['desktop_layout_check']={'command':desktop_command,'exit':desktop_layout.returncode}
                if desktop_layout.returncode or desktop_layout.stderr:raise RuntimeError('desktop layout failed')
                result['class_layout_check']={'command':class_layout_cmd,'exit':class_layout.returncode}
                if class_layout.returncode or class_layout.stderr:raise RuntimeError('class layout check failed')
            if a.wine_shared_session:
                session_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-session-layout.c')]
                session_layout=subprocess.run(session_layout_cmd,capture_output=True,text=True,timeout=60)
                (out/'server-session-layout-check.log').write_text(session_layout.stdout+session_layout.stderr)
                result['server_session_layout_check']={'command':session_layout_cmd,'exit':session_layout.returncode}
                if session_layout.returncode or session_layout.stderr:raise RuntimeError('session layout check failed')
            if a.wine_server_atoms:
                atom_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/server-atoms-layout.c')]
                atom_layout=subprocess.run(atom_layout_cmd,capture_output=True,text=True,timeout=60)
                (out/'server-atoms-layout-check.log').write_text(atom_layout.stdout+atom_layout.stderr)
                result['server_atoms_layout_check']={'command':atom_layout_cmd,'exit':atom_layout.returncode}
                if atom_layout.returncode or atom_layout.stderr:raise RuntimeError('atom layout check failed')
            nls_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/nls-layout.c')]
            nls_layout=subprocess.run(nls_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'nls-layout-check.log').write_text(nls_layout.stdout+nls_layout.stderr)
            result['nls_layout_check']={'command':nls_layout_cmd,'exit':nls_layout.returncode}
            if nls_layout.returncode or nls_layout.stderr:raise RuntimeError('NLS layout check failed')
            process_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/process-layout.c')]
            layout=subprocess.run(process_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'process-layout-check.log').write_text(layout.stdout+layout.stderr)
            result['process_layout_check']={'command':process_layout_cmd,'exit':layout.returncode}
            if layout.returncode or layout.stderr: raise RuntimeError('process layout check failed')
            file_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/file-layout.c')]
            layout=subprocess.run(file_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'file-layout-check.log').write_text(layout.stdout+layout.stderr)
            result['file_layout_check']={'command':file_layout_cmd,'exit':layout.returncode}
            if layout.returncode or layout.stderr: raise RuntimeError('file layout check failed')
            luid_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/luid-layout.c')]
            luid_layout=subprocess.run(luid_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'luid-layout-check.log').write_text(luid_layout.stdout+luid_layout.stderr)
            if luid_layout.returncode or luid_layout.stderr:raise RuntimeError('LUID layout check failed')
            registry_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/registry-layout.c')]
            layout=subprocess.run(registry_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'registry-layout-check.log').write_text(layout.stdout+layout.stderr)
            result['registry_layout_check']={'command':registry_layout_cmd,'exit':layout.returncode}
            if layout.returncode or layout.stderr: raise RuntimeError('registry layout check failed')
            system_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/system-layout.c')]
            layout=subprocess.run(system_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'system-layout-check.log').write_text(layout.stdout+layout.stderr)
            result['system_layout_check']={'command':system_layout_cmd,'exit':layout.returncode}
            if layout.returncode or layout.stderr: raise RuntimeError('system layout check failed')
            kuser_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/kuser-layout.c')]
            layout=subprocess.run(kuser_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'kuser-layout-check.log').write_text(layout.stdout+layout.stderr)
            result['kuser_layout_check']={'command':kuser_layout_cmd,'exit':layout.returncode}
            if layout.returncode or layout.stderr:raise RuntimeError('KUSER layout check failed')
            if a.wine_arm64ec:
                ec_layout_cmd=layout_cmd[:-1]+[str(ROOT/'tests/w-con/ec-layout.c')]
                layout=subprocess.run(ec_layout_cmd,capture_output=True,text=True,timeout=60)
                (out/'ec-layout-check.log').write_text(layout.stdout+layout.stderr)
                result['ec_layout_check']={'command':ec_layout_cmd,'exit':layout.returncode}
                if layout.returncode or layout.stderr:raise RuntimeError('EC thread/process layout check failed')
            token_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/token-layout.c')]
            layout=subprocess.run(token_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'token-layout-check.log').write_text(layout.stdout+layout.stderr)
            result['token_layout_check']={'command':token_layout_cmd,'exit':layout.returncode}
            if layout.returncode or layout.stderr: raise RuntimeError('token layout check failed')
            namespace_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/namespace-layout.c')]
            layout=subprocess.run(namespace_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'namespace-layout-check.log').write_text(layout.stdout+layout.stderr)
            result['namespace_layout_check']={'command':namespace_layout_cmd,'exit':layout.returncode}
            if layout.returncode or layout.stderr: raise RuntimeError('namespace layout check failed')
            image_layout_cmd=layout_cmd[:-1]+[str(wine_virtual.parent/'tests/image-info-layout.c')]
            layout=subprocess.run(image_layout_cmd,capture_output=True,text=True,timeout=60)
            (out/'image-info-layout-check.log').write_text(layout.stdout+layout.stderr)
            result['image_info_layout_check']={'command':image_layout_cmd,'exit':layout.returncode}
            if layout.returncode or layout.stderr: raise RuntimeError('image info layout check failed')
        for name in [probe,runner]:
            sources = [str(source/(name+'.c'))]
            if name == 'RestrictedTasks': sources += [str(source/'payload.S')]
            if name == 'WineBootstrap': sources += [str(source/'payload.S'),str(ROOT/'src/pe/image.c'),'-DWCON_NTDLL_FILE="'+str(wine_dll)+'"']
            if name == 'WineBootstrap' and wine_dispatcher: sources += ['-DWCON_WINE_DISPATCHER=\"'+str(wine_dispatcher)+'\"']
            if name == 'WineBootstrap' and a.wine_heap: sources += ['-DWCON_WINE_HEAP=1']
            if name == 'WineBootstrap' and a.wine_query: sources += ['-DWCON_WINE_QUERY=1']
            if name == 'WineBootstrap' and wine_virtual: sources += [str(wine_virtual),'-I'+str(wine_virtual.parent),'-DWCON_WINE_VIRTUAL=1']
            if name == 'WineBootstrap' and a.wine_process:
                sources=[*(['-DWCON_UNIX_HELPERS',str(wine_virtual.parent/'unixlib.c'),str(ROOT/'src/certs/store.c')] if a.wine_unix_helpers else []),*(['-DWCON_NATIVE_POINTER'] if a.wine_native_pointer else []),*(['-DWCON_NATIVE_EVENTS'] if a.wine_native_events or a.wine_native_keyboard else []),*(['-DWCON_NATIVE_KEYBOARD'] if a.wine_native_keyboard else []),'-isystem',str(sdk/'include/aros/posixc'),str(source/'WineProcess.c'),*([str(ROOT/'src/surface/store.c'),str(ROOT/'src/input/events.c')] if a.wine_server_classes else []),str(source/'process-payload.S'),str(ROOT/'src/pe/image.c'),str(wine_virtual),str(wine_virtual.parent/'process.c'),str(wine_virtual.parent/'file.c'),*[str(wine_virtual.parent/x) for x in ['object.c','name.c','registry.c','system.c','token.c','namespace.c','image_info.c','process_info.c','section.c','view.c','context.c','event.c','alert_many.c','thread.c','tls.c','wait.c','exit.c','realtime.c','kuser.c','luid.c']],'-DWCON_WINE_VERSION="'+wine_version+'"','-DWCON_WINE_BUILD="'+wine_build+'"','-I'+str(wine_virtual.parent),'-DWCON_NTDLL_FILE="'+str(wine_dll)+'"','-DWCON_CONSOLE_FILE="'+str(wine_process)+'"','-DWCON_WINE_DISPATCHER="'+str(wine_dispatcher)+'"']
                if a.wine_server_refusals:sources += ['-DWCON_SERVER_REFUSALS=1']
                if a.wine_server_transport:sources += [str(wine_virtual.parent/'server_channel.c'),'-DWCON_SERVER_TRANSPORT=1']
                if a.wine_server_atoms:sources += [str(wine_virtual.parent/'server_atoms.c'),str(wine_virtual.parent/'atom_query.c'),str(wine_virtual.parent/'mutant.c'),str(wine_virtual.parent/'semaphore.c'),'-DWCON_SERVER_ATOMS=1']
                if a.wine_server_classes:sources += [str(wine_virtual.parent/'server_classes.c'),str(wine_virtual.parent/'server_winstation.c'),str(wine_virtual.parent/'server_shared.c'),str(wine_virtual.parent/'server_desktop.c'),str(wine_virtual.parent/'server_region.c'),str(wine_virtual.parent/'server_user.c'),str(wine_virtual.parent/'server_queue.c'),str(wine_virtual.parent/'server_properties.c'),'-DWCON_SERVER_CLASSES=1']
                if a.wine_shared_session:sources += ['-DWCON_SHARED_SESSION=1']
            if a.wine_named_events:
                sources += ['-DWCON_NAMED_EVENTS']
                if name=='WineBootstrap':sources += [str(wine_virtual.parent/'event_named.c')]
            if a.wine_network_bsp:
                sources += ['-DWCON_NET_BSP']
                if name=='WineBootstrap':sources += [str(ROOT/'src/net/dns-wire.c')]
            if clipboard_library:sources += [str(wine_virtual.parent/'server_clipboard.c'),str(wine_virtual.parent/'server_sent.c'),'-iquote',str(ROOT/'src/clipboard'),'-DWCON_CLIPBOARD_LIBRARY="VMWORK0:System/Libs/pomclipboard.library"']
            if clipboard_device and name=='WineBootstrap':sources += [str(ROOT/'src/clipboard/worker.c'),str(ROOT/'src/clipboard/text.c'),'-DWCON_CLIPBOARD_DEVICE="VMWORK0:System/Devs/clipboard.device"']
            if a.wine_clipboard_native_proof and name=='WineRun':sources += [str(ROOT/'src/clipboard/text.c'),'-DWGUI_CLIPBOARD_NATIVE_VERIFY']
            if a.wine_clipboard_roundtrip and name=='WineRun':sources += [str(ROOT/'src/clipboard/worker.c'),'-isystem',str(sdk/'include/aros/posixc'),'-DWGUI_CLIPBOARD_ROUNDTRIP']
            if a.wine_document and name=='WineRun':sources += ['-DWGUI_DOCUMENT_VERIFY']
            if application_identity and name=='WineBootstrap':
                for macro,key in [('WCON_IMAGE_PATH_UNITS','image_path'),('WCON_CURRENT_DIRECTORY_UNITS','current_directory'),('WCON_COMMAND_LINE_UNITS','command_line')]:
                    sources += ['-D'+macro+'={'+','.join(str(ord(c)) for c in application_identity[key])+'}']
            if a.wine_process:sources += ['-DWCON_RESTRICTED_API='+str(native_api)]
            if a.wine_wow64_ntdll and name=='WineBootstrap':sources += [str(wine_virtual.parent/'wow64_teb.c'),'-DWCON_WOW64=1','-DWCON_WOW64_NTDLL_FILE="'+str(wow64_ntdll)+'"']
            if a.wine_process and name=='WineBootstrap' and not a.wine_gui_lifecycle:sources += ['-DWCON_CONSOLE_BYTES='+str(console_bytes)]
            if (a.wine_exceptions or a.wine_console_class_cache=='absent') and name=='WineBootstrap':sources += ['-DWCON_CONSOLE_CLASSES=0','-DWCON_CONSOLE_THREADS='+str(console_threads)]
            if a.wine_console_class_cache=='observe' and name=='WineBootstrap':sources += ['-DWCON_CONSOLE_CLASSES=-1']
            if (a.wine_exceptions or a.wine_console_text is not None) and name=='WineRun':sources += ['-DWCON_CONSOLE_OUTPUT='+json.dumps(console_output)]
            if a.wine_console_threads is not None and name=='WineBootstrap':sources += ['-DWCON_CONSOLE_THREADS='+str(console_threads)]
            if prefix_header and name=='WineBootstrap':sources += ['-DWCON_PREFIX_PROFILE_FILE=\"'+str(prefix_header)+'\"']
            if font_header and name=='WineBootstrap':sources += ['-DWCON_SYSTEM_FONT_FILE="'+str(font_header)+'"']
            if a.wine_env and name=='WineBootstrap':sources += ['-DWCON_ENVIRONMENT='+json.dumps('|'.join(a.wine_env))]
            if a.venus_sdk and name=='WineRun':sources += ['-DWCON_VENUS']
            if a.venus_sdk and name=='WineBootstrap':
                sources += ['-DWCON_VENUS',*(['-DWCON_WINDOW_REFERENCE','-DW_GFX_REFERENCE_DIAGONAL='+str(a.wine_window_reference_diagonal)] if a.wine_window_reference else []),*([] if a.wine_exceptions else ['-DWCON_CONSOLE_CLASSES=0']),'-idirafter',str(a.venus_sdk.resolve()/'Developer/include'),
                            '-L'+str(a.venus_sdk.resolve()/'Developer/lib'),'-lvenusrenderer','-loop']
            if domain_header:sources += ['-DWCON_DOMAIN_HEADER=\"'+str(domain_header)+'\"']
            if a.wine_arm64ec:
                sources += ['-DWCON_ARM64EC','-DWCON_X64_TRANSLATOR="'+translator_dll+'"']
                if name=='WineBootstrap':sources += [str(ROOT/'src/pe/hybrid.c')]
            if a.wine_pair and name=='WineBootstrap':sources += ['-DWCON_PAIR_PROCESS']
            if a.wine_pair and name=='WineRun':sources += ['-DWGUI_PAIR_VERIFY','-isystem',str(sdk/'include/aros/posixc')]
            if a.wine_gui_lifecycle:sources += ['-DWGUI_LIFECYCLE']
            if a.wine_debug_loader:sources += ['-DWCON_WINE_DEBUG_LOADER']
            if delta_include: sources = ['-I'+str(delta_include)]+sources
            cmd = [str(cross/'bin/clang'),'--target=aarch64-unknown-aros','-O2','-Wall','-Wextra','-Werror','-mcmodel=large','-fno-pic','-fno-pie',
                '-isystem',str(sdk/'include/aros/stdc'),'-isystem',str(sdk/'include'),'-I'+str(mapping),'-nostartfiles','-nodefaultlibs',
                '-B'+str(host),'-L'+str(sdk/'lib'),'-L'+str(cross/'lib/generic'),str(sdk/'lib/startup.o'),*sources,'-o',str(out/name),
                '-Wl,--start-group',*['-l'+x for x in libraries],'-Wl,--end-group',*(['-lintuition','-lcybergraphics'] if a.wine_server_classes else []),'-lclang_rt.builtins-aarch64']
            b = subprocess.run(cmd,capture_output=True,text=True,timeout=60)
            (out/(name+'-build.log')).write_text(b.stdout+b.stderr)
            if b.returncode: raise RuntimeError(name+' build failed')
            result['builds'].append({'command':cmd,'binary_sha256':sha(out/name)})
        if a.wine_build_only:
            result.update(result='NATIVE_BUILT_NOT_EXECUTED',scope='Compiled native Wine development executables only; no guest execution',native_files={name:str(out/name) for name in (probe,runner)})
            (out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
            print(json.dumps({'result':result['result'],'native_files':result['native_files']}))
            return 0
        spec = importlib.util.spec_from_file_location('qmp_qualify',qmp_tool)
        module = importlib.util.module_from_spec(spec); spec.loader.exec_module(module)
        with socket.socket() as s:
            s.bind(('127.0.0.1',0)); port = s.getsockname()[1]
        runtime = out/'runtime'
        expected = r'\[ISOVM\] PASS restricted=2 yields=3072 denied=6 faulted=1 survived=1 heartbeat=[0-9]+ after_fault=[0-9]+ joined=3'
        if a.owner_proof:
            expected=expected.replace('denied=6','denied=24').replace('joined=3','joined=5 replies=402 rejected=16 callbacks=200 resumed=2 cancelled=3 worker_ack=3 close_pending=1 drained=4 removed_worker=1 removed_owners=8 reaped_owners=8 retained_pages=0')
        elif a.retirement_proof:
            expected=expected.replace('denied=6','denied=22').replace('joined=3','joined=5 replies=402 rejected=16 callbacks=200 resumed=2 cancelled=3 worker_ack=3 close_pending=1 drained=4 removed_worker=1')
        elif a.lifetime_proof:
            expected=expected.replace('denied=6','denied=20').replace('joined=3','joined=4 replies=402 rejected=16 callbacks=200 resumed=2 cancelled=3 worker_ack=3 close_pending=1 drained=3')
        elif a.fault_proof:
            expected=expected.replace('denied=6','denied=18').replace('joined=3','joined=4 replies=402 rejected=16 callbacks=200 resumed=2')
        elif a.callback_proof:
            expected=expected.replace('denied=6','denied=12').replace('joined=3','joined=4 replies=400 rejected=12 callbacks=200')
        elif a.service_proof:
            expected=expected.replace('joined=3','joined=4 replies=200 rejected=8')
        prefix = 'RETIRE' if a.remote_retire_proof else 'ISOVM'
        if a.lifecycle_proof: expected=expected.replace('denied=24','denied=32')
        if a.domain_proof: expected=expected.replace('denied=32','denied=46')
        if a.remote_retire_proof:
            expected = r'\[RETIRE\] PASS cpus=2 removed=24 compute=8 switching=8 waiting=8 controller_removed=1'
        if a.wine_bootstrap_dll:
            prefix='WCONBOOT'
            expected=r'\[WCONBOOT\] PASS wine_ntdll_pe=1 relocated=1 compared=16 mismatch=7 retained_pages=0'
            if wine_dispatcher: expected=r'\[WCONBOOT\] PASS wine_ntdll_pe=1 nt_yields=16 invalid_service=1 abi=1 retained_pages=0'
            if wine_virtual: expected=r'\[WCONBOOT\] PASS wine_ntdll_pe=1 nt_yields=16 nt_memory=4 zero_recommit=1 stack_parameters=1 invalid_service=1 retained_pages=0'
            if a.wine_heap: expected=r'\[WCONBOOT\] PASS wine_ntdll_pe=1 nt_yields=16 nt_memory=7 heap_create=1 heap_zero=512 heap_free=1 process_cleanup=1 invalid_service=1 retained_pages=0'
            if a.wine_process: expected=rf'\[WCONPROCESS\] PASS windows_arm64=1 threads_joined={console_threads} exit=0 stdout_bytes={console_bytes} pending=0 retained_pages=0'
            if a.wine_wow64_ntdll:expected=rf'\[WCONPROCESS\] PASS windows_x86=1 threads_joined={console_threads} exit=0 stdout_bytes={console_bytes} pending=0 retained_pages=0'
            if a.wine_arm64ec:expected=rf'\[WXLTPROCESS\] PASS windows_x64=1 threads_joined={console_threads} exit=0 stdout_bytes={console_bytes} pending=0 retained_pages=0'
            if a.wine_gui_lifecycle:expected=rf'\[WGUIPROCESS\] PASS windows_arm64=1 gui=1 threads_joined=0 exit=0 stdout_bytes={gui_bytes} pending=0 retained_pages=0'
            if a.wine_query: expected=r'\[WCONBOOT\] PASS wine_ntdll_pe=1 nt_yields=16 nt_memory=7 nt_query=2 image_base=1 heap_query=1 heap_create=1 heap_zero=512 heap_free=1 process_cleanup=1 invalid_service=1 retained_pages=0'
        result['service_proof']=a.service_proof or a.callback_proof or a.fault_proof or a.lifetime_proof or a.retirement_proof or a.owner_proof
        result['callback_proof']=a.callback_proof or a.fault_proof or a.lifetime_proof or a.retirement_proof or a.owner_proof
        result['fault_proof']=a.fault_proof or a.lifetime_proof or a.retirement_proof or a.owner_proof
        result['dynamic_domain_proof']=a.dynamic_domain_proof
        result['dynamic_thread_proof']=a.dynamic_thread_proof
        result['dynamic_table_proof']=a.dynamic_table_proof
        result['task_list_proof']=a.task_list_proof
        result['large_stack_proof']=a.large_stack_proof
        result['reserved_fault_proof']=a.reserved_fault_proof
        result['wait_proof']=a.wait_proof
        result['suspend_proof']=a.suspend_proof
        result['timeout_proof']=a.timeout_proof
        result['combined_proof']=a.combined_proof
        result['context_proof']=a.context_proof
        result['suspend_context_proof']=a.suspend_context_proof
        result['native_context_proof']=a.native_context_proof
        result['restore_context_proof']=a.restore_context_proof
        result['shared_code_proof']=a.shared_code_proof
        result['continuation_proof']=a.continuation_proof
        result['dynamic_code_proof']=a.dynamic_code_proof
        result['large_code_proof']=a.large_code_proof
        result['region_fault_proof']=a.region_fault_proof
        result['exception_proof']=a.exception_proof
        result['jit_proof']=a.jit_proof
        result['shared_view_proof']=a.shared_view_proof
        result['shared_memory_proof']=a.shared_memory_proof
        result['shared_copy_proof']=a.shared_copy_proof
        result['memory_proof']=a.memory_proof
        result['low_address_proof']=a.low_address_proof
        result['domain_proof']=a.domain_proof
        result['fault_stack_proof']=a.fault_stack_proof
        result['owner_proof']=a.owner_proof
        result['retirement_proof']=a.retirement_proof or a.owner_proof
        result['lifetime_proof']=a.lifetime_proof or a.retirement_proof or a.owner_proof
        run_image = res/'System.img'
        if wine_modules or wow_modules or wine_data or wine_fonts or prefix_directories or application_directories:
            # This is workload preparation, never a mutation of the qualified OS image.
            # The pinned qemu-product-check disk contract places WORK at 64 MiB.
            work_offset = 64 * 1024 * 1024
            if sys.platform=='darwin':
                subprocess.run(['/bin/cp','-c',str(run_image),str(staged_image)],check=True,timeout=30)
                if run_image.stat().st_ino==staged_image.stat().st_ino or sha(run_image)!=sha(staged_image):raise RuntimeError('isolated clone identity mismatch')
                result['workload_copy']='APFS copy-on-write clone; distinct inode and equal initial bytes'
            else:
                shutil.copyfile(run_image, staged_image)
            fixture = {'base_sha256':sha(run_image), 'work_offset':work_offset,
                       'commands':[], 'scope':'workload directories only; OS components unchanged'}
            result['workload_image'] = fixture
            env = {**os.environ, 'TZ':'UTC', 'LC_ALL':'en_US.UTF-8'}
            for directory in ('windows', 'windows/system32', *(['windows/syswow64'] if wow_modules else []), *(['windows/fonts','windows/fonts/source'] if wine_fonts else []), *prefix_directories, *application_directories):
                command = ['mmd','-i',str(staged_image)+'@@'+str(work_offset),'::/'+directory]
                check = subprocess.run(['mdir',*command[1:]],env=env,capture_output=True,text=True,timeout=30)
                if check.returncode:
                    made = subprocess.run(command,env=env,capture_output=True,text=True,timeout=30)
                    fixture['commands'].append({'command':command,'exit':made.returncode,'output':made.stdout+made.stderr})
                    if made.returncode: raise RuntimeError('could not prepare DLL workload directory')
            fixture['sha256'] = sha(staged_image)
            run_image = staged_image
        if a.wine_loader_memory:
            if run_image!=staged_image:raise RuntimeError('loader budget requires an owned workload image')
            result['loader_memory_delta']=loader_budget.prepare(staged_image,out/'loader-budget',a.wine_loader_memory)
            result['workload_image']['sha256']=sha(staged_image)
        # Debug sections only: an AROS module is ET_REL and keeps its relocations
        venus_staged=[]
        if a.venus_sdk:
            (out/'venus-staged').mkdir(exist_ok=True)
            for f in ['Devs/Drivers/vulkan.hidd','Devs/Drivers/lavapipe.hidd','Libs/venusrenderer.library']:
                venus_staged.append(out/'venus-staged'/Path(f).name)
                subprocess.run([str(ROOT.parent/'aros-crosstools/bin/llvm-strip'),'--strip-debug','-o',str(venus_staged[-1]),str(a.venus_sdk.resolve()/f)],check=True)
        cmd = [str(harness),str(runtime),'--image',str(run_image),'--firmware',str(res/'edk2-aarch64-code.fd'),
            *[arg for name,path in diagnostic_components.items() for arg in ['--component',name+'='+str(path)]],
            *([] if a.coherent else ['--component','kernel.resource='+str(kernel),'--component','aros-apple-stage2='+str(stage2)]),
            *(['--session',os.environ.get('AROS_WOW64_SESSION_SECONDS','420'),'--linger-until',r'\[WCONBOOT\] (FAIL|observed-command-rc=)|\[WCONPROCESS\] FAIL|held for debugger'] if a.wine_wow64_ntdll else []),
            *[arg for name,path in paired.items() for arg in ['--component',name+'='+str(path)]],
            '--accel','tcg','--cpus',str(cpus),*(['--memory',os.environ['AROS_VM_MEMORY']] if os.environ.get('AROS_VM_MEMORY') else []),'--timeout',os.environ.get('AROS_VM_TIMEOUT') or ('1500' if a.venus_sdk else None) or (('260' if a.wine_pair else ('190' if (os.environ.get('AROS_NATIVE_RESIZE_PROOF')=='1' or os.environ.get('AROS_NATIVE_CLIPBOARD_PROOF')=='1') else '150')) if a.wine_gui_lifecycle else ('180' if a.wine_arm64ec else ('120' if os.environ.get('AROS_NATIVE_ALLOC_TRACE')=='1' else '90'))),'--gdb',str(port),'--gdb-wait',
            *(['--keep-image'] if a.keep_runtime_image else []),
            *[arg for name,path in runtime_libraries.items() for arg in ['--file','System/Libs/'+name+'='+str(path)]],
            *(['--run','Assign LIBS: VMWORK0:System/Libs ADD'] if runtime_libraries else []),
            '--file','System/C/'+probe+'='+str(out/probe),
            '--file','System/C/'+runner+'='+str(out/runner),
            *([arg for f in venus_staged for arg in ['--file','System/Libs/'+f.name+'='+str(f)]]+
              ['--run','Assign LIBS: VMWORK0:System/Libs ADD','--session','1500','--boot-stall','150','--linger-until',r'\[WCONBOOT\] (FAIL|observed-command-rc=)|\[WXLTFILE\] FAIL|\[WCONPROCESS\] FAIL|held for debugger','--expect',r'\[WCONVENUS\] closed regions_left=0 PASS',*(['--expect',r'\[WGFXPRESENT\] frames=3 pixels=12288 window_mismatches=0'] if a.wine_window_reference else [])] if a.venus_sdk else []),
            *(['--file','System/Libs/pomclipboard.library='+str(clipboard_library),'--expect',r'\[WGUICLIPBOARD\] attached=0 library=0 PASS','--expect',r'\[WCONSENT\] threads=0 sending=0 receiving=0 PASS'] if clipboard_library else []),
            *(['--file','System/Devs/clipboard.device='+str(clipboard_device)] if clipboard_device and not a.wine_native_clipboard else []),
            *(['--expect',r'\[WGUICLIPWORKER\] exports='+('1' if a.wine_clipboard_native_proof else '[0-9]+')+r' native_version=[0-9]+ queued=0 active=0 joined=1 ports=0 requests=0 devices=0'] if clipboard_device else []),
            *(['--expect',r'\[WGUIPAIR\] PASS launched=2 joined=2 alpha_exit=0 beta_exit=0','--expect',r'\[WGUIPAIR\] resources=0 pending=0 pages=0 domains=0 shared=0','--expect',r'\[WGUISESSION\] PASS name=alpha document_verified=1','--expect',r'\[WGUISESSION\] PASS name=beta document_verified=1'] if a.wine_pair else []),
            *(['--expect',r'\[WGUISESSION\] PASS name='+a.wine_session+r' document_verified=1 stdout=VMWORK0:w-con-stdout-'+a.wine_session+r'\.txt'] if a.wine_session else []),
            *(['--expect',r'\[WGUIDOCUMENT\] PASS opened=1 edited=1 saved=1 reloaded=1 native_reread=1 bytes=26 producer_exited=1'] if a.wine_document else []),
            *(['--expect',r'\[WGUICLIPFEED\] published=1 text=Natif_on_AROS native_version=[1-9][0-9]*','--expect',r'\[WGUICLIPFEED\] joined=1 ports=0 requests=0 devices=0','--expect',r'\[WGUICLIPWORKER\].* imports=1 held=0'] if a.wine_clipboard_roundtrip else []),
            *(['--expect',r'\[WGUICLIPNATIVE\] PASS unit=0 text_bytes=13 unicode=1 legacy=1 producer_exited=1 ports=0 requests=0 devices=0'] if a.wine_clipboard_native_proof else []),
            *[arg for name,path in application_files.items() for arg in ['--file',name+'='+str(path)]],
            *[arg for name,path in {**wine_modules,**wine_data}.items() for arg in ['--file','windows/system32/'+name+'='+str(path)]],
            *[arg for name,path in wow_modules.items() for arg in ['--file','windows/syswow64/'+name+'='+str(path)]],
            *[arg for name,path in wine_fonts.items() for arg in ['--file','windows/fonts/'+name+'='+str(path)]],
            *[arg for name,path in wine_font_sources.items() for arg in ['--file',name+'='+str(path)]],
            *[arg for name,path in network_files.items() for arg in ['--file',name+'='+str(path)]],
            *(['--run','Run VMWORK0:System/C/WNet-Start','--expect',r'\[WNETNATIVE\] observer rc=0','--expect',r'\[VM\] AROSTCP DHCP DNS lookup PASS','--expect',r'\[WCONNET\] sockets=0 provider_closed=1 PASS'] if a.wine_network_bsp else []),
            *(['--linger',os.environ.get('AROS_VM_LINGER') or ('390' if a.wine_wow64_ntdll else None) or ('1400' if a.venus_sdk else None) or ('200' if a.wine_pair else ('120' if os.environ.get('AROS_NATIVE_ALLOC_TRACE')=='1' else ('130' if (os.environ.get('AROS_NATIVE_RESIZE_PROOF')=='1' or os.environ.get('AROS_NATIVE_CLIPBOARD_PROOF')=='1') else ('90' if os.environ.get('AROS_NATIVE_CLOSE')=='1' else '45'))))] if smp else []),
            '--run',('Run ' if smp else '')+'VMWORK0:System/C/'+runner+(' pair' if a.wine_pair else (' '+a.wine_session if a.wine_session else '')),
            '--expect',expected,'--expect',r'\['+prefix+r'\] observed-command-rc=0',
            *(['--expect',r'\[WXLTFILE\] bytes=32 verified=1'] if a.wine_arm64ec and not a.venus_sdk else []),
            *(['--expect',re.escape(gui_output.rstrip('\n')),'--expect',rf'\[WCONBOOT\] stdout bytes={gui_bytes} verified=1'] if a.wine_gui_lifecycle else (['--expect',re.escape(console_output.rstrip('\n')),'--expect',rf'\[WCONBOOT\] stdout bytes={console_bytes} verified=1'] if a.wine_process else [])),
            *(['--expect',r'\[WCONREG\] pending=0 bytes=0 PASS','--expect',r'\[WCONKUSER\] updates=[1-9][0-9]* readonly=1 closed=1 PASS'] if a.wine_process else []),
            *(['--expect',r'\[WGUIINPUT\] rundown enabled=1 ports=0 events=0 forced=0 errors=0 .* a_down=[1-9][0-9]* a_up=[1-9][0-9]* left_down=[1-9][0-9]* left_up=[1-9][0-9]*'] if a.wine_native_events else []),
            *(['--expect',r'\[WCONLUID\] native_cpus=2 native_ids=8192 joins=2 PASS','--expect',r'\[WCONREGION\] boolean_ops=3 preserved=1 PASS'] if a.wine_server_classes else []),
            *(['--expect',r'\[WCONTLS\] clears=[1-9][0-9]* pending=0 deferred=0 PASS'] if a.wine_tls_proof else []),
            *(['--expect',r'\[WCONMUTANT\] live=0 names=0 PASS','--expect',r'\[WCONATOM\] pending=0 PASS','--expect',(r'\[WCONPROP\] global_atoms=[0-9]+ PASS' if a.wine_gui_lifecycle else r'\[WCONPROP\] global_atoms=23 PASS'),'--expect',r'\[WCONQUEUE\] live=0 active=0 PASS','--expect',r'\[WCONTIMER\] live=0 PASS','--expect',r'\[WCONMSG\] pending=0 bytes=0 PASS','--expect',(r'\[WCONHW\] pending=0 enqueued=[0-9]+ accepted=[0-9]+ discarded=[0-9]+ window_retired=[0-9]+' if a.wine_gui_lifecycle else r'\[WCONHW\] pending=0 enqueued=[0-9]+ accepted=[0-9]+ discarded=0 window_retired=0'),'--expect',r'\[WCONUSER\] live=0 roots=0 PASS','--expect',r'\[WCONDESKTOP\] live=0 bindings=0 default=0 PASS','--expect',r'\[WCONSHARED\] live=0 slots=0 PASS','--expect',r'\[WCONWINSTA\] live=0 current=0 PASS','--expect',r'\[WCONCLASS\] live=0 poisoned=0 PASS','--expect',r'\[WGUIWINDOW\] rundown live=0 forced=0 opened=[0-9]+ closed=[0-9]+','--expect',r'\[WGUISURFACE\] rundown live=0 bytes=0 uploads=0 forced=0 pending=0 commits=[0-9]+','--expect',r'\[WGUIINPUT\] rundown enabled=[01] ports=0 events=0 forced=0 errors=0 pushed=[0-9]+ acked=[0-9]+ retired=[0-9]+'] if a.wine_server_classes else []),
            *(['--expect',r'\[WCONSESSION\] backing=1327104 closed=1 PASS'] if a.wine_shared_session else []),
            *(['--expect',r'\[ISOVM\] low-address fixed=0x7ffe0000 domains=2 zero=3 isolated=2 recommit=1 guard_fault=1 foreign=5 exclusions=4 kernel_exclusions=2 retained_pages=0 PASS'] if a.low_address_proof else []),
            *(['--expect',r'\[ISOVM\] invalid-stack yield=1 collect=1 status=1 drained=3 PASS'] if a.stack_proof else []),
            *(['--expect',r'\[ISOVM\] fault-stack alternate=1 unregister=1 active-refusal=1 nested=1 guards=2 drained=5 PASS'] if a.fault_stack_proof else []),
            *(['--expect',r'\[ISOVM\] reserved-fault cases=4 read=1 write=1 premature=4 extra_commit=1 re_reserved=1 stale_refused=2 retained_pages=0 PASS'] if a.reserved_fault_proof else []),
            *(['--expect',r'\[ISOVM\] restore-context gp=31 simd=32 fp=1 nzcv=1 stack=1 size_refused=1 retained_pages=0 PASS'] if a.restore_context_proof else []),
            *(['--expect',r'\[ISOVM\] native-return calls=4 normal=3 cancelled=1 gp=11 simd_low=8 fpcr=1 tls=1 stack=1 PASS'] if a.native_context_proof else []),
            *(['--expect',r'\[ISOVM\] suspend-context stable_gp=30 loop_result=1 simd=32 fp=1 nzcv=1 tls=1 stack=1 migrated=1 PASS'] if a.suspend_context_proof else []),
            *(['--expect',r'\[ISOVM\] context-transitions gp=30 fault_gp=31 simd=32 yields=3072 callbacks=200 faults=2 fp=1 nzcv=1 tls=1 stack=1 PASS',
               '--expect',r'\[ISOVM\] code-revisit private=2 shared=2 original_cpu=1 rewritten_values=4 PASS'] if a.context_proof else []),
            *(['--expect',r'\[ISOVM\] combined domains=2 threads=4 private_values=4 shared_slots=4 repaired=8 premature=8 waits=4 recommit_zero=4 held_workers=4 snapshots=2 no_late_write=4 retained_pages=0 PASS'] if a.combined_proof else []),
            *(['--expect',r'\[ISOVM\] timed-wait cases=4 zero=4 overflow=4 expired=2 woken=1 suspended_expiry=1 late_wake=1 closed=1 retained_pages=0 PASS',
               '--expect',r'\[ISOVM\] timed-retirement cases=1 retired=1 stale_refused=2 result_untouched=1 retained_pages=0 PASS',
               '--expect',r'\[ISOVM\] wait-context gp=30 simd=32 fp=1 nzcv=1 tls=1 stack=1 returned=9 PASS'] if a.timeout_proof else []),
            *(['--expect',r'\[ISOVM\] wait-wake domains=2 threads=4 early=2 controller=2 peer=2 foreign=6 native_refused=4 parked_close=2 contexts=6 retained_pages=0 PASS'] if a.wait_proof else []),
            *(['--expect',r'\[ISOVM\] wait-suspend wait_then_suspend=2 wake_held=2 resume_still_waiting=2 close_both=2 PASS',
               '--expect',r'\[ISOVM\] suspend cpu_bound=2 nested=2 wake_held=2 peer_publications=2 held_checks=256 resumed=1 closed=1 foreign=8 native_refused=4 retained_pages=0 PASS'] if a.suspend_proof else []),
            *(['--expect',r'\[ISOVM\] shared-code domains=2 views=3 publications=4 rewrites=1 cpus=3 conflicts=4 write_refused=2 scalar_refused=2 retained_pages=0 PASS'] if a.shared_code_proof else []),
            *(['--expect',r'\[ISOVM\] dynamic-continuations cases=10 repaired=1 callbacks=1 stale_fault=2 stale_handler=2 stale_entry=2 stale_return=2 retained_pages=0 PASS'] if a.continuation_proof else []),
            *(['--expect',r'\[ISOVM\] dynamic-code domains=2 publications=4 rewrites=2 cpus=3 write_refused=2 scalar_refused=2 retained_pages=0 PASS'] if a.dynamic_code_proof else []),
            *(['--expect',r'\[ISOVM\] large-code pages=3 domains=2 repaired=2 write_refused=1 retained_pages=0 PASS'] if a.large_code_proof else []),
            *(['--expect',r'\[ISOVM\] large-stacks stack_pages=17 fault_pages=3 repaired=1 guards=4 drained=5 PASS'] if a.large_stack_proof else []),
            *(['--expect',r'\[ISOVM\] task-list readers=2 cpus=3 created=128 joined=128 sweeps0=[1-9][0-9]* sweeps1=[1-9][0-9]* PASS'] if a.task_list_proof else []),
            *(['--expect',r'\[ISOVM\] table-growth sparse_commits=32 replenished=1 retained_pages=0 PASS'] if a.dynamic_table_proof else []),
            *(['--expect',r'\[ISOVM\] thread-growth concurrent=32 held_workers=32 joined=32 tls=32 retained_pages=0 PASS'] if a.dynamic_thread_proof else []),
            *(['--expect',r'\[ISOVM\] domain-growth domains=12 runs=12 joined=12 retained_pages=0 PASS'] if a.dynamic_domain_proof else []),
            *(['--expect',r'\[ISOVM\] replaced-fault held_handler=2 replaced_page=2 re_reserved=1 stale_resume_refused=2 retained_pages=0 PASS'] if a.region_fault_proof else []),
            *(['--expect',r'\[ISOVM\] region-fault guard_read=1 readonly_write=1 alternate_stack=2 unrepaired_refused=2 resumed=2 retained_pages=0 PASS'] if a.region_fault_proof else []),
            *(['--expect',r'\[ISOVM\] exceptions data_abort=1 brk=1 restored=2 denied_while_active=2 unregistered=1 unhandled=1 fault_stack_restore_refused=1 retained_pages=0 PASS'] if a.exception_proof else []),
            *(['--expect',r'\[ISOVM\] jit mode=2 windows=2 written_executed=4 data_fetch_refused=1 code_write_refused=1 to_code=1 retained_pages=0 PASS',
               '--expect',r'\[ISOVM\] fault-decline declined=1 delivered=1 forged_refused=1 retained_pages=0 PASS',
               '--expect',r'\[ISOVM\] high-window base=0x1000000000 private_memory=1 edge=1 outside_refused=3 PASS'] if a.jit_proof else []),
            *(['--expect',r'\[ISOVM\] shared-view native_reads=2 native_writes=2 one_view=1 copy_alias_refused=1 exec_refused=1 close_refused=1 orphan_reaped=1 retained_pages=0 PASS'] if a.shared_view_proof else []),
            *(['--expect',r'\[ISOVM\] shared-memory domains=2 views=2 shared_values=5 private_permissions=1 decommit_preserved=1 orphan=1 retained_pages=0 PASS'] if a.shared_memory_proof else []),
            *(['--expect',r'\[ISOVM\] shared-copy cross_page=1 readonly_updates=2 foreign_refused=2 executable_refused=1 closed_refused=3 retained_pages=0 PASS'] if a.shared_copy_proof else []),
            *(['--expect',r'\[ISOVM\] private-memory domains=2 fixed=2 zero=3 isolated=2 recommit=1 guard_fault=1 foreign=5 close_regions=2 retained_pages=0 PASS'] if a.memory_proof else []),
            *(['--expect',r'\[ISOVM\] shared-domains domains=2 threads=4 joins=4 replies=4 tls=4 stale=1 retained_pages=0 PASS'] if a.domain_proof else []),
            *(['--expect',r'\[ISOVM\] domain-close cpu_bound=2 held_workers=2 cancelled=2 no_late_write=2 orphan=1 retained_pages=0 PASS'] if a.domain_proof else []),
            *(['--expect',r'\[ISOVM\] shared-migration threads=4 moves0=[1-9][0-9]* moves1=[1-9][0-9]* moves2=[1-9][0-9]* moves3=[1-9][0-9]* PASS'] if a.domain_proof and a.smp_restricted else []),
            *(['--expect',r'\[SMP\] Exec two-core tasks PASS'] if smp else []),
            *(['--expect',r'\[ISOVM\] migration cpus0=3 cpus1=3 moves0=[1-9][0-9]* moves1=[1-9][0-9]* PASS',
               '--expect',r'\[ISOVM\] remote-lifetime caller=0 worker=1 owners=8 owner_cpu=1 reaper_cpu=1 polls=[1-9][0-9]* PASS'] if a.smp_restricted else [])]
        result['runtime_command'] = cmd
        log = (out/'harness.log').open('w')
        process = subprocess.Popen(cmd,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
        deadline = time.monotonic()+45
        while time.monotonic()<deadline:
            if process.poll() is not None: raise RuntimeError('harness exited before QMP admission')
            cp = runtime/'command.json'
            if cp.exists():
                qcmd = json.loads(cp.read_text()); endpoint = Path(qcmd[qcmd.index('-qmp')+1].split(',')[0][5:])
                if endpoint.exists(): break
            time.sleep(.1)
        else: raise RuntimeError('QMP setup deadline')
        monitor = module.QMP(endpoint)
        status = monitor.execute('query-status')
        regs = monitor.execute('human-monitor-command',{'command-line':'info registers'})
        if status['running'] or 'PC=' not in regs: raise RuntimeError('stopped debugger preflight failed')
        result['independent_preflight'] = {'status':status,'registers':regs,'ready_before_guest':True}
        (out/'preflight.json').write_text(json.dumps(result['independent_preflight'],indent=2)+'\n')
        # AROS_EC_OBSERVER_SECONDS: the hybrid observer's overall deadline
        # (default 100 s); slow JIT translators under TCG need more.
        ec_observer_seconds=float(os.environ.get('AROS_EC_OBSERVER_SECONDS','100'))
        if a.debugger_script:
            monitor.close(); monitor = None
            try:
                debug = subprocess.run(['python3', str(a.debugger_script.resolve()), str(port), str(out)],
                    capture_output=True, text=True, timeout=ec_observer_seconds+20 if a.wine_arm64ec else (float(os.environ['AROS_VM_TIMEOUT']) if os.environ.get('AROS_VM_TIMEOUT') else 220 if a.wine_pair else (120 if os.environ.get('AROS_NATIVE_ALLOC_TRACE')=='1' else (150 if (os.environ.get('AROS_NATIVE_RESIZE_PROOF')=='1' or os.environ.get('AROS_NATIVE_CLIPBOARD_PROOF')=='1') else (90 if os.environ.get('AROS_NATIVE_CLOSE')=='1' else 65)))))
            except subprocess.TimeoutExpired as error:
                partial=lambda value:value.decode(errors='replace') if isinstance(value,bytes) else value or ''
                (out/'debugger.log').write_text(partial(error.stdout)+partial(error.stderr))
                raise
            (out/'debugger.log').write_text(debug.stdout+debug.stderr)
            result['debugger_exit'] = debug.returncode
            if not a.wine_gui_lifecycle and not a.wine_arm64ec:raise RuntimeError('exploratory debugger session; inspect debugger capture')
            if debug.returncode:raise RuntimeError('GUI input observer failed')
            monitor=module.QMP(endpoint)
        monitor.execute('cont')
        if a.wine_native_events:
            deadline=time.monotonic()+70
            while time.monotonic()<deadline:
                if process.poll() is not None:raise RuntimeError('guest stopped before native input readiness')
                serial_path=runtime/'serial.log'
                text=serial_path.read_text(errors='replace') if serial_path.exists() else ''
                if '[WGUIINPUT] ready ' in text:break
                time.sleep(0.05)
            else:raise RuntimeError('native input readiness deadline')
            # Bounded host test observation; no product-side delay or fake
            # Windows input. QMP feeds the actual virtual USB devices.
            time.sleep(0.5)
            injected=[]
            def input_command(name,arguments):
                response=monitor.execute(name,arguments);injected.append({'execute':name,'arguments':arguments,'response':response})
                (out/'native-input-injection.json').write_text(json.dumps(injected,indent=2)+'\n')
            input_command('input-send-event',{'events':[{'type':'abs','data':{'axis':'x','value':100*32767//1023}},{'type':'abs','data':{'axis':'y','value':100*32767//767}}]})
            input_command('input-send-event',{'events':[{'type':'btn','data':{'down':True,'button':'left'}}]})
            time.sleep(0.1)
            input_command('input-send-event',{'events':[{'type':'btn','data':{'down':False,'button':'left'}}]})
            time.sleep(0.1)
            input_command('send-key',{'keys':[{'type':'qcode','data':'a'}],'hold-time':80})
        monitor.close(); monitor = None
        if process.wait(timeout=ec_observer_seconds+140 if a.wine_arm64ec else (float(os.environ['AROS_VM_TIMEOUT'])+60 if os.environ.get('AROS_VM_TIMEOUT') else (1560 if a.venus_sdk else 120))): raise RuntimeError('runtime harness failed; inspect stopped-guest capture')
        verdict = json.loads((runtime/'verdict.json').read_text())
        result['runtime_verdict'] = verdict
        serial = (runtime/'serial.log').read_text(errors='replace')
        matches = re.findall(expected,serial)
        if clipboard_library:
            count=2 if a.wine_pair else 1
            if serial.count('[WCONSENT] threads=0 sending=0 receiving=0 PASS')!=count:
                raise RuntimeError('sent provider rundown missing/duplicated')
            result['sent_rundown']={'processes':count,'threads':0,'sending':0,'receiving':0}
        if verdict['result']!='PASS' or verdict['cpus'] != cpus or len(matches)!=(2 if a.wine_pair else 1) or serial.count('['+prefix+'] observed-command-rc=0')!=(2 if a.wine_pair else 1):
            raise RuntimeError('runtime verdict or unique serial result mismatch')
        if '['+prefix+'] FAIL' in serial: raise RuntimeError('guest assertion failed')
        if a.wine_process:
            application=gui_output.rstrip('\n') if a.wine_gui_lifecycle else console_output.rstrip('\n')
            if a.wine_arm64ec and not a.venus_sdk and serial.count('[WXLTFILE] bytes=32 verified=1')!=1:raise RuntimeError('missing independent Native x64 file verification')
            stdout=f'[WCONBOOT] stdout bytes={gui_bytes if a.wine_gui_lifecycle else console_bytes} verified=1'
            file_preflight='[WCONPROCESS] native DOS open-info created=1 truncated=1 exclusive=2 preserved=1 cleanup=1'
            if any(serial.count(marker)!=(2 if a.wine_pair else 1) for marker in (application,stdout,file_preflight)):
                raise RuntimeError('console output, independent reread or native file preflight missing/duplicated')
            if '[WCONPROCESS] FAIL' in serial or '[WCONPROCESS] unsupported NT service' in serial:
                raise RuntimeError('Windows controller failure or unsupported service')
            if a.wine_gui_lifecycle:
                result['gui_lifecycle_checks']={'pe_sha256':sha(wine_process),'stdout_bytes':gui_bytes,'stdout':gui_output,'process_exit':0,'independent_stdout_reread':True,'pending_services':0,'retained_pages':0}
            else:
                result['console_checks']={'pe_sha256':sha(wine_process),'stdout_bytes':console_bytes,'machine':'I386' if a.wine_wow64_ntdll else 'AMD64' if a.wine_arm64ec else 'ARM64',
                    'stdout':application+'\n','windows_threads':console_threads,'process_exit':0,
                    'independent_stdout_reread':True,'pending_services':0,'retained_pages':0}
                if a.wine_console_text is None:
                    result['console_checks'].update({'file_roundtrip':True,'worker_values':[100,101],'worker_exit_codes':[0,0]})
                if a.wine_exceptions:result['console_checks'].update({'access_violation_continued':1,'breakpoint_continued':1,'native_api':native_api})
                if a.wine_cpu is not None:result['console_checks'].update({'cpu_workload':{'atomic_threads':4,'iterations_per_thread':20000,'jit_rewrites':2,'qsort_callback':1,'vector_threads':2,'message_passing_rounds':100000,'x87':bool(a.wine_arm64ec),'simd_mask':'0x'+a.wine_cpu}})
        if a.wine_gui_lifecycle:result['scope']='Actual Windows ARM64 editor typing/system-close and zero-resource teardown; broader GUI application acceptance separate'
        if a.wine_arm64ec:result['scope']='Actual Windows x64 console through pinned Box64EC/Wine on AROS; broader W-CPU criteria separate'
        if a.wine_wow64_ntdll:result['scope']='Experimental x86 WoW64 component diagnostic; application compatibility and native hardware acceptance separate'
        result['guest_result'] = matches[0]
        if frozen != {str(x):sha(x) for x in inputs}: raise RuntimeError('inputs changed during proof')
        if a.wine_clipboard_native_proof:result['clipboard_native_checks']={'unit':0,'text_bytes':13,'text':'Natif on AROS' if a.wine_clipboard_roundtrip else 'aWine on AROS','independent_after_producer_exit':True,'exports':1,'queued':0,'active':0,'joined':1,'ports':0,'requests':0,'devices':0}
        result['result'] = 'PASS_COHERENT_AROS' if a.coherent and not diagnostic_components and not runtime_libraries and (not clipboard_device or a.wine_native_clipboard) and not a.wine_loader_memory else 'DIAGNOSTIC_PASS'
    except Exception as e:
        result['error'] = str(e)
        # The underlying harness captures a stopped guest on semantic failure.
        # Capture independently if our outer deadline/preflight fails first.
        if process is not None and process.poll() is None:
            try:
                if monitor is None: monitor = module.QMP(endpoint)
                monitor.execute('stop')
                result['failure_registers'] = monitor.execute('human-monitor-command',{'command-line':'info registers'})
            except Exception as capture:
                result['capture_error'] = str(capture)
    finally:
        if monitor is not None:
            try: monitor.close()
            except Exception: pass
        if process is not None and process.poll() is None:
            os.killpg(process.pid,signal.SIGTERM)
            try: process.wait(timeout=15)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid,signal.SIGKILL); process.wait(timeout=5)
        if log is not None: log.close()
        if staged_image.exists():
            staged_image.unlink()
            result['workload_image_removed'] = True
        fcntl.flock(profile_lock,fcntl.LOCK_UN); profile_lock.close()
        (out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:result[k] for k in ('result','error','guest_result') if k in result}))
    return int(result['result'] not in ('DIAGNOSTIC_PASS','PASS_COHERENT_AROS'))


if __name__ == '__main__':
    raise SystemExit(main())
