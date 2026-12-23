#!/bin/sh
# Compiles the app's Java alone, for its errors.
cd "$(dirname "$0")"; P="$(cygpath -m "$LOCALAPPDATA")/Android/Sdk/platforms"; V=$(ls "$P" | sort | tail -1); mkdir -p build/jc; javac -encoding UTF-8 --release 17 -Xlint:-options -cp "$P/${V:?}/android.jar" -d build/jc app/java/nl/sasrt/*.java 2>&1 | grep -A2 "error:" | head -${1:-50}
