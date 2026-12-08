# Guía de instalación de Movetron by DarthPoti

Necesitas OBS Studio 30 o superior. Cierra OBS antes de instalar.

## Windows 10/11

1. Descarga `Movetron-X.Y.Z-windows-x64-instalador.exe` desde Releases.
2. Ábrelo. Si Windows avisa de que el archivo no está firmado, pulsa «Más información» › «Ejecutar de todas formas».
3. El instalador encuentra la carpeta de OBS solo. Si OBS está abierto, te pedirá que lo cierres.
4. Abre OBS. En Herramientas › CodePoti › Movetron verás la guía, las novedades y «Buscar actualizaciones».

**A mano (zip):** copia el contenido de `obs-plugins` y `data` del zip dentro de la carpeta de OBS (normalmente `C:\Program Files\obs-studio`).

**Desinstalar:** Configuración de Windows › Aplicaciones › «Movetron by DarthPoti».

## macOS 11 o superior

1. Descarga `Movetron-X.Y.Z-macos.zip` y descomprímelo (doble clic).
2. Doble clic en `instalar.command`.
3. Abre OBS.

Se instala en `~/Library/Application Support/obs-studio/plugins/movetron.plugin`.

### Si macOS dice que no puede abrirlo o te ofrece «Trasladar a la papelera»

Es normal: Movetron no está firmado con una cuenta de desarrollador de Apple (cuesta 99 $/año) y macOS bloquea por defecto todo lo descargado de internet que no lo esté. **No lo mandes a la papelera**: pulsa **Hecho** (o **Cancelar**) y elige una de estas dos opciones.

**Opción A (sin Terminal):**
1. Abre **Ajustes del Sistema › Privacidad y seguridad**.
2. Baja hasta el apartado **Seguridad**. Verás un aviso: *«Se ha bloqueado el uso de "instalar.command"…»*. Pulsa **Abrir igualmente** y confirma con tu contraseña o Touch ID.
3. Vuelve a hacer doble clic en `instalar.command` y, si pregunta, pulsa **Abrir**.

(En macOS 14 o anterior también vale: clic derecho sobre `instalar.command` › **Abrir** › **Abrir**.)

**Opción B (Terminal, un solo comando):**
1. Abre **Terminal** (Aplicaciones › Utilidades).
2. Escribe `xattr -dr com.apple.quarantine ` (con un espacio al final), arrastra la carpeta descomprimida `Movetron-X.Y.Z-macos` a la ventana de Terminal y pulsa Intro.
3. Ya puedes hacer doble clic en `instalar.command`.

**Instalación a mano (si prefieres no usar el script):** en Finder, menú **Ir › Ir a la carpeta…**, pega `~/Library/Application Support/obs-studio/plugins` (crea la carpeta `plugins` si no existe) y copia dentro `movetron.plugin`. Después ejecuta en Terminal `xattr -dr com.apple.quarantine ~/Library/Application\ Support/obs-studio/plugins/movetron.plugin` para que OBS pueda cargarlo.

## Linux x86_64

```bash
tar xzf Movetron-X.Y.Z-linux-x86_64.tar.gz
cd Movetron-X.Y.Z-linux-x86_64
./instalar.sh
```

Se instala en `~/.config/obs-studio/plugins/movetron`. Para OBS instalado con Flatpak, copia la carpeta `movetron` a `~/.var/app/com.obsproject.Studio/config/obs-studio/plugins/`.

## Primer uso

La primera vez que abras OBS aparecerá una guía de 5 pasos. Puedes volver a verla en Herramientas › CodePoti › Movetron › Guía de uso.

1. Clic derecho en la fuente o el grupo › Filtros › + › **Movetron by DarthPoti**.
2. **Capturar posición A** con la fuente donde empieza.
3. Llévala a donde va y **Capturar posición B** (o usa un **preset**).
4. Prueba con **▶ Ir a B**.

## Problemas frecuentes

- **No aparece el filtro:** comprueba que la versión de OBS es 30 o superior y que copiaste las dos carpetas (`obs-plugins` y `data`).
- **No se mueve:** el filtro necesita las posiciones A y B capturadas. El estado aparece en la sección «Posiciones».
- **Un preset no hace nada:** la fuente está dentro de un grupo. Pon el filtro en el grupo, o coloca la posición B a mano y captúrala.
- **Se desenfoca en otra escena también:** el desenfoque se aplica a la fuente, así que si esa misma fuente está en otras escenas también se ve desenfocada mientras esté en B.
