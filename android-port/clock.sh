# sh clock.sh <seconds> <every>: the graphics chip's clock, load and heat while something runs
export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"
$A shell "su -c 'e=\$((\$(date +%s)+$1)); while [ \$(date +%s) -lt \$e ]; do echo \$(cut -d\" \" -f2 /sys/kernel/ged/hal/current_freqency) \$(cat /sys/kernel/ged/hal/gpu_utilization) \$(dumpsys battery | grep temperature | tr -dc 0-9) \$(grep -h -A3 -i \"limit\|ceiling\" /proc/gpufreqv2/limit_table 2>/dev/null | tr -s \" \" | tail -1); sleep $2; done'" < /dev/null
