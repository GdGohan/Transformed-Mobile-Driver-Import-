#!/bin/sh
# The sound engine in the emulator with the memory checker on: every event started and stopped at once.  usage: cut_test.sh [orders...]
export MSYS_NO_PATHCONV=1; cd "$(dirname "$0")"; ADB="$LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe"; a() { "$ADB" -s emulator-5554 "$@" < /dev/null; }; D=/data/local/tmp/sasrt_test
timeout 100 python -c "
from build_guest import NDK; import subprocess,sys,glob,shutil
r=subprocess.run([str(NDK/'bin/clang++.exe'),'--target=x86_64-linux-android30','-std=c++17','-O1','-g1','-fno-omit-frame-pointer','-fsanitize=address','-shared-libasan','-static-libstdc++','-Wno-misleading-indentation','test/engine_test.cpp','-o','build/cut_test']).returncode
shutil.copy(glob.glob(str(NDK/'lib/clang/*/lib/linux/libclang_rt.asan-x86_64-android.so'))[0],'build/'); sys.exit(r)" < /dev/null || exit 1
a shell mkdir -p $D; a push build/cut_test build/books.bin build/libclang_rt.asan-x86_64-android.so $D/ | tail -1
a shell "cd $D && chmod 755 cut_test && LD_LIBRARY_PATH=. ASAN_OPTIONS=detect_leaks=0 timeout 80 ./cut_test books.bin ${SOUND:-/data/local/tmp/game/Data/sound} out.wav ${*:-load all cut} 2>&1" | grep -v "^$" | head -40 | cut -c1-200
