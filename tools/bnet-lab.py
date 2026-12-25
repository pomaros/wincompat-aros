#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""One entry point for the Battle.net lab VM: boot, session, client, observation, verdict.

  up [SECONDS]        boot the profile, start the control server, wait for the guest agent.
                      A detached watchdog stops QEMU after SECONDS (default 14400), or as
                      soon as the build volume disappears.
  down                flush the guest volume, quit QEMU, stop the control server
  status              what is running
  session NAME [CONTROLLER [SWITCHES]]
                      start LinuxHost + Wine + the job runner. SWITCHES are extra Chromium
                      switches for Battle.net, separated by ';'
  client [SECONDS]    start Agent + Battle.net with the DevTools port (job 1 of the runner)
  proxy               start the guest DevTools relay and forward it to 127.0.0.1:19224
  aux COMMAND         run a Windows command line beside the client
  winget WINPATH HOST copy a file the client holds open (through cmd.exe copy)
  eval FILE.js|EXPR   evaluate in the login page, print the JSON value
  cdp METHOD [JSON]   raw DevTools call (Browser.*, Target.*, SystemInfo.* go to the browser target)
  frames [SECONDS]    count requestAnimationFrame callbacks over SECONDS (default 3)
  shot NAME           screenshot into the run directory
  click X Y           left click at framebuffer pixel
  type TEXT           type through the QEMU USB keyboard
  accept              the acceptance check: frames advance and typed text reaches the field
  crash               collect every crash of the session: Wine's report (backtrace, registers,
                      modules; `up` turns the debugger's dialog off so that it is written
                      out) and the controller's record (last exceptions of each process with
                      the page state and the mapped file, native stacks of the crashed
                      process). One crash-N.txt per crash in the run directory.
  run COMMAND         run an AROS shell command through the guest agent
  put SRC DEST / get SRC DEST

