#!/bin/sh
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
# Launch the Battle.net client N times from a stopped lab VM and time each launch.
# usage: launch-loop.sh PREFIX N CONTROLLER-STRING
#   e.g. launch-loop.sh loopA 6 "LinuxHost-keys2 --audit --smp --served"
# One line per launch: seconds from VM off to DevTools and to the login page complete,
# or FAIL with the launcher's last phase. Logs stay in Build/w-bnet-lab/PREFIX<i>/.
BASE=/Users/jkn/Source/aros-project
L=$BASE/wincompat-aros/tools/bnet-lab.py
P=$1; N=$2; C=$3
R=VMWORK0:linux/home/aros/.wine/drive_c/cef-probe/qt-control15-runner.log
for i in $(seq 1 $N); do
  S=$P$i; D=$BASE/Build/w-bnet-lab/$S; mkdir -p $D
  timeout 100 python3 $L down >/dev/null 2>&1
  pgrep -f qemu-system-aarch64 >/dev/null && { pkill -f qemu-system-aarch64; sleep 2; }
  t0=$(date +%s)
  python3 $L up >/dev/null 2>&1
  [ -n "$KEYMAP" ] && python3 $L run "SetKeyboard $KEYMAP" >/dev/null 2>&1
  python3 $L session $S "$C" >/dev/null 2>&1
  for k in $(seq 1 60); do timeout 30 python3 $L get $R $D/runner.log >/dev/null 2>&1; tail -1 $D/runner.log 2>/dev/null | /usr/bin/grep -q READY && break; sleep 1; done
  python3 $L client 3600 >/dev/null 2>&1
  dev=; page=
  while [ $(( $(date +%s) - t0 )) -lt ${LIMIT:-200} ]; do
    timeout 30 python3 $L get VMWORK0:$S.log $D/session.log >/dev/null 2>&1
    if [ -z "$dev" ] && /usr/bin/grep -aq 'DevTools listening' $D/session.log 2>/dev/null; then dev=$(( $(date +%s) - t0 )); python3 $L proxy >/dev/null 2>&1; fi
    if [ -n "$dev" ]; then
      r=$(timeout 30 python3 $L eval '({ready:document.readyState,inputs:document.querySelectorAll("input").length})' 2>/dev/null | tr -d '\n ')
      case "$r" in *complete*inputs\":[1-9]*) page=$(( $(date +%s) - t0 )); break;; esac
    fi
    sleep 2
  done
  timeout 30 python3 $L get VMWORK0:$S-host.log $D/host.log >/dev/null 2>&1
  if [ -n "$page" ]; then echo "$S devtools ${dev}s page ${page}s rescued $(/usr/bin/grep -ac 'rescued pid' $D/host.log)"
  else echo "$S FAIL devtools ${dev:-none} last: $(/usr/bin/grep -a 'IPC pid' $D/session.log 2>/dev/null | tail -1 | cut -c1-70) rescued $(/usr/bin/grep -ac 'rescued pid' $D/host.log)"; fi
done
