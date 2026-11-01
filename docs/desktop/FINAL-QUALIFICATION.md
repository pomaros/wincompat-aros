<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Combined desktop qualification

The [coherent technical cohort](coherent-runtime-evidence.json) passes ARM64
console, combined paired GUI, x64 console, Native clipboard and Native focus
profiles. The deliverable is a simple working Windows executable, as clarified
by John. The qualification editor deliberately checks its demonstration sequence;
a general-purpose editor is outside this milestone.
No product CORE.lock or reference image changes follow from preparing it.

| Requirement | Inspected acceptance evidence | Result |
|---|---|---|
| Genuine Wine ARM64 window, EDIT, controls and keyboard/mouse | Corrected coherent paired run, source-bound PE/DLL and independent debugger entry bytes | PASS |
| Main window and modeless dialogue, overlap/uncover/redraw | Both desktop proofs;71336/28240 covered pixels,0 uncover mismatches; independent glyph/button pixel MATCH | PASS |
| Resize and preserved contents | Three real resize cases per instance, geometry/control/text checks and peer/desktop exposure | PASS |
| Native and Windows focus | Paired physical activation plus coherent Native focus loss/return profile | PASS |
| Clipboard | Bidirectional real EDIT transfer, old-owner notification, independent coherent Native publication/replacement/import | PASS |
| Documents | Physical open/edit/save/erase/reload per instance, independent Native26-byte rereads; survivor saves/reloads again | PASS |
| Two independent concurrent processes | Distinct PID/TID/HWND/backing, foreign identity/scalar send/stale refusal, survivor continues after first exit | PASS |
| Clean shutdown | Both process exit0, joined2; domains/pages/pending/shared/window/surface/event/message counters zero | PASS |
| W-CON regression | Corrected-backend coherent run: exact68-byte stdout/file, two synchronized/joined workers, clean rundown | PASS |
| Actual translated Windows x64 console | Coherent AMD64 PE through pinned unmodified Box64EC:66-byte stdout, independent32-byte file, two joined workers, exit0 | PASS first milestone |
| Translator selection | Pinned FEX ARM64EC and Box64EC source inspection, ntdll-only import/toolchain assessment and measured guest execution | PASS |
| Targeted Wine tests | Four source-exact uitools functions,36 assertions per process; adapted collector disclosed; unexecuted suites listed | PASS selected subset |
| Reproducible source/SDK/distribution and isolation | Frozen core537e7f8, full SMP build/distribution, declared512MiB profile, API32, no kernel/device overrides; fresh locked bounded supervisors | PASS |
| Ownership/integration | Generic core canonical; Wine patch120 private; original MIT integration private; no Apple/product pin/upstream/visibility changes | PASS |

Exact paths/hashes are in the [coherent runtime evidence](coherent-runtime-evidence.json),
[selected Wine subset](wine-subset-evidence.json), [translator audit](BOUNDARIES.md)
and [x64 acceptance](X64-ACCEPTANCE.md). Retained failures are not counted as passes.

## Source preparation

Use an isolated detached worktree of canonical aros-core. The source must include
the already integrated FAT open-file cache correction, clipboard posted-read
cancellation and domain-specific restricted work selection. Build the SMP SDK
with the maintained pomaros-vm configure/build/distribution tools and an explicit
experimental source lock; keep product pins intact. Package with
`tools/package-restricted-candidate.py --smp --loader-reservation 512` using the
[declared qualification profile](COHERENT-PROFILE.md), then use the strict diagnostic driver
in coherent mode with `--wine-native-api 32` and `--wine-native-clipboard`, without
kernel/FAT/device substitutions. Build integration
libraries and Native probes against that same SDK and frozen source.

Retain the previous component/reference cohorts until the replacement has a
terminal receipt. Preserve translator pin/license and distinguish the first
x64 console from complete W-CPU exceptions, atomics, SIMD, JIT/callback and thread
qualification. Games and Battle.net are outside this acceptance.

## Executable delivery

The accepted ARM64 executable is
`artifacts/w-upstream-rect-subset-clean-pe/window.exe` (SHA256
`3bc077b45a156dc2b6522e05a19275b8868ff3bebe0db962a0130152867bbe7f`).
It uses actual Wine DLLs and the native AROS backend. It is a small instrumented
Windows application: the replay types expected text, opens/closes dialogues,
resizes, copies/pastes and saves/reloads documents before closing both instances.
It is not a general-purpose text editor; its document buffer and closing checks
are bounded by that workload.

From the repository root, replay in a fresh isolated profile:

```sh
python3 tools/replay-windows-demo.py --out artifacts/john-windows-demo
```

This uses the retained coherent SDK/image and pinned DLLs, with the existing
bounded supervisor, independent debugger and profile lock. It refuses an existing
output directory. The automated scenario ends by closing the applications;
retain its screenshots, debugger observations and result.json for inspection.
The local build dependencies and command manifest are retained artifacts, not
a standalone redistributable installation. The replay does not update product pins.

## Completion audit

The coherent runtime cohort proves the application, input, focus, dialogue,
resize/redraw, documents, paired independence, clipboard, rundown, ARM64 console
regression and first translated AMD64 console requirements. Receipt hashes and
the accepted GUI PE hash have been rechecked after delivery integration.
The translator alternatives and selection are recorded in [BOUNDARIES.md](BOUNDARIES.md).

The [selected upstream Wine test inventory](wine-subset-evidence.json) records
four source-exact uitools functions and36 assertions per instance, using an
explicit fail-fast adapter before GUI entry. This qualifies the selected subset;
the full winetest runner, FillRect and other suites were not executed. The first
combined subset run failed a native stacking check. The [diagnosis and correction](window-stacking-diagnosis.json)
retain that failure and bind the corrected coherent PASS and pixel MATCH.
Topmost bands, sibling insertion, broader capture and full W-CPU remain outside
this first application milestone. The corrected-backend W-CON regression passes and is bound in the coherent
runtime evidence. The first application/x64 milestone is qualified within these
explicit limits.
