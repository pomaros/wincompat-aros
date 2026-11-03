/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 John Knipper */

/*
 * The Venus renderer's client interface across the restricted-domain
 * boundary. A Windows process calls the private syscall AVS_SYSCALL through
 * ntdll's dispatcher; the native controller serves it from
 * venusrenderer.library. x0 is the operation, x1 the client, x2..x7 the
 * arguments, all numbers: the controller never dereferences a guest pointer.
 * Larger data travels through the client's staging region, which the guest
 * maps and the controller sees through its native view of the shared
 * object: a call uses one slot of it, and replies longer than the mailbox
 * words come back there. Reply word 0 is the status (0 on success), words
 * 1..3 the results.
 */

#ifndef AVS_WIRE_H
#define AVS_WIRE_H

#define AVS_SYSCALL             0x1000

#define AVS_OP_CONNECT          1   /* -> client, staging guest address, staging bytes */
#define AVS_OP_DISCONNECT       2
#define AVS_OP_CAPSET           3   /* x2 slot, x3 bytes -> capset copied to the slot */
#define AVS_OP_MAX_TIMELINES    4   /* -> count */
#define AVS_OP_BLOB_CREATE      5   /* x2 size, x3 blob id, x4 flags -> res id, guest address */
#define AVS_OP_BLOB_UNREF       6   /* x2 res id */
#define AVS_OP_SYNC_CREATE      7   /* x2 initial -> sync id */
#define AVS_OP_SYNC_UNREF       8   /* x2 sync id */
#define AVS_OP_SYNC_READ        9   /* x2 sync id -> value */
#define AVS_OP_SYNC_WRITE       10  /* x2 sync id, x3 value */
#define AVS_OP_SYNC_WAIT        11  /* x2 slot, x3 count, x4 any, x5 timeout ns -> 0 done, 1 timeout */
#define AVS_OP_SUBMIT           12  /* x2 slot, x3 batch count */

#define AVS_STAGING_SLOTS       64
#define AVS_STAGING_SLOT_BYTES  (64 * 1024)
#define AVS_STAGING_BYTES       (AVS_STAGING_SLOTS * AVS_STAGING_SLOT_BYTES)

/* SUBMIT slot layout: count batch records, then their command streams and
 * sync arrays at the offsets the records give, all within the slot */
struct avs_wire_batch
{
    unsigned long long cs_offset, cs_size;
    unsigned int ring_idx, timeline, sync_count, pad;
    unsigned long long ids_offset, values_offset;
};

/* SYNC_WAIT slot layout: count ids (uint32), then count values (uint64) at
 * the next eight-byte boundary */

#endif
