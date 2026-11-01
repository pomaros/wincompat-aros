<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Interactive Windows desktop and first x64 execution

## Outcome

The first application milestone covers W-GUI, W-APP and W-XLT. Completion requires both a useful
Windows ARM64 document application and a genuine translated Windows x64 console
running through Wine under AROS/QEMU. A first window or a translator assessment
alone cannot complete this goal. Status belongs in the [roadmap](../ROADMAP.md).

## Acceptance

- Run an ARM64 PE using real Wine user32/GDI semantics and an AROS window provider.
  Exercise keyboard/mouse delivery, focus, resizing, clipboard and clean close.
- Use a main document window and a secondary dialogue. Check overlap, uncover
  and redraw with independent framebuffer observations and application state.
  A screenshot alone cannot establish input routing or correct content.
- Open a document, edit it through injected input, save and independently reread
  its exact contents. Exercise two concurrent instances with separate documents,
  focus transitions and closing one while the other remains functional.
- Record targeted Wine test results, unsupported cases and native/Windows object
  cleanup. Keep the qualified W-CON console as a regression.
- Select a translator from pinned source inspection, then run a genuine x64 PE
  through Wine on AROS/QEMU with checked stdout, file roundtrip and clean exit.
  Host translator tests and ARM64 code carrying an x64 label do not satisfy it.
- Bind sources, binaries, SDK, image, commands and bounded supervisor results.
  Full W-CPU exception/atomic/SIMD/callback/thread qualification is a later gate.

See the [source-boundary audit](BOUNDARIES.md) and [PE build evidence](build-evidence.json).

The [Win32u port boundary](WIN32U-PORT.md) follows actual GUI initialization
evidence and identifies the next implementation batch.

See the [combined qualification audit](FINAL-QUALIFICATION.md) for the full
requirement matrix and source/build acceptance boundary.

## Implementation order

1. Audit the pinned Wine win32u/user32/GDI split, driver boundary, server calls
   and callback entry. Compile the necessary genuine PE modules and identify
   the first missing runtime boundary using the existing debugger procedure.
2. Implement the native window/event/surface provider and Wine integration;
   qualify a window and real input before adding controls and document workflow.
3. Qualify repaint, focus, clipboard and concurrent instances; integrate the
   editor workload and targeted Wine regression inventory.
4. Inspect FEX ARM64EC and alternatives early for host coupling, memory ownership,
   JIT execution, callbacks and ABI dependencies. Record the selected approach
   and implement the first translated console after its prerequisites exist.

The existing Wine11.0 win32u Makefile declares both win32u.dll and win32u.so;
main.c exposes NtUser/NtGdi syscall entry points. The GUI work must account for
that host implementation boundary and cannot be reduced to drawing a native
window from the console supervisor. This is an initial source observation,
not a selected complete port architecture.

## Ownership and operating rules

Generic OS changes belong only to aros-core. Wine derivatives retain their
license in private wine-aros; original integration belongs in private
wincompat-aros. Preserve validated cohorts and product pins. Use fresh locked,
bounded QEMU profiles and debugger evidence for actual failures. No physical
M1/GPU work, Apple code transfer or external upstream submission is included.
The final audit must distinguish implemented behavior, HOST checks, compilation,
actual AROS execution and Windows execution, and record unsupported features.

## Translation fixture

`tools/build-wcon-probe.py --machine x64` builds a genuine AMD64 PE from the
same file/event/two-thread workload as W-CON. It has an architecture-specific
`W-XLT` output marker. The default ARM64 build remains byte-identical to the
qualified console. [Build evidence](x64-probe-evidence.json) proves compilation
and imports only; translated execution and native teardown are required for
W-XLT acceptance.

## Acceptance record

The [requirement audit](FINAL-QUALIFICATION.md) records the coherent Windows
ARM64 application, selected upstream Wine assertion subset, W-CON regression and
first pinned translated x64 console passes. The executable is an instrumented
small demonstration, matching John's clarified delivery scope. General-purpose
editing, arbitrary applications, full W-CPU and games require separate milestones.
