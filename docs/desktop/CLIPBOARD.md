<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows clipboard integration

Wine user32 EDIT copies immediate CF_UNICODETEXT data through genuine
OpenClipboard, EmptyClipboard, SetClipboardData and CloseClipboard calls.
Win32u owns client cache handles and Unicode marshaling. Its server protocol
uses requests207–218 for open/close, ownership, data, enumeration and listeners.
The copied server transport can carry these requests without exposing a guest
pointer to Native code.

Clipboard contents belong to the shared window-station service. Separate
Windows instances must see published contents; a controller-local byte array
cannot be the production clipboard. Process/channel identities qualify HWND
owners so equal numeric handles from different domains cannot alias. Immediate
published contents survive owner exit; transient transfers and owned locks drain.
Delayed rendering, format conversion and notifications require explicit semantics.

AROS clipboard.device supplies shared Native bytes and version observations.
Production uses primary unit0; isolated substrate tests use unit1. The Native
provider must preserve FTXT/CHRS framing, odd-byte padding and explicit character
encoding. A byte read/write test does not qualify Unicode conversion or clipboard
sharing with every Native text gadget.

The device performs synchronous operations in its caller. A read retains its
unit semaphore until EOF, and a write publishes at CMD_UPDATE. Delayed CBD_POST
rendering can wait for another task. Device I/O therefore belongs to a Native
worker with its own reply port/request; the Wine coordinator must remain able to
service input, callbacks and cancellation. The existing trusted service boundary
is the integration point, rather than another POSIX implementation.

The device's per-read handle and current published version are different
identities. CBD_CURRENTREADID and CBD_CURRENTWRITEID report the write version;
an active CMD_READ uses its own read-session ID. Import/cache invalidation must
respect this distinction. The service must also coordinate Windows clipboard
open/owner state across clients; clipboard.device's per-operation synchronization
alone does not implement the Windows open-lock contract.

The [Native substrate evidence](native-clipboard-evidence.json) and
[source audit](clipboard-source-audit.json) separate actual AROS execution from
unimplemented Windows server/provider behavior. Full W-CLP acceptance includes
real EDIT copy/paste, cross-instance contents, Native integration, invalidation
and failure/retirement cleanup.
