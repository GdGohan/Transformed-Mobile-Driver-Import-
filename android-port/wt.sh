# sh wt.sh <name> [VAR=value ...]: the emulator's third picture of the Afterburner time attack, build/wt_<name>.png
cd "$(dirname "$0")"; export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s emulator-5554"; n=$1; shift
RUNLOG=build/run_e.log timeout 80 sh run_emu.sh ${SECS:-45} SASRT_SHOTS=13 SASRT_SIZE=1386x636 SART_SKIPINTRO=1 SART_AUTORACE=1 SART_AUTOEVENT=wt,22 SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 "$@" -- -noaudio -touch > /dev/null 2>&1
f=$($A shell ls /data/local/tmp/game/save/ < /dev/null | tr -d '\r' | grep shot_ | tail -1); $A pull /data/local/tmp/game/save/$f build/wt_$n.ppm < /dev/null > /dev/null; ffmpeg -y -v error -i build/wt_$n.ppm -vf scale=924:-1 build/wt_$n.png < /dev/null
