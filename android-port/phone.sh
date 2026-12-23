#!/bin/sh
# The player's phone during tests: awake on the USB cable (so it does not lock), its panel off when nothing is tested.
# usage: phone.sh start | on | off | state | restore      (start keeps the old settings in phone_before.txt, restore puts them back)
export MSYS_NO_PATHCONV=1; cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"
P=${PHONE:-$("$ADB" devices | awk 'NR>1&&$2=="device"&&$1!~/^emulator/{print $1}' | head -1)}; [ -z "$P" ] && { echo "no phone"; exit 1; }
sh_() { "$ADB" -s "$P" shell "$@" < /dev/null | tr -d '\r'; }
KEYS="global:stay_on_while_plugged_in system:screen_brightness system:screen_brightness_mode"
case "$1" in
start) [ -f phone_before.txt ] || for k in $KEYS; do echo "${k%%:*} ${k##*:} $(sh_ settings get ${k%%:*} ${k##*:})"; done > phone_before.txt
  sh_ "settings put global stay_on_while_plugged_in 2; settings put system screen_brightness_mode 0; settings put system screen_brightness 1";;
on) sh_ cmd display power-reset 0;;
off) sh_ cmd display power-off 0;;
restore) sh_ cmd display power-reset 0; while read -r a b c; do if [ "$c" = null ]; then sh_ settings delete $a $b; else sh_ settings put $a $b $c; fi; done < phone_before.txt;;
esac
sh_ 'dumpsys power | grep -E "mWakefulness=|mStayOn="; dumpsys window | grep -m1 isKeyguardShowing; dumpsys battery | grep -E " level|temperature"; echo "brightness $(settings get system screen_brightness) stay_on $(settings get global stay_on_while_plugged_in)"; dumpsys SurfaceFlinger | grep -m2 -i "powerMode"; for f in /sys/class/backlight/*/brightness; do [ -e $f ] && echo $f $(su -c cat $f); done'
