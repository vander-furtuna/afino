#!/bin/sh
# builds the engine, the tray and the installer from any system that has python and the ziglang package
# "compilar.sh simulado" pretends the audio service, only for the tests
set -e
cd "$(dirname "$0")/src"
ZIG="python3 -m ziglang"
FLAGS="-target x86_64-windows-gnu -std=c++20 -O2 -Wall -Wextra -fno-exceptions -fno-rtti -static -s -municode -Wl,--subsystem,windows"
NAME="Instalar Afino.exe"
if [ "$1" = simulado ]; then FLAGS="$FLAGS -DAFINO_SIMULA"; NAME=simulado.exe; fi
mkdir -p ../bin
../../motor/compilar.sh
cp ../../motor/bin/motor.dll ../bin/motor.dll
$ZIG rc /fo ../bin/bandeja.res bandeja.rc
$ZIG c++ $FLAGS bandeja.cpp ../bin/bandeja.res -o ../bin/afino.exe -lole32 -ladvapi32 -luser32 -lgdi32 -lgdiplus -ldwmapi -lshell32 -lwtsapi32
$ZIG rc /fo ../bin/instalador.res instalador.rc
$ZIG c++ $FLAGS instalador.cpp ../bin/instalador.res -o "../bin/$NAME" -lole32 -ladvapi32 -luser32 -lshell32 -lcomctl32 -luuid
