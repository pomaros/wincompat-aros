<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-AUD: host capability and Wine dependency audit

**Result:** PASS for the bounded source audit and W-ISO specification. Wine
execution, a complete configure/link dependency closure and target qualification
are not claimed. Runtime facilities below are requirements to implement or test,
not facilities admitted by the presence of a header.

## Selected source and SDK cohort

Use the existing apple-aarch64 VM guest reference at common core
`9b25c2456d74a3970dd8c3829849a0f9064bf056`, SDK
`../Build/pomaros-vm-common-reference/bin/apple-aarch64/AROS/Developer`.
Its configure profile includes `--enable-vm-guest` and LLVM 20.1.0.
The retained VZ receipt reports worker/read_dir/join/command return and desktop
quiescence at this revision, not Wine, networking or M1 acceptance.

The canonical source audited and HOST-tested is
`2f3145a04852820557371effc0df8a6a9bbbe98b`. It is newer than the selected SDK.
The seventeen central source files listed in [evidence.json](evidence.json)
have identical Git blobs at both revisions. This comparison does not establish
identity of the entire builds. Do not rebuild the retained SDK in place against
the newer source. W-ISO creates a separate candidate with its own source/SDK pin.

The native product's newer graphics candidate is not selected: its pending
installed qualification is irrelevant to the first generic memory experiment.
The existing native product and its recovery references are untouched.

Wine is the locked 11.0 commit, FEX and D4Mac are the commits in
[the source lock](../../sources.lock.json). Inspection follows the selected
`arch/aarch64-apple` kernel, also used by the VM profile. The different
`arch/aarch64-native` Raspberry Pi path has EL1t task assumptions and must not
be mistaken for the selected EL0 task path.

## Findings that change implementation order

1. **Isolation requires a restricted execution class, not only new mappings.**
   The selected kernel saves registers, SIMD and task TLS but has no per-domain
   page-table selection in cpu_Dispatch. Its trusted-task SVC path also permits
   a supplied Supervisor callback. Compatibility tasks must be identified and
   rejected from privileged, pointer-bearing legacy services before entering
   EL0. Existing native tasks retain their explicit trusted profile.
2. **Mapping mechanisms exist, integration does not.** Reservation/page state,
   pager and lifetime-domain components pass HOST checks. They expressly require
   a coordinator for scheduler waits, real faults, CPU quiescence and coherence.
   A KrnMappingDomain is a lifetime object, not a hardware address space.
3. **POSIX spelling does not establish behavior.** mmap/mprotect/munmap,
   sigaltstack, posix_spawn and socketpair are reserved POSIXC vectors. kill
   explicitly fails ENOSYS; sigaction and sigprocmask do not deliver asynchronous
   contexts. sigsuspend is a CTRL-C-to-SIGINT adapter, not Wine's signal model.
4. **FEX has a useful Windows/ARM64EC route.** It can consume NT services
   through Wine instead of requiring a complete Linux syscall environment.
   Its Unix helper remains Linux-specific; unsupported optional helpers and
   mandatory memory/context behavior must be distinguished.
5. **The D4Mac runtime is not stock Wine 11.0.** Its CrossOver-specific write-copy
   option is absent from the pinned Wine source; FindNextFileNameW is commented
   as a stub in both kernel32 and kernelbase export specs. Do not assume that
   replaying its environment produces its behavior.

## Capability matrix

Status meanings: **GAP** requires implementation; **PARTIAL** has useful source
but lacks required semantics/qualification; **ADAPT** needs a Wine-specific
backend; **DEFER** is outside the initial console gate. No row means that a
function name alone is sufficient. The path references are relative to the
pinned Wine tree (**W**) or canonical core (**C**); links follow the table.

