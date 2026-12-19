#!/bin/bash
# Compila Layer Sketch 3D. make de devkitPro no soporta espacios en la ruta,
# así que copia el proyecto a una carpeta temporal sin espacios.
# Uso:  D:\devkitPro\msys2\usr\bin\bash.exe -l "E:/Proyectos Claude/dibujo3d/build.sh"
set -e
SRC="$(cd "$(dirname "$0")" && pwd)"
TMP=/tmp/dibujo3d-build
mkdir -p "$TMP"
rm -rf "$TMP/source" "$TMP/gfx" "$TMP/data"
cp -r "$SRC/source" "$SRC/gfx" "$SRC/data" "$SRC/Makefile" "$TMP/"
[ -f "$SRC/icon.png" ] && cp "$SRC/icon.png" "$TMP/"
cd "$TMP"
make
mkdir -p "$SRC/dist"
cp LayerSketch3D.3dsx "$SRC/dist/"
echo "OK -> $SRC/dist/LayerSketch3D.3dsx"
