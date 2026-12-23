# [-t: the measuring ones too] after a change to one of the port's own shaders: every variant compiled here, those no longer asked for moved to build/shaders_old, all sent to the phone (and the emulator, when it runs)
cd "$(dirname "$0")"; export MSYS_NO_PATHCONV=1; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; mkdir -p build/shaders_old
python shader_variants.py $1 < /dev/null | tail -1 | sed 's/.*others here: *//' | tr -d '\r' | tr ' ' '\n' | grep . | while read h; do mv build/shaders/$h.* build/shaders_old/ 2>/dev/null; done
timeout 100 python make_shaders.py local < /dev/null 2>&1 | grep -a "rror\|fail"; echo "$(ls build/shaders/*.hlsl | wc -l) asked for, $(ls build/shaders/*.cso | wc -l) compiled"
for d in $("$ADB" devices | awk 'NR>1&&$2=="device"{print $1}'); do "$ADB" -s $d shell 'rm -rf /data/local/tmp/game/shaders; mkdir -p /data/local/tmp/game/shaders' < /dev/null; "$ADB" -s $d push build/shaders/. /data/local/tmp/game/shaders/ < /dev/null | tail -1; done
