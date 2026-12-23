#!/bin/sh
# One race in the emulator's app with these settings, and a picture of it.  usage: look.sh <name> <cup,track> "<VAR=value ...>" [seconds] -> build/look_<name>.png
export MSYS_NO_PATHCONV=1; cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; e() { "$ADB" -s emulator-5554 "$@" < /dev/null; }
e shell "am force-stop nl.sasrt.port; am start -n nl.sasrt.port/nl.sasrt.GameActivity --es options 'SART_AUTORACE=$2 SART_AUTOHUD=1 SART_SEED=5 SART_SKIPINTRO=1 SART_INTROWAIT=0 $3'" > /dev/null
sleep ${4:-32}; e exec-out screencap -p > build/look_$1.png; e exec-out cat /sdcard/Android/data/nl.sasrt.port/files/run.log > build/look_$1.log; grep -a -i "CRASH\|shader.*\(missing\|not \)\|not possible\|STOPPED" build/look_$1.log | cut -c1-160 | sort | uniq -c | sort -rn | head -6; grep -a "frames:" build/look_$1.log | tail -1
