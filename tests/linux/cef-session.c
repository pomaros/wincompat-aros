/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Keep the native shell launch short while preparing the Linux/Wine session. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    int quick = argc == 2 && !strcmp(argv[1], "--quick");
    if (argc != 1 && !quick) {
        fputs("usage: cef-session [--quick]\n", stderr);
        return 2;
    }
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
    if (quick && setenv("CEF_PROBE_RUN_SECONDS", "300", 1)) {
        perror("cef-session quick bound");
        return 2;
    }
    /* A session started with CEF_SESSION_WINEDEBUG gets those Wine debug channels */
    const char *channels = getenv("CEF_SESSION_WINEDEBUG");
    if (channels && *channels && setenv("WINEDEBUG", channels, 1)) {
        perror("cef-session WINEDEBUG");
        return 2;
    }
    printf("CEF_SESSION_ENV_READY page_seconds=%s\n", quick ? "300" : "1200");
    fflush(stdout);
    execl("/usr/bin/wine", "/usr/bin/wine", "C:/cef-probe/probe-runner.exe", (char *)NULL);
    perror("cef-session exec wine");
    return 3;
}
