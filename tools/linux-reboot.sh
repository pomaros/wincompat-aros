#!/bin/sh
# Restart the profile VM (disk kept) and wait for the guest agent.
cd /Users/jkn/Source/aros-project/wincompat-aros
P=../Build/w-linux-profile
kill $(cat $P/qemu.pid) 2>/dev/null; sleep 2
python3 tools/linux-vm.py start >/dev/null
for i in $(seq 1 90); do /usr/bin/grep -aq "WDEV\] ready" $P/runtime/serial.log 2>/dev/null && break; sleep 2; done
sleep 3
