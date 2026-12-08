#!/usr/bin/env bash
# Movetron by DarthPoti - compila el plugin para Linux x86_64
# Copyright (C) 2026 DarthPoti
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Requiere: gcc, g++, libobs-dev (cabeceras y libobs), libcurl-dev, qt6-base-dev (guia)
# Uso: [VERSION=1.2.0] scripts/build-linux.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION=${VERSION:-1.2.0}
OBS_INC=${OBS_INC:-/usr/include/obs}
OUT="$ROOT/build/linux"
NAME="Movetron-$VERSION-linux-x86_64"
PKG="$OUT/$NAME"
rm -rf "$OUT"; mkdir -p "$PKG/movetron/bin/64bit" "$PKG/movetron/data"

mkdir -p "$OUT/obj"
QTDEF=""; QTLIBS=""
if pkg-config --exists Qt6Widgets; then
  # ventana de la guia (Qt6, el mismo que usa OBS en Linux)
  g++ -fPIC -O2 -std=c++17 -Wall -DQT_NO_DEBUG $(pkg-config --cflags Qt6Widgets) \
    -c "$ROOT/src/guide-qt.cpp" -o "$OUT/obj/guide-qt.o"
  QTLIBS="$(pkg-config --libs Qt6Widgets)"
else
  echo "AVISO: sin Qt6 (qt6-base-dev); la guia usara las ventanas del sistema"
  QTDEF="-DMV_NO_QT"
fi
for f in "$ROOT"/src/*.c; do
  gcc -fPIC -O2 -std=gnu11 -Wall -Wno-unused-parameter $QTDEF \
    -DMOVETRON_VERSION="\"$VERSION\"" -DMOVETRON_UPDATER_POSIX \
    -I"$OBS_INC" -c "$f" -o "$OUT/obj/$(basename "${f%.c}").o"
done
g++ -shared "$OUT"/obj/*.o -o "$PKG/movetron/bin/64bit/movetron.so" \
  -lobs -lobs-frontend-api $QTLIBS -lcurl -lm -lpthread
cp -r "$ROOT/data/." "$PKG/movetron/data/"
cp "$ROOT/LICENSE" "$ROOT/README.md" "$ROOT/GUIA-INSTALACION.md" "$PKG/"
cat > "$PKG/instalar.sh" <<'SH'
#!/usr/bin/env bash
# Movetron by DarthPoti - instala el plugin para tu usuario
set -e
DEST="${XDG_CONFIG_HOME:-$HOME/.config}/obs-studio/plugins"
mkdir -p "$DEST"
rm -rf "$DEST/movetron"
cp -r "$(dirname "$0")/movetron" "$DEST/"
echo "Movetron instalado en $DEST/movetron. Abre OBS y añade el filtro a una escena."
SH
chmod +x "$PKG/instalar.sh"
(cd "$OUT" && tar czf "$NAME.tar.gz" "$NAME")
echo "Listo: $OUT/$NAME.tar.gz"
