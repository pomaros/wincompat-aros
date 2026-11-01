<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Copied synchronous messages

The resident Native broker transports copied scalar envelopes and completion
values between admitted compatibility clients. Wine owns its message layouts,
thread send/receive stacks, queue masks and callback dispatch. No service call
waits for another Windows message procedure, retains a borrowed buffer or calls
back into client code.

## Identity and admission

The [canonical registry](USER-IDENTITY.md) resolves a complete HWND to its actual
client and thread. Submit rejects stale generations, non-window identities and
mismatched expected recipients. The resident API overwrites envelope source
client/TID with the admitted request identity. The trusted Native Wine adapter
must resolve that TID from the actual kernel work channel, never a Windows
request field. Native client tokens are not exposed to untrusted Windows code.

The envelope contains canonical window, code, scalar wparam/lparam and an
absolute microsecond deadline. A zero deadline means infinite. Scalar storage
does not authorize arbitrary Windows messages: the Wine adapter must reject
pointer-bearing or unimplemented packing layouts. The initial clipboard-owner
notification has no copied body or pointer arguments.

## Ownership and completion

The service owns bounded record storage for256 simultaneous messages. Tokens
increase monotonically without reuse; exhaustion refuses further admission.
Delivery is FIFO per recipient even when storage slots are reused. Source and
receiver hold separate logical leases on a record.

| State | Source lease | Receiver lease | Required behavior |
|---|---|---|---|
| Queued | Live | Not dispatched | Recipient can take the copied envelope |
| Dispatched | Live | Live | Only the actual recipient thread can reply |
| Early reply | Live until collection | Live until remove | Result is immutable; receiver can finish later |
| Timeout/cancellation/destruction | Live until collection | Retired | Result wakes source; late completion is refused |
| Collected | Retired | May survive early reply | Reclaim when both leases are retired |
| Source detach | Retired | Retired | No completion can reach the departed caller |

Window/client/thread retirement cancels pending work. A successful early reply
remains successful even if its receiver later disappears. Expiration checks use
a shared monotonic maximum of trusted samples, so a preempted coordinator cannot
move time backwards or extend a deadline. Invalid/overflow clock sentinels must be rejected by the coordinator, not fed
to the shared maximum. Lifecycle operations must be preceded
by a current clock pump in the Wine coordinator. Broker storage and token history
remain resident across client closure; live messages must drain.

## Wine bridge obligations

The source audit pins four requests and their existing semantics:

| Request | Opcode | Integration requirement |
|---|---:|---|
| send_message |119| Preserve existing MSG_POSTED6 path; scalar synchronous sends need an owned result token |
| get_message |122| Sent messages precede posted filters and internal-only refusal; delivery creates a receiver stack frame |
| reply_message |123| remove0 preserves the receiver frame; remove1 pops it without replacing an early reply |
| get_message_reply |125| Inspect/consume the sender stack head; pending cancellation must preserve Wine's status semantics |

Source send results and receiver frames are separate per-thread LIFO stacks.
Native token FIFO ordering cannot replace those stacks. The producer owns
QS_SENDMESSAGE0x40 while a sent message is available and QS_SMRESULT0x8000 only
when the current source stack head has a terminal result. Publish these bits
through the owned queue/event path so real Wine waits wake on reply or timeout.
A Native coordinator must continue servicing other threads while a sender waits.

Readiness polling uses a non-consuming recipient peek and takes the envelope
only at the actual get_message delivery boundary. This
keeps queued timeout removal faithful and avoids a cancelled prefetch being
reported as a new Windows message. A late receiver completion retires its local
frame while the broker refuses to touch an expired source result.

Wine sends finite timeouts as relative negative100ns units. Convert them to
checked absolute Native microseconds; preserve TIMEOUT_INFINITE separately.
SEND_MSG_ABORT_IF_HUNG requires trusted queue activity, not a fabricated ready
flag. Wine's result_timeout uses STATUS_TIMEOUT; receiver queue destruction uses
STATUS_ACCESS_DENIED. get_message_reply(cancel1) without a ready result removes
its sender record while retaining STATUS_PENDING. The adapter must derive its
error mappings from these paths rather than inventing successful zero replies.

The Wine adapter implements the copied scalar MSG_OTHER_PROCESS path and owns
separate thread stacks. The queue provider delivers sent messages before posted
filters. Native WineProcess binds actual channel identities and publishes queue
bits; teardown destroys the adapter before unregistering the provider and
retiring queues. Pointer-bearing layouts and abort-if-hung sends without a
trusted activity provider fail explicitly.

The Native coordinator publishes active Wine queue snapshots to the resident
activity registry: actual thread identity, Native shared access time and the
wake/changed-mask plus internal-bit signal expression. The hung callback queries
the canonical WINDOW owner at the service boundary; no guest-provided timestamp
or fabricated responsiveness supplies the decision. Queue retirement removes
its activity record. [Activity evidence](queue-activity-evidence.json) separates
primitive, resident-service and live Wine regression gates.

## Verification scope

[Broker evidence](sent-message-evidence.json) separates sanitized HOST state and
lifetime checks, AROS object compilation and actual Native resident-library IPC.
The Native probe exchanges a full64-bit result between real AROS tasks and uses
controlled clock samples for expiry/cancellation tests. It is not Windows
SendMessage execution or a real-time Wine timeout qualification.

Actual Windows notification delivery requires its own pair gate: retain the
real clipboard owner, deliver WM_DESTROYCLIPBOARD to its actual procedure,
verify completion and transfer, exercise timeout/destruction/detach, keep the
survivor functional and require zero request/message/client resources. The
foreign clipboard mapper resolves the complete canonical WINDOW and verifies
the resident owner token. [Owner notification evidence](clipboard-owner-evidence.json)
tracks the separate actual Windows transfer gate.

[Adapter evidence](sent-adapter-evidence.json) records sanitized adapter/queue
checks, complete patch replay, Native broker execution and the actual ARM64
W-CON/TLS regression with the live provider and empty sent-message rundown.
Those gates do not prove a Windows WindowProc received a foreign send.
