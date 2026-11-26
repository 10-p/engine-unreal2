#!/usr/bin/env bash
# Starts the work folder's Android emulator on the GPU, creating its AVD first if it is missing; stops it.
#
#   tools/test/android-emu-start.sh          # start and wait until Android has booted
#   tools/test/android-emu-start.sh stop     # adb emu kill, then the private display
#   tools/test/android-emu-start.sh status
#
# The environment is android-emu-env.sh's (the AVD in <work>/.cache/android-avd, console port 5582, adb serial
# emulator-5582). The AVD (u2-x86_64) is a Pixel 5 on the SDK's Android 11 Google APIs x86_64 image
# (system-images;android-30;google_apis;x86_64), whose ARM translation runs the armeabi-v7a and arm64-v8a libraries
# too: 4 GB, 4 cores, an 8 GB data partition and no SD card image (the game goes to /sdcard), a hardware keyboard,
# the host's GPU, cold boots and no snapshots. The emulator draws on a private rootful Xwayland
# (private-display.sh, U2_EMU_DISPLAY), so its window is a GPU surface of its own; sound is discarded on the host
# side (AUDIO=none, the default; the guest keeps its audio device). Its output goes to
# <work>/run/android-emu/emulator.log, the two process ids to emulator.pids there. One emulator at a time.
# adb: the adb server already running on the machine is used as it is; the emulator is given that server's public
# key (ADB_KEY_PUB, default adb's own ~/.android/adbkey.pub), copied once into its user folder, so it trusts it.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/android-emu-env.sh"
OUT="$U2_WORK/run/android-emu"; mkdir -p "$OUT"
PIDS="$OUT/emulator.pids"
IMAGE="system-images;android-30;google_apis;x86_64"
IMAGEDIR="$ANDROID_SDK_ROOT/system-images/android-30/google_apis/x86_64"
DISPNUM=${U2_EMU_DISPLAY#:}

running() { adb -s "$ANDROID_SERIAL" get-state >/dev/null 2>&1; }

stop() {
  if running; then adb -s "$ANDROID_SERIAL" emu kill >/dev/null 2>&1; fi
  if [ -f "$PIDS" ]; then
    read -r _ xp _ ep < "$PIDS"
    for i in $(seq 60); do kill -0 "$ep" 2>/dev/null || break; sleep 0.5; done
    kill "$ep" 2>/dev/null
    kill "$xp" 2>/dev/null
    for i in $(seq 20); do kill -0 "$xp" 2>/dev/null || break; sleep 0.5; done
    rm -f "$PIDS"
  fi
  echo "emulator $ANDROID_SERIAL stopped"
}

create_avd() {
  local avd="$ANDROID_AVD_HOME/$U2_EMU_AVD.avd"
  [ -f "$IMAGEDIR/system.img" ] || { echo "no system image $IMAGE in $ANDROID_SDK_ROOT (install it with sdkmanager)"; exit 1; }
  mkdir -p "$avd"
  printf 'avd.ini.encoding=UTF-8\npath=%s\npath.rel=avd/%s.avd\ntarget=android-30\n' "$avd" "$U2_EMU_AVD" \
    > "$ANDROID_AVD_HOME/$U2_EMU_AVD.ini"
  cat > "$avd/config.ini" <<EOF
AvdId=$U2_EMU_AVD
avd.ini.displayname=$U2_EMU_AVD
avd.ini.encoding=UTF-8
abi.type=x86_64
hw.cpu.arch=x86_64
hw.cpu.ncore=$U2_EMU_CORES
hw.ramSize=4096
vm.heapSize=256M
disk.dataPartition.size=8G
hw.sdCard=no
image.sysdir.1=system-images/android-30/google_apis/x86_64/
tag.id=google_apis
tag.display=Google APIs
PlayStore.enabled=no
hw.device.manufacturer=Google
hw.device.name=pixel_5
hw.lcd.width=1080
hw.lcd.height=2340
hw.lcd.density=440
hw.initialOrientation=portrait
hw.keyboard=yes
hw.keyboard.charmap=qwerty2
hw.mainKeys=no
hw.dPad=no
hw.trackBall=no
hw.screen=multi-touch
hw.gpu.enabled=yes
hw.gpu.mode=host
hw.audioInput=yes
hw.audioOutput=yes
hw.accelerometer=yes
hw.gyroscope=yes
hw.sensors.orientation=yes
fastboot.forceColdBoot=yes
fastboot.forceFastBoot=no
fastboot.forceChosenSnapshotBoot=no
firstboot.bootFromLocalSnapshot=no
firstboot.saveToLocalSnapshot=no
firstboot.bootFromDownloadableSnapshot=no
showDeviceFrame=no
EOF
  echo "created AVD $U2_EMU_AVD in $ANDROID_AVD_HOME"
}

case "${1:-start}" in
  stop) stop; exit 0 ;;
  status)
    if running; then echo "$ANDROID_SERIAL: $(adb -s "$ANDROID_SERIAL" get-state) (pids: $(cat "$PIDS" 2>/dev/null))"
    else echo "$ANDROID_SERIAL: not running"; fi
    exit 0 ;;
  start) ;;
  *) echo "usage: $0 [start|stop|status]"; exit 2 ;;
esac

if running; then echo "$ANDROID_SERIAL is already running"; exit 0; fi
if [ -e "/tmp/.X11-unix/X$DISPNUM" ]; then echo "display $U2_EMU_DISPLAY is in use (U2_EMU_DISPLAY picks another)"; exit 1; fi
[ -f "$ANDROID_AVD_HOME/$U2_EMU_AVD.avd/config.ini" ] || create_avd
KEY="${ADB_KEY_PUB:-$HOME/.android/adbkey.pub}"
if [ ! -f "$ANDROID_USER_HOME/adbkey.pub" ] && [ -f "$KEY" ]; then cp "$KEY" "$ANDROID_USER_HOME/adbkey.pub"; fi

"$HERE/private-display.sh" "$U2_EMU_DISPLAY" 1920x1080 > "$OUT/display.log" 2>&1 &
XP=$!
for i in $(seq 40); do [ -e "/tmp/.X11-unix/X$DISPNUM" ] && break; sleep 0.25; done
[ -e "/tmp/.X11-unix/X$DISPNUM" ] || { echo "the private display did not start ($OUT/display.log)"; kill $XP 2>/dev/null; exit 1; }
DISPLAY=$U2_EMU_DISPLAY nice -n 5 emulator -avd "$U2_EMU_AVD" -port "$U2_EMU_PORT" -gpu host -no-boot-anim \
  -no-metrics -no-snapshot-save -cores "$U2_EMU_CORES" -audio "${AUDIO:-none}" > "$OUT/emulator.log" 2>&1 &
EP=$!
echo "display $XP emulator $EP" > "$PIDS"

# Booted: adb sees the device and Android says so.
for i in $(seq 300); do
  kill -0 $EP 2>/dev/null || { echo "the emulator exited ($OUT/emulator.log)"; kill $XP 2>/dev/null; rm -f "$PIDS"; exit 1; }
  [ "$(adb -s "$ANDROID_SERIAL" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ] && break
  sleep 1
done
if [ "$(adb -s "$ANDROID_SERIAL" shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" != 1 ]; then
  echo "$ANDROID_SERIAL did not boot in 300 s ($OUT/emulator.log); stop it with: $0 stop"; exit 1
fi
echo "$ANDROID_SERIAL booted ($(adb -s "$ANDROID_SERIAL" shell getprop ro.product.cpu.abilist | tr -d '\r')); pids in $PIDS"
