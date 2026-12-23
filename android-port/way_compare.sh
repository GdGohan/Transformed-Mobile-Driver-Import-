# sh way_compare.sh "<cup,track>" ...: on the phone, off the screen and at full size, frames of each track drawn in several ways (SART_ONEPASS=5) and compared (way_compare.py)
cd "$(dirname "$0")"; export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"
until mkdir build/phone.lock 2>/dev/null; do sleep 2; done; trap 'rmdir build/phone.lock' EXIT
for t in "$@"; do d=build/way_$(echo $t | tr , _); mkdir -p $d; $A shell 'rm -f /data/local/tmp/game/save/lit*.raw' < /dev/null
	RUNLOG=build/run_w.log timeout 80 sh phone_run.sh ${SECS:-32} SART_ONEPASS=5 SASRT_SIZE=2772x1272 SART_SKIPINTRO=1 SART_AUTORACE=$t SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 $VARS -- -noaudio -touch > /dev/null 2>&1
	rm -f $d/lit*.raw; $A pull /data/local/tmp/game/save/. $d/ < /dev/null > /dev/null 2>&1; $A shell 'rm -f /data/local/tmp/game/save/lit*.raw' < /dev/null; python way_compare.py $d < /dev/null; rm -f $d/lit*.raw; done
