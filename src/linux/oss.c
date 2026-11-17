/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Linux OSS4 playback over ahi.device unit 0. A single AROS task owns
 * each stream's reply port and both linked AHI requests.
 */
#include "host.h"
#include <devices/ahi.h>
#include <proto/exec.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum { fragment_bytes = 2048, buffer_bytes = fragment_bytes * 8 };
enum { oss_s16le = 0x10, oss_output = 0x20000 };

struct sysinfo_oss {
    char product[32], version[32];
    int32_t versionnum;
    char options[128];
    int32_t numaudios, openedaudio[8], numsynths, nummidis, numtimers, nummixers;
    int32_t openedmidi[8], numcards, numaudioengines;
    char license[16];
    int32_t reserved[236];
};
struct audioinfo_oss {
    int32_t dev;
    char name[64];
    int32_t busy, pid, caps, iformats, oformats, magic;
    char cmd[64];
    int32_t card, port, mixer, legacy, enabled, flags;
    int32_t min_rate, max_rate, min_channels, max_channels, binding, rate_source;
    char handle[32];
    uint32_t nrates, rates[20];
    char song[64], label[16];
    int32_t latency;
    char devnode[32];
    int32_t next_play, next_rec, reserved[184];
};
_Static_assert(sizeof(struct sysinfo_oss) == 0x4e0, "OSS4 sysinfo");
_Static_assert(sizeof(struct audioinfo_oss) == 0x49c, "OSS4 audioinfo");
_Static_assert(offsetof(struct audioinfo_oss, devnode) == 0x194, "OSS4 devnode");

struct fragment {
    struct AHIRequest request;
    int16_t samples[fragment_bytes / 2];
    unsigned length;
};
struct pcm {
    pthread_mutex_t mutex;
    pthread_cond_t ready;
    pthread_t thread;
    struct Task *owner;
    ULONG wake;
    int initialized, failed, closing, reset;
    unsigned rate, channels, head, queued, playing;
    uint64_t completed, nonzero;
    uint8_t ring[buffer_bytes];
};
static unsigned completion_pending;

void oss_pump(void)
{
    if (__atomic_load_n(&completion_pending, __ATOMIC_ACQUIRE) &&
        __atomic_exchange_n(&completion_pending, 0, __ATOMIC_ACQ_REL))
        changed();
}

static unsigned master_gain = 0x6464, pcm_gain = 0x6464;

static void wake_pcm(struct pcm *s)
{
    if (s->owner) Signal(s->owner, s->wake);
}

/* The caller holds mutex. Samples in the Linux device are signed LE16. */
static void prepare_fragment(struct pcm *s, struct fragment *f, struct AHIRequest *previous)
{
    struct AHIRequest *r = &f->request;
    unsigned length = s->queued < fragment_bytes ? s->queued : fragment_bytes;
    for (unsigned i = 0; i < length; i += 2) {
        unsigned pos = (s->head + i) % buffer_bytes;
        int sample = (int16_t)(s->ring[pos] | (s->ring[pos + 1] << 8));
        unsigned shift = (s->channels == 2 && (i & 2)) ? 8 : 0;
        unsigned native_gain = (__atomic_load_n(&master_gain, __ATOMIC_RELAXED) >> shift) & 255;
        unsigned stream_gain = (__atomic_load_n(&pcm_gain, __ATOMIC_RELAXED) >> shift) & 255;
        f->samples[i / 2] = sample * (int)(native_gain * stream_gain) / 10000;
        if (f->samples[i / 2]) s->nonzero++;
    }
    s->head = (s->head + length) % buffer_bytes;
    s->queued -= length;
    s->playing += length;
    f->length = length;
    r->ahir_Std.io_Command = CMD_WRITE;
    r->ahir_Std.io_Data = f->samples;
    r->ahir_Std.io_Length = length;
    r->ahir_Std.io_Actual = r->ahir_Std.io_Offset = 0;
    r->ahir_Std.io_Error = 0;
    r->ahir_Frequency = s->rate;
    r->ahir_Type = s->channels == 2 ? AHIST_S16S : AHIST_M16S;
    r->ahir_Volume = 0x10000;
    r->ahir_Position = 0x8000;
    r->ahir_Link = previous;
    SendIO((struct IORequest *)r);
}

