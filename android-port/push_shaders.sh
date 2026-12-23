# sh push_shaders.sh: the shaders compiled beforehand (make_shaders.py) to the phone's app
export MSYS_NO_PATHCONV=1; A="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe -s SERIAL"; $A push build/shaders/. /data/local/tmp/game/shaders/ < /dev/null | tail -1
$A shell 'su -c "F=/sdcard/Android/data/nl.sasrt.port/files; cp /data/local/tmp/game/shaders/*.cso \$F/shaders/; chown \$(stat -c %u \$F):1078 \$F/shaders/*.cso; chmod 660 \$F/shaders/*.cso; ls \$F/shaders/*.cso | wc -l"' < /dev/null
