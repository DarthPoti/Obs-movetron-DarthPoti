<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/movetron-portada-fondo-oscuro-1280x640.png">
    <img src="assets/movetron-portada-fondo-claro-1280x640.png" alt="Movetron by DarthPoti" width="640">
  </picture>
</p>

# Movetron by DarthPoti

**Plugin de OBS Studio que mueve, agranda y desenfoca fuentes con una animación suave, sin cambiar de escena.**

Ejemplo: pulsas un botón del Stream Deck y tu grupo «cámara + overlay» viaja desde la esquina hasta el centro, se hace grande y el juego de detrás se desenfoca y oscurece. Pulsas otra vez y todo vuelve a su sitio. Una escena de «Just Chatting» al instante, sin cambiar de escena.

Autor: **DarthPoti** · Versión: **0.1.0-beta.1** · Licencia: GPL-3.0-or-later · **Windows 10/11, macOS 11+ (Apple Silicon e Intel) y Linux x86_64** · OBS Studio 30 o superior

## Características

- **Filtro para cualquier fuente o grupo.** Se pone directamente en lo que quieres mover: una cámara, una imagen, un texto o un grupo entero.
- **Dos posiciones: NORMAL y FOCO.** Las capturas con un botón después de colocar la fuente a mano, o pulsas **Foco automático** para que la centre y la agrande sola.
- **Animación suave** de posición, tamaño y giro, con 7 curvas (suave, lineal, arranque o frenada suave, rebote, elástico, se pasa y vuelve) y la duración que quieras.
- **Fondo en modo foco:** desenfoca **todo lo que hay detrás** o **solo las fuentes que elijas**, con 5 tipos de desenfoque (gaussiano, lineal/caja, píxel, movimiento y zoom) y oscurecido opcional. El desenfoque entra y sale a la vez que el movimiento.
- **Funciona en todas las escenas** donde esté la fuente: si cambias de escena en modo foco, sigue en foco.
- **Control como prefieras:** el ojo del filtro (encendido = foco), atajos de teclado, **Stream Deck** u obs-websocket.
- Filtro **Movetron: desenfoque** que también puedes usar a mano en cualquier fuente.
- **Actualizaciones desde OBS:** al abrir OBS avisa si hay versión nueva. En Windows la descarga, comprueba su huella SHA-256 y la instala; en Mac y Linux abre la página de descarga.
- En español e inglés.

## Instalación

Descarga la última versión en [Releases](../../releases) y sigue la [guía de instalación](GUIA-INSTALACION.md).

- **Windows:** `Movetron-X.Y.Z-windows-x64-instalador.exe` (o el .zip para copiarlo a mano).
- **macOS:** `Movetron-X.Y.Z-macos.zip`, doble clic en `instalar.command`.
- **Linux:** `Movetron-X.Y.Z-linux-x86_64.tar.gz`, ejecuta `instalar.sh`.

## Uso rápido

1. Clic derecho en la fuente o el grupo que quieres mover › **Filtros** › **+** › **Movetron by DarthPoti**.
2. Con la fuente en su sitio de siempre, pulsa **Capturar NORMAL**.
3. Pulsa **Foco automático** (o mueve y agranda la fuente a mano y pulsa **Capturar FOCO**).
4. Elige qué se desenfoca detrás y cómo.
5. Prueba con **▶ Ir a FOCO** y **◀ Volver a NORMAL**.

El ojo del filtro en la lista de filtros indica el estado: **encendido = FOCO, apagado = NORMAL**.

## Stream Deck y atajos

- **Atajos de teclado:** OBS › Ajustes › Atajos de teclado, busca «Movetron». Hay tres por filtro: alternar foco, ir a foco y volver a normal.
- **Stream Deck:** con el plugin oficial de OBS para Stream Deck, usa la acción de **filtro** sobre tu fuente y el filtro «Movetron»: cada pulsación alterna foco y normal. También vale una acción de atajo de teclado con el atajo de arriba.
- **obs-websocket** (Touch Portal, Streamer.bot…): `SetSourceFilterEnabled` con la fuente y el filtro.

## Compilar

Ver `scripts/` (Windows se compila con MinGW desde Linux; macOS con clang; Linux con gcc y `libobs-dev`). Cada versión se compila y prueba sola en GitHub Actions; la prueba de Linux abre OBS sin interfaz, mueve una fuente y un grupo y comprueba los píxeles del desenfoque.

## Licencia

GPL-3.0-or-later. Copyright (C) 2026 DarthPoti.
