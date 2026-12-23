# sh light.sh "<cup,track>" ...: on the emulator, each track's light both ways (SART_ONEPASS=2), compared: build/lit_<track>/sheet<n>.png and how far apart
cd "$(dirname "$0")"; export MSYS_NO_PATHCONV=1; E="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s emulator-5554"
for t in "$@"; do
	d=build/litd_$(echo $t | tr ',' '_'); mkdir -p $d; $E shell 'rm -f /data/local/tmp/game/save/lit*.raw' < /dev/null
	RUNLOG=build/run_e.log timeout 100 sh run_emu.sh ${SECS:-50} SART_ONEPASS=2 SASRT_SIZE=1108x508 SART_SKIPINTRO=1 SART_AUTORACE=$t SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 $VARS -- -noaudio -touch > /dev/null 2>&1
	$E pull /data/local/tmp/game/save/. $d/ > /dev/null 2>&1 < /dev/null; echo "== $t $(grep "^gp,$t," build/events.txt | cut -d, -f4)"; python lit_compare.py $d < /dev/null
done
