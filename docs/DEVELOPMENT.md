<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Development procedure

Read the [plan](PLAN.md) and [roadmap](ROADMAP.md) before implementation.

1. Pick one roadmap outcome and its evidence requirements.
2. Route generic OS work to the canonical aros-core and Apple platform work to
   pomaros-native. Read that repository's AGENTS.md/CLAUDE.md before editing.
3. Keep original compatibility libraries here and Wine changes in the private
   wine-aros patch queue. Do not add a competing POSIX implementation.
4. Resolve sources from sources.lock.json; check repository URL, commit, dirty
   state and submodule requirements. Inspection clones are not complete SDKs.
5. Keep downloads, prefixes, logs and build output outside tracked sources.
   Use explicit sibling Build directories, not the retired integration checkout.
6. Review licenses before importing code. Preserve upstream notices. New
   standalone sources use SPDX-License-Identifier: MIT and Copyright (c) 2026
   John Knipper. AROS changes use its required APL header; Wine derivatives
   retain Wine's applicable licensing.
7. Run focused checks, record identities and limits, update roadmap status and
   the journal, inspect diff/check and commit to the authorized private origin.

Before any physical target access, read the native product's current milestone
and target-control documents. A target hold includes readiness probes. Do not
restart retired agents or board automation.

External upstream remotes are fetch-only. Publishing here is authorized;
changing visibility or sending upstream patches is a separate action requiring
John's authorization. Never transfer private Git ancestry into public aros-core.