static void *pcm_worker(void *arg)
{
    struct pcm *s = arg;
    struct MsgPort *port = CreateMsgPort();
    struct AHIRequest *base = port ? (void *)CreateIORequest(port, sizeof(*base)) : NULL;
    LONG bit = AllocSignal(-1);
    int open = 0, last = -1;
    struct fragment slots[2] = {0};
    if (base && bit >= 0) {
        base->ahir_Version = 4;
        open = OpenDevice((CONST_STRPTR)AHINAME, 0, (struct IORequest *)base, 0) == 0;
    }
    pthread_mutex_lock(&s->mutex);
    if (open) {
        slots[0].request = slots[1].request = *base;
        s->wake = 1UL << bit;
        s->owner = FindTask(NULL);
    } else s->failed = 1;
    s->initialized = 1;
    pthread_cond_signal(&s->ready);
    while (open) {
        for (unsigned i = 0; i < 2; ++i) {
            struct fragment *f = &slots[i];
            if (!f->length) continue;
            struct IORequest *io = (struct IORequest *)&f->request;
            if (s->reset || s->failed) AbortIO(io);
            if (!CheckIO(io) && !s->reset && !s->failed) continue;
            LONG err = WaitIO(io);
            if (!s->reset && (err || f->request.ahir_Std.io_Actual != f->length)) s->failed = 1;
            if (!err) s->completed += f->request.ahir_Std.io_Actual;
            s->playing -= f->length;
            __atomic_store_n(&completion_pending, 1, __ATOMIC_RELEASE);
            f->length = 0;
        }
        if (s->reset || s->failed) {
            s->queued = s->head = 0;
            s->reset = 0;
            pthread_cond_broadcast(&s->ready);
        }
        if ((s->closing || s->failed) && !s->queued && !s->playing) break;
        for (unsigned i = 0; i < 2 && s->queued; ++i) {
            if (slots[i].length) continue;
            struct AHIRequest *prev = last >= 0 && slots[last].length ? &slots[last].request : NULL;
            prepare_fragment(s, &slots[i], prev);
            last = (int)i;
        }
        pthread_mutex_unlock(&s->mutex);
        Wait(s->wake | (1UL << port->mp_SigBit));
        pthread_mutex_lock(&s->mutex);
    }
    s->owner = NULL;
    pthread_cond_broadcast(&s->ready);
    pthread_mutex_unlock(&s->mutex);
    if (open) CloseDevice((struct IORequest *)base);
    if (bit >= 0) FreeSignal(bit);
    if (base) DeleteIORequest((struct IORequest *)base);
    if (port) DeleteMsgPort(port);
    return NULL;
}

long oss_open(struct file *f, int mixer)
{
    if (mixer) return 0;
    if (!(f->flags & 3)) return -19; /* output only */
    struct pcm *s = calloc(1, sizeof(*s));
    if (!s) return -12;
    s->rate = 48000;
    s->channels = 2;
    if (pthread_mutex_init(&s->mutex, NULL)) { free(s); return -12; }
    if (pthread_cond_init(&s->ready, NULL)) {
        pthread_mutex_destroy(&s->mutex); free(s); return -12;
    }
    int created = !pthread_create(&s->thread, NULL, pcm_worker, s);
    if (created) {
        pthread_mutex_lock(&s->mutex);
        while (!s->initialized) pthread_cond_wait(&s->ready, &s->mutex);
        int ok = !s->failed;
        pthread_mutex_unlock(&s->mutex);
        if (ok) { f->pcm = s; return 0; }
        pthread_join(s->thread, NULL);
    }
    pthread_cond_destroy(&s->ready);
    pthread_mutex_destroy(&s->mutex);
    free(s);
    return created ? -19 : -12;
}

void oss_close(struct file *f)
{
    struct pcm *s = f->pcm;
    if (!s) return;
    pthread_mutex_lock(&s->mutex);
    s->closing = 1;
    wake_pcm(s);
    pthread_mutex_unlock(&s->mutex);
    pthread_join(s->thread, NULL);
    if (s->completed || s->failed)
        logf_("[LX] OSS output rate=%u channels=%u completed_bytes=%llu nonzero_samples=%llu error=%d\n",
              s->rate, s->channels, (unsigned long long)s->completed, (unsigned long long)s->nonzero, s->failed);
    pthread_cond_destroy(&s->ready);
    pthread_mutex_destroy(&s->mutex);
    free(s);
}

