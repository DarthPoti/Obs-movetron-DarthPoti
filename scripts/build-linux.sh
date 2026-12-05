#!/usr/bin/env bash
# Movetron by DarthPoti - compila el plugin para Linux x86_64
# Copyright (C) 2026 DarthPoti
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Requiere: gcc, libobs-dev (cabeceras y libobs), libcurl-dev
# Uso: [VERSION=1.0.0] scripts/build-linux.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION=${VERSION:-1.0.0}
OBS_INC=${OBS_INC:-/usr/include/obs}
OUT="$ROOT/build/linux"
NAME="Movetron-$VERSION-linux-x86_64"
PKG="$OUT/$NAME"
rm -rf "$OUT"; mkdir -p "$PKG/movetron/bin/64bit" "$PKG/movetron/data"

gcc -shared -fPIC -O2 -std=gnu11 -Wall -Wno-unused-parameter \
  -DMOVETRON_VERSION="\"$VERSION\"" -DMOVETRON_UPDATER_POSIX \
  -I"$OBS_INC" "$ROOT"/src/*.c \
  -o "$PKG/movetron/bin/64bit/movetron.so" \
  -lobs -lobs-frontend-api -lcurl -lm -lpthread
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
