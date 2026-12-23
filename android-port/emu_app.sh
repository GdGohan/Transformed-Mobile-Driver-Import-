#!/bin/sh
# Gives the emulator's app the game's files of /data/local/tmp/game, after it was installed anew.  usage: emu_app.sh [language, such as nl-NL]
export MSYS_NO_PATHCONV=1; "$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe" -s emulator-5554 shell "am start -n nl.sasrt.app/nl.sasrt.LauncherActivity > /dev/null; sleep 2; am force-stop nl.sasrt.app; cmd locale set-app-locales nl.sasrt.app --locales '$1'
d=/data/media/0/Android/data/nl.sasrt.app/files; su 0 setenforce 0; su 0 mkdir -p \$d/Data; su 0 chown \$(su 0 stat -c %u /data/data/nl.sasrt.app) \$d/Data; mount | grep -q sasrt || su 0 mount --bind /data/local/tmp/game/Data \$d/Data; su 0 chmod 755 /data/local/tmp; su 0 chmod -R a+rX /data/local/tmp/game/Data
echo 'SASRT_SOUND=null SART_SKIPINTRO=1' > /data/local/tmp/o.txt; su 0 sh -c \"cat /data/local/tmp/o.txt > \$d/options.txt\"; su 0 chmod 666 \$d/options.txt; ls -la \$d/Data | wc -l" < /dev/null
