# sh clockwatt.sh "<cup,track>" <opp> ... : for each a race off the screen (it may be locked) at 60 a second with the graphics chip held at that step of /proc/gpufreqv2 (-1: left to the phone), and the power it takes. Set back after.
cd "$(dirname "$0")"; export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"; t=$1; shift
until mkdir build/phone.lock 2>/dev/null; do sleep 2; done
back() { rmdir build/phone.lock; $A shell 'su -c "echo -1 > /proc/gpufreqv2/fix_target_opp_index"; rm -f /data/local/tmp/cw.sh' < /dev/null; }; trap back EXIT INT TERM
cat > build/cw.sh <<'E2'
i=0; while [ $i -lt 42 ]; do echo "$(cat /sys/class/power_supply/battery/current_now) $(cat /sys/class/power_supply/battery/voltage_now) $(cat /sys/devices/platform/charger/mmi_ibus) $(cat /sys/class/power_supply/battery/temp) $(cut -d' ' -f2 /sys/kernel/ged/hal/current_freqency) $(cut -d' ' -f1 /sys/kernel/ged/hal/gpu_utilization)"; sleep 0.9; i=$((i+1)); done
E2
$A push build/cw.sh /data/local/tmp/cw.sh < /dev/null > /dev/null 2>&1
for o in "$@"; do
	$A shell "su -c 'echo $o > /proc/gpufreqv2/fix_target_opp_index'" < /dev/null
	( sleep 22; $A shell "su -c 'sh /data/local/tmp/cw.sh'" < /dev/null | tr -d '\r' > build/cw.txt ) &
	RUNLOG=build/run_c.log timeout 80 sh phone_run.sh 66 SASRT_SIZE=2772x1272 SART_SKIPINTRO=1 SART_AUTORACE=$t SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 -- -noaudio -touch > /dev/null 2>&1; wait
	awk -v o=$o '{W+=-$1*$2/1e12+$3*5/1000;f+=$5;u+=$6;n++;T=$4} END{if(n) printf "step %s: %.2f W | %.0f MHz, %.0f%% busy | %d values, %.1f C", o, W/n, f/n/1000, u/n, n, T/10}' build/cw.txt; echo " | $(grep -a 'frames:' build/run_c.log | sed 's/.*(\([0-9.]*\) a sec.*/\1/' | tail -n +5 | paste -sd' ')"
done
