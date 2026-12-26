# Project X

Programa de etalonaje en directo para el DIT: varias cámaras, CDL sobre ACES, salidas SDI y LUT boxes, grabación y biblioteca de tomas. Nombre provisional.

**Estado:** versión de prueba (fase 1). La señal de cada cámara es una toma SDI (Blackmagic o AJA), un archivo de vídeo o una carta de prueba, y cada monitor sale por SDI o en una ventana, con su layout. Graba las tomas SDI en ProRes, reproduce, etalona, carga y exporta CDL, AMF, EDL, ALE y CSV, y se maneja también con Tangent y con Stream Deck. Las tarjetas, las cámaras por red, los routers y las mesas están probados solo con aparatos simulados. Aún no hay LUT boxes.

- `src/`: el programa (C++17, Dear ImGui, Direct3D 11 y Metal). `src/nucleo/`: piezas que vienen de Rotato
- `terceros/decklink-sdk/`: cabeceras del SDK de Blackmagic, con su licencia. El SDK de AJA (libajantv2, MIT) se descarga al compilar
- `recursos/color.pak`: IDT y ODT de ACES 1.3 y 2.0, generadas con OpenColorIO por `herramientas/color/hacer.py`
- `lector/`, junto al programa: ONNX Runtime y los modelos de PaddleOCR, para leer lo que la cámara escribe en la imagen. Se descargan al compilar
- `NOTICE`: condiciones que hay que aceptar para usarlo con cámaras Sony FX3, FX6 y BURANO, y licencias de lo que lleva dentro
- `CLAUDE.md`: contexto y decisiones. `docs/`: documento de diseño. `diseño/`: boceto de las pantallas

## Compilar

Windows (Visual Studio 2022 y CMake); sin `FFMPEG_DIR` compila igual, pero no lee vídeo:

    cmake -B build -A x64 -DFFMPEG_DIR=C:/ruta/ffmpeg-win64-lgpl-shared
    cmake --build build --config Release

Autoprueba: `ProjectX.exe --selftest carpeta [--video archivo.mov]`. Compara la GPU con OpenColorIO, prueba los nodos, la exportación, las salidas SDI con tarjetas simuladas y el autoguardado, y guarda una captura de cada pantalla.

El código de macOS está escrito, pero todavía no se ha compilado ni probado.
