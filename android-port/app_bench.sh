# sh app_bench.sh "<vars>" "<vars>" ...: the real app on the phone's screen, ~27 s for each set: frames a second in the race, the video
# (PT= leaves the pass times out)  chip's ms a frame, and what the chips ran at (video chip MHz and load; fast and slow processor cores' present limit in GHz)
export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"
for v in "$@"; do
	($(:); sleep $((${SECS:-27} - 7)); $A shell 'su -c "for i in 1 2 3 4 5 6 7 8; do echo \$(cut -d\" \" -f2 /sys/kernel/ged/hal/current_freqency) \$(cut -d\" \" -f1 /sys/kernel/ged/hal/gpu_utilization) \$(cat /sys/devices/system/cpu/cpu7/cpufreq/scaling_max_freq) \$(cat /sys/devices/system/cpu/cpu4/cpufreq/scaling_max_freq); sleep 0.5; done"' > build/mhz_app.txt) &
	LINES_SHOWN=1 timeout $((${SECS:-27} + 25)) sh phone_app.sh ${SECS:-27} "SART_SKIPINTRO=1 SART_AUTORACE=1 SART_AUTOHUD=1 SART_SEED=5 ${PT-SASRT_PASSTIMES=1} $v" > /dev/null 2>&1; wait
	echo "== $v: $(grep -a "frames:" build/app.log | tail -1 | sed 's/.*(\(.*\) a second.*/\1/') a second, chip $(grep -a "PASSTIMES frame" build/app.log | tail -1 | sed 's/.*: //') | $(awk '{f+=$1;u+=$2;a=$3;b=$4;n++} END {printf "video %d MHz %d%% busy, cores to %.1f and %.1f GHz", f/n/1000, u/n, a/1e6, b/1e6}' build/mhz_app.txt) | $(grep -a "a frame:" build/app.log | tail -1 | sed "s/.*a frame: //")"
done
