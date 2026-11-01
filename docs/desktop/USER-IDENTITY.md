<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows identities across AROS domains

A Windows HWND returned by the clipboard must identify its actual window across
process boundaries. Equal process-local numbers are insufficient. The clipboard
provider retains the owner client/window pair; an unresolved foreign pair fails
before OpenClipboard changes lock ownership. Returning a local alias or clearing
the owner to make a paste succeed violates this contract.

## Process and thread identity

Native WineProcess obtains a utility.library GetUniqueID64 value for each
Windows process and thread and projects the supported boot sequence interval
one-to-one into nonzero32-bit Windows PIDs/TIDs. Values outside that interval fail admission rather
than wrapping. The full Native identity remains the allocation source; Windows
PID is propagated to the thread registry, main/child TEB client IDs, window
metadata and client-owned USER entries. A process does not obtain a new PID
when it creates another thread.

Utility's boot sequence starts at0x100000000. The bounded PID projection accepts
0x100000000 through0x1fffffffe and adds one after subtracting the sequence base.
It exhausts explicitly after that interval; arbitrary truncation is forbidden.
The Wine thread registry admits explicit Native TIDs and rejects reused/backward
values; its minimum advances only after successful preparation. The global
Native allocator never rolls back or reuses an allocation on failure. Main and
child TEB client IDs, queries and USER metadata use those IDs. Native domain
channels remain separate scoped execution keys. USER indices still require a
shared allocation/lifetime contract; identities alone do not route messages.

## Shared USER and routing contract

The independent Native compatibility service owns canonical window identity,
not generic OS code or a duplicate POSIX provider. Its contract requires:

- A globally allocated USER index/generation, qualified by its owning process
  and thread. Destroy/recreate must reject stale handles without aliasing a
  different process's window. The Native owner retains its actual window object.
- Process-local shared USER tables expose the correct PID/type/generation.
  Foreign entries cannot expose another domain's private object pointers or
  private shared-slot locators. Broker lookups revalidate canonical lifetime.
- Foreign window metadata and message requests route to the real owning Native
  coordinator. Numeric equality with a local HWND never selects a recipient.
- Synchronous clipboard-owner notifications use copied scalar payloads and
  owned completion tokens. Timeout, owner/window destruction and client detach
  retire pending sends; late replies cannot write into a retired caller.
- Immediate clipboard data remain available while the originating window lives
  or after its client detaches according to the clipboard service contract.
  Delayed rendering is a separate capability, not fabricated empty data.

Wine-specific handle/message adaptation belongs in wine-aros. Original Native
broker/library state and its copied contract belong in wincompat-aros. Kernel
changes, if required for a generic capability, belong only in aros-core.

## Canonical registry primitive

The original Native [registry](../../src/user/identity.h) stores only scalar
client/PID/TID/type ownership, indexed across all clients. Its resident owner
supplies storage and serializes calls. The registry contains no private window
pointer, shared-slot locator or callback. Native owners retain those locally.

Allocation uses Wine's index encoding (0x20 + 2 * index) and generations1 through
65534. Retirement retains the generation tombstone; exhaustion retires the index
permanently. Query/release require the complete canonical handle. Foreign release
is denied. Client detach revokes its entries without revoking peer identities.
Wine's truncated/odd aliases require an explicit adapter resolution; the shared
broker does not accept them as canonical capabilities.

The [primitive check](../../tools/test-user-identity.py) exercises ownership,
stale/odd/truncated handles, two clients, survivor lifetime, complete generation
exhaustion and the last representable index under HOST ASan/UBSan, with optional
AROS object compilation. This is distinct from resident-service execution,
process-local Wine table publication and routed Windows message acceptance.

## Resident admission and ownership

The Native pomclipboard.library exposes PomUserRequest at vector6 under the
same semaphore as client admission and clipboard ownership. PC_ATTACH issues a
client identity; PC_DETACH revokes its canonical USER entries. First allocation
binds that client to its Windows PID; subsequent allocations cannot switch PID.
Trusted Native coordinators resolve the thread identity before requesting work.
The library is not an untrusted Windows-call entry point.

The resident service owns and lazily allocates the full bounded registry. Its
storage and generation tombstones persist across last-client closure, preventing
handle resurrection on reopen. Client-owned identities drain separately from
this deliberately resident allocator storage. Query copies scalar metadata to
an attached client; release requires the allocating client. Failed calls do not
replace handle/identity outputs. No service request invokes a private callback.

Wine allocation requests canonical identities before publishing its local
USER table and releases them if publication fails. Local publication is revoked before
retiring canonical ownership on destruction. The provider remains attached until
local manager cleanup completes. A failed provider release poisons the store
and stops local lookups. Foreign table entries must carry
correct PID/type/generation without local object pointers or private locators.
The [publication/rollback integration](shared-user-allocation-evidence.json)
has a separate acceptance gate from the
Native service protocol.

## Fresh foreign lookup

A foreign identity lookup returns copied scalar metadata from the canonical
service at the time of the query. It must not grant access to a private owner
pointer or shared payload locator. Complete stale generations fail; any lookup
race is bounded by that authoritative query rather than an unbounded cached
foreign table entry. Local current-process table publication retains its owned
lifetime and existing fast path.

The resident PU_RESOLVE operation explicitly implements Wine's truncated,
odd-handle and wildcard-generation lookup forms and returns the current complete
handle plus owner metadata. PU_QUERY and release remain canonical-only.
Resolution does not acquire ownership or a window object reference. A clipboard
owner pair uses exact canonical validation against its expected client and
WINDOW type; alias resolution cannot replace that check.

The [source audit](foreign-user-query-audit.json) records the direct Win32u
metadata read and the required fresh-query boundary. The generated get_user_handle_info request
and WINE_AROS_GUEST Win32u path resolve foreign/missing entries afresh through
the Native service. Returned temporary entries contain scalar PID/TID/type and
generation with zero private locators; they are not cached into the local table.
[Query evidence](foreign-user-query-evidence.json) separates HOST foreign checks,
actual Windows wire assertions and the actual paired-editor metadata gate.
This identity path does not deliver Windows messages.

## Acceptance

The pair observer reads actual TEB client IDs and requires two distinct nonzero
Windows PIDs and distinct nonzero Windows TIDs together with independent physical mappings at equal virtual
addresses. Existing document/focus/survivor and zero-resource gates remain.

The cross-instance clipboard gate must copy exact text from alpha's real EDIT,
read it back at the source, paste it into beta's EDIT, and check exact destination
text. It must then transfer ownership, deliver the real destroy-clipboard
notification, exercise owner closure and keep the survivor functional. Final
client/window/message/clipboard/resource counts must drain to zero.

Negative controls cover equal domain-local HWND values, unknown/foreign owners,
stale generation, window destruction during a send, timeout/late completion,
client detach and attempts to open after a mapping failure. No test may replace
shared ownership with a cleared owner or a locally aliased handle.

[Pair clipboard evidence](clipboard-pair-evidence.json) records the original
failure. Status and active implementation gates belong in the [roadmap](../ROADMAP.md).
