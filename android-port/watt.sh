# sh watt.sh "<cup,track>" [VAR=value ...]: a race in the app with the normal frame limit; the power the phone takes (battery + cable) from 24 s on, over 60 s (its meter gives a new value each 5 s), clocks, frames
# A='<root command>' B='<root command>' : those are done in turn, 15 s each, and told apart (for what can be changed while the game runs; $p is the game's process)
cd "$(dirname "$0")"; export MSYS_NO_PATHCONV=1; A_="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"; t=$1; shift; N=${N:-60}
until mkdir build/phone.lock 2>/dev/null; do sleep 2; done; trap 'rmdir build/phone.lock' EXIT INT TERM   # one race at a time on the phone
cat > build/watt_on.sh <<E2
p=\$(pidof nl.sasrt.port:game); i=0; w=A
while [ \$i -lt $N ]; do
	if [ -n '$A$B' ] && [ \$((i%15)) = 0 ]; then if [ \$((i/15%2)) = 0 ]; then w=A; { $A
:; } > /dev/null 2>&1; else w=B; { $B
:; } > /dev/null 2>&1; fi; fi
	echo "\$w \$((i%15)) \$(cat /sys/class/power_supply/battery/current_now) \$(cat /sys/class/power_supply/battery/voltage_now) \$(cat /sys/devices/platform/charger/mmi_ibus) \$(cat /sys/class/power_supply/battery/temp) \$(cut -d' ' -f2 /sys/kernel/ged/hal/current_freqency) \$(cut -d' ' -f1 /sys/kernel/ged/hal/gpu_utilization) \$(cat /sys/devices/system/cpu/cpufreq/policy*/scaling_cur_freq | tr '\n' ' ')"
	sleep 0.85; i=\$((i+1))
done
E2
$A_ push build/watt_on.sh /data/local/tmp/watt_on.sh < /dev/null > /dev/null 2>&1
( sleep 23; $A_ shell "dumpsys SurfaceFlinger" < /dev/null | grep -i -m4 "activeMode\|refresh-rate\|vsyncPeriod" | tr -d "\r" | tr -s " " | cut -c1-90 | paste -sd"|" > build/watt_hz.txt ) &
( sleep 24; $A_ shell "su -c 'sh /data/local/tmp/watt_on.sh'" < /dev/null | tr -d '\r' > build/watt.txt 2>&1 ) &
sh phone_app.sh $((N+N/8+26)) "SART_SKIPINTRO=1 SART_AUTORACE=$t SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 $*" > /dev/null 2>&1; wait; $A_ shell rm /data/local/tmp/watt_on.sh < /dev/null; HZ=$(cat build/watt_hz.txt)
awk -v n="$t $*" -v two="$A$B" '$3>=0||(two!=""&&$2<7){next} {k=$1;W[k]+=-$3*$4/1e12+$5*5/1000;F[k]+=$7*$8/100;f[k]+=$7;a[k]+=$9;b[k]+=$10;c[k]+=$11;q[k]++;T=$6} END{for(k in q) printf "%s %s: %.2f W | gpu %.0f MHz, %.0f busy | cpu %.2f %.2f %.2f | %d values, %.1f C\n", n, two!=""?k:"", W[k]/q[k], f[k]/q[k]/1000, F[k]/q[k]/1000, a[k]/q[k]/1e6, b[k]/q[k]/1e6, c[k]/q[k]/1e6, q[k], T/10}' build/watt.txt | sort; echo "   $(grep -a 'frames:' build/app.log | sed 's/.*(\([0-9.]*\) a sec.*/\1/' | tail -n +5 | paste -sd' ')"; echo "   screen: $HZ"