| ID / facility | Wine requirement and inspected call sites | AROS evidence / status | Owner, action and fallback |
|---|---|---|---|
| C01 Private VA domains | W ntdll/unix/virtual.c fixed anonymous mappings and user_shared_data | C kernel_cpu.c restores context without selecting a domain root; mapping/domain.c is lifetime only. GAP | Core/Exec: restricted task/domain attachment and root switch. No shared-space fallback for isolated execution. W-ISO |
| C02 Reservations and commitment | W virtual.c map_fixed_area, anonymous allocation, fixed reservation | C POSIXC mmap/munmap reservations; mapping engine has state transitions only. GAP/PARTIAL | Core mapping coordinator, then POSIX facade. Reservation collisions must fail without replacing unrelated memory. W-ISO/W-MEM |
| C03 Protection and JIT | W virtual.c mprotect, PROT_EXEC and guard/write tracking | C AArch64MapPage/RemapPage refuse W+X/JIT32; platform protection/JIT mechanisms exist separately. PARTIAL | Core alias-aware W^X protocol plus Wine adaptation. Evaluate Windows RWX requests explicitly; never report unsupported protection as success. W-MEM/W-CPU |
| C04 Private/shared file sections | W virtual.c map_file_into_view, MAP_PRIVATE/MAP_SHARED and read fallback | C pager positioned-read/EOF/cancellation logic has no installed filesystem coordinator. PARTIAL | Core/DOS provider owns backing and coherence; Wine read fallback only where its semantics permit, never for required shared writes. W-MEM |
| C05 Fault-to-SEH delivery | W signal_arm64.c segv_handler reads ESR, fault VA and ucontext, adjusts continuation | C runtime.c routes unowned task traps to crash handling; guard proof is narrow. POSIX sigaction lacks asynchronous delivery. GAP | Core resumable fault upcall; Wine maps it to NT exceptions. No POSIX signal emulation by polling. W-ISO fault proof, W-MEM generalization |
| C06 Alternate stacks/context | W server.c sigaltstack; signal_arm64.c SA_ONSTACK, usr1/2 context handlers | C sigaltstack reserved; ucontext operations NOTIMPL; saved kernel register frame exists. GAP | Core owned exception stacks, complete context and validated resume; Wine-specific conversion. W-MEM |
| C07 TLS, x18 and SIMD | W thread.c and signal_arm64.c syscall dispatcher/TEB context | C selected cpu_Dispatch restores x0..x30, SIMD and task TLS; native ABI permits x18 clobber. PARTIAL | Wine transition stubs preserve TEB across native calls and callbacks. Existing TLS support is reused, cross-module lifetime needs tests. W-ISO/W-MEM |
| C08 Worker creation/join | W thread.c pthread_create with stack attributes | C pthread_create captures CRT contexts, uses NewStackSwap; shared-space runtime worker evidence exists. PARTIAL | Shared runtime and domain-aware creation; don't invoke shared-pointer startup directly from private mappings. W-MEM/W-CON |
| C09 Suspension/termination | W signal_arm64.c SIGUSR1/SIGUSR2; server.c process/thread control | C kill returns ENOSYS, sigprocmask has no async delivery. GAP | Core safe stopped-context API and wait cancellation; Wine NT lifecycle layer. Must coordinate teardown before freeing stack/code. W-MEM |
| C10 Loader and PE placement | W loader.c dlopen(RTLD_NOW), virtual.c built-in Unix modules; Wine owns PE loading | C dlopen handles dlmodule-link objects, not arbitrary Unix shared objects. ADAPT | wine-aros host-module packaging and import resolution; independent service bridge for native calls. RTLD_GLOBAL refusal alone is not the main blocker: inspected call sites use RTLD_NOW. W-CON |
| C11 Process launch | W loader.c posix_spawn; process.c fork/double-fork and socketpair paths; server/request.c daemon fork | C posix_spawn reserved, execve uses __exec_prepare/__exec_do, native DOS process creation exists. GAP/ADAPT | Shared runtime spawn provider or Wine native launch backend; explicit inherited handles/environment/cwd and start failure. Foreground server avoids daemonization; no requirement to implement general fork. W-CON |
| C12 Server transport/handle passing | W server.c and server/request.c SCM_RIGHTS; process.c PF_UNIX socketpair | C POSIXC sendmsg/recvmsg/socketpair reserved. AROSTCP has sendmsg/recvmsg source, which does not prove cross-provider descriptor transfer. GAP | Wine IPC adapter using owned native handles, or coherent shared socket provider. Never transmit bare process-local fd integers/pointers. W-CON |
| C13 Readiness/event loop | W server/fd.c poll with platform accelerators | C POSIXC poll reserved; native signals and socket readiness are separate providers. GAP | Shared readiness provider or Wine wait backend covering file/pipe/socket close races and timeouts. epoll/kqueue not mandatory. W-CON |
| C14 NT synchronization/APCs | W sync.c server_wait and optional NTSYNC/futex paths | C Exec signals/semaphores and pthread condition implementation exist; complete NT wait semantics unqualified. PARTIAL/ADAPT | First qualify wineserver-mediated auto/manual events, mutex ownership, alertable waits, cancellation and deadlines. No Linux NTSYNC dependency for baseline. W-MEM/W-CON |
| C15 Files/paths/metadata | W ntdll/unix/file.c and directory.c | C shared POSIX/filesystem providers and scoped read_dir/file evidence exist, full Windows path/share/locking semantics unqualified. PARTIAL | Shared runtime correctness fixes; Wine owns drive mapping and Windows semantics. Add minimal console file read/write probe first, broader cases later. W-CON/W-WOW |
| C16 Clocks and process environment | W unix sync/thread/process paths use timeouts, environment and cwd | C timeout/CRT primitives available, isolated-domain lifecycle unqualified. PARTIAL | Reuse runtime clocks and explicit copied launch state; test monotonic deadline/wake and cleanup. W-MEM/W-CON |
| C17 Network/TLS/fonts/redists | W networking modules and D4Mac prerequisite sequence | Native network providers exist; selected retained VM probe explicitly does not qualify networking. DEFER | Host libraries rebuilt for AROS, both guest VC++ architectures and font assets qualified in profile. W-WOW/W-BNET |
| C18 GUI/input/audio | Wine driver interfaces; D4Mac requires a functioning launcher | Native AROS services exist but pointer-bearing APIs cannot be directly exposed to restricted tasks. ADAPT | Wine native drivers through service bridge; qualify windows before Battle.net. W-GUI/W-BNET |
| C19 Vulkan/D3D | Wine Vulkan interface, DXVK/vkd3d application requirements | Native graphics evidence is separate from selected VM SDK and Wine interop. DEFER | Audit exact device extensions and presentation/sync paths before W-GFX; no generic Vulkan-support claim substitutes for compatibility. W-GFX |
| C20 x64/x86 execution | Wine ARM64EC and WoW64 interfaces | FEX Windows frontends available; no AROS-qualified translator. DEFER | Investigate PE frontend first; validate native NT services and helpers, guest memory ordering, code invalidation and both bitnesses. W-CPU/W-WOW |

