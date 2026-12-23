# sh pic.sh <name> [VAR=value ...]: the countdown of the test race off screen on the phone, as build/<name>.png (always the same moment)
N=$1; shift; timeout 50 sh phone_run.sh 28 SART_SKIPINTRO=1 SART_AUTORACE=1 SART_AUTOHUD=1 SART_SEED=5 SART_INTROWAIT=0 SASRT_SHOTS=5 "$@" -- -noaudio -touch > /dev/null 2>&1
ANDROID_SERIAL=SERIAL timeout 25 python shots.py 1 4 5 < /dev/null | tail -1; cp build/shots/sheet.png build/$N.png
