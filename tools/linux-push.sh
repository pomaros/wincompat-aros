#!/bin/sh
# Push a host directory tree into the running VM under VMWORK0:linux/DEST.
# usage: linux-push.sh HOSTDIR /linux/dest
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
C="$BASE/Build/w-linux-profile/control/control.sock"
T="$BASE/wincompat-aros/tools/wine-vm-control.py"
SRC=$1; DEST=${2#/}
cd "$SRC" || exit 1
find . -type d | sed 's|^\./||;s|^\.$||' | while read d; do
  python3 $T --control $C run "MakeDir >NIL: VMWORK0:linux/$DEST/$d ALL" >/dev/null
done
find . -type f | sed 's|^\./||' | while read f; do
  python3 $T --control $C put "$f" "VMWORK0:linux/$DEST/$f" | /usr/bin/grep -q DELIVERED || echo "FAILED $f"
done
