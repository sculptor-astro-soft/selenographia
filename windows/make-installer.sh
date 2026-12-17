#!/bin/sh
# windows/make-installer.sh — el instalador de Selenographia para Windows (un .exe), desde Linux con NSIS.
# © 2026 Santiago Roland, Sculptor Astro Soft. GNU General Public License, versión 3 o posterior.
#
#   sh windows/make-installer.sh CARPETA [SALIDA.exe]
#
# CARPETA es la que deja `observatorium/windows/make-app.sh selenographia` (la del zip, sin comprimir: bin\,
# lib\, etc\, share\). El instalador sale al lado, como Selenographia-<versión>-windows-instalador.exe, salvo que
# se diga otro nombre. Necesita makensis (Debian/Ubuntu: apt install nsis).
#
# Lo arma también la acción de GitHub (.github/workflows/windows.yml) con cada cambio en main.

APP=selenographia
NAME=Selenographia

set -e
HERE=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$HERE/.." && pwd)

SRC=$1
[ -n "$SRC" ] && [ -f "$SRC/bin/$APP.exe" ] || {
    echo "Uso: sh windows/make-installer.sh CARPETA [SALIDA.exe]"
    echo "CARPETA: la que deja observatorium/windows/make-app.sh $APP (con bin/$APP.exe adentro)"; exit 1; }
SRC=$(cd "$SRC" && pwd)
command -v makensis >/dev/null || { echo "Falta makensis (Debian/Ubuntu: apt install nsis)"; exit 1; }
[ -f "$SRC/LICENSE.txt" ] || { echo "Falta $SRC/LICENSE.txt (lo copia make-app.sh)"; exit 1; }

VERSION=$(sed -n 's/^#define SL_VERSION "\(.*\)"/\1/p' "$TOP/src/version.h")
[ -n "$VERSION" ] || { echo "No encuentro la versión en src/version.h"; exit 1; }
OUT=${2:-$(dirname "$SRC")/$NAME-$VERSION-windows-instalador.exe}
case $OUT in /*) ;; *) OUT=$(pwd)/$OUT ;; esac

makensis -V2 -INPUTCHARSET UTF8 \
    -DAPP="$APP" -DNAME="$NAME" -DVERSION="$VERSION" \
    -DSRC="$SRC" -DICON="$TOP/art/icon/$APP.ico" -DOUTFILE="$OUT" \
    "$HERE/installer.nsi"
echo "$OUT ($(du -h "$OUT" | cut -f1))"
