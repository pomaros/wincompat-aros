#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Render the same diagnostic workload for a Linux chroot or AROS LinuxHost."""
import argparse
import re
import shlex

LINUXHOST_DEFAULTS = (
    "PATH=/usr/bin:/bin", "HOME=/home/aros", "USER=aros", "LOGNAME=aros",
    "TMPDIR=/tmp", "LANG=C.UTF-8",
)
WINE_ENV = ("WINEPREFIX=/home/aros/.wine", "WINEDEBUG=-all,err+all")
RELAY_ENV = "WINE_AROS_SPAWN_RELAY=/usr/bin/wine-spawn-relay"
RELAY = "/home/aros/spawn-relay-test"
CASES = {
    "ntsync": ["/home/aros/ntsync-probe1"],
    "relay": [RELAY, "/usr/bin/wine-spawn-relay", RELAY],
    "fork": ["/home/aros/fork-protection64"],
    "console": ["/usr/bin/wine", "cmd.exe", "/c", "echo", "WINE_PROFILE_CONSOLE_PASS"],
    "arm64": ["/usr/bin/wine", "/home/aros/tools/loadtest-aarch64.exe", "user32.dll"],
    "x86": ["/usr/bin/wine", "/home/aros/tools/loadtest-i386.exe", "user32.dll"],
    "login": ["/usr/bin/wine", "C:/cef-probe/agent-ipc-lab.exe", "--battle-debug", "180"],
}


def aros_path(value):
    if not re.fullmatch(r"[A-Za-z0-9_.-]+:[A-Za-z0-9_./-]+", value):
        raise argparse.ArgumentTypeError("expected an AROS volume and a path")
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="backend", required=True)
    linux = modes.add_parser("linux")
    linux.add_argument("--root", required=True)
    aros = modes.add_parser("aros")
    for option in ("controller", "root", "seed", "log-prefix"):
        aros.add_argument("--" + option, required=True, type=aros_path)
    for mode in (linux, aros):
        mode.add_argument("case", choices=CASES)
    args = parser.parse_args()
    command = CASES[args.case]
    if args.backend == "linux":
        print(shlex.join(["env", "-i", *LINUXHOST_DEFAULTS, *WINE_ENV,
                          "/usr/sbin/chroot", args.root, *command]))
        return
    options = [args.controller, "--root", args.root, "--no-audit", "--smp",
               "--served", "--native-io", "--file-faults", "--entropy-seed", args.seed]
    for item in (*WINE_ENV, RELAY_ENV):
        options.extend(["--env", '"' + item + '"'])
    options.extend(["--log", args.log_prefix + ".log", "--host-log",
                    args.log_prefix + "-host.log", "--", *command])
    print("Stack 262144")
    print("FailAt 21")
    print(" ".join(options))
    print("Set probeRC $RC")
    print(f'Echo "WINE_PROFILE_RC=$probeRC" >{args.log_prefix}.rc')
    print("Quit $probeRC")


if __name__ == "__main__":
    main()
