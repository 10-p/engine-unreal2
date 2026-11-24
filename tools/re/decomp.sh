#!/bin/sh
# Decompiled C of functions of a stock DLL, to standard output: decomp.sh <program, e.g. Core.dll> <name|re:regex|0xaddress>...
# (ghidra.sh run <program> Decompile.java ..., without Ghidra's own messages.)
here=$(cd "$(dirname "$0")" && pwd)
prog=$1; shift
"$here/ghidra.sh" run "$prog" Decompile.java "$@" 2>/dev/null | sed -n '/^\/\/====/,/^\/\/==== end/p'
