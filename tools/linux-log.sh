#!/bin/sh
# Read the controller log from the running VM's WORK volume (read-only).
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
python3 "$BASE/wincompat-aros/tools/wine-vm-control.py" --control "$BASE/Build/w-linux-profile/control/control.sock" get VMWORK0:lx-host.log "$BASE/Build/w-linux-profile/lx-host.log" >/dev/null 2>&1 && cat "$BASE/Build/w-linux-profile/lx-host.log"
