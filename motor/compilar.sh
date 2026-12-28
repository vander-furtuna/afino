#!/bin/sh
# builds the windows files from any system that has python and the ziglang package
set -e
cd "$(dirname "$0")/src"
ZIG="python3 -m ziglang"
FLAGS="-target x86_64-windows-gnu -std=c++20 -O2 -Wall -Wextra -fno-exceptions -fno-rtti -static -s"
mkdir -p ../bin
$ZIG c++ $FLAGS -shared motor.cpp motor.def -o ../bin/motor.dll -lole32 -ladvapi32 -luser32
$ZIG c++ $FLAGS -municode afino.cpp -o ../bin/afino-teste.exe -lole32 -ladvapi32 -lpsapi -luser32
rm -f ../bin/*.lib ../bin/*.pdb
