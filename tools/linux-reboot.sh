#!/bin/sh
# Restart the profile VM (disk kept) and wait for the guest agent.
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
cd "$BASE/wincompat-aros"
P=../Build/w-linux-profile
# flush the guest FAT handler before stopping (put does ACTION_FLUSH)
echo flush > $P/flush.txt
timeout 20 python3 tools/wine-vm-control.py --control $P/control/control.sock put $P/flush.txt VMWORK0:flush.txt >/dev/null 2>&1
kill $(cat $P/qemu.pid) 2>/dev/null; sleep 2
python3 tools/linux-vm.py start >/dev/null
for i in $(seq 1 90); do /usr/bin/grep -aq "WDEV\] ready" $P/runtime/serial.log 2>/dev/null && break; sleep 2; done
sleep 3
