# sh pinned.sh "<cup,track>" [VAR=value ...]: a race off the screen, full size, no frame limit, with the graphics chip at the 858 MHz it is left with when the phone is warm (set back after)
cd "$(dirname "$0")"; export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"; t=$1; shift
until mkdir build/phone.lock 2>/dev/null; do sleep 2; done   # one race at a time on the phone
back() { rmdir build/phone.lock; $A shell 'su -c "echo -1 > /proc/gpufreqv2/fix_target_opp_index"' < /dev/null; }; trap back EXIT INT TERM
$A shell 'su -c "echo 25 > /proc/gpufreqv2/fix_target_opp_index"' < /dev/null
RUNLOG=build/run_p.log timeout 90 sh phone_run.sh ${SECS:-44} SASRT_PASSTIMES=1 SASRT_SIZE=2772x1272 SART_FRAMECAP=0 SART_SKIPINTRO=1 SART_AUTORACE=$t SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 "$@" -- -noaudio -touch > /dev/null 2>&1
cp build/run_p.log build/app.log; grep -a -q "loading.*[Tt]rack\|2048x2048" build/app.log || { echo "NO RACE in $t (no shadow map drawn): figures of no use"; exit 1; }; echo "== $t $* | $($A shell 'su -c "cut -d\" \" -f2 /sys/kernel/ged/hal/current_freqency"' < /dev/null | tr -dc 0-9) | $(grep -a 'frames:' build/app.log | sed 's/.*(\([0-9.]*\) a sec.*/\1/' | tail -n +4 | paste -sd' ')"; grep -a "PASSTIMES" build/app.log | tail -4 | sed 's/.*frame//' | paste -sd' '