long oss_write(struct file *f, const uint8_t *data, size_t length)
{
    struct pcm *s = f->pcm;
    if (!s) return -9;
    pthread_mutex_lock(&s->mutex);
    long result = -5;
    if (s->failed) goto done;
    unsigned frame = s->channels * 2;
    if (length % frame) { result = -22; goto done; }
    if (length) {
        unsigned space = buffer_bytes - s->queued - s->playing;
        if (!space) { result = f->flags & 04000 ? -11 : BLOCK; goto done; }
        if (length > space) length = space;
        unsigned tail = (s->head + s->queued) % buffer_bytes;
        unsigned first = buffer_bytes - tail;
        if (first > length) first = length;
        memcpy(s->ring + tail, data, first);
        memcpy(s->ring, data + first, length - first);
        s->queued += length;
        wake_pcm(s);
    }
    result = length;
done:
    pthread_mutex_unlock(&s->mutex);
    return result;
}

int oss_poll(struct file *f)
{
    struct pcm *s = f->pcm;
    if (!s) return 0;
    pthread_mutex_lock(&s->mutex);
    int events = s->failed ? 8 : (s->queued + s->playing < buffer_bytes ? 4 : 0);
    pthread_mutex_unlock(&s->mutex);
    return events;
}

long oss_ioctl(struct file *f, struct mm *mm, uint32_t request, uint64_t addr)
{
    struct pcm *s = f->pcm;
    int32_t value = 0;
    if ((request >> 30) & 1) {
        if (!mm_read(mm, addr, &value, sizeof(value))) return -14;
    }
    switch (request) {
    case 0x84e05801: { /* SNDCTL_SYSINFO */
        struct sysinfo_oss info = { .product="AROS AHI", .version="4.0", .versionnum=0x040000,
            .numaudios=1, .nummixers=1, .numcards=1, .numaudioengines=1 };
        return mm_write(mm, addr, &info, sizeof(info)) ? 0 : -14;
    }
    case 0xc49c5807: /* SNDCTL_AUDIOINFO */
    case 0xc49c580c: { /* SNDCTL_ENGINEINFO */
        if (value != 0 && !(s && value == -1)) return -22;
        struct audioinfo_oss info = { .name="AHI default output", .caps=oss_output,
            .oformats=oss_s16le, .enabled=1, .min_rate=44100, .max_rate=48000,
            .min_channels=1, .max_channels=2, .nrates=2, .rates={44100,48000},
            .latency=-1, .devnode="/dev/dsp", .next_play=-1, .next_rec=-1 };
        return mm_write(mm, addr, &info, sizeof(info)) ? 0 : -14;
    }
    case 0x80044d76: value = 0x040000; break; /* OSS_GETVERSION */
    case 0x80044d00: case 0x80044d04: case 0xc0044d00: case 0xc0044d04: {
        unsigned *gain = (request & 255) ? &pcm_gain : &master_gain;
        if (request >> 30 == 3) {
            unsigned left = (unsigned)value & 255, right = ((unsigned)value >> 8) & 255;
            if (left > 100 || right > 100) return -22;
            __atomic_store_n(gain, left | right << 8, __ATOMIC_RELAXED);
        }
        value = __atomic_load_n(gain, __ATOMIC_RELAXED);
        break;
    }
    default:
        if (!s) return -25;
        pthread_mutex_lock(&s->mutex);
        unsigned used = s->queued + s->playing;
        long result = 0;
        switch (request) {
        case 0x5000: /* RESET */
            if (!s->failed && used) {
                s->reset = 1;
                wake_pcm(s);
                while (s->reset && !s->failed) pthread_cond_wait(&s->ready, &s->mutex);
            }
            break;
        case 0x5001: result = s->failed ? -5 : used ? BLOCK : 0; break; /* SYNC */
        case 0x8004500b: case 0xc0045005: value = oss_s16le; break; /* GETFMTS, SETFMT */
        case 0xc0045002: /* SPEED */
            if (value && used) { result = -16; break; }
            if (value) s->rate = value <= 46050 ? 44100 : 48000;
            value = s->rate;
            break;
        case 0xc0045006: /* CHANNELS */
            if (value && used) { result = -16; break; }
            if (value) s->channels = value <= 1 ? 1 : 2;
            value = s->channels;
            break;
        case 0xc0045004: value = fragment_bytes; break; /* GETBLKSIZE */
        case 0x8010500c: { /* GETOSPACE */
            int32_t free_bytes = buffer_bytes - used;
            int32_t info[] = { free_bytes / fragment_bytes, buffer_bytes / fragment_bytes,
                               fragment_bytes, free_bytes };
            result = mm_write(mm, addr, info, sizeof(info)) ? 0 : -14;
            break;
        }
        default: result = -25; break;
        }
        pthread_mutex_unlock(&s->mutex);
        if (result || request == 0x8010500c || !(request >> 30)) return result;
    }
    return mm_write(mm, addr, &value, sizeof(value)) ? 0 : -14;
}
