# Sourced by the Android emulator tools (android-emu-start.sh, android-emu-test.sh, android-emu-run.sh,
# android-scenario.py through them), or by a shell that drives the emulator by hand:
#   . tools/test/android-emu-env.sh
# Everything the emulator writes stays in the work folder (<repo>/..): the AVD in .cache/android-avd, the emulator's
# own files in .cache/android-user, its temporary files in .cache/android-tmp. adb talks to this emulator only
# (ANDROID_SERIAL): other emulators and devices on the machine are left alone.
#   U2_EMU_AVD      the AVD's name (u2-x86_64)
#   U2_EMU_PORT     the emulator's console port (5582; adb's serial is emulator-<port>)
#   U2_EMU_DISPLAY  the private X display the emulator draws on (:950)
#   U2_EMU_CORES    the emulator's CPU cores (4)
_u2_emu_repo="$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")/../.." && pwd)"
U2_WORK="$(cd "$_u2_emu_repo/.." && pwd)"
export U2_WORK
export ANDROID_SDK_ROOT="${ANDROID_SDK_ROOT:-/usr/lib/android-sdk}"
export ANDROID_AVD_HOME="$U2_WORK/.cache/android-avd"
export ANDROID_USER_HOME="$U2_WORK/.cache/android-user"
export ANDROID_EMULATOR_HOME="$ANDROID_USER_HOME"
export ANDROID_TMP="$U2_WORK/.cache/android-tmp"
export TMPDIR="$ANDROID_TMP"
export U2_EMU_AVD="${U2_EMU_AVD:-u2-x86_64}"
export U2_EMU_PORT="${U2_EMU_PORT:-5582}"
export U2_EMU_DISPLAY="${U2_EMU_DISPLAY:-:950}"
export U2_EMU_CORES="${U2_EMU_CORES:-4}"
export ANDROID_SERIAL="emulator-$U2_EMU_PORT"
mkdir -p "$ANDROID_AVD_HOME" "$ANDROID_USER_HOME" "$ANDROID_TMP"
unset _u2_emu_repo