Each run writes into Build/w-bnet-lab/<session>/; journal.jsonl there has one line per step.
"""
import base64, fcntl, json, os, signal, socket, struct, subprocess, sys, time, urllib.request
from pathlib import Path
from urllib.parse import urlsplit

BASE = Path(os.environ.get('AROS_PROJECT') or Path(__file__).resolve().parents[2])
VOLUME = Path('/Volumes/AROSWORK')
PROFILE = Path(os.environ.get('BNET_PROFILE', BASE / 'Build/w-gdb-lab/profile')).resolve()
LAB = Path(os.environ.get('BNET_LAB', BASE / 'Build/w-bnet-lab')).resolve()
CONTROL = Path(__file__).with_name('wine-vm-control.py')
# The Linux tree LinuxHost serves (BNET_ROOT, a DOS path): the FAT work volume by default.
ROOT = os.environ.get('BNET_ROOT', 'VMWORK0:linux')
CEF = ROOT + '/home/aros/.wine/drive_c/cef-probe/'
RUNNER = 'qt-control15'
DEFAULT_CONTROLLER = 'LinuxHost-heldstat3'
KEYS = {' ': 'spc', '.': 'dot', '-': 'minus', '@': 'shift-2', '\n': 'ret', '\t': 'tab'}


def process_command(pid):
    # Never pass a missing PID, a process group or kill(-1) to the OS.
    if type(pid) is not int or pid <= 1:
        return ''
    r = subprocess.run(['ps', '-p', str(pid), '-o', 'command='], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 else ''


def owned_process(pid, kind, s=None):
    command = process_command(pid)
    if kind == 'qemu':
        return 'qemu-system-aarch64' in command and f'unix:{PROFILE}/qmp.sock,' in command
    if kind == 'control':
        s = state() if s is None else s
        directory = str(Path(s.get('control', '/missing/control.sock')).parent)
        return str(CONTROL) in command and f'--out {directory} serve' in command
    return False


def stop_owned(pid, kind, s=None):
    if not owned_process(pid, kind, s):
        return False
    try:
        os.kill(pid, signal.SIGTERM)
    except ProcessLookupError:
        return False
    return True


def alive(name):
    try:
        pid = int((PROFILE / name).read_text())
        return pid if owned_process(pid, 'qemu') else None
    except (OSError, ValueError):
        return None


def state():
    f = LAB / 'state.json'
    return json.loads(f.read_text()) if f.exists() else {}


def save(**changes):
    LAB.mkdir(exist_ok=True)
    s = {**state(), **changes}
    (LAB / 'state.json').write_text(json.dumps(s, indent=1) + '\n')
    return s


def rundir():
    d = LAB / state().get('session', 'boot')
    d.mkdir(parents=True, exist_ok=True)
    return d


def journal(step, **data):
    with (rundir() / 'journal.jsonl').open('a') as f:
        f.write(json.dumps({'t': round(time.time(), 1), 'step': step, **data}) + '\n')


class ControlError(SystemExit):
    def __init__(self, operation, result, detail):
        self.response = result
        super().__init__(f'control {operation} failed: {detail[-500:]}')


def control(*args, timeout=120):
    sock = state().get('control')
    if not sock:
        sys.exit('no control server; run `up` first')
    # The guest agent transfers to and from VMWORK0: only. A file on another
    # volume (the Linux tree on an AFS+ disk) goes through a staging name
    # there and a guest Copy.
    if args[0] in ('put', 'get') and not args[1 if args[0] == 'get' else 2].startswith(('VMWORK0:', 'RAM:WDev/')):
        stage = f'VMWORK0:transfer-{os.getpid()}.tmp'
        if args[0] == 'put':
            reply = control('put', args[1], stage, timeout=timeout)
            control('run', f'Copy "{stage}" TO "{args[2]}" CLONE QUIET', timeout=timeout)
        else:
            control('run', f'Copy "{args[1]}" TO "{stage}" CLONE QUIET', timeout=timeout)
            reply = control('get', stage, args[2], timeout=timeout)
        control('run', f'Delete >NIL: "{stage}" QUIET', timeout=timeout)
        return reply
    r = subprocess.run([sys.executable, str(CONTROL), '--control', sock, *args],
                       capture_output=True, text=True, timeout=timeout)
    if r.returncode:
        try:
            result = json.loads(r.stdout)
        except ValueError:
            result = {}
        raise ControlError(args[0], result, r.stderr.strip() or r.stdout.strip())
    if args[0] == 'run':
        # Delivery of a shell command is not successful execution. In
        # particular, Rename/List failures must not look like completed
        # changes merely because the control connection remained healthy.
        result = json.loads(r.stdout)
        if result.get('result') != 'COMMAND_RESULT' or result.get('command_rc') != 0:
            raise ControlError(args[0], result, r.stdout.strip())
    return r.stdout


def put_text(text, dest):
    tmp = LAB / 'transfer.tmp'
    tmp.write_bytes(text.encode())
    control('put', str(tmp), dest)


def qmp(*messages):
    with socket.socket(socket.AF_UNIX) as s:
        s.settimeout(15)
        deadline = time.monotonic() + 15
        while True:
            try:
                s.connect(str(PROFILE / 'qmp.sock'))
                break
            except ConnectionRefusedError:
                # QEMU admits one monitor client at a time. Retry admission
                # only; never replay a click/command that has been submitted.
                if time.monotonic() >= deadline:
                    raise
                time.sleep(.1)
        f = s.makefile('rw')
        f.readline()
        out = []
        for m in [{'execute': 'qmp_capabilities'}, *messages]:
            f.write(json.dumps(m) + '\n'); f.flush()
            while True:
                r = json.loads(f.readline())
                if 'event' not in r:
                    break
            out.append(r)
        return out[1:]


def serial_has(text):
    try:
        return text.encode() in (PROFILE / 'runtime/serial.log').read_bytes()
    except OSError:
        return False


QT_GUEST = '::/linux/home/aros/.wine/drive_c/Program Files (x86)/Battle.net-before-alias/Battle.net.17986/Qt5Core.dll'
QT_PATCHED = BASE / 'Build/w-bnet-root15/qt-candidate/Qt5Core.dll'


def ensure_qt():
    """Record the installed Qt; LAB_PATCH_QT=1 explicitly selects the diagnostic DLL."""
    import hashlib
    work = f'{PROFILE}/runtime/System.img@@67108864'
    env = {**os.environ, 'MTOOLS_SKIP_CHECK': '1'}
    tmp = LAB / 'qt-readback.tmp'
    LAB.mkdir(exist_ok=True)
    subprocess.run(['/opt/homebrew/bin/mcopy', '-n', '-o', '-i', work, QT_GUEST, str(tmp)], check=True, env=env)
    have = hashlib.sha256(tmp.read_bytes()).hexdigest()
    tmp.unlink()
    if os.environ.get('LAB_PATCH_QT') == '1' and have != hashlib.sha256(QT_PATCHED.read_bytes()).hexdigest():
        subprocess.run(['/opt/homebrew/bin/mcopy', '-o', '-i', work, str(QT_PATCHED), QT_GUEST], check=True, env=env)
        print('Qt5Core: explicitly requested diagnostic file installed')
    else:
        print('Qt5Core:', have[:8])


REG_GUEST = '::/linux/home/aros/.wine/user.reg'


def ensure_crash_reports():
    """Wine's debugger shows a dialog and keeps its report for whoever clicks. With
    ShowCrashDialog=0 it writes the report to the program's output, which the session logs."""
    work = f'{PROFILE}/runtime/System.img@@67108864'
    env = {**os.environ, 'MTOOLS_SKIP_CHECK': '1'}
    tmp = LAB / 'user-reg.tmp'
    LAB.mkdir(exist_ok=True)
    subprocess.run(['/opt/homebrew/bin/mcopy', '-n', '-o', '-i', work, REG_GUEST, str(tmp)], check=True, env=env)
    text = tmp.read_bytes()
    if b'"ShowCrashDialog"=dword:00000000' not in text:
        text = text.rstrip(b'\n') + b'\n\n[Software\\\\Wine\\\\WineDbg] %d\n"ShowCrashDialog"=dword:00000000\n' % int(time.time())
        tmp.write_bytes(text)
        subprocess.run(['/opt/homebrew/bin/mcopy', '-o', '-i', work, str(tmp), REG_GUEST], check=True, env=env)
        print('Wine debugger: crash dialog turned off, reports go to the session log')
    tmp.unlink()


