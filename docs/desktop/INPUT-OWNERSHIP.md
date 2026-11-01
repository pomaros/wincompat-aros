<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Thread input ownership

The native Wine queue owns its input's active window and keyboard focus as
separate identities. [Evidence](focus-evidence.json) covers requests193/194 and
read-only shared state. These requests do not deliver keyboard/mouse events,
attach input groups or send synthetic focus messages. Foreground selection has
a separate provider boundary below.

## Focus and activation

set_focus_window193 publishes the full canonical HWND in input_shm_t.focus and
returns the previous focus. set_active_window194 publishes input_shm_t.active
and returns the previous active HWND. Each nonzero target must be a live ordinary
window belonging to the current thread input. Invalid/root handles fail with
STATUS_INVALID_HANDLE; another thread's window fails with STATUS_ACCESS_DENIED.
The admitted profile has independent per-thread inputs, with no attachment.
A zero target always clears the corresponding identity.

Activation also remembers the selected window as last_active on its owner chain.
get_window_info returns that popup while its full USER identity is live, and
falls back to the queried window when the recorded popup has been destroyed.
The owner walk is bounded and validated before mutation. A shared-publication
failure poisons the provider; partial compound activation cannot be exposed by
subsequent valid server calls. This is fail-stop, not rollback.

Destroying a window clears matching active, focus, capture, menu/move-size and
caret references before retirement. Caret extent/hide/state reset follows its
existing contract. Input publication retains the other fields; a focus change
does not manufacture foreground state or an active-window change.

Actual WM_SETFOCUS/WM_KILLFOCUS processing belongs to genuine Wine Win32u/user32
logic around these server operations. Public SetFocus/SetActiveWindow callbacks
and native OS activation need their own end-to-end qualification.

## Hardware delivery boundary

[The native source](NATIVE-EVENTS.md) owns Intuition ports, raw event copies and
ReplyMsg lifetime. Refresh handling and complete multiwindow ordering need their
own qualification. Hardware input must enter Wine's
hardware queue and acceptance path with real target/focus/capture ownership.
Posted WM_CHAR shortcuts do not prove keyboard translation or hardware delivery.
Foreground selection, hardware IDs/acceptance, native cursor position, key-state
publication and Wine keyboard-layout translation are separate implementation
steps. The interactive application additionally requires wake delivery, focus
transfer, editing, resize/overlap, clipboard and multiple independent instances.

## Foreground provider boundary

The [pinned source audit](foreground-source-audit.json) separates foreground
selection from active/focus state. Request192 selects a desktop's input owner;
request188 with tid0 returns that owner's shared locator. The previous HWND and
notification flags drive Wine's client activation path, including transitions
between independent thread inputs. Updating active/focus alone cannot replace
this operation.

A target must belong to the caller's desktop, have a live thread/input and not
be a pure child window. Threadless desktop/message roots must not acquire an
invented owner. Foreground selection must be cleared before the selected input
is retired. Publication failure follows the provider's fail-stop contract.
The audit receipt records source identities and acceptance cases; it does not
qualify an implemented foreground provider or interactive keyboard delivery.

Request192 selects an ordinary window's input on the caller's retained desktop.
The selected input publishes foreground=1; the old input publishes0. Previous
active HWND and caller-relative old/new notification flags follow Wine's server
contract. Request188/tid0 resolves the selected input's locator. Repeated selection
preserves publication state. Window destruction clears active/focus identities
but leaves its input selected; queue retirement or desktop migration removes
that selection. Selection is derived from live inputs rather than a separate
pointer that could survive retirement.

The admitted runtime has one Windows process. Cross-process foreground-lock and
user-time policy are outside this capability profile; hardware translation and
client cross-thread activation notification delivery require separate evidence.

## Keyboard state

Requests190/191 provide synchronous per-input and asynchronous per-desktop key
state. [Evidence](keyboard-state-evidence.json) separates state services from
physical keyboard message delivery. Each input retains the last observed desktop
bytes. Synchronization updates only bytes that changed on the desktop, preserving
thread-local SetKeyboardState values for unchanged keys; an outstanding input
keystate lock inhibits synchronization. Creation and desktop migration initialize
the comparison snapshot from the selected desktop.

Asynchronous reads return the old byte and clear only bit0x40 on that desktop,
advancing its generation. Synchronous reads use the input's synchronized byte.
Set writes copy at most256 bytes and preserve the remaining bytes. Async writes
also update desktop state and generation. Compound publication failure poisons
the provider, preventing resumed clients from observing a partial update.
The hardware queue must update these states at the producer/accept boundaries;
the state service alone does not qualify translated keystrokes.

## Legacy keyboard hardware queue

The [hardware keyboard evidence](hardware-keyboard-evidence.json) covers the
native Wine server boundary121/122/124. A legacy keyboard packet updates the
desktop state, then queues a bounded owned record on the selected input. Hardware
and injected origins remain distinct. Focus is resolved at retrieval time; an
input without focus uses its active window and SYSKEY message form. Filters and
continuation IDs retain messages that the caller skips.

GetMessage with PM_REMOVE still retains legacy hardware until explicit124
acceptance. The48-byte payload carries copied extra information, stable message
ID, low-level keyboard flags and device/origin. The queue holds its keyboard
state lock while keys remain outstanding. Acceptance updates input key state;
the last acceptance or discard releases the lock and synchronizes desktop state.
Retirement drains ownership and records discarded messages separately.

The queue admits4096 records across the service. IDs are assigned on successful
retrieval, are never reused during the service lifetime and fail on32-bit
exhaustion. Missing-focus traversal removes the exact node, including unassigned
nodes around a continuation marker. No Native or guest pointer crosses the wire.
Publication failures poison the provider before another request can resume.

This profile implements legacy keyboard only. Physical Native scancode mapping,
Win32u driver event consumption, public keyboard message dispatch, input hooks,
raw-input registration, server repeat timers, pointer input and attachment need
separate evidence. A server-wire producer is not a physical keyboard event.
