<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Drawing through another process's window DC

Build win-gdi-foreign-dc.c as PE32 with the pinned llvm-mingw compiler,
Wall/Wextra/Werror/O2/static, linking user32 and gdi32. It creates a top-level
window and child, draws blue through its own child's DC, then launches itself
with that HWND. The second process draws green through GetDC on the foreign
child. The parent pumps messages while waiting, independently reads the pixels,
prints a result, and leaves the window visible for10seconds. An unresponsive
owned worker is bounded to15seconds.

## Installed M1 acceptance after the driver change

Wine Linux patch 0017 shares the backing section of an ordinary window with
foreign DCs. The worker and parent must both read the expected green value.
The GDI probe exits 0 only when the local and foreign checks pass. On
generation 12 the native panel independently showed both rectangles.

    DRAW pid=32 hwnd=0001006C ok=1 pixel=dc3c1e expected=dc3c1e
    DRAW pid=220 hwnd=0001006C ok=1 pixel=46be14 expected=46be14
    GDI-FOREIGN local=1 before=f5f5f5 after=46be14 expected=46be14 worker=0 PASS

The direct scanout sampled RGB (30,60,219) and (20,189,70) in the interiors
of the two rectangles. The tested win32u.so SHA-256 is
508f3bea21ea87d63b3ecce1b1ffe572a595a3679c5d1ea9dd1b2b9bc56a0de6.
The fixed driver still needs the same check on QEMU.

## Earlier controls

Actual api36s/LinuxHost/Wine result in persistent runner1, job4:

```text
DRAW pid=648 hwnd=0005005E ok=1 pixel=dc3c1e expected=dc3c1e
DRAW pid=684 hwnd=0005005E ok=1 pixel=ffffffff expected=46be14
GDI-FOREIGN local=1 before=f5f5f5 after=f5f5f5 expected=46be14 worker=2 FAIL
```

Blue is visible, green is absent. This is a reproduced backend gap, not an
upstream Wine defect or a passing graphics qualification. Source inspection:
win32u/dce.c update_visible_region calls pGetDC, but takes a window surface only
from a locally-owned top-level WND. The minimal AROS driver has no pGetDC/GDI
foreign-drawable backend. Ordinary in-process GDI works.

On installed M1 generation 12, the same PE32 test under LinuxHost d2e4abe
read dc3c1e for its own blue rectangle. The worker read ffffffff after
drawing green through the foreign child DC. The owner read f5f5f5 both
before and after the worker. The native log contains the FAIL verdict.
The QEMU and M1 results agree at all three pixel checks.

Chromium108's software_output_device_win.cc chooses WinDirect for ordinary
non-layered windows. That code calls GetDC(hwnd) and copies the software canvas.
Its layered-window alternative delegates drawing to the browser process.
This makes foreign drawing a concrete explanation to test for CEF's loaded
but white ordinary window; the small GDI failure alone does not prove which
path the installed fork actually took.

The next controlled comparison keeps the same CEF probe and adds the normal
Chromium switch --in-process-gpu. Rendering/input must be observed before
claiming that configuration works. A configuration comparison does not implement
foreign DC support in the backend.

PE32 SHA8bbbd98417c3746c12bcd29664f68b21ff51c4aa98a7480e8b389501f297e371;
Build/w-win-gdi-foreign1/gdi-foreign.exe, runner1 log, and
Build/w-linux-launch/gdi-foreign1-current.png preserve the evidence.

Pinned primary source:
https://raw.githubusercontent.com/chromium/chromium/108.0.5359.125/components/viz/service/display_embedder/software_output_device_win.cc
and sibling components/viz/host/layered_window_updater_impl.cc.