def crash():
    """One file per crash: the controller's record and Wine's report, in the order they happened."""
    name = state().get('session')
    d = rundir()
    control('get', f'VMWORK0:{name}-host.log', str(d / 'host.log'))
    control('get', f'VMWORK0:{name}.log', str(d / 'session.log'))
    host = (d / 'host.log').read_bytes().decode('latin1').splitlines()
    wine = (d / 'session.log').read_bytes().decode('latin1').splitlines()
    records, current = [], None
    for line in host:
        if line.startswith('[LX] CRASH BEGIN'):
            current = [line]
        elif current is not None:
            current.append(line)
            if line.startswith('[LX] CRASH END'):
                records.append(current); current = None
    reports, i = [], 0
    while i < len(wine):
        if 'Unhandled' in wine[i] and ('starting debugger' in wine[i] or wine[i].startswith('Unhandled exception')):
            j = i + 1
            while j < len(wine) and j - i < 400 and not ('Unhandled' in wine[j] and 'starting debugger' in wine[j]):
                j += 1
            # What the program said last is usually the reason: Chromium logs FATAL, then stops itself.
            before = [l for l in wine[max(0, i - 40):i] if 'tcp_socket_win.cc' not in l][-10:]
            reports.append(before + [l for l in wine[i:j] if 'tcp_socket_win.cc' not in l]); i = j
        else:
            i += 1
    count = max(len(records), len(reports))
    if not count:
        print('no crash in session', name); return
    for n in range(count):
        out = d / f'crash-{n + 1}.txt'
        text = [f'Session {name}, crash {n + 1} of {count}', '', '== Wine ==']
        text += reports[n] if n < len(reports) else ['(no report in the session log)']
        text += ['', '== Controller ==']
        text += records[n] if n < len(records) else ['(no record in the host log: controller older than the crash record)']
        out.write_text('\n'.join(text) + '\n')
        head = reports[n][0] if n < len(reports) else records[n][0]
        crashed = next((l for l in (records[n] if n < len(records) else []) if 'started the debugger' in l), '')
        print(f'{out}\n  {head[:160]}\n  {crashed[:200]}')
    journal('crash', count=count)


