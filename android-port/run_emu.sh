#!/bin/sh
# Starts the game in the emulator without an app.  usage: run_emu.sh <seconds> [VAR=value ...] [-- arguments for the game]
export MSYS_NO_PATHCONV=1 ANDROID_SERIAL=${ANDROID_SERIAL:-emulator-5554}; cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; T=/data/local/tmp/game; time=$1; shift; vars=""; while [ $# -gt 0 ] && [ "$1" != "--" ]; do vars="$vars '$1'"; shift; done; [ "$1" = "--" ] && shift
"$ADB" push --sync build/host/sasrt build/game.macho build/game.macho.map build/dxvk/libdxvk_d3d9.so $T/bin/ >/dev/null 2>&1 || { "$ADB" shell mkdir -p $T/bin; "$ADB" push build/host/sasrt build/game.macho build/game.macho.map build/dxvk/libdxvk_d3d9.so $T/bin/ >/dev/null; }
for f in touch_ios.tex hud_ios.bin intro_ios.bin pause_ios.bin; do [ -f build/$f ] && "$ADB" push --sync build/$f $T/ >/dev/null 2>&1; done
"$ADB" shell "cd $T && chmod 755 bin/sasrt && rm -f save/shot_*.ppm; env SASRT_DXVK=$T/bin/libdxvk_d3d9.so $vars timeout -s KILL $time bin/sasrt $T $T/bin/game.macho ${*:--noaudio} 2>&1 | tee run.log" > ${RUNLOG:-build/run.log}
tail -n 1 ${RUNLOG:-build/run.log} | cut -c1-160; "$ADB" get-state
