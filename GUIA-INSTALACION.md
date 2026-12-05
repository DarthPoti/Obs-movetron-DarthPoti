# Guía de instalación de Movetron by DarthPoti

Necesitas OBS Studio 30 o superior. Cierra OBS antes de instalar.

## Windows 10/11

1. Descarga `Movetron-X.Y.Z-windows-x64-instalador.exe` desde Releases.
2. Ábrelo. Si Windows avisa de que el archivo no está firmado, pulsa «Más información» › «Ejecutar de todas formas».
3. El instalador encuentra la carpeta de OBS solo. Si OBS está abierto, te pedirá que lo cierres.
4. Abre OBS. En Herramientas verás «Movetron: buscar actualizaciones».

**A mano (zip):** copia el contenido de `obs-plugins` y `data` del zip dentro de la carpeta de OBS (normalmente `C:\Program Files\obs-studio`).

**Desinstalar:** Configuración de Windows › Aplicaciones › «Movetron by DarthPoti».

## macOS 11 o superior

1. Descarga `Movetron-X.Y.Z-macos.zip` y descomprímelo.
2. Doble clic en `instalar.command` (si macOS lo bloquea: clic derecho › Abrir).
3. Abre OBS.

Se instala en `~/Library/Application Support/obs-studio/plugins/movetron.plugin`.

## Linux x86_64

```bash
tar xzf Movetron-X.Y.Z-linux-x86_64.tar.gz
cd Movetron-X.Y.Z-linux-x86_64
./instalar.sh
```

Se instala en `~/.config/obs-studio/plugins/movetron`. Para OBS instalado con Flatpak, copia la carpeta `movetron` a `~/.var/app/com.obsproject.Studio/config/obs-studio/plugins/`.

## Primer uso

1. Clic derecho en la fuente o el grupo › Filtros › + › **Movetron by DarthPoti**.
2. **Capturar NORMAL** con la fuente en su sitio.
3. **Foco automático** (o colócala a mano y **Capturar FOCO**).
4. Prueba con **▶ Ir a FOCO**.

## Problemas frecuentes

- **No aparece el filtro:** comprueba que la versión de OBS es 30 o superior y que copiaste las dos carpetas (`obs-plugins` y `data`).
- **No se mueve:** el filtro necesita las dos posiciones capturadas. El estado aparece en la sección «Posiciones».
- **Foco automático no hace nada:** la fuente está dentro de un grupo. Pon el filtro en el grupo, o coloca el foco a mano y captúralo.
- **Se desenfoca en otra escena también:** el desenfoque se aplica a la fuente, así que si esa misma fuente está en otras escenas también se ve desenfocada mientras dure el foco.
