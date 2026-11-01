<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Box64EC cross-build prototype

Use the Box64 commit and LLVM-MinGW archive pinned in `sources.lock.json`.
Verify the archive SHA256 before extracting into an isolated tool directory.
Retain the archive's licences and notices. The host compiler does not become
an AROS runtime component. No global toolchain replacement is needed.

Create a detached worktree at the pinned Box64 commit and a fresh build directory.
The upstream build generates ignored headers in its source tree; keep the
inspection clone separate. Read its AGENTS.md and CONTRIBUTING.md. This procedure
builds unmodified source and does not prepare an upstream contribution.

With that archive's `bin` directory prepended to the environment of both commands:

```sh
cmake -S /ABS/BOX64-SOURCE -B /ABS/BOX64-BUILD \
  -DNOBOX64=ON -DARM64EC=ON -DARM64=ON -DARM_DYNAREC=OFF \
  -DCMAKE_BUILD_TYPE=Release
cmake --build /ABS/BOX64-BUILD --target box64ec --parallel 2
```

The output is `box64ec-prefix/src/box64ec-build/box64ec.dll` beneath the build.
Inspect it using the same toolchain's `llvm-readobj --file-headers --coff-imports
--coff-exports --coff-load-config`. Require the ARM64EC machine type, CHPE metadata,
the ten interface exports recorded in [evidence](box64ec-build-evidence.json)
and the measured import inventory. Record the compiler/toolchain identities,
source cleanliness, commands and output hashes. A successful link is not a
translator execution test.

The integration prototype uses the C interpreter. Its runtime prerequisites are
Wine's hybrid loader, EC code bitmap, CHPE CPU area and emulator stack per thread,
NT memory operations and full native context/exception transitions. Imported
name presence in the plain ARM64 console DLL does not satisfy these contracts.
Use the genuine [x64 console fixture](x64-probe-evidence.json) for eventual AROS
execution, including checked file contents, output and teardown. Keep FEX as
an alternative until this runtime path is qualified. JIT, broad exception/SIMD/
atomic coverage and games remain separate milestones.


## Hybrid Wine image and projection

Configure a separate build against a clean maintained Wine source commit using
`--enable-archs=arm64ec,aarch64` and the pinned LLVM-MinGW compiler through
`--with-mingw=/ABS/TOOLCHAIN/bin/clang`. Supply a supported Bison explicitly
when the host default is too old. Build only the required hybrid ntdll target:

```sh
gmake -j2 dlls/ntdll/aarch64-windows/ntdll.dll
```

This target combines native and ARM64EC object sets in one ARM64X image. A
separate arm64ec-windows DLL target does not exist in this configuration.
Record configure/build commands and inspect file headers, CHPE code ranges,
dynamic relocation metadata and both export views. LLVM presents normalized
ARM64X/ARM64EC machine labels; the raw COFF tags can instead be ARM64/AMD64.
[Build evidence](hybrid-ntdll-build-evidence.json) records the prototype cohort.

Run the original parser regression with `tests/pe/run.py`. Then run
`tests/pe/hybrid-run.py --out /FRESH/RESULT --hybrid /ABS/HYBRID/ntdll.dll
--x64 /ABS/console.exe --translator /ABS/box64ec.dll --arm64 /ABS/NATIVE/ntdll.dll
--readobj /ABS/TOOLCHAIN/bin/llvm-readobj`. This HOST gate compares the native
and alternate export RVAs with an independent LLVM inspection, admits all four
actual image classes, and exercises supported dynamic fixups and malformed
records under sanitizers. [Projection evidence](hybrid-projection-evidence.json)
is distinct from AROS compilation and Windows execution.

The projection helper returns unpublished unrelocated scratch bytes only.
Apply the matching hybrid base relocations and complete bitmap, CPU-area,
context and syscall initialization before admitting a hybrid process. Preserve
the qualified plain ARM64 SDK and runtime images during this work.


## Native loader mechanism gate

The hybrid HOST gate also enumerates base relocation targets independently
through LLVM, then compares entire images at higher and lower load addresses.
It retains hashed preferred/relocated image bytes and the independent target
list. `wcon_pe_materialize_arm64ec` projects into a fresh unpublished buffer,
validates projected headers/directories and snapshots relocation metadata into
separate caller-sized scratch before applying DIR64 writes. Unsupported records
and overlapping scratch/file/image buffers are refused.

Build a Native probe with `tools/build-native-hybrid-probe.py`, passing explicit
`--build`, matching frozen `--source`, `--cross`, `--hybrid`, `--translator`,
successful `--host-proof` and `--imports-proof` directories and fresh `--out`. The builder verifies HOST inputs
and outputs, derives an oracle from LLVM's target list and preferred image,
and records the exact AROS compile/link closure. It does not execute Wine.

Run `tools/run-native-hybrid-probe.py --probe /ABS/PROBE --resources
/ABS/MATCHING/Resources --out /FRESH/RESULT`. The runner validates source/SDK/image
cohort and hashes, locks a fresh profile, starts bounded TCG with an independently
checked stopped-debugger preflight, then checks the exact captured Native command
output and strict supervisor verdict. [Native evidence](hybrid-relocation-evidence.json)
proves the helper's execution only. No projected Windows code or translator
instruction is entered by this probe.


## Import graph and native entry lookup

Run `tests/pe/ec-imports-run.py --hybrid /ABS/HYBRID/ntdll.dll --translator
/ABS/box64ec.dll --readobj /ABS/TOOLCHAIN/bin/llvm-readobj --out /FRESH/RESULT`.
The HOST gate independently inspects both binaries, projects/relocates the Wine
image, creates a query-only mapped view and binds actual translator imports.
Every ordinary IAT slot is compared with LLVM's alternate Wine export RVA.
The auxiliary IAT and its copy must remain identical; missing dependencies and
undersized plans must not write partial imports. Native export/DLL entry
redirections are compared with LLVM's CHPE redirection table.

Pass the successful directory through `--imports-proof` when building the
Native probe. Its generated oracle binds all ordinary IAT values and native
entry source/destination RVAs to those independently inspected files. The
Native runner checks the exact imports, entry count, auxiliary preservation and
buffer retirement markers in addition to the relocation workload.
[Import evidence](ec-import-evidence.json) describes the qualified scope.
Resolving an address is not executing the DLL initializer or translator.


Build the matching hybrid `dlls/kernel32/aarch64-windows/kernel32.dll` and
`dlls/kernelbase/aarch64-windows/kernelbase.dll` targets in the same configured
Wine build. Keep the pinned toolchain bin directory in the scoped build PATH
so winebuild can find dlltool; an absolute --with-mingw compiler alone does not
supply that tool-search path. Record source epoch, commands, tool/configuration
identities and DLL hashes. Inspect both normalized architecture views and the
import-library closure independently. [Console DLL build evidence](ec-console-dll-evidence.json)
is compilation/inspection only; using plain ARM64 system DLLs does not establish
the ARM64EC ABI required by the translated console.


## Full console graph and EC bitmap

Run `tests/pe/ec-console-graph-run.py` with explicit `--console`, hybrid
`--ntdll`, `--kernel32`, `--kernelbase`, pinned `--translator`, `--readobj`
and fresh `--out`. Its independent LLVM oracle handles both direct exports and
ForwardedTo chains. It checks all import slots and unchanged image bytes, then
compares the complete bitmap against CHPE ARM64EC ranges.
[Full graph evidence](complete-ec-graph-evidence.json) is HOST-only.

The two-module import gate also writes checked bitmap oracles with two, one and
zero modules. The Native builder embeds the two-module oracle, and the Native
probe constructs and compares the entire bitmap under AROS/QEMU, retaining its
relocation/import/entry checks and freeing five buffers.
[Native bitmap evidence](ec-bitmap-evidence.json) does not install the table in
a Windows PEB or execute a translator. The table helper's explicit address
limit must match the admitted process's eventual address-space contract.