def up(seconds=14400):
    if not 60 <= seconds <= 43200:
        sys.exit('VM lifetime must be between 60 and 43200 seconds')
    if not VOLUME.is_dir() or not (PROFILE / 'runtime/System.img').exists():
        sys.exit('build volume or image missing')
    lock = open(PROFILE / 'profile.lock', 'a+b')
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        lock.close()
        sys.exit('profile is locked by another run')
    if alive('qemu.pid'):
        sys.exit('already running')
    cmd = json.loads((PROFILE / 'command.json').read_text())
    expected_qmp = f'unix:{PROFILE}/qmp.sock,server=on,wait=off'
    if '-qmp' not in cmd or cmd[cmd.index('-qmp') + 1] != expected_qmp:
        sys.exit('command.json QMP endpoint does not belong to this profile')
    disks = [json.loads(cmd[i + 1]) for i, arg in enumerate(cmd) if arg == '-blockdev']
    # The first disk is the system image; a profile may add data disks of its own.
    if not disks or Path(disks[0]['file']['filename']).resolve() != PROFILE / 'runtime/System.img' or \
            any(Path(d['file']['filename']).resolve().parent != PROFILE / 'runtime' for d in disks):
        sys.exit('command.json disks do not belong to this profile')
    # A control server left from an earlier VM keeps port 18861 and the new
    # guest connects to it; stop it, then check the port is free.
    if stop_owned(state().get('control_pid'), 'control'):
        time.sleep(1)
    probe = socket.socket()
    try:
        probe.bind(('127.0.0.1', 18861))
    except OSError:
        sys.exit('port 18861 is held by another process (lsof -nP -iTCP:18861)')
    finally:
        probe.close()
    ensure_qt()
    ensure_crash_reports()
    # LAB_CPUS=N boots with N virtual CPUs instead of the profile's count.
    if os.environ.get('LAB_CPUS') and '-smp' in cmd:
        cmd[cmd.index('-smp') + 1] = os.environ['LAB_CPUS']
    serial = PROFILE / 'runtime/serial.log'
    if serial.exists():
        serial.rename(PROFILE / f'runtime/serial-{int(time.time())}.log')
    (PROFILE / 'qmp.sock').unlink(missing_ok=True)
    out = LAB / f'control-{int(time.time())}'
    LAB.mkdir(exist_ok=True)
    c = subprocess.Popen([sys.executable, str(CONTROL), '--out', str(out), 'serve'], stdin=subprocess.DEVNULL,
                         stdout=open(LAB / 'control.log', 'ab'), stderr=subprocess.STDOUT, start_new_session=True)
    q = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=open(PROFILE / 'qemu.log', 'wb'),
                         stderr=subprocess.STDOUT, start_new_session=True, pass_fds=(lock.fileno(),))
    (PROFILE / 'qemu.pid').write_text(str(q.pid))
    # The supervisor holds the profile lock for the VM's complete lifetime.
    w = subprocess.Popen([sys.executable, str(Path(__file__).resolve()), '_watch',
                          str(q.pid), str(c.pid), str(out), str(seconds)],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                         stderr=subprocess.DEVNULL, start_new_session=True, pass_fds=(lock.fileno(),))
    lock.close()
    save(qemu=q.pid, watchdog=w.pid, control_pid=c.pid, control=str(out / 'control.sock'),
         deadline=time.time() + seconds, session='boot', job=0, proxy=False,
         client_deadline=0, proxy_deadline=0, runner_deadline=0)
    for _ in range(120):
        if serial_has('WDEV] ready') and (out / 'connected.json').exists():
            print(f'up: qemu {q.pid}, agent connected, bound {seconds}s')
            journal('up', qemu=q.pid, seconds=seconds)
            return
        if q.poll() is not None:
            sys.exit('QEMU exited during boot; see qemu.log')
        time.sleep(2)
    sys.exit('guest agent did not connect in 240 s (VM left running; inspect serial.log)')


