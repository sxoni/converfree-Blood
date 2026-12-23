# Medición reproducible de compresión

Ensayo realizado el 22 de diciembre de 2026 en Windows con AMD Ryzen 7 5800X y NVIDIA GeForce RTX 3060. FFmpeg 9.0.1 utilizado en el ensayo usa SVT-AV1 4.2.0-73-gfb0ed7e59. Una ejecución por combinación, en serie; los tiempos son orientativos y pueden variar con la carga, versión de FFmpeg y hardware.

Se generaron dos clips sintéticos de 15 segundos, 1280 × 720 a 30 fps, con tono sinusoidal de 440 Hz: diapositivas con texto y una pantalla con texto y patrón animado. Se comprimieron primero a MP4 (libx264 CRF 23 preset medium, AAC 128 kb/s). El patrón animado no es una grabación real de pantalla y el tono no es voz. No se midió calidad visual ni inteligibilidad: no se debe extrapolar el ahorro a cursos reales.

La conversión CPU reproduce los parámetros de motor/bridge.c: SVT-AV1 preset 8, yuv420p y Opus mono; Mínimo limita a 720p/15 fps, CRF 41 y 28 kb/s de audio; Equilibrado, 1080p/24 fps, CRF 35 y 40 kb/s; Detalle, resolución original par/30 fps, CRF 30 y 56 kb/s. Como los ejemplos son 720p, ninguno evalúa la reducción desde resoluciones mayores.

El modo Híbrido de CursoWebM decodifica y escala con CUDA, transfiere fotogramas a memoria de sistema y codifica con SVT-AV1 en CPU. No es codificación AV1 por GPU. Requiere hardware NVIDIA y FFmpeg con CUDA compatible. El tiempo incluye el proceso FFmpeg completo, no la generación inicial. Reducción = 100 × (1 − salida/entrada); negativa significa que aumentó el tamaño.

![Ahorro por perfil](ahorro.svg)

| Escena | Perfil | Modo | Entrada (bytes) | Salida (bytes) | Reducción (%) | Tiempo (s) |
|---|---|---|---:|---:|---:|---:|
| diapositivas | Mínimo | CPU | 304472 | 138296 | 54.58 | 0.89 |
| diapositivas | Equilibrado | CPU | 304472 | 203910 | 33.03 | 0.99 |
| diapositivas | Detalle | CPU | 304472 | 251532 | 17.39 | 1.17 |
| diapositivas | Mínimo | Hibrido | 304472 | 138296 | 54.58 | 0.97 |
| diapositivas | Equilibrado | Hibrido | 304472 | 203910 | 33.03 | 1.18 |
| diapositivas | Detalle | Hibrido | 304472 | 251532 | 17.39 | 1.32 |
| pantalla | Mínimo | CPU | 5957952 | 1602386 | 73.11 | 1.64 |
| pantalla | Equilibrado | CPU | 5957952 | 4249821 | 28.67 | 1.89 |
| pantalla | Detalle | CPU | 5957952 | 7553430 | -26.78 | 2.33 |
| pantalla | Mínimo | Hibrido | 5957952 | 1602386 | 73.11 | 1.88 |
| pantalla | Equilibrado | Hibrido | 5957952 | 4249821 | 28.67 | 2.11 |
| pantalla | Detalle | Hibrido | 5957952 | 7553430 | -26.78 | 2.3 |

En la escena de pantalla, Detalle generó un archivo 26,78 % mayor que el MP4 de partida. El modo híbrido tardó más en cinco de las seis combinaciones; en la restante fue 0,03 s más rápido. Una sola ejecución no permite establecer una ventaja de rendimiento.

## Repetir

En PowerShell 5.1 o posterior, desde la raíz del proyecto:

```powershell
.\benchmark\medir.ps1
.\benchmark\medir.ps1 -Hybrid
```

El segundo comando requiere CUDA. Se puede indicar otro ejecutable con `-Ffmpeg` y otra carpeta para CSV y JSON con `-OutputDirectory`. Las salidas sobrescriben los resultados anteriores. El script genera los medios en una carpeta temporal y los elimina al terminar; CSV y JSON contienen tamaños en bytes y tiempos en segundos.