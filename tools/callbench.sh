#!/bin/sh
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
# What a Linux system call costs under a given controller, in the running lab VM.
# usage: callbench.sh BUILD-DIR [CONTROLLER-FLAGS...]
#   BUILD-DIR is a directory of Build/ holding the LinuxHost to measure, e.g. w-linux-host-served1.
# Uses Build/w-callbench/callbench-served (src/linux/tests/callbench.c linked with the served
# C library; it falls back to the queue under a controller that does not serve).
# Prints the bench lines; the whole run takes under a minute after `bnet-lab.py up`.
set -e
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
L=$BASE/wincompat-aros/tools/bnet-lab.py
DIR=$1; shift
OUT=$BASE/Build/w-callbench
TAG=$(echo "$DIR" | tr -c 'A-Za-z0-9\n' '-')-$(date +%H%M%S)
python3 $L run "MakeDir VMWORK0:linux/bench" >/dev/null 2>&1 || true
python3 $L put $OUT/callbench-served VMWORK0:linux/bench/callbench >/dev/null
python3 $L put $BASE/Build/$DIR/LinuxHost VMWORK0:System/C/LinuxHost-bench >/dev/null
python3 $L run "Run >NIL: VMWORK0:System/C/LinuxHost-bench $* --log VMWORK0:$TAG.log --host-log VMWORK0:$TAG-host.log -- /bench/callbench ${CALLS:-20000}" >/dev/null
for i in $(seq 1 60); do
  python3 $L get VMWORK0:$TAG.log $OUT/$TAG.log >/dev/null 2>&1 || true
  /usr/bin/grep -q "CALLBENCH DONE" $OUT/$TAG.log 2>/dev/null && break
  sleep 2
done
/usr/bin/grep CALLBENCH $OUT/$TAG.log || { echo "no result: see $OUT/$TAG.log and the serial log"; exit 1; }
