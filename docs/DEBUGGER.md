<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Debugging Linux processes under LinuxHost

LinuxHost serves the GDB remote protocol for one Linux process of the
session. lldb on the Mac attaches to it, reads registers and memory, sets
breakpoints, steps and interrupts. The stub uses the kernel's
restricted-domain debug service (API 40) and nothing of the Linux
personality, so it works when a system call is what is broken.

## Use

Start the controller with the stub, forward the port, attach:

```sh
LinuxHost --served --gdb 9300 [--gdb-exe TEXT | --gdb-pid PID] ... -- program
# QMP: hostfwd_add net tcp:127.0.0.1:19300-:9300
tools/lx-lldb.py 19300                 # interactive lldb with symbols
tools/lx-lldb.py 19300 --pid 141       # another process of the session
tools/lx-lldb.py 19300 --batch -o bt -o detach
```

`--gdb-exe TEXT` debugs the oldest process whose command line contains TEXT
(`wineserver`); without a selector, the oldest process. Inside lldb,
`process plugin packet monitor procs` lists the processes, `monitor target
PID` selects the one the next connection debugs, `monitor maps` prints the
address space and `monitor faults on` also stops on the faults the program
would handle itself (off by default: Wine takes hundreds at start).

`lx-lldb.py` needs a host copy of the guest's Linux tree at the same paths,
with the loader the guest runs in `/lib` (`--sysroot`, default
`Build/w-gdb-lab/sysroot`). lldb reads the library list from the process
through its auxiliary vector and takes the files from there.

## What it does

| | |
|---|---|
| Threads | all threads of the process; all-stop |
| Registers | x0-x30, sp, pc, cpsr, v0-v31, fpsr, fpcr; read and write |
| Memory | read and write through the controller's memory layer |
| Breakpoints | the CPU's hardware breakpoints, six at most, in any text |
| Step | hardware single step |
| Interrupt | stops a running process |

## Limits

- Six breakpoints. No code is written, which is why shared and read-only
  text can be broken on; a seventh is refused.
- No watchpoints.
- One process per connection. A child is not followed across fork or exec.
- Code translated by FEX shows as the generated ARM code, without x86
  frames. Use it for the Unix side of Wine (ntdll.so, win32u.so,
  wineserver) and for native ARM64 code.
- A thread running in its domain is parked a moment after the stop request;
  the stub waits up to 200 ms for it. A thread that cannot be read reports
  an error for its registers.
- The controller needs `--served`.
- Open: on two of about twelve controller starts the stub's wait on its
  socket failed with EBADF for every connection of that instance. The log
  line `[LXGDB] wait failed` records the descriptor and round; restart the
  controller.

## Kernel service

`debug_domain`, `debug_context`, `debug_step` and `debug_breakpoints` of
`struct AROSRestrictedAPI` (version 40,
`aros-core/arch/aarch64-apple/include/aros/apple/restricted.h`). A stop
leaves the domain as a served call does: the thread's own native task
receives the event and holds the thread until the stub lets it go, resuming
it or handing the exception to the program. LinuxHost still starts on an
API 39 kernel, without `--gdb`.

## Qualified

Lab kernel `Build/w-linux-kernel-debug2` (aros-core `fc7302ae97`), QEMU/HVF,
two CPUs: attach, breakpoint in a function with its argument read, step,
step over, continue to the next hit, write a global, interrupt, detach and
normal continuation on a fixture (`Build/w-gdb-test/gdbtest.c`); attach to
the wineserver of a running Wine session with a symbolized backtrace. Not
run: several threads stopping at once, the M1.
