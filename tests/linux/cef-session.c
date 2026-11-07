/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Keep the native shell launch short while preparing the Linux/Wine session. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    static const struct { const char *name, *value; } environment[] = {
        {"WINEDEBUG", "-all,err+all"},
        {"WINEPREFIX", "/home/aros/.wine"},
        {"WINE_AROS_SPAWN_RELAY", "/usr/bin/wine-spawn-relay"},
        {"WIN_PROBE_RUN_SECONDS", "3600"},
        {"CEF_PROBE_RENDER", "software-only"},
        {"CEF_PROBE_IPC_TIMEOUT", "600"},
        {"CEF_PROBE_RUN_SECONDS", "1200"},
        {"CEF_PROBE_STAY_OPEN", "1"}
    };
    for (unsigned i = 0; i < sizeof(environment) / sizeof(*environment); ++i)
        if (setenv(environment[i].name, environment[i].value, 1)) {
            perror("cef-session setenv");
            return 2;
        }
    puts("CEF_SESSION_ENV_READY");
    fflush(stdout);
    execl("/usr/bin/wine", "/usr/bin/wine", "C:/cef-probe/probe-runner.exe", (char *)NULL);
    perror("cef-session exec wine");
    return 3;
}
