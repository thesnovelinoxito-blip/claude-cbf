#!/usr/bin/env bash
set -euo pipefail
SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
: "${SDK:?Define ANDROID_HOME}"

PLATFORM_DIR="$(ls -d "$SDK"/platforms/android-3[0-6]/ 2>/dev/null | sort -V | tail -1)"
[ -z "$PLATFORM_DIR" ] && PLATFORM_DIR="$(ls -d "$SDK"/platforms/android-*/ | grep -v beta | sort -V | tail -1)"
PLATFORM="${PLATFORM_DIR}android.jar"
D8="$(ls -d "$SDK"/build-tools/*/ | sort -V | tail -1)d8"
echo "android.jar: $PLATFORM"
echo "d8: $D8"

rm -rf build_java && mkdir -p build_java
javac --release 8 -cp "$PLATFORM" -d build_java java/cbf/CBFTouch.java
"$D8" --min-api 21 --lib "$PLATFORM" --output build_java build_java/cbf/*.class
mkdir -p resources
cp build_java/classes.dex resources/cbf.dex
echo "OK -> resources/cbf.dex"
