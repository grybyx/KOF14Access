#!/bin/sh
# KOFXIVAccess bauen: version.dll (64 Bit, MinGW-w64), KOFXIVAccessSpeech.exe (Go 386, SAPI),
# KOFXIVAccessSpeech64.exe (Go amd64, Prism fuer OneCore und Screenreader), KOFXIVAccess_Daten_sammeln.exe (Go amd64).
# Umgebungsvariablen: OUT (Ausgabe, Standard ./build), CXX (Standard x86_64-w64-mingw32-g++), GO (Standard go)
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
OUT="${OUT:-$ROOT/build}"
CXX="${CXX:-x86_64-w64-mingw32-g++}"
GO="${GO:-go}"
SRC="$ROOT/src/dll"
mkdir -p "$OUT/obj"
FLAGS="-std=c++17 -O2 -fno-exceptions -fno-rtti -Wall -Wno-unused-function -Wno-unused-variable -Wno-missing-braces -Wno-class-memaccess -Wno-format -Wno-cast-function-type"
OBJS=""
for f in rt core input speech duck menu gfx game battle; do
  $CXX $FLAGS -c "$SRC/$f.cpp" -o "$OUT/obj/$f.o"
  OBJS="$OBJS $OUT/obj/$f.o"
done
$CXX -shared -o "$OUT/version.dll" $OBJS "$SRC/version.def" -static -static-libgcc -static-libstdc++ \
  -Wl,-Map,"$OUT/version.map" -lole32 -luser32 -lshell32 -lkernel32 -ladvapi32 -luuid
( cd "$ROOT/src/speech" && GOOS=windows GOARCH=386 CGO_ENABLED=0 "$GO" build -trimpath -ldflags "-s -w -H windowsgui" -o "$OUT/KOFXIVAccessSpeech.exe" . )
( cd "$ROOT/src/speech" && GOOS=windows GOARCH=amd64 CGO_ENABLED=0 "$GO" build -trimpath -ldflags "-s -w -H windowsgui" -o "$OUT/KOFXIVAccessSpeech64.exe" . )
( cd "$ROOT/src/datensammler" && GOOS=windows GOARCH=amd64 CGO_ENABLED=0 "$GO" build -trimpath -ldflags "-s -w" -o "$OUT/KOFXIVAccess_Daten_sammeln.exe" . )
echo "Fertig: $OUT"
