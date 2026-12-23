# Project X: contexto para trabajar

Programa de etalonaje en directo en set, separado de Rotato. Lo usa un DIT de cine y publicidad.

**Este repositorio es público.** No subir nunca los protocolos de BoxIO, IS-mini o COLR, manuales de terceros ni el programa de prueba de LUT boxes. Eso está en el zip «Project X privado», que se adjunta en la conversación. Si no está adjunto, pedirlo antes de tocar LUT boxes. Al descomprimirlo, hacerlo fuera del repositorio.

## Cómo trabajar con él
- Siempre en español, claro y breve. Preguntas en texto normal.
- «debate», «divaga», «solo pregunto», «no compiles», «no hagas cambios»: solo hablar.
- Medir, no suponer. Si algo no está probado con aparatos reales, decirlo.
- Interfaz limpia, pocos botones, etiqueta gris pequeña sobre cada control y explicaciones en tooltips.
- Nunca enseñar una imagen congelada cuando se pierde la señal.
- Los LUT de fabricante no se tocan.
- Compilaciones de prueba: Windows y Mac Intel.
- No nombrar programas de la competencia en la interfaz, el código, los commits ni los textos del repositorio.

## Equipo
Mac Studio, un Mac Intel para pruebas y un PC (Ryzen 9 7950X3D, RTX 3070). AJA KONA 5, DeckLink Duo 2, Tangent Ripple, Stream Deck. Cámara habitual: ARRI Alexa 35 (LogC4, AWG4). LUT boxes solo en préstamo.

## Fuentes de verdad
- `docs/diseño.md` es una copia del 23/12/2026. El original vivo: https://claude.ai/artifact/J7SmE7mAYNMEmcJguu1By7
- Boceto de pantalla (copia en `diseño/`): https://claude.ai/artifact/UM9W1bQsvsTG1GLJkjbK7d

