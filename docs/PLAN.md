<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Plan: Windows applications on AROS

## Outcome

Provide a maintainable Windows execution environment for AArch64 AROS, first
for native Windows ARM64 programs and then x64/x86 software through instruction
translation. The [qualified W-CON console](console/ACCEPTANCE-AUDIT.md) establishes
the first application profile; broader compatibility follows separate gates. Deliver against our maintained PomAROS core without waiting for
AROS upstream. Keep generic changes independently reviewable so selected work
can be offered upstream later with concrete benefits and regression evidence.

The first engineering outcome is a proven memory/fault/service boundary. The
first application outcome is a tiny ARM64 Windows console executable that uses
files and two threads. [Diablo IV](DIABLO-IV.md) is the long-term stress target,
not the initial implementation scope or a promise of compatibility.

The next application objective combines [desktop integration and first x64
execution](desktop/GOAL.md): an interactive ARM64 document application with
multiple windows and concurrent instances, followed by a translated x64 console.
The [first x64 console acceptance](desktop/X64-ACCEPTANCE.md) records actual
translated execution separately from the complete desktop and W-CPU gates.
The [hybrid startup evidence](desktop/hybrid-startup-evidence.json) separates real
loader/translator initialization from completed execution of that console.

## Constraints and prior decisions

Our POSIX submission was refused by the upstream maintainer. PomAROS decision
D-139 retains our stdc/posixc implementation with upstream-compatible public
ABI and selective integration of upstream fixes. D-140 gives general POSIX
facilities one provider in the shared runtime. This plan does not reverse those
decisions or move POSIX state into competing per-application implementations.

