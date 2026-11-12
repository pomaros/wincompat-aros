<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Source inventory

The [lock](../sources.lock.json) records exact inspection commits and local
checkout locations. These are upstream sources, not vendored into our private
repositories. Fetch-only push URLs protect against accidental upstream writes.
The [W-AUD audit](w1/README.md) selects the retained VM core/SDK reference and
records the newer canonical source inspection separately.
The Wine base is also recorded in wine-aros/upstream.lock.json; update both in
one coordinated change when changing that base.

| Input | Use | License boundary |
|---|---|---|
| Wine 11.0 | ntdll host boundary, loader, server, ARM64 and ARM64EC audit | Wine file licenses and COPYING.LIB; derivatives retain their terms |
| musl1.2.5 | Linux libc and [AROS transport queue](../third_party/musl/README.md), including counter-backed clock reads | MIT; retain upstream notices |
| FreeType 2.14.3 | Font engine for the ARM64 PE graphics profile; static archive compiled only | FTL; retain upstream notices and binary documentation attribution |
| FEX | Candidate translator/ARM64EC feasibility audit | Inspect root and FEXCore licenses plus dependency notices before reuse |
| Mozilla public CA bundle through curl | Pinned certificate input for the host-helper profile; HOST decoding only | MPL2.0; retain source/license notices when packaging |
| jonx/D4Mac | Launcher/game dependencies and macOS comparison | MIT launcher; bundled third-party components have separate terms |
| CEF branch5359 C API headers | Standalone consumer of the installed CEF108 library; [probe inputs and ABI](../tests/linux/CEF-BROWSER.md) | BSD; notices in tests/linux/cef-licenses. Chromium's pinned net_error_list.h is a separately hashed header input, not a Chromium source checkout |

Clones are shallow, detached and pinned, with no recursive submodule checkout.
Fetch missing history or required submodules explicitly when a build or review
needs them. No upstream build scripts or downloaded game/runtime bundles are run
by the bootstrap. Never treat the checked-out ref name as a substitute for the
locked commit.

## Our patch queues and upstream contributions

A third-party project we modify is carried as our own patch queue on its
pinned clone: [wine-aros](https://github.com/pomaros/wine-aros) for Wine,
[box64-aros](https://github.com/pomaros/box64-aros) for Box64. FEX runs
unmodified; its first patch creates `pomaros/fex-aros` on the same model.
Our fixes never wait on upstream. Every defect in upstream code that we find
and fix is listed in the queue's `docs/BUGS.md`, with the upstream commit at
which it was last seen; recheck each entry when the lock moves.

The private local `../qt-aros` queue owns the Qt Win32 event-loop correction.
Its lock selects the official Qt Base source; vendor DLL diagnostics require
the exact recorded hash and stay separate from source-built Qt qualification.
The delayed posted-event fixture and actual application execution live here.

The private local `../cef-aros` queue owns the Windows CEF allocator correction
for Wine. Its Chromium source-file pin and exact vendor diagnostic are separate
from a full source-built CEF release and from the native AROS browser port.
Application execution and lock-dependency diagnostics live here.

We submit a fix upstream only to a project whose contribution policy accepts
LLM-written code, and only with John's go-ahead for that submission. Check
the policy again before proposing a submission. A project that refuses gets
no pull request; the bug list stays in our queue.

| Project | LLM-written contributions | Checked | Source |
|---|---|---|---|
| Wine | Refused | 2026-11-02 | wine-devel "AI Assisted Code Contributions Policy" |
| Box64 | Refused when fully or predominantly AI-generated | 2026-11-01, main 22f67f2 | CONTRIBUTING.md, AGENTS.md |
| FEX | Refused ("No AI/ML/LLM/etc code contributions") | 2026-10-29, d321f49 | CONTRIBUTING.md, AGENTS.md |

## Existing sources to reuse

- Canonical generic OS: ../aros-core. Read its own instructions before editing.
- Native product: ../pomaros-native. Core/SDK acceptance and target holds live
  in its docs/MILESTONES.md; this inventory does not override them.
- Runtime rationale: ../aros-next/docs/features/posix-runtime/design.md.
  Historical design assertions need matching canonical source/runtime evidence.
- Native POSIX decisions: D-139 and D-140 in the native product decision log.

## Fetch when their milestones require them

- [DXVK](https://github.com/doitsujin/dxvk) and
  [vkd3d-proton](https://github.com/HansKristian-Work/vkd3d-proton): W-GFX feature
  audit and integration. Select versions against the actual Vulkan provider.
- Additional translator dependencies: only after the FEX feasibility audit.
- Wine/CrossOver source corresponding to a D4Mac-specific fix: only after the
  exact distributed source version and actual patch have been located.

Apple's [GPTK repository](https://github.com/apple/game-porting-toolkit) is a
reference, not a runtime dependency. No GPTK/D3DMetal/Rosetta binaries are cloned
or redistributed by this project.

## Additional translator comparison

The pinned Box64 inspection clone supplies a second candidate alongside FEX.
Inspect its dedicated wine/box64ec target separately from the Linux executable;
the README/CMake option labels lag the source implementation. The
[boundary audit](desktop/BOUNDARIES.md) records this discrepancy and remaining
ABI/runtime requirements. No translator is selected by a successful clone.

## FreeType attribution

The font-engine work is based in part on the work of the FreeType Team.
[FreeType Project](https://freetype.org/). The unmodified pinned source retains
LICENSE.TXT, docs/FTL.TXT and per-file notices; distribution packaging must
carry those notices and this attribution with any binary that uses the engine.
The compiled static archive is a prerequisite, not Wine font/runtime acceptance.

## Wine Tahoma fixture

The installed system-font profile also carries the unmodified System.ttf and
Tahoma.ttf from the selected Wine tree. System.sfd records Huw D M Davies and
Dmitry Timoshkov's2004 copyright and LGPL2.1-or-later notice. The profile copies
both corresponding SFD sources and Wine's COPYING.LIB alongside the runtime
fonts, and binds their hashes. These third-party assets retain their original
notices and license.

The controlled font probe embeds the unmodified Tahoma.ttf from pinned Wine.
The corresponding tahoma.sfd carries Larry Snyder's2004 copyright, the
Bitstream Vera Sans2003 attribution and LGPL2.1-or-later license notice.
The builder records both font and source-notice hashes. Font bytes retain their
upstream notices and are not relicensed by our MIT test wrapper.

## Liberation default families

The Wine prefix uses unchanged Liberation Sans, Serif and Mono TTFs from the
archive pinned in `sources.lock.json`. Their original SIL Open Font License1.1
and embedded notices accompany the staged runtime files. Wine registry aliases
provide the Windows default family names without modifying the font binaries.
See the [prefix setup procedure](../tests/linux/DWRITE-FONT.md#prefix-font-setup)
and its separate DirectWrite/Chromium checks.