def watch(qpid, cpid, out, seconds):
    deadline = time.monotonic() + int(seconds)
    qpid, cpid = int(qpid), int(cpid)
    while owned_process(qpid, 'qemu'):
        if time.monotonic() >= deadline or not VOLUME.is_dir():
            stop_owned(qpid, 'qemu')
            time.sleep(5)
            if owned_process(qpid, 'qemu'):
                os.kill(qpid, signal.SIGKILL)
        time.sleep(2)
    stop_owned(cpid, 'control', {'control': str(Path(out) / 'control.sock')})


def down():
    s = state()
    if alive('qemu.pid'):
        try:
            put_text('flush\n', 'VMWORK0:flush.txt')
        except (SystemExit, subprocess.TimeoutExpired):
            sys.exit('volume flush failed; VM retained for diagnosis')
        try:
            qmp({'execute': 'quit'})
        except OSError:
            sys.exit('QMP quit failed; VM retained for diagnosis')
        for _ in range(50):
            if not alive('qemu.pid'):
                break
            time.sleep(0.2)
        if alive('qemu.pid'):
            sys.exit('VM did not exit; inspect it before forcing shutdown')
    stop_owned(s.get('control_pid'), 'control', s)
    print('down')


def session(name, controller=DEFAULT_CONTROLLER, switches='', *, no_ntsync=False, trace_files=False, trace_denied=False, trace_messages=False, cef_mem_reset=False, qt_timer_yield=False):
    """switches: extra Chromium switches for Battle.net, separated by ';'."""
    if '\n' in switches or '\r' in switches:
        raise ValueError('Chromium switches must fit one native command line')
    # Execute treats an unquoted semicolon as a comment, truncating the
    # command before its executable. AmigaDOS escapes quotes with '*'.
    switch_env = ('BATTLE_EXTRA_ARGS=' + switches).replace('*', '**').replace('"', '*"')
    save(session=name, job=0, aux=0, proxy=False, client_deadline=0, proxy_deadline=0)
    extra = f'--env "{switch_env}" ' if switches else ''
    options = ('--no-ntsync ' if no_ntsync else '') + ('--trace-file-changes ' if trace_files else '')
    if trace_denied:
        options += '--env WINE_AROS_TRACE_DENIED=1 '
    if trace_messages:
        options += '--env WINE_AROS_TRACE_MESSAGES=1 '
    if cef_mem_reset:
        options += '--env WINE_AROS_CEF_MEM_RESET=1 '
    if qt_timer_yield:
        options += '--env WINE_AROS_QT_TIMER_YIELD=1 '
    seed = LAB / 'seed.tmp'
    seed.write_bytes(os.urandom(64))
    control('put', str(seed), f'VMWORK0:{name}.seed')
    seed.unlink()
    # A stale request from an earlier session would be executed by the new runner.
    put_text('0\nNONE\nEND\n', CEF + RUNNER + '-request.txt')
    put_text('0\nNONE\nEND\n', CEF + RUNNER + '-aux-request.txt')
    root = '' if ROOT == 'VMWORK0:linux' else f'--root {ROOT} '
    script = (f'Stack 262144\nVMWORK0:System/C/{controller} {root}--no-audit --smp --served --native-io '
              f'{options}--entropy-seed VMWORK0:{name}.seed --file-faults '
              f'--host-log VMWORK0:{name}-host.log --log VMWORK0:{name}.log {extra}-- /home/aros/cef-session-root15 --quick\n')
    put_text(script, f'VMWORK0:{name}.script')
    control('run', f'Run >VMWORK0:{name}-native.log Execute VMWORK0:{name}.script')
    save(runner_deadline=time.time() + 3600, controller=controller, cef_mem_reset=cef_mem_reset, qt_timer_yield=qt_timer_yield,
         expected_ntsync=0 if no_ntsync else 1, trace_denied=trace_denied, trace_messages=trace_messages,
         expected_mode={'served': 1, 'smp': 1, 'native_io': 1, 'audit': 0})
    journal('session', controller=controller, switches=switches, cef_mem_reset=cef_mem_reset, qt_timer_yield=qt_timer_yield)
    print('session', name, 'submitted; the runner is ready when its log says READY')


