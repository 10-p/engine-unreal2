#!/bin/sh
# Starts a private X display for one test run and stays in the foreground: kill it to stop the display.
#   private-display.sh <:N> <W>x<H>
#   private-display.sh --mode            prints the mode the callers use: gpu or soft
# U2_DISPLAY=gpu (the default where a Wayland session and Xwayland exist): a rootful Xwayland, drawn by the
# machine's GPU (it shows as a window on the desktop while it runs). U2_DISPLAY=soft: Xvfb, software GL.
mode=${U2_DISPLAY:-}
if [ -z "$mode" ]; then
  if [ -n "${WAYLAND_DISPLAY:-}" ] && command -v Xwayland >/dev/null 2>&1; then mode=gpu; else mode=soft; fi
fi
if [ "${1:-}" = "--mode" ]; then echo "$mode"; exit 0; fi
disp=$1; size=$2
case $mode in
  gpu) exec Xwayland "$disp" -geometry "$size" -nolisten tcp ;;
  *)   exec Xvfb "$disp" -screen 0 "${size}x24" -nolisten tcp ;;
esac
