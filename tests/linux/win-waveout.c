/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 */
#include <windows.h>
#include <mmsystem.h>

static short samples[48000 * 2];

static void report(const char *message, DWORD size)
{
    DWORD written;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), message, size, &written, NULL);
}
#define REPORT(s) report(s, sizeof(s) - 1)

void entry(void)
{
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0};
    WAVEHDR header = {0};
    HWAVEOUT device;
    HANDLE done;
    DWORD volume;
    unsigned int frame;
    MMRESULT result;
    int status;

    if (!waveOutGetNumDevs()) { REPORT("WAVEOUT_NO_DEVICE\n"); ExitProcess(2); }
    done = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!done) ExitProcess(3);
    result = waveOutOpen(&device, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT);
    if (result) { REPORT("WAVEOUT_OPEN_FAILED\n"); ExitProcess(4); }
    result = waveOutGetVolume(device, &volume);
    if (result) { REPORT("WAVEOUT_VOLUME_UNKNOWN\n"); ExitProcess(5); }
    if (!volume) { REPORT("WAVEOUT_MUTED\n"); ExitProcess(6); }
    REPORT("WAVEOUT_VOLUME_NONZERO\n");

    for (frame = 0; frame < 48000; ++frame)
    {
        int phase = frame % 100;
        short sample = (short)(48 * (phase < 50 ? phase : 100 - phase) - 1200);
        samples[2 * frame] = samples[2 * frame + 1] = sample;
    }
    header.lpData = (char *)samples;
    header.dwBufferLength = sizeof(samples);
    if (waveOutPrepareHeader(device, &header, sizeof(header))) ExitProcess(7);
    ResetEvent(done);
    result = waveOutWrite(device, &header, sizeof(header));
    status = 8;
    if (!result)
    {
        DWORD start = GetTickCount();
        while (!(header.dwFlags & WHDR_DONE))
        {
            DWORD elapsed = GetTickCount() - start;
            if (elapsed >= 4000 || WaitForSingleObject(done, 4000 - elapsed) != WAIT_OBJECT_0) break;
        }
        if (header.dwFlags & WHDR_DONE) status = 0;
    }
    if (status) waveOutReset(device);
    if (waveOutUnprepareHeader(device, &header, sizeof(header)) && !status) status = 9;
    if (waveOutClose(device) && !status) status = 10;
    CloseHandle(done);
    if (!status) REPORT("WAVEOUT_PLAYED_AND_CLOSED\n");
    ExitProcess(status);
}
