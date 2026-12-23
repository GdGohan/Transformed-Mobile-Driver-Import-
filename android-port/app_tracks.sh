# sh app_tracks.sh "<cup,track>" ...: each track in the real app on the phone's screen without a frame limit: frames a second (each 5 seconds, from the start line on)
cd "$(dirname "$0")"; mkdir -p build/apptracks; export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"
for t in "$@"; do
	n=$(echo $t | tr ',' '_'); sh phone_app.sh ${SECS:-66} "SASRT_FULLHZ=1 SART_FRAMECAP=${CAP-0} SART_SKIPINTRO=1 SART_AUTORACE=$t SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 $VARS" > /dev/null 2>&1; cp build/app.log build/apptracks/$n.log
	echo "$t $(grep "^gp,$t," build/events.txt | cut -d, -f4): $(grep -a 'frames:' build/app.log | sed 's/.*(\([0-9.]*\) a sec.*/\1/' | tail -n +4 | paste -sd' ') | $(grep -a -c 'CRASH\|NOT AVAILABLE\|not compiled' build/app.log) faults | $($A shell 'su -c "cut -d\" \" -f2 /sys/kernel/ged/hal/current_freqency"' < /dev/null | tr -dc 0-9) $($A shell 'dumpsys battery | grep temperature' < /dev/null | tr -dc 0-9)"
done
