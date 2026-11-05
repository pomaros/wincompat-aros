#!/bin/sh
# Push the latest LinuxHost into the running VM and run a Linux command line.
# usage: linux-run.sh [--trace] /linux/path args...
P=/Users/jkn/Source/aros-project/Build/w-linux-profile
C=$P/control/control.sock
T=/Users/jkn/Source/aros-project/wincompat-aros/tools/wine-vm-control.py
python3 $T --control $C put /Users/jkn/Source/aros-project/Build/w-linux-host/LinuxHost VMWORK0:System/C/LinuxHost >/dev/null || exit 1
MARK=$(wc -c < $P/runtime/serial.log)
echo $MARK > $P/last-mark
python3 $T --control $C run "Run >NIL: VMWORK0:System/C/LinuxHost --env WINEDEBUG=${WINEDEBUG:-err+all} --log VMWORK0:lx-console.txt $*" >/dev/null
