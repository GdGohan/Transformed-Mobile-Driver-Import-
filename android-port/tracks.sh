# sh tracks.sh "<cup,track>" ...: each track's race off screen at the phone's full resolution without a frame limit; frames a second while racing (each 5 seconds), pictures in build/tracks
cd "$(dirname "$0")"; mkdir -p build/tracks; export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"
for t in "$@"; do
	n=$(echo $t | tr ',' '_'); RUNLOG=build/tracks/$n.log timeout 100 sh phone_run.sh ${SECS:-62} SASRT_SIZE=2772x1272 SART_FRAMECAP=${CAP-0} SART_SKIPINTRO=1 SART_AUTORACE=$t SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 SASRT_SHOTS=9.7 $VARS -- -noaudio -touch > /dev/null 2>&1
	rm -f build/tracks/$n.*.ppm; for s in $($A shell 'ls /data/local/tmp/game/save/shot_*.ppm | tail -3' < /dev/null | tr -d '\r'); do $A pull $s build/tracks/$n.$(basename $s) > /dev/null 2>&1 < /dev/null; done
	echo "$t $(grep "^gp,$t," build/events.txt | cut -d, -f4): $(grep -a 'frames:' build/tracks/$n.log | sed 's/.*(\([0-9.]*\) a sec.*/\1/' | tail -n +4 | paste -sd' ') | $(grep -a -c 'CRASH\|NOT AVAILABLE\|not compiled' build/tracks/$n.log) faults | $($A shell 'dumpsys battery | grep temperature' < /dev/null | tr -dc 0-9)"
done
