#!/bin/sh
# Runs the test race a number of times and, when the drawing stops, keeps the log and what every thread was doing.  usage: hang.sh <times>
export MSYS_NO_PATHCONV=1; cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; n=0
while [ $n -lt $1 ]; do n=$((n+1)); sh run_emu.sh 52 $HANG_VARS SART_SKIPINTRO=1 SART_AUTORACE=1 SART_AUTOHUD=1 "SASRT_TOUCH=33,150,750,185,750,2;37,900,800,900,800,1" -- -noaudio -touch > /dev/null & w=$!; sleep 8; hung=0
	while kill -0 $w 2>/dev/null; do if [ $hung = 0 ] && grep -aq "ring has been full" build/run.log; then sleep 3; hung=1; p=$("$ADB" shell pidof sasrt | tr -d '\r'); "$ADB" shell "su 0 debuggerd -b $p" > build/hang_$n.txt 2>&1; "$ADB" shell "su 0 sh -c 'for t in /proc/$p/task/*; do echo \$(basename \$t) \$(cat \$t/comm) \$(cat \$t/wchan) \$(cut -d\" \" -f3,14,15 \$t/stat); done'" > build/hang_$n.threads; fi; sleep 1; done
	cp build/run.log build/hang_$n.log; echo "run $n: $(grep -ac 'ring has been full' build/run.log) stalls, last $(grep -a 'frames:' build/run.log | tail -1)"
done
