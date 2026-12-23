# Project X

Programa de etalonaje en directo para el DIT: varias cámaras, CDL sobre ACES, salidas SDI y LUT boxes, grabación y biblioteca de tomas. Nombre provisional.

**Estado:** primera versión de prueba (fase 1). La interfaz funciona con datos inventados y la cadena de color es real. La señal de cada cámara es una carta de prueba o un archivo de vídeo. Aún no hay SDI, grabación real, LUT boxes ni mesas de color.

- `src/`: el programa (C++17, Dear ImGui, Direct3D 11 y Metal). `src/nucleo/`: piezas que vienen de Rotato
- `recursos/color.pak`: IDT y ODT de ACES 1.3 y 2.0, generadas con OpenColorIO por `herramientas/color/hacer.py`
- `CLAUDE.md`: contexto y decisiones. `docs/`: documento de diseño. `diseño/`: boceto de las pantallas

## Compilar

Windows (Visual Studio 2022 y CMake); sin `FFMPEG_DIR` compila igual, pero no lee vídeo:

    cmake -B build -A x64 -DFFMPEG_DIR=C:/ruta/ffmpeg-win64-lgpl-shared
    cmake --build build --config Release

Autoprueba: `ProjectX.exe --selftest carpeta [--video archivo.mov]`. Compara la GPU con OpenColorIO, prueba los nodos y la exportación, y guarda una captura de cada pantalla.

El código de macOS está escrito, pero todavía no se ha compilado ni probado.