## Source anchors

Wine anchors use the locked 11.0 commit:

- [Virtual memory](https://github.com/wine-mirror/wine/blob/db11d0fe6a169c457e23d007e20404643d067aa8/dlls/ntdll/unix/virtual.c): lines 264, 594, 1932, 2336, 4407.
- [ARM64 exceptions](https://github.com/wine-mirror/wine/blob/db11d0fe6a169c457e23d007e20404643d067aa8/dlls/ntdll/unix/signal_arm64.c): segv_handler, usr1_handler, usr2_handler, signal_init_process.
- [Loader](https://github.com/wine-mirror/wine/blob/db11d0fe6a169c457e23d007e20404643d067aa8/dlls/ntdll/unix/loader.c),
  [process](https://github.com/wine-mirror/wine/blob/db11d0fe6a169c457e23d007e20404643d067aa8/dlls/ntdll/unix/process.c),
  [thread](https://github.com/wine-mirror/wine/blob/db11d0fe6a169c457e23d007e20404643d067aa8/dlls/ntdll/unix/thread.c),
  [server transport](https://github.com/wine-mirror/wine/blob/db11d0fe6a169c457e23d007e20404643d067aa8/dlls/ntdll/unix/server.c),
  [synchronization](https://github.com/wine-mirror/wine/blob/db11d0fe6a169c457e23d007e20404643d067aa8/dlls/ntdll/unix/sync.c),
  [server readiness](https://github.com/wine-mirror/wine/blob/db11d0fe6a169c457e23d007e20404643d067aa8/server/fd.c).

Core anchors use the audited clean source:

- [POSIX exports](https://github.com/pomaros/aros-core/blob/2f3145a04852820557371effc0df8a6a9bbbe98b/compiler/crt/posixc/posixc.conf): reserved spawn, alternate-stack, mapping and socket interfaces.
- [Mapping contract](https://github.com/pomaros/aros-core/blob/2f3145a04852820557371effc0df8a6a9bbbe98b/rom/kernel/mapping/README.md),
  [AArch64 helpers](https://github.com/pomaros/aros-core/blob/2f3145a04852820557371effc0df8a6a9bbbe98b/arch/aarch64-all/kernel/mapping.h).
- [Selected dispatcher](https://github.com/pomaros/aros-core/blob/2f3145a04852820557371effc0df8a6a9bbbe98b/arch/aarch64-apple/kernel/kernel_cpu.c),
  [SVC/fault boundary](https://github.com/pomaros/aros-core/blob/2f3145a04852820557371effc0df8a6a9bbbe98b/arch/aarch64-apple/kernel/runtime.c).
- [Signals](https://github.com/pomaros/aros-core/blob/2f3145a04852820557371effc0df8a6a9bbbe98b/compiler/crt/posixc/sigaction.c),
  [dynamic loading](https://github.com/pomaros/aros-core/blob/2f3145a04852820557371effc0df8a6a9bbbe98b/compiler/crt/posixc/dlopen.c),
  [pthread admission](https://github.com/pomaros/aros-core/blob/2f3145a04852820557371effc0df8a6a9bbbe98b/compiler/pthread/pthread_create.c).

## FEX feasibility assessment

Prefer investigating the PE ARM64EC/ARM64 WoW64 frontends over porting FEX's
Linux application loader. Source/Windows/Common/Threads.cpp calls NT thread
services; Common/WinAPI/Alloc.cpp uses NT virtual memory. This makes working
Wine NT services a prerequisite and avoids pretending the whole Linux ABI is
needed first. The top-level CMake accepts only Linux/Windows and requires Clang;
this is not a ready-made AROS host build.

Source/Windows/UnixLib/FEXUnixLib.cpp includes sys/prctl.h, mmap/madvise,
shared-memory statistics and hardware-TSO/unaligned-atomic controls.
Common/FEXUnixLib.cpp checks helper availability and can decline some optional
operations. Classify each helper; missing cache/statistics optimization is not
the same as missing atomic or virtual-memory correctness. Hardware TSO is not
a prerequisite if the software memory-ordering path is correct and qualified.

There is a version-compatibility risk: this FEX snapshot probes
MemoryWineLoadUnixLibByName and MemoryWineUnixFuncs; pinned Wine 11.0 contains
only the latter name. That is not proof of incompatibility, since FEX has a
fallback, but the pair needs a compiled interface and runtime probe before
selection. No emulator port or FEX/Wine pair is qualified by this audit.

Inspect JIT write/execute transitions, self-modifying code invalidation,
unaligned atomics, NT context imports, x64-to-ARM64EC callbacks, 32-bit address
limits, toolchain/dependency closure and guest instruction features before W-CPU.
Do not enable Rosetta AVX flags or assume arbitrary advertised capabilities.

## Validation and remaining uncertainty

Three existing suites ran against the clean audited core: mapping engine/domain
with 15 semantic negative controls; pager with two controls; AArch64 leaf helpers
with five controls. All passed. They exercise actual C with sanitizers, but
synthetic callbacks/tables do not prove MMU switching, SMP shootdown, live faults
or filesystem coherence. [Evidence](evidence.json) records receipt hashes,
selected SDK fingerprints and retained runtime provenance.

No new target/VM execution, Wine configure/build, compiler closure test or game
launch occurred. Optional Wine subsystems are not exhaustively enumerated; their
configure/link closure belongs to their implementation milestone. The bounded
W-CON host foundation and the early W-CPU/W-WOW risks have explicit owners and dispositions.
The critical next experiment is [W-ISO](ISOLATION-EXPERIMENT.md), not a full Wine build.
