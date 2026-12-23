#!/bin/sh
# one run with the given variables; when the drawing stops, keeps what every thread was doing (build/stall.txt).  usage: hang_wide.sh <seconds> VAR=... -- args
export MSYS_NO_PATHCONV=1 ANDROID_SERIAL=${ANDROID_SERIAL:-emulator-5554}; cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; rm -f build/stall.txt build/stall.threads
sh run_emu.sh "$@" > /dev/null & w=$!; sleep 8; hung=0
while kill -0 $w 2>/dev/null; do if [ $hung = 0 ] && grep -aq "ring has been full" build/run.log; then sleep 1; hung=1; p=$("$ADB" shell pidof sasrt | tr -d '\r'); "$ADB" shell "su 0 debuggerd -b $p" > build/stall.txt 2>&1; "$ADB" shell "su 0 sh -c 'for t in /proc/$p/task/*; do echo \$(basename \$t) \$(cat \$t/comm) \$(cat \$t/wchan) \$(cut -d\" \" -f3,14,15 \$t/stat); done'" > build/stall.threads; "$ADB" shell "su 0 kill -9 $p"; fi; sleep 1; done
echo "stalls $(grep -ac 'ring has been full' build/run.log); $(grep -a 'frames:' build/run.log | tail -1)"
