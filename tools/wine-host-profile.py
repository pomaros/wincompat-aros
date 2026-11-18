#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Render the same diagnostic workload for a Linux chroot or AROS LinuxHost."""
import argparse
import json
from pathlib import Path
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
    "pool": ["/usr/bin/wine", "/home/aros/tools/drvpool.exe"],
    "window": ["/usr/bin/wine", "/home/aros/tools/gdi-present.exe"],
    "graphics": ["/usr/bin/wine", "/home/aros/tools/reference-vktri.exe"],
    "audio": ["/usr/bin/wine", "/home/aros/tools/waveout.exe"],
    "login": ["/usr/bin/wine", "C:/cef-probe/agent-ipc-lab.exe", "--battle-debug", "180"],
}


def aros_path(value):
    if not re.fullmatch(r"[A-Za-z0-9_.-]+:[A-Za-z0-9_./-]+", value):
        raise argparse.ArgumentTypeError("expected an AROS volume and a path")
    return value


def graphics_line(line, device):
    return bool(re.fullmatch(
        r"\[W-GFX\] wine venus device=" + re.escape(device) +
        r" api=\d+\.\d+\.\d+ pixels=4096 mismatches=0 sync=1 cycles=3 PASS", line))


def check_run(host_log, status_file, audio=False, device=None):
    checks = dict(marker=False, main_exit=False, workers=False, ntsync=False,
                  network=False, shell=False, crash_free=True, services=True)
    if audio:
        checks.update(volume=False, pcm=False)
    marker = "WAVEOUT_PLAYED_AND_CLOSED" if audio else "WINE_PROFILE_CONSOLE_PASS"
    with host_log.open(errors="replace") as stream:
        for line in stream:
            line = line.rstrip()
            if device is not None and line.startswith("[LXOUT] [W-GFX] "):
                checks["marker"] |= graphics_line(line.removeprefix("[LXOUT] "), device)
            elif device is None and line == "[LXOUT] " + marker:
                checks["marker"] = True
            elif audio and line == "[LXOUT] WAVEOUT_VOLUME_NONZERO":
                checks["volume"] = True
            elif audio and line.startswith("[LX] OSS output "):
                checks["pcm"] |= bool(re.fullmatch(
                    r"\[LX\] OSS output rate=48000 channels=2 completed_bytes=192000 "
                    r"nonzero_samples=94080 error=0", line))
                if not line.endswith(" error=0"):
                    checks["crash_free"] = False
            elif line.startswith("[LX] process 100 exits status "):
                checks["main_exit"] = line == "[LX] process 100 exits status 0"
            elif line.startswith("[LX] native cleanup "):
                checks["workers"] = bool(re.fullmatch(
                    r"\[LX\] native cleanup workers_joined=[1-9]\d* libraries_closed=1", line))
            elif line.startswith("[LX] ntsync contexts="):
                checks["ntsync"] = line.split()[2:5] == [
                    "contexts=0", "objects=0", "active_waits=0"]
            elif line.startswith("[LX] network cleanup "):
                checks["network"] = line == "[LX] network cleanup tracked_sockets=0"
            if line.startswith("[LX] CRASH BEGIN") or re.search(
                    r"^\[LXOUT\] (?:wine: )?Unhandled (?:page fault|exception)\b", line, re.I):
                checks["crash_free"] = False
            if line.startswith("[LXOUT] ") and re.search(
                    r":err:service:.*failed to start|:err:module:loader_init .*failed to initialize", line):
                checks["services"] = False
    statuses = [line for line in status_file.read_text().splitlines()
                if line.startswith("WINE_PROFILE_RC=")]
    checks["shell"] = statuses == ["WINE_PROFILE_RC=0"]
    return checks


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
    for name in ("check-console", "check-audio", "check-graphics"):
        check = modes.add_parser(name, help="qualify a completed LinuxHost probe")
        check.add_argument("host_log", type=Path)
        check.add_argument("status_file", type=Path)
        if name == "check-graphics":
            check.add_argument("--device", required=True, help="exact expected Vulkan device name")
            check.add_argument("--linux", action="store_true", help="read Wine output and numeric exit code")
    args = parser.parse_args()
    if args.backend.startswith("check-"):
        if args.backend == "check-graphics" and args.linux:
            with args.host_log.open(errors="replace") as lines:
                rendered = any(graphics_line(line.rstrip(), args.device) for line in lines)
            checks = {"marker": rendered, "exit": args.status_file.read_text().strip() == "0"}
        else:
            checks = check_run(args.host_log, args.status_file, args.backend == "check-audio",
                               getattr(args, "device", None))
        passed = all(checks.values())
        print(json.dumps({"result": "PASS" if passed else "FAIL", "checks": checks}, indent=2))
        return 0 if passed else 1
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
    raise SystemExit(main())