## Decisiones tomadas
- Montaje habitual: dos cámaras. La señal con look sale de la LUT box, entra en un router (AJA Kumo o Videohub) y desde ahí se reparte a monitores y video assist. El programa no configura ese reparto. La LUT box es el camino principal; la tarjeta captura la entrada de cámara.
- Montaje por cámara (`diseño/Puestos.dc.html`): por qué SDI entra, elegido viendo la imagen de cada toma; modelo, curva y EI puestos a mano, porque la señal muchas veces no trae metadatos (si los trae, solo confirman o avisan de que no cuadran); y LUT box con IP y rango. En ACES, la IDT sale sola del modelo y la curva.
- Una entrada por cámara, pero las salidas a los monitores del DIT van aparte: una o varias, cada una con un layout (por defecto una con A | B). El hueco de cada cámara enseña su directo, su playback o sus pruebas en privado.
- Playback: doble clic en la miniatura del clip, nunca con un clic, porque el DIT edita metadatos mientras mira el directo. Un clic selecciona; doble clic en un campo lo edita. Si el clip se grabó con el trigger junto al de la otra cámara, salen los dos en sync por timecode, cada uno en el hueco de su cámara. Si solo hay uno, la otra cámara sigue en directo.
- En playback se carga el pipeline del clip para modificar su look y dar continuidad a la secuencia. No toca el directo ni la LUT box. Los cambios hay que guardarlos en el clip; al salir sin guardar conserva el look que tenía, con un aviso que permite recuperarlos.
- Las acciones de look van en el clic derecho del clip o del directo, no en botones: usar look en directo, copiar, pegar, volver al look del rodaje, guardar en Looks, exportar. Simplificar siempre que se pueda.
- Modo de vista por cámara: con look, sin CDL (solo el paso a Rec 709 o el LUT) y limpio (la señal log). Solo cambia el monitor del DIT, nunca la LUT box.
- Color: dos juegos de mandos sobre el mismo CDL. «Ajustes» (exposición, contraste con pivote en gris medio, temperatura, tinte, saturación) y «Lift Gamma Gain». Se pueden añadir nodos (CDL, curvas, LUT 3D).
- Conversión a CDL, exacta por canal. LGG: `slope = gain − lift`, `offset = lift`, `power = 1/gamma`. Los ajustes son `x·a + b` antes del LGG: `slope = a·(gain − lift)`, `offset = b·(gain − lift) + lift`. Se guardan los mandos además del CDL, para volver a abrirlos igual. Dos nodos CDL no siempre caben en uno (power y saturación por medio): se exporta uno por nodo.
- Con el trigger activado, si la cámara graba durante el playback, se graba el clip y el programa vuelve a directo (ajuste).
- El pipeline de color (ACES CDL, ACES avanzado, CDL + LUT, CDL avanzado, libre) pertenece al clip, no a la cámara ni al montaje. El puesto en directo tiene uno activo; al grabar, el clip se lo queda, y al cargarlo vuelve con él. Se cambia en un desplegable o pegando el look de otro clip, que trae pipeline, CDL y LUT. Al pasar entre ACEScct y log se conserva el CDL y se avisa de que no se verá igual.
- ACES con CDL en ACEScct por defecto (1.3 o 2.0 por proyecto); CDL en log como alternativa. OpenColorIO 2.5 o posterior.
- En la tarjeta la cadena se calcula exacta por píxel; a la caja se le manda cocinada en un LUT 3D.
- Rango: por defecto manda el programa, con la opción de que mande la caja. Se relee y se avisa si otra app lo cambia.
- La caja conserva su LUT si se cierra el programa o se reinicia el ordenador. Al arrancar no se manda nada hasta recuperar el look. Si la caja se apaga y vuelve, se le reenvía el look actual, o el último aprobado si hay modo privado.
- El look se guarda en la memoria fija al cerrar el programa o a mano, nunca por toma. En modo privado, nunca.
- Modo privado por cámara: el DIT ve sus pruebas en su monitor y la LUT box sigue con el look enviado, hasta que lo envía o las descarta.
- Mesas de color: Tangent manda incrementos de los parámetros que define la aplicación, así que el LGG y su conversión a CDL son cosa del programa. Blackmagic Micro Color Panel: sin soporte oficial para terceros, pero hay protocolo USB y Bluetooth documentado por la comunidad (github.com/Bipedal/BMD-MicroColorPanel-Tools, CC0; probado por su autor solo en Windows). Mini Panel y Micro Panel antigua: sin documentación conocida.
- Precisión medida en la carta LogC4, error medio sobre 1023: 33 puntos, 2 a 4; 26 puntos, 3 a 5; 17 puntos, 6 a 11. Pendiente: probar el LUT 1D de entrada de la BoxIO para mejorar los 17.

## Relación con Rotato
https://github.com/Pepillow/Rotato, C++17, Dear ImGui, CMake, D3D11 y Metal. Reutilizable: `Compositor*`, `Shaders*`, `VideoIO`, `DeckLinkIO`, `AjaIO`, `FileInput` y decodificadores, `Scopes`, `FalseColor`, `Levels`, `Lut`, `Platform*`, y sus workflows de GitHub Actions. `App.cpp` (7.000 líneas) mezcla interfaz y lógica: no copiarlo, sacar de ahí solo lo necesario. Lo que se arregle en piezas comunes debe llegar a los dos programas; falta decidir cómo se comparten.

## Por dónde empezar (fase 1)
1. Ventana con la interfaz del boceto y datos de prueba, sin tarjeta.
2. Cadena de color LogC4 → ACEScct → CDL → salida, en GPU, comparada con OpenColorIO.
3. Entradas y salidas SDI con el núcleo de Rotato, una transformación por salida.
4. LUT boxes, cuando lleguen los registros de las pruebas reales.

## Herramientas
- `herramientas/cartas/hacer.py`: genera las cartas TIFF y las tablas ACES (pip: opencolorio numpy tifffile pillow). Ejecutar desde su carpeta, con `out/` creada.

## GitHub Actions
Compilar a mano (`workflow_dispatch`) o al terminar un bloque de trabajo, no en cada cambio pequeño.
