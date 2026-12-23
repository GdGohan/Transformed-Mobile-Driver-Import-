# sh cpu.sh "<cup,track>" [VAR=value ...]: a race in the app with the normal frame limit; from 28 s on each thread's share of a core over 8 s, and the clocks
cd "$(dirname "$0")"; export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"; t=$1; shift
$A push build/cputime.sh /data/local/tmp/cputime.sh < /dev/null > /dev/null
( sleep 28; $A shell "su -c 'sh /data/local/tmp/cputime.sh 8'" < /dev/null > build/cpu.txt 2>&1 ) &
sh phone_app.sh ${SECS:-40} "SART_SKIPINTRO=1 SART_AUTORACE=$t SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 $*" > /dev/null 2>&1; wait; $A shell rm /data/local/tmp/cputime.sh < /dev/null
awk '/^==/{k++; next} !k{print;next} k==1{a[$3]=$1} k==2&&($3 in a){d=$1-a[$3]; t+=d; if(d>=8) printf "%5.1f%%  core %s  %s\n", d/8, $2, $4 | "sort -rn"} END{close("sort -rn"); printf "together %.0f%% of a core\n", t/8}' build/cpu.txt; grep -a 'frames:' build/app.log | sed 's/.*(\([0-9.]*\) a sec.*/\1/' | paste -sd' '
