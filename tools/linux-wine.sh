#!/bin/sh
# Run a Linux command line in the VM and wait for this run's controller to finish.
# usage: linux-wine.sh [controller options] -- /usr/bin/wine args...   (WAIT=seconds, default 300; UNTIL=pattern)
# Waits on the serial console (controller lines are mirrored there), so a busy
# filesystem or a lost guest agent cannot stall the wait; the full log is
# fetched once at the end.
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
cd "$BASE/wincompat-aros"
TOKEN=$(date +%s)$$
WINEDEBUG=${WINEDEBUG:-} timeout 60 tools/linux-run.sh --env LXRUN=$TOKEN --env WINEPREFIX=/home/aros/.wine "$@" || exit 1
W=${WAIT:-300}; t=0
while [ $t -lt $W ]; do
  S=$(tools/linux-serial.sh '^\[LX')
  echo "$S" | /usr/bin/grep -aq "run $TOKEN" && echo "$S" | /usr/bin/grep -aq "\[LX\] done\|${UNTIL:-NEVERMATCH}" && break
  sleep 5; t=$((t+5))
done
timeout 60 tools/linux-log.sh > "$BASE/Build/w-linux-profile/last-run.log"
echo "token $TOKEN after ${t}s"
