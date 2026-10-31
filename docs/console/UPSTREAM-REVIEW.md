<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# W-CON source ownership and upstream review candidates

Delivery uses the maintained PomAROS core; it does not wait for acceptance of
our POSIX submission. This classification prepares review, not external
publication. All generic commits are already in the authorized public
pomaros/aros-core history, with no private Apple ancestry or source transfer.

| Source group | Owner and disposition | Benefit and evidence |
|---|---|---|
| DOS50.88 atomic OpenWithInfo and FAT create/truncate outcomes | aros-core a58239cae6d; candidate for a focused upstream API/filesystem review | Reliable create-vs-truncate outcome without a pre-stat race, useful beyond Wine; native outcome/sharing/content/cleanup checks and full console file roundtrip. Public ABI addition requires maintainer review. |
| FAT shared-open rejection against an exclusive lock | aros-core93305c7a54e; candidate for an independent correctness fix | Restores exclusive sharing in both directions. The debugger exposed the defect; native regression verifies refusals and preserved data. |
| API29 isolated low mappings and API30 validated context restoration | aros-core, retained PomAROS architectural extension; upstream discussion before proposing individual patches | Private address spaces and complete context restoration support compatibility runtimes beyond Wine. Full W-MEM and genuine console evidence; architectural review is broader than a filesystem fix. |
| Native/restricted trap admission and associated probes | aros-core; review alongside the API extension | Prevents native caller admission to restricted-only operations; HOST admission controls and coherent runtime regression. |
| Windows handles, loader/NT transport, waits, threads and process state | Private wine-aros LGPL patch queue | Windows semantics stay outside the generic OS. Thirty replayable patches and qualified console execution. A future Wine submission requires separate scope/license review and John's authorization. |
| Original loader/service orchestration and qualification tooling | Private wincompat-aros MIT integration | Independently maintained compatibility runtime using one generic core; no second POSIX or kernel implementation. |
| Apple hardware/platform sources | Private pomaros-native; outside W-CON changes | No M1/GPU work or hardware-source publication performed for this milestone. |

The earlier [W-MEM classification](../memory/UPSTREAM-REVIEW.md) remains the
review record for that substrate. Keep public fixes small with standalone
regressions and consumer benefits. The official upstream remote is fetch-only;
actual external submissions and visibility changes require explicit authorization.
