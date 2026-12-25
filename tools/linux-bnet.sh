#!/bin/sh
# After the prefix exists: install FEX as the WoW64 CPU backend, check that a
# 32-bit program loads, then start the official Battle.net installer.
# usage: linux-bnet.sh [setup|wow64|loadtest]
BASE=${AROS_PROJECT:-$(cd "$(dirname "$0")/../.." && pwd)}
cd "$BASE/wincompat-aros"
P=../Build/w-linux-profile
C=$P/control/control.sock
T=tools/wine-vm-control.py
SYS32=VMWORK0:linux/home/aros/.wine/drive_c/windows/system32
case ${1:-setup} in
wow64)
  python3 $T --control $C put ../Build/w-bnet-fex-wow64/Bin/libwow64fex.dll $SYS32/libwow64fex.dll | grep -o DELIVERED
  WINEDEBUG=err+all tools/linux-wine.sh -- /usr/bin/wine reg add 'HKLM\Software\Microsoft\Wow64\x86' /ve /t REG_SZ /d libwow64fex.dll /f
  ;;
loadtest)
  WINEDEBUG=err+all,warn+module UNTIL=LOADTEST tools/linux-wine.sh -- /usr/bin/wine /home/aros/tools/loadtest-i386.exe ${2:-user32.dll}
  grep -a "LOADTEST\|LXOUT" $P/last-run.log | tail -12
  ;;
setup)
  WINEDEBUG=err+all,warn+module WAIT=1800 tools/linux-wine.sh -- /usr/bin/wine /home/aros/Battle.net-Setup.exe
  ;;
esac
