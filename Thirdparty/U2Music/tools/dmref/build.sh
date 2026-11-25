#!/bin/sh
# Builds dmref.exe (32-bit Windows) with clang as Visual C++ against wine's headers and import libraries, the
# toolchain of engine-u2's tools/msvcabi/build.py. Usage: build.sh <output dir>
set -e
OUT=${1:?usage: build.sh <output dir>}
WINC=${U2_WINE_INCLUDE:-/usr/include/wine/wine}
WLIB=${U2_WINE_LIB:-/usr/lib/x86_64-linux-gnu/wine/i386-windows}
HERE=$(cd "$(dirname "$0")" && pwd)
RES=$(clang -print-resource-dir)
mkdir -p "$OUT"
clang++ --target=i686-pc-windows-msvc -fms-extensions -fms-compatibility -O1 -w -fno-exceptions -fno-rtti \
	-nostdinc -isystem "$RES/include" -isystem "$WINC/msvcrt" -isystem "$WINC/windows" \
	-D_MSVCR_VER=0 -DWINE_UNICODE_NATIVE -DUNICODE -D_UNICODE -DWIN32 -D_X86_ -D_WIN32_WINNT=0x0500 \
	-c "$HERE/dmref.cpp" -o "$OUT/dmref.obj"
lld-link /nologo /machine:x86 /subsystem:console /entry:mainCRTStartup /nodefaultlib /safeseh:no \
	/out:"$OUT/dmref.exe" "$OUT/dmref.obj" \
	"$WLIB/libole32.a" "$WLIB/libuser32.a" "$WLIB/libshell32.a" "$WLIB/libwinmm.a" "$WLIB/libmsvcrt.a" "$WLIB/libkernel32.a" "$WLIB/libntdll.a"
echo "$OUT/dmref.exe"
