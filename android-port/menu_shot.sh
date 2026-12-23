#!/bin/sh
# Pictures of the start screen on the emulator.  usage: menu_shot.sh <name> [tap x y | key code | wait s | start]...  (x and y in thousandths) -> build/menu_<name>.png
APP=${APP:-nl.sasrt.app}; export MSYS_NO_PATHCONV=1; cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; S=${SERIAL:-emulator-5554}; a() { "$ADB" -s $S "$@" < /dev/null; }; n=$1; shift
size=$(a shell wm size | tail -1 | tr -d '\r' | sed 's/.*: //'); p=${size%x*}; q=${size#*x}; [ $p -gt $q ] && W=$p H=$q || W=$q H=$p
while [ $# -gt 0 ]; do case $1 in
	start) a shell am start -n $APP/nl.sasrt.LauncherActivity > /dev/null; sleep 3; shift;;
	tap) a shell input tap $(($2 * W / 1000)) $(($3 * H / 1000)); sleep 0.5; shift 3;;
	swipe) a shell input swipe $(($2 * W / 1000)) $(($3 * H / 1000)) $(($4 * W / 1000)) $(($5 * H / 1000)) 300; sleep 1; shift 5;;
	key) a shell input keyevent $2; sleep 0.4; shift 2;;
	wait) sleep $2; shift 2;; esac; done
a exec-out screencap -p > build/menu_$n.png; ls -l build/menu_$n.png | awk '{print $5}'
