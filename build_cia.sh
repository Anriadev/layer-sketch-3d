#!/bin/bash
# Crea dist/LayerSketch3D.cia (instalable en el menú HOME, con icono, banner y sonido).
# Necesita makerom y bannertool en E:/dev-tools/3ds.
# Uso:  D:\devkitPro\msys2\usr\bin\bash.exe -l "E:/Proyectos Claude/dibujo3d/build_cia.sh"
set -e
SRC="$(cd "$(dirname "$0")" && pwd)"
TOOLS=/e/dev-tools/3ds
TMP=/tmp/dibujo3d-build
bash "$SRC/build.sh"
cd "$SRC/cia"
"$TOOLS/bannertool.exe" makebanner -i "$SRC/banner.png" -a jingle.wav -o banner.bnr
"$TOOLS/bannertool.exe" makesmdh -s "Layer Sketch 3D" -l "Dibuja por capas en 3D" -p "anriadev" -i "$SRC/icon.png" -o icon.icn
"$TOOLS/makerom.exe" -f cia -o "$SRC/dist/LayerSketch3D.cia" -elf "$TMP/LayerSketch3D.elf" -rsf app.rsf \
	-icon icon.icn -banner banner.bnr -exefslogo -target t -major 1 -minor 1 -micro 0
echo "OK -> $SRC/dist/LayerSketch3D.cia"
