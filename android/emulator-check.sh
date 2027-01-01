#!/usr/bin/env bash
# Installs the APK on a running emulator, opens every page and leaves and returns, and fails if the app dies.
set -euo pipefail
APP=com.markdsp.app
OUT=android-screens
mkdir -p "$OUT"
trap 'adb logcat -d > "$OUT/logcat.txt" || true' EXIT

shot() { adb exec-out screencap -p > "$OUT/$1.png"; }
alive() { adb shell pidof "$APP" > /dev/null || { echo "The app is not running after: $1"; exit 1; }; }

adb install -r Mark-DSP-*.apk
adb shell pm grant "$APP" android.permission.RECORD_AUDIO
adb shell settings put secure immersive_mode_confirmations confirmed # skip Android's one-time full screen hint
adb logcat -c
adb shell monkey -p "$APP" -c android.intent.category.LAUNCHER 1 > /dev/null
sleep 12
alive launch
shot 0-launch
# The screen is sideways: read its real size, then tap along the row of pages at the bottom.
read -r W H < <(adb shell wm size | tail -1 | grep -oE '[0-9]+x[0-9]+' | awk -Fx '{ if ($1 > $2) print $1, $2; else print $2, $1 }')
for page in 1 2 3 4 5 6 7; do
    adb shell input tap $(( W * (2 * page - 1) / 14 )) $(( H * 94 / 100 ))
    sleep 2
    shot "page-$page"
    alive "page $page"
done
adb shell input tap $(( W * 97 / 100 )) $(( H * 6 / 100 ))
sleep 2
shot audio-settings
alive "opening audio settings"
FIRST=$(adb shell pidof "$APP")
adb shell input keyevent KEYCODE_HOME
sleep 3
adb shell monkey -p "$APP" -c android.intent.category.LAUNCHER 1 > /dev/null
sleep 5
alive "coming back from the home screen"
test "$(adb shell pidof "$APP")" = "$FIRST" || { echo "The app restarted instead of resuming"; exit 1; }
shot resumed
adb logcat -d | grep "Mark DSP audio" | tee "$OUT/audio.txt"
if adb logcat -d | grep -E "FATAL EXCEPTION|Fatal signal" ; then exit 1; fi
