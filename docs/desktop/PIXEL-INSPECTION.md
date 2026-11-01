<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Independent GDI pixel inspection

The observer captures an actual Windows editor color DIB and compares it with
the QEMU display. [Evidence](editor-pixel-evidence.json) records results and
scope. A snapshot match does not qualify input, exposure, resizing, document
operations, multiple instances or normal application teardown.

## Frozen observer cohort

Use tools/inspect-wgui-surfaces.py through tools/restricted-vm-diagnostic.py's
--debugger-script option and a fresh coherent isolated profile. The observer is
specific to the qualified lot89 Win32u DLL, SHA
c14cc238bc4ce37492190dd84f144efca1b251fdf2ac4764e786cf8c6f4bb957.
It checks its local identity, loaded packet/flush instruction signatures and
captures only bounded, validated top-down32-bit color DIBs. Its private Windows
surface header offsets and callback RVA require revalidation when that DLL
changes. A link map generated from a byte-identical DLL establishes callback
location; the recorded command and hash proof live in the evidence receipts.
Keep earlier validated frontends and SDKs intact.

The debugger records the last color surface before the first NT0x5b message
wait, its dirty bounds and the queue handle. It then resumes the actual wait for
one bounded0.5-second host observation interval and independently interrupts the
VM. QMP captures the resulting screen. This interval belongs to observation;
no product sleep, fake input or renderer modification is introduced. It is not
a guarantee that arbitrary rendering workloads have settled.

Pausing immediately before that wait can capture a preceding display frame even
though Wine has rendered the EDIT text and retired its dirty bounds. Preserve
that mismatch as an observation rather than changing the renderer from a photo.
Wine's wait_objects path already flushes surfaces before waiting. Inspect the
actual source, upload and display state before choosing a correction.

## Pixel comparison

After the bounded diagnostic terminates, run:

```sh
python3 tools/compare-wgui-pixels.py \
  --capture artifacts/w-gui-edit-pixel-proof \
  --out artifacts/FRESH-pixel-comparison \
  --window-rect 80 60 480 320
```

The rectangle is the observed native window x,y,width,height. The tool requires
successful independent capture, fixed opaque surface origin, bounded source
bytes and supported PNG8-bit RGB/RGBA encoding. It validates PNG CRC/zlib data,
compares every RGB pixel and records input hashes and derived source previews in
a fresh output directory. Capture files are unchanged. A mismatch returns1;
MATCH returns0. Neither result changes the diagnostic driver's exploratory FAIL
into complete GUI acceptance. Retain its debugger_exit and evidence scope.

Native resource/W-CON qualification uses the separate strict surface runtime.
After terminal diagnostics, remove only their owned disks under profile locks
and after verifying no live consumers. Retain source bitmaps, screenshots,
comparison receipts, commands and the qualified DLL.