def client(seconds=2700):
    # The job runner refuses a longer run (limit_ms in its READY line) and the client never starts.
    if int(seconds) > 3600:
        sys.exit('the job runner accepts at most 3600 seconds')
    s = save(job=state().get('job', 0) + 1)
    put_text(f'{s["job"]}\nC:\\cef-probe\\agent-ipc-lab.exe --battle-debug {int(seconds)}\nEND\n',
             CEF + RUNNER + '-request.txt')
    journal('client', job=s['job'], seconds=seconds)
    save(client_deadline=time.time() + int(seconds))
    print('client requested as job', s['job'])


def aux(command):
    """Run one Windows command line beside the client (runner auxiliary slot, 180 s bound)."""
    s = save(aux=state().get('aux', 0) + 1)
    put_text(f'{s["aux"]}\n{command}\nEND\n', CEF + RUNNER + '-aux-request.txt')
    print('aux', s['aux'])


def winget(windows_path, host_path):
    """Copy a file the client holds open: Windows share modes allow what a native open refuses."""
    name = f'lab-copy-{int(time.time())}.bin'
    aux(f'C:\\windows\\system32\\cmd.exe /c copy /y "{windows_path}" C:\\cef-probe\\{name}')
    for _ in range(40):
        time.sleep(5)
        r = subprocess.run([sys.executable, str(CONTROL), '--control', state()['control'], 'get', CEF + name, host_path],
                           capture_output=True, text=True)
        if not r.returncode and Path(host_path).exists() and Path(host_path).stat().st_size:
            print('copied', Path(host_path).stat().st_size, 'bytes'); return
    sys.exit('copy did not appear in 200 s')


