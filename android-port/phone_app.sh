#!/bin/sh
# Starts the app on the phone, takes pictures of the screen, stops it and turns the panel off.  usage: phone_app.sh <seconds> <"options"> [picture times in seconds...]
export MSYS_NO_PATHCONV=1; cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; P=$("$ADB" devices | awk 'NR>1&&$2=="device"&&$1!~/^emulator/{print $1}' | head -1); a() { "$ADB" -s "$P" "$@"; }; time=$1; options=$2; shift; shift; rm -f build/app_*.png
a shell "am force-stop nl.sasrt.port; cmd display power-reset 0; logcat -c; am start -n nl.sasrt.port/nl.sasrt.GameActivity --es options 'SASRT_SOUND=null $options'" | tail -1
from=$(date +%s); i=0; for t in "$@"; do while [ $(($(date +%s) - from)) -lt $t ]; do sleep 0.3; done; i=$((i+1)); a exec-out screencap -p > build/app_$i.png; done; while [ $(($(date +%s) - from)) -lt $time ]; do sleep 0.5; done
echo "running: $(a shell pidof nl.sasrt.port:game)"; [ -n "$KEEP" ] || a shell "am force-stop nl.sasrt.port"; a shell "cmd display power-off 0"; a exec-out "cat /sdcard/Android/data/nl.sasrt.port/files/run.log" > build/app.log; a logcat -d -v brief > build/app_logcat.txt
grep -a "window\|frames:\|CRASH\|called from\|STOPPED\|away\|back\|low memory" build/app.log | tail -${LINES_SHOWN:-20} | cut -c1-180; grep -a -E "FATAL|AndroidRuntime|DEBUG.*(signal|#0)|avc.*sasrt" build/app_logcat.txt | head -12 | cut -c1-200
