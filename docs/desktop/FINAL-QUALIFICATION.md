<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Combined desktop qualification

The [coherent technical cohort](coherent-runtime-evidence.json) passes ARM64
console, combined paired GUI, x64 console, Native clipboard and Native focus
profiles. The deliverable is a simple working Windows executable, as clarified
by John. The qualification editor deliberately checks its demonstration sequence;
a general-purpose editor is outside this milestone.
No product CORE.lock or reference image changes follow from preparing it.

| Requirement | Existing evidence | Final qualification needed |
|---|---|---|
| Genuine Wine ARM64 document application, controls and physical input | [Editor](editor-lifecycle-evidence.json), [pointer](native-pointer-evidence.json) | Same application/binaries as the combined desktop run |
| Main window and modeless dialogue, overlap, uncover and redraw | [Dialogue](dialogue-evidence.json) | Independent surface/display checks in the final cohort |
| Resize and preserved control contents | [Resize](resize-evidence.json) | Repeat geometry/content/exposure checks in the final cohort |
| Native and Windows focus transitions | [Focus](native-focus-evidence.json), [pair](pair-evidence.json) | Combined physical focus and two-instance independence |
| Native clipboard interoperability | [Outbound](clipboard-native-publication-evidence.json), [inbound](clipboard-inbound-evidence.json) | Regress against selected complete distribution |
| Shared clipboard ownership and notification | [Owner transfer](clipboard-owner-evidence.json) | Bidirectional paste after owner change, retained Native bridge and final rundown |
| Open, edit, save, erase and reload | [Documents](document-evidence.json) | Both independent Native document rereads plus survivor edits |
| Two concurrent independent instances and clean shutdown | [Pair](pair-evidence.json), [copied sends](sent-adapter-evidence.json) | Same combined cohort, zero client/domain/message/event/shared resources |
| Windows ARM64 console regression | [W-CON audit](../console/ACCEPTANCE-AUDIT.md) | Advanced file/thread/TLS regression against final Native backend |
| Real translated Windows x64 console | [x64 acceptance](X64-ACCEPTANCE.md) | Regress pinned Box64EC and real AMD64 PE against selected cohort |
| Targeted Wine tests and explicit unsupported cases | [Provider inventory](WIN32U-PORT.md) | Source-bound inventory for the final Wine queue |
| Matching sources, SDK, distribution and bounded locked run | Component receipts | Fresh frozen core, full SDK/distribution, no component overrides |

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
`artifacts/w-final-combined-pair-ready-pe/window.exe` (SHA256
`605226d1de1ca3a55c3c8a0feaaf203a7f2a34da5f19f37ea21733e931a96cea`).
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

One evidence gap prevents closing the full engineering goal: the linked provider
inventory is not an inventory of executed upstream Wine tests. The sent/queue
HOST checks and custom Windows application are valuable separate evidence, but
do not establish an upstream user32/ntdll test result. Record a source-bound
selection, actual results and unsupported/skipped cases before full completion.
This does not prevent delivery of the simple executable John requested.
