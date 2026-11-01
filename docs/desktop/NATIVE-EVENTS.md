<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Owned native event source

The experimental --wine-native-events profile copies real Intuition events into
an owned FIFO and wakes a Windows thread through Wine's queue wait handle.
[Evidence](native-event-evidence.json) separates this raw driver handshake from
Wine hardware-message translation and interactive editor acceptance. The profile
is opt-in; the ordinary frontend does not consume these events yet.

## Ports and owned copies

Each native top-level opens a dedicated automatically allocated UserPort through
ModifyIDCMP. It requests activation/deactivation, mouse motion/buttons and raw
keys. ReportMouse supplies relative window coordinates. The coordinator owns the
ports and polls them in the same serialized context as shared-memory publication.
It verifies the port signal task and originating window, copies numeric fields,
then ReplyMsg releases the original Intuition message. Native pointers never
appear in Windows packets. CloseWindow synchronously stops delivery, replies
outstanding messages and deletes the automatic port; the adapter does not delete
that port independently.

The MIT FIFO binds each copied event to a full HWND, admitted channel and64-bit
serial. Repeated peek retains the event; only acknowledgement of that channel's
head serial/HWND retires it. Window retirement cancels retained events. The
1024-event cap and allocation refusals preserve existing data; readiness
publication failure latches failure. Quiesced cleanup reports discarded events,
and normal qualification requires no ports, events, forced cleanup or errors.

Kinds1..5 are activation, deactivation, mouse motion, mouse button and raw key.
Codes and qualifiers are AROS values, not Windows virtual keys. Coordinates are
window-relative. Timestamps are monotonic microseconds sampled on collection,
not physical-device latency measurements. Multiple per-window port ordering,
wheel/capture behavior and keyboard-layout translation need further work.

## Driver handshake

Packet31 actions10/11 are peek/ack. Peek returns status in word0, serial in1,
HWND in2, kind in3, code/qualifier in the low/high32 bits of4, signed x/y in the
low/high32 bits of5, and monotonic microseconds in6. A zero serial means empty.
Ack supplies HWND in2 and serial in3. The channel is derived from the actual
restricted caller; callers cannot choose another channel. Action12 is a
cohort-specific diagnostic snapshot of an owned native frame's scalar state;
it exposes no pointers and is not a general hardware interface.

The first pending event sets QS_DRIVER in queue_shm_t.internal_bits. It changes
neither public wake_bits nor changed_bits. The queue's retained wait event is
level-triggered by internal bits independently of requested masks. The final ack
or window purge clears only driver readiness, preserving other producers such
as paint. set_queue_mask poll/rearm retains a still-ready native source without
requiring a Unix fd. These private constants are bound to both pinned Wine
server/queue.c and win32u/message.c by the queue test tool.

This profile's Windows wire probe waits through real NtWaitForSingleObject,
peeks/acks copied events and validates physical A down/up and left down/up.
It does not pass those records to user32 as keyboard/mouse messages. The genuine
Wine hardware queue, acceptance IDs, focus/foreground/capture and key-state/layout
translation remain separate steps; posted WM_CHAR shortcuts do not qualify them.

## Visibility and test procedure

ShowWindow(window,NULL) means WINDOW_BACKMOST for ordinary windows, while bound
render-context windows admit only NULL. The adapter calls it only when becoming
shown, verifies success, then calls WindowToFront explicitly. Geometry-only
updates never call ShowWindow again. Hiding, zero extent and frame reparenting
reset the desired shown state. Complete Wine/native Z-order remains unqualified.

Build the Windows class fixture with --native-event-proof and enable the native
source with --wine-native-events in a fresh isolated coherent runtime. The
supervisor waits for the owned native frame's ready marker, allows one bounded
host observation interval, then feeds the actual virtual USB tablet/keyboard
through QMP. Input commands and responses are retained. Required native rundown
includes A/button press and release counts, plus the full W-CON resource gates.
The test delays belong to the host supervisor; no product sleep or fabricated
Windows character is introduced. Preserve stopped-guest inspection on failure.

Before enabling the source for the actual editor, implement its genuine Wine
consumer and hardware provider; source readiness without a consumer is not
interactive input support.

## Pointer consumer profile

`--wine-native-pointer` extends the keyboard profile's subscriptions with
IDCMP_MOUSEMOVE and IDCMP_MOUSEBUTTONS. The Native producer converts the
borderless window-local mouse position to signed desktop pixels before copying
the event. The Wine driver submits internal absolute mouse hardware input;
Windows child hit testing and normal message dispatch remain in Wine.
Deactivation is not subscribed in this profile until its transition is implemented.

The observer's `AROS_NATIVE_POINTER_PROOF=1` uses real QMP virtual USB events,
Home for deterministic caret placement, and reads the appended application
move/button/focus counters while stopped. It never posts synthetic Windows
mouse messages. [Evidence](native-pointer-evidence.json) separates this single
window scenario from capture/drag and cross-window focus qualification.
