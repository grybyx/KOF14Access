#!/bin/sh
# Paket bauen: PRISM=<entpacktes prism-windows-x64> ./package.sh <version>
set -e
V=$1; R=$(cd "$(dirname "$0")" && pwd); P=$R/dist/pkg; PR="${PRISM:-$R/thirdparty/prism}"
rm -rf "$P" && mkdir -p "$P/KOFXIVAccess/licenses/prism"
cp "$R/build/version.dll" "$R/build/KOFXIVAccess_Daten_sammeln.exe" "$P/"
cp "$R/build/KOFXIVAccessSpeech.exe" "$R/build/KOFXIVAccessSpeech64.exe" "$PR/dynamic/release/bin/prism.dll" "$P/KOFXIVAccess/"
cp -r "$PR/LICENSES" "$PR/NOTICE" "$P/KOFXIVAccess/licenses/prism/"
python3 - "$R" "$P" <<'PY'
import sys
R,P=sys.argv[1],sys.argv[2]
def w(src,dst,bom):
    s=open(src,encoding='utf-8-sig').read().replace('\r\n','\n').replace('\n','\r\n')
    open(dst,'w',encoding='utf-8-sig' if bom else 'utf-8',newline='').write(s)
w(R+'/dist_src/KOFXIVAccess_README.txt',P+'/KOFXIVAccess_README.txt',True)
w(R+'/LICENSE',P+'/KOFXIVAccess/LICENSE.txt',False)
w(R+'/dist_src/THIRD_PARTY_NOTICES.txt',P+'/KOFXIVAccess/THIRD_PARTY_NOTICES.txt',False)
PY
mkdir -p "$R/dist"
cd "$P" && rm -f "$R/dist/KOFXIVAccess_$V.zip" && zip -qr9 "$R/dist/KOFXIVAccess_$V.zip" version.dll KOFXIVAccess_README.txt KOFXIVAccess_Daten_sammeln.exe KOFXIVAccess
cd "$R" && rm -f "dist/KOFXIVAccess_${V}_Quellcode.zip" && zip -qr9 "dist/KOFXIVAccess_${V}_Quellcode.zip" src build.sh package.sh dist_src LICENSE -x "*/__pycache__/*"
echo "Paket: dist/KOFXIVAccess_$V.zip"
