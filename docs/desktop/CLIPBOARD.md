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
identity and library reference are retired. Forced task-death recovery requires separate qualification. The asynchronous
worker, Native text conversion and Wine adapter have dedicated gates.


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


## Native text representation

The original allocation-free codec uses UTF16LE with a terminal NUL at the Windows
boundary and FORM FTXT with separate CHRS/UTF8 chunks at the Native boundary.
The [registered UTF8 chunk](https://wiki.amigaos.net/wiki/UTF8_IFF_UTF-8_Unicode_Text)
allows legacy and Unicode representations together; Unicode readers select UTF8
chunks regardless of their position. Export preserves all Unicode in UTF8 and
counts substitutions in the Latin1 CHRS representation. Legacy CHRS-only gadgets
cannot display arbitrary Unicode; this is not evidence that they understand UTF8.
The [CSET definition](https://wiki.amigaos.net/wiki/CSET_IFF_Text_Character_Set)
identifies codeset0 as the standard Latin1 character set. Import accepts this
profile, selects full Unicode where supplied and refuses unknown declared
legacy encodings instead of guessing.

Conversion validates IFF bounds/padding, strict Unicode scalar encodings and
surrogate pairs before writing output. It normalizes Windows CRLF/CR to Native
LF and Native newline sequences to Windows CRLF. Text formatting controls are
unsupported; truncated frames, malformed text, overlapping buffers and short
destinations cannot publish partial output. Inputs must stay immutable during a
call; the asynchronous bridge must own its copied input and output buffers.

The [text gate](clipboard-text-evidence.json) separates sanitized HOST checks
from actual Native clipboard.device execution. Three independent joined readers
cover full Unicode, an independently constructed legacy Native stream and an
invalid UTF8 stream. Unit1 is cleared and owned device resources close normally.
The codec is consumed by the asynchronous worker and outbound Wine integration.

A posted Native clipboard read may wait for its CBD_POST owner. The frozen
baseline's AbortIO does not cancel it. The generic device correction registers
that waiting request and wakes its exact reader on cancellation. It clears the
wake signal before releasing the unit lock, so an abort on another CPU cannot
be erased before Wait. The reader unlinks its wait record, releases the unit
semaphore and completes with IOERR_ABORTED, zero bytes and an invalidated read ID.

The [cancellation gate](clipboard-cancellation-evidence.json) first observes the
actual Native task in TS_WAIT/SIGF_SINGLE through an independently prepared
stopped debugger. The unchanged device requires a real publication to rescue the
reader; the changed component cancels without rescue and also passes the ordinary
Unicode/legacy/malformed text gate. Its rebuild proves the unchanged component's
allocated sections and relocations match the SDK reference. This is an isolated
device qualification, not a new SDK/image or a Wine worker qualification.

AbortIO never waits behind the unit semaphore. A worker coordinator must retry
cancellation while necessary and observe actual completion, rather than treating
the AbortIO return value as a completion acknowledgement. Request/port lifetime
must cover the abort call; the worker owns and closes its task-affine ports.
The worker gate covers competing readers, early cancellation and normal shutdown.
General filesystem I/O cancellation and forced task-death recovery remain separate.


## Asynchronous worker and outbound publication

The original [worker](clipboard-worker-evidence.json) owns its reply port, request
and device open in its own Native task. A bounded copied job remains owned until
collection; short result buffers leave it available. Polling and cancellation
hold only lifecycle metadata locks, with no synchronous device transfer in the
coordinator. The request stays alive across AbortIO. Normal stop cancels a posted
read, releases ports in the owning task and permits destructive join only after
STOPPED. An export which commits before cancellation reports committed success;
cancellation cannot undo a published clipboard value.

The private Wine adapter snapshots logical CF_UNICODETEXT while the clipboard
is open and queues publication before successful close. It trims spare allocation
bytes after the first UTF16 NUL and suppresses unchanged-sequence re-publication.
WineProcess keeps only an active transfer and a latest pending copied transfer;
the resident library remains authoritative for Windows clipboard contents. The
worker converts and writes the Native primary unit0 asynchronously. Normal
Windows exit drains accepted publications and joins the Native worker before
releasing its code and coordinator resources.

The [actual outbound gate](clipboard-native-publication-evidence.json) runs the
real EDIT copy/delete/paste fixture. After the Windows producer process exits,
the Native parent opens an independent device request and verifies both Unicode
and legacy bytes on unit0. The provider-enabled W-CON gate includes worker startup
and shutdown with no publication and preserves its file/two-thread/output checks.

Automatic Native-to-Windows import and cache invalidation use deferred copied
Wine transactions and asynchronous device reads. Global arbitration between
concurrent Windows exporters requires further integration. Native device
write IDs must not be treated as permanent generations across the last device
close/reopen; a new synchronization session must perform an initial refresh.
The outbound fixture does not qualify general clipboard formats, notifications,
Native gadget Unicode rendering or failure-atomic Native file writes.


## Conditional Native import

PC_EXTERNAL replaces the authoritative format set only when the clipboard is
closed and its sequence equals the coordinator's pre-read snapshot. Allocation
and copying precede any state change. A stale result or open client returns BUSY
without replacing data; callers must resample rather than blindly retry with the
current sequence returned in the reply. Format0 is an explicit external clear.
Successful replacement clears Windows owner identity and marks external origin.
Local Empty/Put reset origin to local. The request-size guard binds consumers to
the extended provider contract; the library and Native clients rebuild together.

The Wine publication hook recognizes external origin, so a read-only close does
not send imported text back to Native. An explicit later local change remains
publishable. The [import gate](clipboard-import-evidence.json) uses real device
reads and a second service client to reject stale delivery, check open-lock
exclusion, replace formats, change per-format sequence and clear ownership.
The actual Native Wine adapter reads those data and checks publication feedback.
Existing Windows-to-Native and W-CON workloads pass with the extended contract.

This operation is a concurrency primitive for the synchronization manager, not
the manager itself. It does not establish Native data age before the sampling
snapshot or order pending exports across controllers. Windows-call refresh defers its copied server transaction while Native I/O
runs, accounts for the live device session and gives accepted exports priority.
The [actual inbound EDIT gate](clipboard-inbound-evidence.json) starts an
independent Native client with its own worker. After reading the Windows-exported
text, it publishes different text through clipboard.device. Physical Ctrl+V
then reads the replacement through genuine Wine APIs and updates EDIT. The
fixture checks one Native import, no extra Windows export, exact text, joined
workers and clean Windows process/domain retirement. Old-owner notifications,
simultaneous Windows-instance arbitration and foreign HWND mapping have separate
acceptance requirements.


## Independent Windows instances

The [two-editor gate](pair-evidence.json) qualifies independent windows,
documents, focus and survivor lifetime. The [cross-instance paste diagnostic](clipboard-pair-evidence.json)
adds physical alpha copy and beta paste. Its failure must not invalidate the
qualified document/window gate or be relabeled as clipboard acceptance.
Source readback uses genuine OpenClipboard/GetClipboardData/GlobalLock before
interpreting destination failure; an observed Ctrl+C alone cannot prove that
source bytes reached the provider.

The provider's (client,window) identity cannot be flattened to a domain-local
HWND. Equal numeric HWNDs identify different real windows in the two domains.
An inter-domain owner contract must preserve that distinction and define remote
window queries, owner retirement and message delivery. Returning the receiver's
local HWND or clearing authoritative ownership would hide the missing contract.
Export workers additionally need global publication/version arbitration; a
per-controller acknowledgement is not proof that foreign clipboard data were
published to Native clipboard.device.
