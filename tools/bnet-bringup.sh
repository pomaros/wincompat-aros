#!/bin/sh
# usage: bringup.sh SESSION MINUTES  — runner ready, client, DevTools, then wait for the login document
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
cd "$BASE/wincompat-aros"
S=$1; D=../Build/w-bnet-lab/$S; L=tools/bnet-lab.py; mkdir -p $D
R=VMWORK0:linux/home/aros/.wine/drive_c/cef-probe/qt-control15-runner.log
ready() { python3 $L get $R $D/runner.log >/dev/null 2>&1; tail -1 $D/runner.log 2>/dev/null | /usr/bin/grep -q READY; }
for i in $(seq 1 40); do ready && break; sleep 5; done
ready || { echo "$(date +%T) RUNNER_NOT_READY"; exit 1; }
echo "$(date +%T) runner ready"; python3 $L client 2700
for i in $(seq 1 60); do python3 $L get VMWORK0:$S.log $D/session.log >/dev/null 2>&1; /usr/bin/grep -aq 'DevTools listening' $D/session.log && break; sleep 5; done
/usr/bin/grep -aq 'DevTools listening' $D/session.log || { echo "$(date +%T) NO_DEVTOOLS"; exit 1; }
echo "$(date +%T) devtools up"; python3 $L proxy >/dev/null
end=$(( $(date +%s) + $2 * 60 ))
while [ $(date +%s) -lt $end ]; do
  r=$(python3 $L eval '({ready:document.readyState,inputs:document.querySelectorAll("input").length,href:location.host})' 2>/dev/null | tr -d '\n ')
  case "$r" in *complete*inputs\":[1-9]*) echo "$(date +%T) PAGE_READY $r"; exit 0;; esac
  sleep 10
done
echo "$(date +%T) PAGE_TIMEOUT last=$r"; exit 2
