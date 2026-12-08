<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/movetron-portada-fondo-oscuro-1280x640.png">
    <img src="assets/movetron-portada-fondo-claro-1280x640.png" alt="Movetron by DarthPoti" width="640">
  </picture>
</p>

# Movetron by DarthPoti

**Plugin de OBS Studio que mueve cualquier fuente o grupo de una posición A a una posición B con una animación suave, cambiando su tamaño si quieres, sin cambiar de escena.** Como complemento, puede desenfocar o pixelar el fondo.

**English:** Movetron is a free OBS Studio plugin that smoothly moves and scales any source or group from position A to B, and can blur, pixelate or darken the background, with presets, hotkeys and Stream Deck support. Windows, macOS and Linux.

Web: [codepoti.com](https://codepoti.com) · Descarga: [última versión](../../releases/latest)

Lo mueves a donde quieras: de una esquina a otra, al centro, fuera de plano... Un ejemplo (incluido como preset): pulsas un botón del Stream Deck y tu grupo «cámara + overlay» viaja desde la esquina hasta el centro, se hace grande y el juego de detrás se desenfoca. Pulsas otra vez y todo vuelve a su sitio.

**Versión estable y totalmente funcional.**

Autor: **DarthPoti** · Versión: **1.2.1** · Licencia: GPL-3.0-or-later · **Windows 10/11, macOS 11+ (Apple Silicon e Intel) y Linux x86_64** · OBS Studio 30 o superior

## Características

- **Filtro para cualquier fuente o grupo.** Se pone directamente en lo que quieres mover: una cámara, una imagen, un texto o un grupo entero.
- **Posición A y posición B.** Colocas la fuente a mano y capturas cada posición con un botón. El tamaño se anima solo si quieres.
- **Presets para probarlo en un clic:** las 4 esquinas, el centro, centro y más grande, esquina a la mitad de tamaño y dos «modo charla» (al centro, grande y con el fondo desenfocado o pixelado). Desmarca «Cambiar el tamaño en los presets» y solo moverán la fuente.
- **Guía dentro de OBS** con imágenes y botones Atrás/Siguiente la primera vez que abres OBS, y con las **novedades** después de cada actualización (todo lo de Movetron está en Herramientas › CodePoti › Movetron, junto a los demás plugins by DarthPoti).
- **Animación suave** de posición, tamaño y giro, con 7 curvas (suave, lineal, arranque o frenada suave, rebote, elástico, se pasa y vuelve) y la duración que quieras.
- **Complemento opcional para el fondo** mientras está en B: desenfoca **todo lo que hay detrás** o **solo las fuentes que elijas**, con 5 tipos de desenfoque (gaussiano, lineal/caja, píxel, movimiento y zoom) y oscurecido opcional. El desenfoque entra y sale a la vez que el movimiento.
- **Funciona en todas las escenas** donde esté la fuente: si cambias de escena mientras está en B, sigue en B.
- **Control como prefieras:** el ojo del filtro (encendido = B, apagado = A), atajos de teclado, **Stream Deck** u obs-websocket.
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
2. Con la fuente donde debe empezar, pulsa **Capturar posición A**.
3. Muévela (y cambia su tamaño si quieres) a donde debe ir y pulsa **Capturar posición B**. O elige un **preset** y pulsa **Aplicar preset**.
4. Si quieres, elige duración, curva y qué pasa con el fondo mientras está en B.
5. Prueba con **▶ Ir a B** y **◀ Volver a A**.

El ojo del filtro en la lista de filtros indica el estado: **encendido = B, apagado = A**.

## Stream Deck y atajos

- **Atajos de teclado:** OBS › Ajustes › Atajos de teclado, busca «Movetron». Hay tres por filtro: alternar A/B, ir a B y volver a A.
- **Stream Deck:** con el plugin oficial de OBS para Stream Deck, usa la acción de **filtro** sobre tu fuente y el filtro «Movetron»: cada pulsación alterna entre A y B. También vale una acción de atajo de teclado con el atajo de arriba.
- **obs-websocket** (Touch Portal, Streamer.bot…): `SetSourceFilterEnabled` con la fuente y el filtro.

## Compilar

Ver `scripts/` (Windows se compila con MinGW desde Linux; macOS con clang; Linux con gcc y `libobs-dev`). Cada versión se compila y prueba sola en GitHub Actions; la prueba de Linux abre OBS sin interfaz, mueve una fuente y un grupo y comprueba los píxeles del desenfoque.

## Uso de IA (transparencia)

Movetron se ha desarrollado con ayuda sustancial de un asistente de programación con IA (Claude, de Anthropic). La IA generó, siguiendo mis indicaciones, gran parte del código en C, los shaders de desenfoque, los scripts de compilación, el instalador, las pruebas automáticas y el icono provisional. Yo (DarthPoti) he definido las funciones y el diseño, he probado el plugin en OBS Studio 33 y me encargo de mantenerlo y de atender los fallos que se reporten.

*Movetron was developed with substantial help from an AI coding assistant (Anthropic's Claude). Under my direction, AI generated most of the C code, the blur shaders, build scripts, installer, automated tests and the provisional icon. I (DarthPoti) defined the features and design, tested it in OBS Studio 33, and maintain it and handle bug reports.*

## Licencia

GPL-3.0-or-later. Copyright (C) 2026 DarthPoti.
