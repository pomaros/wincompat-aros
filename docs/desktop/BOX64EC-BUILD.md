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
