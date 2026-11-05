#!/bin/sh
# Read the controller log from the running VM's WORK volume (read-only).
python3 /Users/jkn/Source/aros-project/wincompat-aros/tools/wine-vm-control.py --control /Users/jkn/Source/aros-project/Build/w-linux-profile/control/control.sock get VMWORK0:lx-host.log /Users/jkn/Source/aros-project/Build/w-linux-profile/lx-host.log >/dev/null 2>&1 && cat /Users/jkn/Source/aros-project/Build/w-linux-profile/lx-host.log
