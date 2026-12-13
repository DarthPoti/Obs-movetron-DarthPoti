# Historial de cambios de Movetron by DarthPoti

## 1.2.2 - 2026-12-13

- **Presets con marcos y overlays grandes**: si un grupo lleva un marco que es una página de 1920×1080 escalada (por ejemplo, la overlay de Marcotron alrededor de la cámara), los presets centran y amplían la parte que se ve de verdad (el marco con la cámara), no la caja entera de 1920×1080 con su zona transparente. Funciona con cualquier fuente que indique su zona visible; con las demás, todo sigue igual.

## 1.2.1 - 2026-12-08

- El instalador de Windows tiene el mismo diseño que los demás plugins by DarthPoti (bienvenida oscura con el logo y la franja roja y azul, cabecera blanca).
- El panel de ajustes del filtro muestra el logo de Movetron junto al texto de ayuda (también en Windows, donde las rutas con espacios hacían que saliera como imagen rota en otros plugins).

## 1.2.0 - 2026-12-08

- **Menú CodePoti**: todo lo de Movetron (guía de uso, novedades, buscar actualizaciones y aviso al iniciar) está ahora en Herramientas › CodePoti › Movetron, un submenú compartido con los demás plugins by DarthPoti. Herramientas queda mucho más limpio.
- **Más seguro al cerrar OBS**: si OBS se cierra con la ventana de actualización abierta o mientras comprueba versiones, ya no puede quedarse colgado ni cerrarse con error.

## 1.1.0 - 2026-12-07

- **Guía nueva dentro de OBS**: una sola ventana con imágenes en cada paso y botones Atrás y Siguiente (también con las flechas del teclado). Tras actualizar empieza por las novedades. En Windows, macOS y Linux.
- **Presets sin cambiar el tamaño**: nueva casilla «Cambiar el tamaño en los presets». Desmárcala y cualquier preset solo mueve la fuente, sin escalarla.
- La descripción de cada versión en GitHub se rellena sola con la imagen de cabecera y las novedades.

## 1.0.0 - 2026-12-06

Primera versión estable y totalmente funcional.

- Mueve cualquier fuente o grupo de la posición A a la B con animación suave, con o sin cambio de tamaño.
- Presets: 4 esquinas, centro, centro grande, esquina a la mitad y dos «modo charla» (fondo desenfocado o pixelado).
- Complemento opcional para el fondo: 5 tipos de desenfoque y oscurecido.
- Atajos de teclado, Stream Deck y obs-websocket.
- Guía paso a paso en el primer arranque y, tras cada actualización, una ventana con las novedades (también en Herramientas › Movetron: novedades de esta versión).
- Mac: pasos para cuando macOS bloquea instalar.command (LEEME-PRIMERO en el zip y guía).
- Actualizador integrado.
- Windows 10/11, macOS 11+ y Linux x86_64.

Desarrollado con ayuda de un asistente de programación con IA (ver «Uso de IA» en el README).

## 0.1.0-beta.2 - 2026-12-06

- Ahora se habla de **posición A y posición B**: mueve cualquier fuente o grupo a donde quieras, con o sin cambio de tamaño (nueva casilla «Animar también el tamaño»).
- **Presets** para probar en un clic: 4 esquinas, centro, centro y más grande, esquina a la mitad de tamaño y dos «modo charla» (centro grande con fondo desenfocado o pixelado).
- El desenfoque del fondo pasa a ser un complemento opcional (desactivado por defecto).
- **Guía paso a paso** al abrir OBS por primera vez tras instalar, y en Herramientas › Movetron: guía de uso.

## 0.1.0-beta.1 - 2026-12-05

Primera beta pública: filtro para fuentes y grupos, animación suave de posición, tamaño y giro, 7 curvas, desenfoque del fondo (5 tipos), atajos, Stream Deck, obs-websocket, actualizador. Windows, macOS y Linux.