def proxy(seconds=3600, binary=None, port=None):
    seconds = int(seconds)
    if not 60 <= seconds <= 43200:
        raise ValueError('relay lifetime must be between 60 and 43200 seconds')
    binary = binary or state().get('proxy_binary', 'CefDebugProxy3')
    port = int(port or state().get('proxy_port', 9224))
    if not binary or any(c not in 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._' for c in binary):
        raise ValueError('relay binary must be one System/C basename')
    if not 1024 <= port <= 65535 or port == 9222:
        raise ValueError('invalid relay port')
    control('run', f'Run >VMWORK0:{state()["session"]}-proxy.log VMWORK0:System/C/{binary} {seconds} {port}')
    r = qmp({'execute': 'human-monitor-command',
             'arguments': {'command-line': f'hostfwd_add net tcp:127.0.0.1:19224-:{port}'}})
    save(proxy=True, proxy_deadline=time.time() + seconds, proxy_binary=binary, proxy_port=port)
    print('proxy', r)


def cdp(method, params, timeout=60, browser=False, target=None, event_handler=None, after_reply=0,
        before_commands=(), port=19224):
    """One DevTools call on the first page target, or on the browser target (answered by
    the browser process alone, so it separates a stuck browser from a stuck renderer).
    An event_handler receives decoded notifications and the command reply;
    after_reply keeps the acknowledged connection open within the total timeout."""
    deadline = time.monotonic() + timeout
    def remaining():
        left = deadline - time.monotonic()
        if left <= 0:
            raise TimeoutError('DevTools probe deadline exceeded')
        return left
    if target is not None:
        u = urlsplit(target['webSocketDebuggerUrl'])
    elif browser:
        with urllib.request.urlopen(f'http://127.0.0.1:{port}/json/version', timeout=remaining()) as response:
            u = urlsplit(json.load(response)['webSocketDebuggerUrl'])
    else:
        with urllib.request.urlopen(f'http://127.0.0.1:{port}/json/list', timeout=remaining()) as response:
            pages = [t for t in json.load(response) if t.get('type') == 'page' and t.get('webSocketDebuggerUrl')]
        if not pages:
            raise RuntimeError('no page target')
        u = urlsplit(pages[0]['webSocketDebuggerUrl'])
    s = socket.create_connection(('127.0.0.1', port), timeout=remaining())
    s.settimeout(remaining())
    acknowledged = None
    try:
        key = base64.b64encode(os.urandom(16)).decode()
        s.sendall((f'GET {u.path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n'
                   f'Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n').encode())
        buf = b''
        while b'\r\n\r\n' not in buf:
            s.settimeout(remaining())
            part = s.recv(4096)
            if not part:
                raise EOFError('handshake')
            buf += part
        head, buf = buf.split(b'\r\n\r\n', 1)
        if not head.startswith(b'HTTP/1.1 101'):
            raise RuntimeError('WebSocket handshake refused')

        def read(n):
            nonlocal buf
            remaining()
            while len(buf) < n:
                s.settimeout(remaining())
                part = s.recv(65536)
                if not part:
                    raise EOFError()
                buf += part
            r, buf = buf[:n], buf[n:]
            return r

        def send(data, opcode=1):
            s.settimeout(remaining())
            mask = os.urandom(4); n = len(data); h = bytes([0x80 | opcode])
            h += bytes([0x80 | n]) if n < 126 else bytes([0x80 | 126]) + struct.pack('!H', n) if n < 65536 \
                else bytes([0x80 | 127]) + struct.pack('!Q', n)
            s.sendall(h + mask + bytes(x ^ mask[i % 4] for i, x in enumerate(data)))

        # Enable related diagnostic domains on this same connection. Separate
        # Runtime/Network connections would consume twice as many relay slots.
        for identity, (setup_method, setup_params) in enumerate(before_commands, 2):
            send(json.dumps({'id': identity, 'method': setup_method, 'params': setup_params}).encode())
        send(json.dumps({'id': 1, 'method': method, 'params': params}).encode())
        while True:
            data = b''
            while True:
                h = read(2); n = h[1] & 127
                if n == 126: n = struct.unpack('!H', read(2))[0]
                if n == 127: n = struct.unpack('!Q', read(8))[0]
                p = read(n)
                op = h[0] & 15
                if op == 9: send(p, 10); continue
                if op == 8: raise EOFError('websocket closed')
                data += p
                if h[0] & 128: break
            reply = json.loads(data)
            if event_handler is not None:
                event_handler(reply)
            if reply.get('id') == 1:
                if not after_reply or 'error' in reply:
                    return reply
                acknowledged = reply
                deadline = min(deadline, time.monotonic() + after_reply)
    except TimeoutError:
        if acknowledged is not None:
            return acknowledged
        raise
    finally:
        s.close()


def evaluate(expression, timeout=60, target=None):
    reply = cdp('Runtime.evaluate', {'expression': expression, 'returnByValue': True}, timeout, target=target)
    result = reply.get('result', {})
    if 'error' in reply or 'exceptionDetails' in result:
        raise RuntimeError('evaluation failed: ' + json.dumps(reply)[:300])
    return result.get('result', {}).get('value')


def frames(seconds=3):
    started = time.time()
    evaluate('(()=>{if(window.__lab?.stop)window.__lab.stop();'
             'const p=window.__lab={raf:0,timer:0};let frame,interval,deadline;'
             'p.stop=()=>{cancelAnimationFrame(frame);clearInterval(interval);clearTimeout(deadline)};'
             'const f=()=>{p.raf++;frame=requestAnimationFrame(f)};'
             'frame=requestAnimationFrame(f);interval=setInterval(()=>p.timer++,100);'
             f'deadline=setTimeout(p.stop,{int(seconds * 1000)});return 1' + '})()')
    installed = time.time()
    time.sleep(seconds)
    value = evaluate('({raf:window.__lab.raf,timer:window.__lab.timer,visible:document.visibilityState})')
    value.update(seconds=seconds, install_latency=round(installed - started, 2),
                 read_latency=round(time.time() - installed - seconds, 2))
    return value


def shot(name):
    ppm = rundir() / (name + '.ppm')
    qmp({'execute': 'screendump', 'arguments': {'filename': str(ppm)}})
    png = ppm.with_suffix('.png')
    subprocess.run(['sips', '-s', 'format', 'png', str(ppm), '--out', str(png)], capture_output=True)
    ppm.unlink(missing_ok=True)
    return png


def click(x, y):
    pos = [{'type': 'abs', 'data': {'axis': 'x', 'value': x * 32767 // 1023}},
           {'type': 'abs', 'data': {'axis': 'y', 'value': y * 32767 // 767}}]
    ev = lambda events: {'execute': 'input-send-event', 'arguments': {'events': events}}
    qmp(ev(pos)); time.sleep(0.3)
    qmp(ev([{'type': 'btn', 'data': {'down': True, 'button': 'left'}}])); time.sleep(0.15)
    qmp(ev([{'type': 'btn', 'data': {'down': False, 'button': 'left'}}]))


def type_text(text):
    for ch in text:
        keys = KEYS.get(ch, ch.lower()).split('-')
        if ch.isupper():
            keys = ['shift', ch.lower()]
        qmp({'execute': 'send-key', 'arguments': {'keys': [{'type': 'qcode', 'data': k} for k in keys]}})
        time.sleep(0.25)


FIELD = "(document.getElementById('accountName')||document.querySelector('input:not([type=hidden]):not([type=password])'))"


def accept():
    """Frames advance, and text typed on the keyboard reaches the first visible text field.
    Only our own test text is typed; only its length is read back; the field is cleared after."""
    result = {'frames': frames(3)}
    rect = evaluate(f"(()=>{{const e={FIELD};if(!e)return null;const r=e.getBoundingClientRect();"
                    "return {x:r.x+r.width/2,y:r.y+r.height/2,before:e.value.length,"
                    "sx:window.screenX,sy:window.screenY}})()")
    result['field'] = rect
    if rect and rect['before'] == 0:
        origin = state().get('page_origin', [337, 95])
        click(int(origin[0] + rect['x']), int(origin[1] + rect['y']))
        time.sleep(1)
        type_text('aros')
        time.sleep(3)
        result['typed_length'] = evaluate(f'{FIELD}.value.length')
        result['shot'] = str(shot('accept-' + time.strftime('%H%M%S')))
        if result['typed_length']:
            qmp({'execute': 'send-key', 'arguments': {'keys': [{'type': 'qcode', 'data': 'ctrl'}, {'type': 'qcode', 'data': 'a'}]}})
            time.sleep(0.3)
            qmp({'execute': 'send-key', 'arguments': {'keys': [{'type': 'qcode', 'data': 'backspace'}]}})
    f = result['frames']
    result['verdict'] = 'PASS' if f['raf'] >= 10 * f['seconds'] and result.get('typed_length') == 4 else 'FAIL'
    journal('accept', **result)
    print(json.dumps(result, indent=1))
    return result['verdict'] == 'PASS'


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    op, a = sys.argv[1], sys.argv[2:]
    if op == 'up': up(int(a[0]) if a else 14400)
    elif op == '_watch': watch(*a)
    elif op == 'down': down()
    elif op == 'status':
        s = state()
        print(json.dumps({'qemu': alive('qemu.pid'), 'volume': VOLUME.is_dir(), 'session': s.get('session'),
                          'job': s.get('job'), 'minutes_left': round((s.get('deadline', 0) - time.time()) / 60)}, indent=1))
    elif op == 'session': session(*a)
    elif op == 'client': client(*a)
    elif op == 'proxy': proxy(*a)
    elif op == 'aux': aux(a[0])
    elif op == 'winget': winget(a[0], a[1])
    elif op == 'eval':
        print(json.dumps(evaluate(Path(a[0]).read_text() if a[0].endswith('.js') else a[0]), indent=1))
    elif op == 'cdp':
        print(json.dumps(cdp(a[0], json.loads(a[1]) if len(a) > 1 else {}, browser=a[0].split('.')[0] in ('Browser', 'Target', 'SystemInfo')), indent=1)[:3000])
    elif op == 'frames':
        v = frames(int(a[0]) if a else 3); journal('frames', **v); print(json.dumps(v))
    elif op == 'shot': print(shot(a[0]))
    elif op == 'click': click(int(a[0]), int(a[1]))
    elif op == 'type': type_text(a[0])
    elif op == 'accept': sys.exit(0 if accept() else 1)
    elif op == 'crash': crash()
    elif op == 'run': print(control('run', a[0]))
    elif op in ('put', 'get'): print(control(op, a[0], a[1]))
    else: sys.exit(__doc__)


if __name__ == '__main__':
    main()
