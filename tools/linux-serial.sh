#!/bin/sh
# Print the controller lines mirrored to the VM's serial console since the last run started
# (no guest agent and no filesystem involved). usage: linux-serial.sh [grep-pattern]
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
P="$BASE/Build/w-linux-profile"
MARK=$(cat $P/last-mark 2>/dev/null || echo 0)
tail -c +$((MARK + 1)) $P/runtime/serial.log | LC_ALL=C tr -d '\r' | LC_ALL=C /usr/bin/grep -a "${1:-^\[LX}"
