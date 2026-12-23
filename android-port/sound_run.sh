# The test race on the phone, off screen, its sound to build/game.wav only.  usage: sound_run.sh <seconds> [VAR=value ...]
export MSYS_NO_PATHCONV=1; cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; T=$1; shift; "$ADB" -s SERIAL shell 'pidof sasrt && killall sasrt; rm -f /data/local/tmp/game/sound.raw' < /dev/null
timeout $((T + 30)) sh phone_run.sh $T SART_SKIPINTRO=1 SART_SEED=5 SASRT_SOUND=file "$@" -- -touch > build/r1.txt 2>&1; grep -a "sound:\|sound package\|CRASH\|assert" build/run.log | cut -c1-200 | tail -${LINES_SHOWN:-12}
"$ADB" -s SERIAL pull /data/local/tmp/game/sound.raw build/sound.raw < /dev/null | tail -1; ffmpeg -y -v error -f s16le -ar 48000 -ac 2 -i build/sound.raw build/game.wav < /dev/null; ls -la build/game.wav | cut -c20-80