The reference is the private native repository's
[decision log](https://github.com/pomaros/pomaros-native/blob/main/docs/DECISION-LOG.md)
and [POSIX surface](https://github.com/pomaros/pomaros-native/blob/main/docs/features/posix-surface/README.md).
Independent libraries own compatibility-specific state and interfaces; generic
facilities extend the maintained core when kernel or shared-runtime support is
necessary. Stock upstream AROS support is a separate capability profile, not an
assumed consequence of distributing a library.

## Architecture and ownership

```text
Windows ARM64 PE                 Windows x64/x86 PE
       |                                |
       |                     translator (Box64EC prototype; FEX alternative)
       +----------------+---------------+
                        |
              Wine PE DLLs / ntdll
                        |
             Wine AROS host backend
                        |
       independent compatibility runtime / service bridge
                        |
       PomAROS shared runtime + generic kernel facilities
                        |
        platform services and native graphics drivers
```

For graphics, evaluate WineD3D for an early simple application, then DXVK for
D3D9/10/11 and vkd3d-proton for D3D12 over AROS Vulkan/Mesa. CPU translation and
graphics translation are independent workstreams with separate acceptance.
Apple GPTK, D3DMetal and Rosetta are not required runtime dependencies.

| Facility | Owner | Required behavior |
|---|---|---|
| Virtual address spaces, mappings, permissions, fault entry, context switching | Generic kernel/Exec in aros-core | Real semantics with bounded allocation and reliable cleanup |
| Descriptors, files, POSIX threads and general POSIX adapters | Existing shared runtime in aros-core | One implementation/state owner; ABI-reviewed additions |
| Compatibility-process lifecycle and AROS service bridge | Independent runtime here | Explicit ownership, marshalled buffers and completion semantics |
| Windows objects, registry, PE loading, NT exception mapping | wine-aros patches | Preserve Wine semantics without putting Windows structures in the kernel |
| x86 instruction execution and guest memory model | Selected translator | Correct atomics, exceptions, SIMD, JIT permissions and CPU feature reporting |
| Window/input/audio and graphics API integration | Wine backend and native providers | Native AROS behavior with explicit resource lifetime |

## Address-space feasibility gate

The design adds an isolated execution mode alongside AROS's shared native
environment. W-MEM qualifies this mode on the maintained generic core, including
two compatibility domains mapping different contents at the same virtual address.
This does not claim that stock upstream AROS supplies those extensions. Existing native applications
must continue functioning under their supported shared-space model.

Prototype how an isolated process reaches DOS/Exec/GUI services. AROS APIs often
exchange pointers and callbacks. Define handles, buffer copying or deliberate
shared mappings, validation, callback reentry and cancellation before exposing
those services. Do not map the entire native system into every process and call
that isolation. Avoid assuming ordinary linked AROS libraries can be invoked
unchanged from a private address space.

Required facilities include address reservation, commit/decommit, zero-fill,
fixed mappings, shared/private views, executable-memory policy, instruction
cache maintenance, SMP TLB invalidation, guard faults and resumable exceptions.
A malloc wrapper or a successful no-op mprotect is not an implementation.
Fault handling must define alternate stacks, nested faults, handler lifetime,
thread suspension and recovery without filesystem calls in unsafe contexts.

Native AROS treats x18 as caller-saved; Windows ARM64 uses it for the TEB.
Specify every Windows/native transition, callback, signal/fault and context
switch. Audit TLS and pthread/module ownership with the same rigor.

If this boundary cannot be made coherent, compare translator-managed guest
address spaces and a VM-backed execution environment in a written decision.
Record performance, integration and maintenance costs. A library-only solution
cannot be promised to supply absent hardware protection or private mappings.

## Source and maintenance strategy

Use pinned Wine 11.0 as the initial inspection baseline. It aligns with the
D4Mac reference's stated Wine generation, but its CrossOver-derived build
is not equivalent to stock Wine. Audit its required source patches and newer
Wine fixes before the first build; version selection is not proof of compatibility. Pin exact commits
and replay small patches. FEX is a candidate, not a selected AROS-ready backend.
Inspect its ARM64EC path separately from its Linux application frontend.

Do not clone a second generic OS checkout for this project. Reviewed generic
changes have one home in aros-core; any isolated worktree shares that ancestry.
Private integration and Apple sources never enter public core history. A build
selects one exact core/SDK/runtime/patch set and records all identities.

Track downstream generic changes by owner, justification, tests, ABI impact,
and upstream disposition. After the first useful runtime proof, prepare a
small upstream-review candidate set. Upstream acceptance is optional; maintainer
feedback may improve implementation without forcing a different product model.
No external submission or visibility change occurs without John's authorization.

## Application packaging

Use a self-contained, versioned application profile to reduce deployment and
configuration variation. The [Diablo IV recipe](DIABLO-IV.md) specifies the
runtime, per-bitness DLL providers, prerequisites and settings to investigate.
The first game product qualifies one complete combination instead of asking
users to assemble a general-purpose Wine environment. This narrows application
qualification without compromising generic OS facilities or their reuse.

## Scope and cost controls

Exclude full Darwin/Metal emulation, arbitrary kernel-mode Windows drivers,
DRM or anti-cheat bypasses, and broad game compatibility claims. Keep the first
proof independent of networking, GUI, x86 translation and proprietary binaries.
Audit launcher bitness early so a 64-bit-only prototype does not become an
unexamined product constraint.

Use milestone gates rather than promised dates. Estimate implementation only
after the substrate audit and service-bridge experiment identify actual work.
A failing prerequisite blocks dependent claims, not unrelated analysis.

## Completion definition

A usable release has reproducible builds, capability checks, an install/remove
path, qualified workload results, retained diagnostics, documented limits and
component license/source provenance. The [roadmap](ROADMAP.md) defines how each
claim becomes evidence. macOS results are comparison evidence only.

## Clipboard service boundary

The [clipboard contract](desktop/CLIPBOARD.md) keeps Win32 format/cache/owner
semantics in the Wine adapter and shared Native publication outside individual
Windows instances. Use the existing AROS clipboard.device and trusted Native
worker boundary; no replacement POSIX stack or upstream acceptance is required.
Native byte/version qualification precedes genuine Windows copy/paste and
cross-instance qualification.


Clipboard acceptance separates an unchanged-text copy/paste regression from an
independent Native replacement during the Windows session. The latter requires
actual EDIT paste, client-cache invalidation, no feedback publication and joined
Native workers; [runtime evidence](desktop/clipboard-inbound-evidence.json)
records that gate. Concurrent Windows instances require their own sharing and
independence evidence.


W-DOC isolates document persistence from the broader W-APP gate: physical open,
edit, save, erase and reload use real Windows file/control APIs, with exact
Native byte verification after process exit. The [qualified fixture](desktop/document-evidence.json)
is bounded and uses a fixed UTF-16LE document; multiple independent documents
and simultaneous Windows instances require separate acceptance.


W-PAIR uses [session-qualified launch identities and independent process
observation](desktop/PAIR.md). The same Windows PE selects its document from
GetCommandLineW; Native paths are isolated before launching concurrent processes.
Pair acceptance includes deactivation, physical focus changes and editing the
survivor after peer retirement, beyond a pair of visible windows.


Native deactivation relinquishes only the caller's domain foreground through a
private internal backend request, then uses Wine's activation/focus callbacks.
A stale HWND event cannot clear a replacement active window. The
[Native focus gate](desktop/native-focus-evidence.json) checks physical loss and
return plus exact state/text in the composite editor. Two-process focus and
shared USER/clipboard behavior remain W-PAIR acceptance requirements.


The first translated-console prototype pairs the pinned Box64EC interpreter
with an ARM64X Wine ntdll containing both native and ARM64EC code. The
[hybrid build evidence](desktop/hybrid-ntdll-build-evidence.json) establishes
linking and CHPE metadata only. Bootstrap admission must distinguish ARM64X,
ARM64EC and AMD64 images explicitly, apply the correct hybrid dynamic fixups
and initialize code classification, per-thread CPU areas and context transitions
before any x64 entry. The existing plain ARM64 runtime remains the regression
cohort; a linked hybrid DLL cannot replace its qualified execution evidence.


Image admission classifies CHPE metadata as well as the raw COFF machine.
ARM64X files can carry the ARM64 tag, and ARM64EC files the AMD64 tag; inspector
labels are not a substitute for the actual header. The [projection gate](desktop/hybrid-projection-evidence.json)
checks both raw files and independent native/alternate exports. Dynamic fixups
apply only to unpublished unrelocated scratch storage, with explicit refusal
of unsupported table versions or record types. Base relocation snapshots the projected relocation table before applying any
DIR64 writes, so writes to image metadata cannot alter later records. The
[Native loader gate](desktop/hybrid-relocation-evidence.json) checks all target
values and unchanged bytes under AROS/QEMU at two load addresses. Hybrid process
initialization and actual translator execution have separate acceptance.


The hybrid import graph retains ordinary IAT pointers to x64-compatible export
entries. The compiler-generated auxiliary IAT and its copy retain native EC
call trampolines; rewriting every ordinary import to its native redirection
would confuse these ABI boundaries. Explicit native startup/callback entry
lookup uses the CHPE redirection table separately. [Import graph evidence](desktop/ec-import-evidence.json)
checks the actual translator and Wine images against independent LLVM export
and redirection tables. A mapped-view descriptor permits export/import queries
and refuses rematerialization from the original native-view file. Version1/2
common-prefix metadata validation does not qualify every CHPE field or runtime
transition.


The [five-module graph gate](desktop/complete-ec-graph-evidence.json) covers the
actual x64 console, hybrid system libraries and pinned translator before process
admission. Independent inspection resolves direct and forwarded exports and
compares every IAT slot, every other image byte and the complete EC bitmap.

The [EC bitmap helper](desktop/ec-bitmap-evidence.json) constructs one bit per
4KiB virtual page over an explicit caller-selected address range. Only CHPE
code-map kind1 pages are marked; x64, native ARM64 and unused pages stay clear.
A rebuild from the current module set clears stale entries. All module bounds,
metadata and output aliasing are checked before writes. The caller must keep
input descriptors/images immutable during construction. Publishing the table
through PEB.EcCodeBitMap and choosing a production range consistent with the
process address-space contract belong to process initialization. The test range
is not a product ABI limit.

## Graphics integration acceptance

The [graphics design](desktop/GRAPHICS.md) follows upstream's Vulkan subclass
interface. [Sync evidence](desktop/gfx-sync-evidence.json) records the working
QEMU native/Wine/D3D12/FEX cohort; [main evidence](desktop/gfx-main-evidence.json)
records its source-bound merged-core acceptance. Main integration requires a fresh matching SDK,
reconciled MorphOS DOS64 consumers and AFS+ packet checks, native Vulkan and
Windows triangle/window gates, pixel negative controls, and CPU/console
regressions. Native AGX interface admission and DXVK D3D11 extend this ladder.
Product pins and physical hardware acceptance require their own integration.


## Named NT object boundary

Controller-local event/mutant state supports isolated Windows mechanisms. A
Battle.net browser/agent process tree requires a common typed namespace and
native broker for event/mutant identity, cross-type name collisions, per-handle
rights, cross-process wake and lifetime. W-OBJ owns that acceptance boundary;
local numeric handles cannot substitute for shared object identity. The bounded
[Windows x86 named-event diagnostic](desktop/named-events-evidence.json) covers
local creation/open/reset/wait/retirement, with cross-process limits explicit.
