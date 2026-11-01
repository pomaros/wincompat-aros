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

The [real EDIT boundary probe](clipboard-boundary-evidence.json) selects through
Ctrl+Home and Ctrl+Shift+End, verifies EM_GETSEL, then sends Ctrl+C. Classic EDIT
does not supply Ctrl+A selection in this pinned implementation. The application
observes format availability and sequence independently of its processed-copy
counter. The observer refuses to clear or paste until actual clipboard data is
available, so a received key cannot be mistaken for a successful copy.

The final workload also checks the empty EDIT state after Delete and exact text
after Ctrl+V before process stdout. Its ABI checks bind the pinned clipboard
request identifiers and field offsets. A captured unsupported open_clipboard
response is an implementation boundary, never an acceptance result.

Shared-service data and code must outlive whichever Windows client initially
creates them. A resident Native library/service can own this lifetime while Wine
adapters retain their downstream licensing. A published pointer into one
controller's CRT heap or code segment cannot supply shared process-independent
ownership.

## Native service implementation

`src/clipboard/pomclipboard.conf` defines `pomclipboard.library`, with one
Wine-independent copied-byte request vector. Its resident no-expunge lifetime
keeps published bytes available between client sessions. The library base owns
its semaphore, client identities, qualified open/owner windows, opening thread and format
allocations; no stored callbacks or client CRT allocations cross this boundary.
Detach releases that client's open lock and owner identity while preserving
immediate contents. Request data is copied before returning. Allocation failure
preserves the previous format; reads report required capacity without partial
copies. Delayed rendering is explicitly refused.

`tools/build-native-clipboard-service.py` generates the standard AROS module
scaffolding and links against a clean matching SDK/source cohort. Generated AROS
code retains its upstream notices in artifacts, outside the original MIT source.
A linked library does not prove loading, interprocess sharing or Windows support.
The [Native runtime gate](clipboard-service-evidence.json) opens the same library
from independent Native tasks, checks contention, publication after the last
library close and publisher detach, stale-client refusal and lock release on
detach. The publisher process itself stays alive during this test; its client
identity and library reference are retired. Forced task-death recovery, asynchronous device workers,
Native encoding conversion and the Wine protocol adapter require further work.


The provider exposes copied format listing/enumeration, per-format sequence
numbers and an opening-thread identity. Reopening the same window within a
client transfers the open lock to the calling thread; the previous thread cannot
close or read it. Client and HWND qualification prevent equal handles in
independent domains from being treated as the same window.

The [Wine protocol gate](clipboard-protocol-evidence.json) calls the downstream
LGPL adapter from a Native program against the resident library. Its provider
contract uses standard fixed-width types and no AROS headers, so the Wine code
holds neither native library internals nor its own clipboard contents. Windows
wire layouts remain private to Wine. Owner HWND mapping is an explicit callback;
unmapped foreign identities must fail rather than alias another domain's HWND.
This gate does not replace the real Windows EDIT clipboard workload.


## Windows EDIT integration

WineProcess optionally opens the resident provider, attaches its own client,
dispatches clipboard requests through the downstream Wine adapter and detaches
before desktop teardown. HWND callbacks validate the current domain and refuse
unmapped foreign domains. Published bytes belong to the shared service; the
coordinator owns its library reference and client attachment.

The [actual Windows EDIT gate](clipboard-copy-paste-evidence.json) selects through
physical keyboard events, copies, verifies format availability and sequence,
deletes to empty text and pastes the exact original text. Final Windows assertions
precede process stdout. Alt-F4, independent stdout reread and zero-resource
domain/window/input rundown are mandatory. Same-process Wine cache reuse is valid
when the per-format sequence matches. Cross-instance byte retrieval, Native
device synchronization and the remaining clipboard semantics require other gates.
