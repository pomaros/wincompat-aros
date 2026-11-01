<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Software surface implementation plan

W-SRF delivers actual Wine GDI window pixels to ordinary Intuition windows.
It is a dependency of the interactive editor, not GUI acceptance by itself.

## Audited Wine boundary

Pinned Wine11 win32u/dce.c creates driver surfaces through pCreateWindowSurface.
The callback receives a monitor-DPI rectangle rounded up to128-pixel extents.
A successful replacement owns the returned surface reference and releases the
previous one. Generic window_surface_create owns its color DIB and initializes
its pixels; window_surface_release deletes DIB/shape/clip objects before the
backend destroy callback. The backend must not dereference those objects in
that destroy callback.

window_surface_flush holds the surface mutex, intersects accumulated damage
with the surface extent and passes color BITMAPINFO/bits plus optional shape.
Dirty coordinates are relative to the surface origin; the separate rectangle
provides its window-relative offset. Returning FALSE retains dirty bounds for
retry. Returning TRUE must mean copied pixels are retained or presented by the
native owner. An unimplemented fallback silently discards painting.

## Ownership and transport

Keep native surface records separate from native window records: Wine may
paint before pCreateWindow. Allocate a per-surface generation token; bind it to
full HWND and channel. Resize replaces a surface without allowing old destroy
or delayed chunks to retire its successor. Destruction, window retirement and
process rundown release every pending upload and public backing.

Extend the existing copied packet31 exchange with explicit surface operations.
Use bounded copied chunks, never guest pointers. Stage uploads separately from
committed pixels; only a validated complete upload may change presentation.
Validate dimensions, stride, offsets, byte counts, signed destination arithmetic,
HWND/thread identity, generation, limits and cancellation before mutation.
Retain committed backing for exposure/redraw and for painting before native
window creation. Avoid millions of per-pixel service calls: transfer contiguous
chunks, then commit one rectangle.

## AROS presentation

The qualified SDK offers cybergraphics WritePixelArray with RECTFMT_BGR032
(115), matching opaque little-endian32-bit BI_RGB bytes B,G,R,unused. It also
exposes RECTFMT_BGRA32, whose alpha semantics are distinct. Inspect and qualify
the actual QEMU screen HIDD bitmap and pixel readback; declarations alone do
not prove presentation. Source buffers crossing into graphics/Intuition must
be owned MEMF_PUBLIC allocations. Bound srcmod/destination arguments to the
public API widths. Use the native window RastPort so normal OS clipping applies;
coordinate placement and visible-region clipping still need end-to-end tests.
Shape/alpha/color-key behavior cannot be claimed from opaque pixel delivery.

## Acceptance

- Real Wine GDI draws text and nonuniform colored regions in a Windows window;
  captured destination pixels match source samples, orientation and offsets.
- Paint before native creation, resize/replacement, partial dirty updates,
  occlusion/exposure, clip changes and independent windows retain correct pixels.
- Malformed/partial/stale uploads preserve committed pixels and cannot cross
  channels; failure and teardown release staging/backing with no pending work.
- Strict AROS/QEMU run preserves W-CON and all existing resource gates.

The editor additionally requires real input/focus, controls/dialog, clipboard,
document operations and two independent instances. W-XLT remains separate.
