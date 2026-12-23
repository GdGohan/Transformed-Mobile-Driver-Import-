#!/bin/sh
# GPU time per render pass in a race on the phone.  usage: passes.sh <least ms shown> <size> [VAR=v ...]
cd "$(dirname "$0")"; least=$1; z=$2; shift; shift
export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"; ( sleep 24; $A shell "su -c 'for i in 1 2 3 4 5 6 7 8; do cut -d\  -f2 /sys/kernel/ged/hal/current_freqency; sleep 0.4; done'" | awk '{s+=$1/1000;n++} END{printf "%d MHz",s/n}' > build/mhz.txt ) &
timeout 40 sh phone_run.sh 27 SART_SKIPINTRO=1 SART_AUTORACE=1 SART_AUTOHUD=1 SART_SEED=5 SASRT_SIZE=$z SASRT_PASSTIMES=1 "$@" -- -noaudio -touch > /dev/null 2>&1; wait
echo "== $z $*   $(cat build/mhz.txt)   $(grep -a 'frames:' build/run.log | tail -1 | sed 's/.*(//;s/)//')"; L=$(grep -a -n "PASSTIMES frame" build/run.log | tail -1 | cut -d: -f1); tail -n +$L build/run.log | grep -a "PASS" | sed 's/warn:  //;s/VK_FORMAT_//g;s/_UNORM//g;s/_SFLOAT/F/g;s/fs\.\(........\).*/\1/' | awk -v l=$least '/PASSTIMES/{print;next} $2>=l{printf "%6.2f %s",$2,$4; for(i=5;i<=NF;i++)printf " %s",$i; print ""} $2<l{r+=$2} END{printf "%6.2f all smaller ones\n",r}'
