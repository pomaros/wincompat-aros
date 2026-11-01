<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# First translated Windows x64 console acceptance

**W-XLT passes as an AROS/QEMU component diagnostic.** The unchanged AMD64
console runs through pinned Box64EC and genuine Wine11.0, verifies its file and
workers, writes checked stdout and exits cleanly. The [runtime evidence](x64-runtime-evidence.json)
binds the terminal DIAGNOSTIC_PASS and strict supervisor PASS with no failures.
This accepts the first x64 console milestone; the complete interactive desktop
and full W-CPU objectives remain separate.

| Requirement | Inspected authoritative evidence | Result |
|---|---|---|
| Genuine Windows x64 program | PE machine0x8664, unchanged SHA2566456de94…6ae04; original13 kernel32 imports. The program contains AMD64 instructions, not an ARM64 body carrying an x64 label. | PASS |
| Identified translator and source audit | [Boundary audit](BOUNDARIES.md), [Box64EC build](BOX64EC-BUILD.md); sourcee86a766cbe1e147fd90ff8248e2bf9beb007ff8e, unmodified DLL SHA256d2c07faf…88c8a, matched at admission and after execution. | PASS |
| Actual Wine/AROS execution | Real hybrid ntdll/kernel32/kernelbase; independent stopped-guest preflight, actual EC loader/CPU-area/bitmap observations, Box64EC thread-object call and successful NtTerminateProcess. Native services transport actual requests; no host translator run substitutes for the guest. | PASS |
| Checked file | Windows creates w-con-roundtrip.txt, writes through its relocated absolute pointer, seeks, rereads and compares every byte. After Windows exits, Native WineRun independently opens the volume file and compares all32 bytes, rejecting extra bytes. Unique WXLTFILE bytes32 verified1 marker. | PASS |
| Two workers and synchronization | Real Windows CreateThread/event waits and WaitAll; fixture checks values100/101, both zero exit codes and closes both handles. Native controller joins both before publishing completion; its final assertion requires two joins. | PASS |
| Checked stdout | Real inherited output handle writes66 bytes; Native WineRun closes/reopens the capture and compares every byte. Exactly one program PASS, stdout verification and command rc0 marker. | PASS |
| Clean process and resource termination | Real Wine thread/process detach and NtTerminateProcess0; controller requires both exit phases, no children/waits/held queries/leases, anonymous/shared mappings released, EC bitmap closed and VM destroyed. Native global live/pending/pages/domains/shared objects/metadata/tables/waits/deadlines/suspended counts all zero before WXLTPROCESS PASS. | PASS |
| Bounded isolated supervisor | Fresh locked profile, explicit TCG/two CPUs, independent debugger before guest start; debugger exit0 and terminal supervisor PASS. All19727 frozen input hashes match. | PASS |
| Source/build identity | Wine backend32b9ca40 and113-patch replay treef4476c519d748b822c2ac2a68e766f5829cfc255; pinned PE/DLL/toolchain hashes, frozen base SDK/image and explicit component deltas recorded. | PASS diagnostic |
| Preserved ARM64 W-CON/TLS regression | Fresh terminal DIAGNOSTIC_PASS on the same backend: exact68-byte stdout/file, two joined workers, exit0, zero resource counters; positive TLS-clear scenario73 transactions drained. | PASS |
| Coherent complete distribution | Runtime explicitly has coherent=false: the frozen base uses enumerated kernel/FAT/clipboard component deltas. This result is not a coherent-distribution qualification. | Separate gate |

The [thread-object evidence](thread-object-evidence.json) preserves failed
iterations: observer stack over-read, ARM64-specific cache assertions, provider
seed-atom correction, pre-QMP disk exhaustion and an inherited optional TLS proof
flag. These failures are not relabelled as passes. The accepted command omits
only the unexercised positive TLS-clear scenario; mandatory zero pending TLS
transactions remain checked. ARM64 regression retains that scenario.

The first console does not qualify exception conversion, arbitrary atomics/SIMD,
JIT invalidation, general callbacks, complete TLS/multithreading semantics,
32-bit Windows, graphics or games. The [coherent runtime cohort](coherent-runtime-evidence.json) additionally passes
the complete-distribution x64 regression. The [combined audit](FINAL-QUALIFICATION.md)
records the first GUI/application/x64 milestone; complete W-CPU remains separate.
