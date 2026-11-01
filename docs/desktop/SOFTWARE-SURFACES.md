<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Owned software surfaces

The Wine AROS driver implements pCreateWindowSurface with real Wine color DIBs.
GDI paints ordinary top-level surfaces; children use their parent's surface.
Layered/shape composition, native input and complete editor acceptance have
separate gates. [Evidence](surface-evidence.json) distinguishes HOST storage,
actual Windows transport, and real editor observation. [Editor pixel evidence](editor-pixel-evidence.json)
records actual EDIT text and complete initial viewport equality; [inspection](PIXEL-INSPECTION.md)
separates early display snapshots from settled observations.

## Wine lifetime

win32u/dce.c supplies monitor-DPI rectangles rounded to128-pixel extents.
window_surface_create owns the color DIB and initializes it to white. A successful
replacement owns the returned reference and releases its predecessor. Generic
window_surface_release deletes DIB/shape/clip objects before the backend destroy
callback; that callback uses only its token and owned clip array.

window_surface_flush holds the surface mutex and intersects damage with the
extent. Dirty coordinates are surface-local; the separate rectangle supplies the
window-relative origin. The driver accepts top-down32-bit BI_RGB, copies visible
clip intersections and retains dirty bounds on transfer failure. Shape bitmap
composition is unsupported. Native ordinary window clipping applies separately.

## Copied transport

Packet31 retains window actions1/2/3. Surface actions use this layout:

| Action | Fields after opcode/action/HWND | Meaning |
|---|---|---|
|4 create| width,height,uint32-encoded signed x,y | Allocate owned white backing; reply word1 is a64-bit token |
|5 begin| token,left,top,right,bottom | Stage one bounded surface-local dirty rectangle |
|6 data| token,offset,length; bytes48..255 | Append up to208 copied bytes, contiguous in the staged rectangle |
|7 commit| token | Publish only a complete upload, retain backing and present the newest generation |
|8 destroy| token | Retire exact token; repeated retirement is harmless |
|9 abort| token | Discard staging without changing committed pixels |

Every request derives its thread from the admitted channel. Creation checks the
full HWND's actual thread owner; subsequent actions bind token, channel and HWND.
Dimensions are at most4096, with128 records and32MiB aggregate backing/staging.
Bounds, byte counts and allocation failures preserve committed pixels. Source
pointers never cross the packet boundary. Uploads use independent staging and
commit copies complete rows. A replacement suppresses presentation by older
references even before its first paint. Retirement frees staging and backing.

Native surface records are independent of native window records: Wine may paint
before pCreateWindow. Committed pixels are retained until native construction.
Destroying a native window also cancels its retained surfaces and partial uploads.
Normal teardown requires live0/bytes0/uploads0 and no forced cleanup.

## Native presentation

Native backing and staging use MEMF_PUBLIC. Presentation uses the matching native
window RastPort and cybergraphics WritePixelArray/RECTFMT_BGR032, with B,G,R and
an unused byte. Viewport cropping bounds native coordinates and16-bit stride.
The alpha byte is not interpreted as transparency. Native dimensions include
Wine's nonclient frame, because the Intuition window is borderless.

A newly shown native window enters the front of the native stack. Later geometry
notifications preserve native ordering. This does not qualify general Wine
Z-order, focus or multiwindow overlap. Exposure/redraw and zero-extent/reparent
visibility transitions require additional qualification.

## Acceptance gates

- Genuine GDI text/nonuniform colors appear in a Windows window; destination
  samples match source orientation, coordinates and dirty updates.
- Pre-create painting, resize/replacement, occlusion/exposure, clip changes and
  independent windows retain correct pixels.
- Malformed/partial/stale uploads preserve committed pixels and cannot cross
  channels; failure and teardown release all staging/backing.
- Strict AROS/QEMU execution preserves W-CON and its resource gates.

The interactive editor additionally requires keyboard/mouse/focus, controls and
dialogue, clipboard, document operations and two independent concurrent instances.
W-XLT remains separate. A screenshot alone does not satisfy these acceptance gates.
