"""lldb: `wpipes` lists, from a stopped wineserver, every named pipe end and completion port of every
process: queued messages, pending reads and writes. Reads memory only; calls nothing in the target."""
import lldb
def off(t, name):
    for i in range(t.GetNumberOfFields()):
        f = t.GetFieldAtIndex(i)
        if f.GetName() == name: return f.GetOffsetInBytes()
    raise KeyError(name)
def wpipes(debugger, command, result, internal_dict):
    target = debugger.GetSelectedTarget(); process = target.GetProcess(); err = lldb.SBError()
    T = lambda n: target.FindFirstType(n)
    rp = lambda a: process.ReadPointerFromMemory(a, err)
    ru = lambda a, n=4: process.ReadUnsignedFromMemory(a, n, err)
    sym = lambda n: target.FindFirstGlobalVariable(n).GetLoadAddress() if target.FindFirstGlobalVariable(n).IsValid() else target.FindSymbols(n)[0].GetSymbol().GetStartAddress().GetLoadAddress(target)
    tproc, tht, tend, tasyncq, tcomp, tobj, tmsg, tiosb, tasync, tthread = (T(n) for n in ('process', 'handle_table', 'pipe_end', 'async_queue', 'completion', 'object', 'pipe_message', 'iosb', 'async', 'thread'))
    ops_off = off(tobj, 'ops')
    client_ops, server_ops, comp_ops = sym('pipe_client_ops'), sym('pipe_server_ops'), sym('completion_ops')
    def listlen(head, limit=10000):
        n = 0; p = rp(head); items = []
        while p != head and p and n < limit: items.append(p); n += 1; p = rp(p)
        return items
    head = sym('process_list'); seen = {}
    for entry in listlen(head):
        proc = entry - off(tproc, 'entry')
        pid = ru(proc + off(tproc, 'id')); table = rp(proc + off(tproc, 'handles'))
        if not table: continue
        count = ru(table + off(tht, 'count')); last = ru(table + off(tht, 'last')); entries = rp(table + off(tht, 'entries'))
        data = process.ReadMemory(entries, (last + 1) * 16, err) if last < 100000 else b''
        for i in range(len(data) // 16):
            ptr = int.from_bytes(data[i * 16:i * 16 + 8], 'little')
            if not ptr: continue
            ops = rp(ptr + ops_off)
            handle = (i + 1) * 4
            if ops in (client_ops, server_ops):
                msgs = listlen(ptr + off(tend, 'message_queue'))
                rq = listlen(ptr + off(tend, 'read_q') + off(tasyncq, 'queue')); wq = listlen(ptr + off(tend, 'write_q') + off(tasyncq, 'queue'))
                size = 0
                for m in msgs:
                    iosb = rp(m + off(tmsg, 'iosb')); size += ru(iosb + off(tiosb, 'in_size')) - ru(m + off(tmsg, 'read_pos'))
                conn = rp(ptr + off(tend, 'connection'))
                def asyncs(q):
                    out = []
                    for a in q:
                        a -= off(tasync, 'queue_entry'); th = rp(a + off(tasync, 'thread'))
                        out.append('tid %x' % ru(th + off(tthread, 'id')) if th else 'no thread')
                    return ','.join(out)
                if msgs or wq or seen.get(ptr) is None:
                    print('pid %04x handle %04x %s end %x peer %x state %u: %u messages (%u bytes) queued, %u reads pending [%s], %u writes pending [%s]' % (
                        pid, handle, 'client' if ops == client_ops else 'server', ptr, conn, ru(ptr + off(tend, 'state')), len(msgs), size, len(rq), asyncs(rq), len(wq), asyncs(wq)), file=result)
                seen[ptr] = pid
            elif ops == comp_ops:
                q = listlen(ptr + off(tcomp, 'queue')); w = listlen(ptr + off(tcomp, 'wait_queue'))
                print('pid %04x handle %04x completion port %x: %u completions queued, %u waiters' % (pid, handle, ptr, len(q), len(w)), file=result)
def __lldb_init_module(debugger, internal_dict):
    debugger.HandleCommand('command script add -f wpipes.wpipes wpipes')
def wapc(debugger, command, result, internal_dict):
    """wapc: every thread with queued APCs (system and user), with its wait state."""
    target = debugger.GetSelectedTarget(); process = target.GetProcess(); err = lldb.SBError()
    T = lambda n: target.FindFirstType(n)
    rp = lambda a: process.ReadPointerFromMemory(a, err)
    ru = lambda a, n=4: process.ReadUnsignedFromMemory(a, n, err)
    tthread, tproc, tapc = T('thread'), T('process'), T('thread_apc')
    sym = lambda n: target.FindFirstGlobalVariable(n).GetLoadAddress()
    def items(head, limit=1000):
        out = []; p = rp(head)
        while p != head and p and len(out) < limit: out.append(p); p = rp(p)
        return out
    head = sym('thread_list'); n = 0
    for e in items(head, 5000):
        th = e - off(tthread, 'entry'); n += 1
        sysq = items(th + off(tthread, 'system_apc')); userq = items(th + off(tthread, 'user_apc'))
        if not sysq and not userq: continue
        proc = rp(th + off(tthread, 'process'))
        kinds = []
        for a in sysq:
            a -= off(tapc, 'entry'); kinds.append('type %u executed %u' % (ru(a + off(tapc, 'call')), ru(a + off(tapc, 'executed'))))
        print('pid %04x tid %04x unix_tid %d: %u system APCs [%s], %u user APCs, wait %x, state %u' % (ru(proc + off(tproc, 'id')), ru(th + off(tthread, 'id')),
            ru(th + off(tthread, 'unix_tid')), len(sysq), '; '.join(kinds), len(userq), rp(th + off(tthread, 'wait')), ru(th + off(tthread, 'state'))), file=result)
    print('%u threads examined' % n, file=result)
def __lldb_init_module(debugger, internal_dict):
    debugger.HandleCommand('command script add -f wpipes.wpipes wpipes')
    debugger.HandleCommand('command script add -f wpipes.wapc wapc')
