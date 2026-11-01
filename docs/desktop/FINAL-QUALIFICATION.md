<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Combined desktop qualification

The full goal requires one reproducible application/runtime cohort. Component
passes establish individual behaviors; they do not establish this final gate.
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
`tools/package-restricted-candidate.py --smp` and use the strict diagnostic driver
in coherent mode without kernel/FAT/device substitutions. Build integration
libraries and Native probes against that same SDK and frozen source.

Retain the previous component/reference cohorts until the replacement has a
terminal receipt. Preserve translator pin/license and distinguish the first
x64 console from complete W-CPU exceptions, atomics, SIMD, JIT/callback and thread
qualification. Games and Battle.net are outside this acceptance.
