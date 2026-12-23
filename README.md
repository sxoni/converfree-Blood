# converfree-Blood

Conversor de videos para Windows x64 con interfaz nativa en [Blood](https://github.com/anomalyco/blood/tree/v0.0.19/pkg/ui). La aplicación se llama **CursoWebM** y comprime grabaciones de cursos con AV1 y audio Opus mono. Todo se procesa en tu equipo.

**[Descargar CursoWebM.exe para Windows x64](https://github.com/sxoni/converfree-Blood/releases/latest/download/CursoWebM.exe)** · [Versiones y sumas SHA-256](https://github.com/sxoni/converfree-Blood/releases)

**Primera apertura.** Guarda el ejecutable en una carpeta donde puedas escribir. Si falta `ffmpeg.exe`, CursoWebM descarga [FFmpeg 9.1 Full para Windows x64](https://github.com/GyanD/codexffmpeg/releases/tag/9.1) desde GitHub, verifica el archivo comprimido y el ejecutable mediante SHA-256 y coloca `ffmpeg.exe` en esa carpeta. La descarga es de 75,5 MB. Reserva al menos 320 MB libres para la instalación.

Si ya tienes FFmpeg junto al conversor, se conserva y la aplicación funciona sin conexión. Para actualizar CursoWebM, cierra la versión anterior y reemplaza solo `CursoWebM.exe`. Puedes mover la carpeta completa a otro equipo compatible.

La instalación usa `curl.exe` y `tar.exe` de Windows. Si falla, revisa la conexión, los permisos y el espacio disponible y pulsa **Reintentar**. También puedes extraer manualmente `bin/ffmpeg.exe` de la compilación Full y colocarlo junto al conversor. La edición Essentials de Gyan carece de SVT-AV1.

## Uso

1. Abre `CursoWebM.exe` y espera a que termine la preparación inicial.
2. Pulsa **Seleccionar videos**. Puedes elegir varios archivos de una carpeta.
3. Elige un perfil y un modo de codificación. Pulsa **Convertir a WebM**.

| Modo | Funcionamiento |
| --- | --- |
| Automático | Prueba NVENC, Intel QSV y AMD AMF con un fotograma AV1. Si ninguno funciona o falla la conversión por GPU, usa CPU. |
| CPU | Codifica con SVT-AV1. Recomendado para priorizar el tamaño y evitar el tiempo de detección. |
| GPU | Requiere un codificador AV1 compatible. Si no está disponible, muestra un aviso. |
| Híbrido | NVIDIA decodifica y escala con CUDA. La CPU comprime con SVT-AV1. Requiere una entrada compatible con NVDEC y el filtro `scale_cuda`. |

La GeForce RTX 3060 admite el modo Híbrido. En este modelo, Automático selecciona CPU porque NVENC carece de codificación AV1. Las pruebas de esta versión cubren CPU, Híbrido y la detección de GPU no compatible. Falta validar la codificación AV1 por hardware en equipos compatibles.

Los archivos se procesan en serie y se guardan junto a los originales. Si ya existe el nombre de destino, la aplicación añade un número. Usa **Cancelar** para detener el lote antes de cerrar la ventana.

| Perfil | Resolución máxima | FPS máximos | CRF en CPU e híbrido | Audio | Uso recomendado |
| --- | --- | ---: | ---: | ---: | --- |
| Mínimo | 1280 × 720 | 15 | 41 | 28 kb/s | Diapositivas y clases habladas |
| Equilibrado | 1920 × 1080 | 24 | 35 | 40 kb/s | Tutoriales con texto pequeño |
| Detalle | Original, ajustada a dimensiones pares | 30 | 30 | 56 kb/s | Código y capturas detalladas |

El tamaño final depende de la fuente. Prueba una lección antes de convertir un curso completo. Se conserva la primera pista de video y, si existe, la primera pista de audio. Los subtítulos independientes y las pistas de audio adicionales quedan fuera del WebM. Un archivo incompatible detiene el lote.

## ¿Cuánto se ahorra?

![Gráfico de ahorro por perfil y tipo de contenido](benchmark/ahorro.svg)

En dos clips sintéticos de 720p, Mínimo redujo el tamaño un **54,58 %** y un **73,11 %**. Detalle aumentó el tamaño del ejemplo con movimiento un **26,78 %**. El modo Híbrido tardó más en cinco de seis pruebas. Las mediciones incluyen cambios de FPS y audio, y no garantizan la misma calidad perceptual ni el mismo ahorro en otros videos.

[Ver las 12 mediciones y repetir la prueba](benchmark/README.md) · [CSV](benchmark/resultados.csv) · [JSON](benchmark/resultados.json)

## Compilar en Windows x64

Necesitas Docker Desktop en modo de contenedores Linux, Git, curl y tar. Ejecuta los comandos desde la raíz del repositorio en PowerShell.

1. Crea la imagen con Blood 0.0.19, Clang 18 y LLD.

   ```powershell
   docker build -t blood-local:0.0.19-lld .
   ```

2. Descarga [xwin 0.10.0 para Windows x64](https://github.com/Jake-Shadle/xwin/releases/tag/0.10.0), extrae el archivo y coloca `xwin.exe` en la raíz. Revisa la licencia de Microsoft que presenta xwin antes de continuar.

   ```powershell
   .\xwin.exe --arch x86_64 splat --disable-symlinks --output sdk
   ```

   Si Windows devuelve el error 1314 al crear enlaces simbólicos, activa el modo de desarrollador o ejecuta xwin en una terminal con permisos para crearlos. La compilación busca los encabezados y bibliotecas en `sdk/crt` y `sdk/sdk`.

3. Compila. El script descarga las fuentes de Blood 0.0.19 si faltan y ejecuta las comprobaciones de Blood dentro del contenedor.

   ```powershell
   .\compilar.cmd
   ```

4. Abre `CursoWebM\CursoWebM.exe` en Windows x64 con Direct3D 12. La primera ejecución prepara FFmpeg si falta.

## Código y pruebas

- [motor/main.blood](motor/main.blood) implementa la ventana, los perfiles y la actualización del progreso.
- [motor/setup.h](motor/setup.h) gestiona la descarga, las comprobaciones de integridad y la instalación local de FFmpeg.
- [motor/bridge.c](motor/bridge.c) conecta el selector de Windows, la cola de archivos y el proceso de FFmpeg.
- [pruebas/test.c](pruebas/test.c) permite probar el puente por separado. Compílalo como aplicación de consola de Windows con `comdlg32`, `user32` y `bcrypt`. Coloca el ejecutable junto a FFmpeg. Recibe el modo (0–3 según la tabla), el perfil (0–2), la ruta del video y, opcionalmente, milisegundos hasta cancelar.

Para comprobar la aplicación, convierte un MP4 corto dos veces. Deben aparecer dos WebM reproducibles y el MP4 debe permanecer intacto. Comprueba también el texto pequeño y el audio.

## Licencia

Código del proyecto bajo la [licencia MIT](LICENSE).

[Blood](BLOOD-LICENSE.txt) usa la licencia MIT. FFmpeg se ejecuta como programa externo y su licencia depende de la compilación elegida. El repositorio no distribuye FFmpeg, el SDK de Windows ni las bibliotecas de Microsoft.
