/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 */
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <unistd.h>

int main(void)
{
    oss_sysinfo system = {0};
    oss_audioinfo device = {0};
    int volume, format = AFMT_S16_LE, rate = 48000, channels = 2;
    short samples[600 * 2];
    unsigned total = 0;
    int mixer = open("/dev/mixer", O_RDONLY);
    if (mixer < 0 || ioctl(mixer, SNDCTL_SYSINFO, &system) || system.numaudios < 1 ||
        ioctl(mixer, SNDCTL_AUDIOINFO, &device) || !(device.caps & PCM_CAP_OUTPUT) ||
        ioctl(mixer, SOUND_MIXER_READ_VOLUME, &volume) || !(volume & 0xffff))
        return 2;
    printf("MIXER_OK %s %s level=%x\n", system.product, device.devnode, volume);
    close(mixer);
    int fd = open(device.devnode, O_WRONLY);
    if (fd < 0 || ioctl(fd, SNDCTL_DSP_SETFMT, &format) || format != AFMT_S16_LE ||
        ioctl(fd, SNDCTL_DSP_SPEED, &rate) || rate != 48000 ||
        ioctl(fd, SNDCTL_DSP_CHANNELS, &channels) || channels != 2)
        return 3;

    for (int frame = 0; frame < 600; frame++) {
        int phase = frame % 100;
        samples[2 * frame] = samples[2 * frame + 1] =
            48 * (phase < 50 ? phase : 100 - phase) - 1200;
    }
    for (int buffer = 0; buffer < 40; buffer++) {
        size_t offset = 0;
        while (offset < sizeof(samples)) {
            ssize_t count = write(fd, (char *)samples + offset, sizeof(samples) - offset);
            if (count <= 0) { perror("write"); return 4; }
            offset += count;
            total += count;
        }
    }
    if (ioctl(fd, SNDCTL_DSP_SYNC, 0) || close(fd)) return 5;
    printf("OSS_PCM_DRAINED %u\n", total);
    return 0;
}
