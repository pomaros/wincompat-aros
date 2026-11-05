#!/bin/sh
# Run a Linux command line in the VM and wait for this run's controller log.
# usage: linux-wine.sh [--trace-from PID] -- /usr/bin/wine args...   (WAIT=seconds, default 300)
cd /Users/jkn/Source/aros-project/wincompat-aros
TOKEN=$(date +%s)$$
WINEDEBUG=${WINEDEBUG:-} timeout 60 tools/linux-run.sh --env LXRUN=$TOKEN --env WINEPREFIX=/home/aros/.wine "$@" || exit 1
W=${WAIT:-300}; t=0
while [ $t -lt $W ]; do
  L=$(tools/linux-log.sh)
  echo "$L" | /usr/bin/grep -aq "run $TOKEN" && echo "$L" | /usr/bin/grep -aq "\[LX\] done\|${UNTIL:-NEVERMATCH}" && break
  sleep 5; t=$((t+5))
done
tools/linux-log.sh > /Users/jkn/Source/aros-project/Build/w-linux-profile/last-run.log
echo "token $TOKEN after ${t}s"
