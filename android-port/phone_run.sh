#!/bin/sh
# One run on the phone, off screen (its panel stays off).  usage: phone_run.sh <seconds> [VAR=value ...] [-- arguments]     then: ANDROID_SERIAL=<phone> python shots.py ...
cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; export ANDROID_SERIAL=${PHONE:-$("$ADB" devices | awk 'NR>1&&$2=="device"&&$1!~/^emulator/{print $1}' | head -1)}
[ -z "$ANDROID_SERIAL" ] && { echo "no phone"; exit 1; }
sh run_emu.sh "$@"; "$ADB" shell 'dumpsys battery | grep -E " level|temperature"' | tr -d '\r' | tr '\n' ' '; echo; grep -a "frames:\|CRASH\|NOT AVAILABLE\|DXT pictures\|err:" ${RUNLOG:-build/run.log} | tail -${LINES_SHOWN:-25} | cut -c1-200
