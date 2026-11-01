<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Native window ownership

The private ARM64 guest Win32u driver uses the existing synchronous copied
256-byte mailbox transport. Packet word0 is31, word1 is the action (1 create,
2 destroy,3 legacy geometry placement,13 position-v1), and word2 is the full32-bit HWND. No guest pointers or
native pointers appear in the packet. This is an AROS integration message,
not an upstream Wine server opcode or a Windows NT service.

The trusted coordinator derives the process/thread from the admitted channel.
It validates the HWND in Wine's native USER/desktop owner and queries parent,
style and screen-relative geometry from that owner. Desktop/Message roots
have no corresponding native window. Child windows have presentation records;
Wine draws their contents into the parent's surface. A first-level ordinary
window has an Intuition window. The provider is bounded to128 presentation
records and signed16-bit native constructor geometry, with a96-DPI initial
profile. Zero extent hides the native window without inventing visible pixels.

Intuition owns borderless native windows. Constructor tags reside in the
coordinator during the synchronous call; the retained title uses an owned
MEMF_PUBLIC allocation. Guest/private strings and buffers are never given to
the Intuition task. The ordinary profile keeps IDCMP zero. The opt-in [native source](NATIVE-EVENTS.md)
owns raw event ports/replies separately from Wine hardware-message translation. Native activation, complete Z-order synchronization and custom shape require
separate qualification. A newly shown top-level calls ShowWindow(NULL) once and WindowToFront explicitly;
later geometry updates skip ShowWindow, because NULL means WINDOW_BACKMOST for
ordinary windows. [Owned software surfaces](SOFTWARE-SURFACES.md)
supply GDI pixels through copied uploads.

Wine can notify placement before pCreateWindow; that notification validates
identity but creates no presentation record. Create rejects a duplicate record.
Destroy retires the exact full HWND/channel record and is idempotent after
retirement. Geometry/visibility updates use the server's current state.
The coordinator releases each native window, public title and record, and
closes its Intuition lease. Normal process acceptance requires zero records
before forced cleanup and equal native-open/native-close counts; forced cleanup
cannot turn an incomplete application teardown into a pass.

[Evidence](native-window-evidence.json) separates direct Windows bridge/lifetime
qualification from the actual editor's exploratory driver execution. This
provider handles native frame lifetime; the surface provider owns pixels.
Native keyboard, mouse, focus and clipboard delivery remain separate.

## Position-v1 ordering

Action13 carries uint32 flags in word3, uint32 insert-after in word4, version1
in word5 and zero reserved words6..31. Ownership checks precede presentation.
Legacy action3 retains geometry-only behavior. SWP_NOZORDER ignores insert-after
and preserves native depth. Supported explicit depth intents are HWND_TOP,
HWND_BOTTOM and HWND_NOTOPMOST, mapped to native front/back without activation.
Topmost bands and insertion after a sibling are explicitly unsupported; their
status is returned and logged by the Wine driver. No guest/native pointer crosses
the boundary. Complete cross-process sibling ordering needs a shared service.

[Stacking diagnosis](window-stacking-diagnosis.json) and
[Wine subset/runtime evidence](wine-subset-evidence.json) retain the original
failure separately from the corrected qualification.
