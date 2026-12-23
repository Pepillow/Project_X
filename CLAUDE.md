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
- Las acciones de look van en el clic derecho del clip o del directo, no en botones: usar look en directo, copiar, pegar, «Reset color» (CDL y curvas a cero; deja IDT, LUT y ODT), cargar CDL o AMF, guardar en Looks, exportar. Simplificar siempre que se pueda.
- Modo de vista por cámara: con look, sin CDL (solo el paso a Rec 709 o el LUT) y limpio (la señal log). Solo cambia el monitor del DIT, nunca la LUT box.
- Color: dos juegos de mandos sobre el mismo CDL. «Lift Gamma Gain» es lo primero que sale (en Ajustes se puede cambiar a slope, offset y power); detrás, «Ajustes» (exposición, contraste con pivote en gris medio, temperatura, tinte, saturación).
- Nodos: CDL, curvas de hue (hue vs hue, sat y lum; lum vs sat; sat vs sat), curvas RGB y LUT 3D. Se añaden y se arrastran para ordenarlos, antes o después de la ODT. La IDT va siempre primera. IDT y ODT se eligen en desplegable (1.3 y 2.0).
- Un solo CDL por clip: todos los nodos CDL seguidos, antes de la primera curva o LUT, se unen en uno. Regla: `S = S·s`, `O = O·s + o`, `P = P·p`, `Sat = Sat·sat`, en el orden de los nodos. La imagen se calcula con ese CDL unido, así lo que se ve es lo que se exporta. Cada nodo muestra dónde viaja: CDL, AMF (curvas y LUT como CLF) o solo LUT (después de la ODT, o cualquier curva sin ACES).
- Conversión a CDL, exacta por canal. LGG: `slope = gain − lift`, `offset = lift`, `power = 1/gamma`. Los ajustes son `x·a + b` antes del LGG: `slope = a·(gain − lift)`, `offset = b·(gain − lift) + lift`. Se guardan los mandos además del CDL, para volver a abrirlos igual.
- Con el trigger activado, si la cámara graba durante el playback, se graba el clip y el programa vuelve a directo (ajuste).
- El pipeline de color (ACES 2.0, ACES 1.3 o sin ACES) pertenece al clip, no a la cámara ni al montaje. El puesto en directo tiene uno activo; al grabar, el clip se lo queda, y al cargarlo vuelve con él. Se cambia en un desplegable o pegando el look de otro clip, que trae pipeline, CDL y LUT. Al pasar entre ACEScct y log se conserva el CDL y se avisa de que no se verá igual.
- ACES con CDL en ACEScct por defecto (1.3 o 2.0, según el look); CDL en log como alternativa. OpenColorIO 2.5 o posterior.
- En la tarjeta la cadena se calcula exacta por píxel; a la caja se le manda cocinada en un LUT 3D.
- Rango: por defecto manda el programa, con la opción de que mande la caja. Se relee y se avisa si otra app lo cambia.
- La caja conserva su LUT si se cierra el programa o se reinicia el ordenador. Al arrancar no se manda nada hasta recuperar el look. Si la caja se apaga y vuelve, se le reenvía el look actual, o el último aprobado si hay modo privado.
- El look se guarda en la memoria fija al cerrar el programa o a mano, nunca por toma. En modo privado, nunca.
- Modo privado por cámara: el DIT ve sus pruebas en su monitor y la LUT box sigue con el look enviado, hasta que lo envía o las descarta.
- Grupos inteligentes: varios a la vez, cada uno con su árbol. Cada grupo tiene niveles ordenables (por defecto día, escena, plano, toma y cámara) y una condición opcional. El árbol y la tabla siguen ese orden.
- Exportar: uno o varios clips (Mayúsculas, Cmd/Ctrl, Cmd/Ctrl + A) o un grupo entero con clic derecho. Ventana con CDL (.cdl, .cc, .ccc), AMF con sus CLF, imagen de referencia (fotograma aleatorio, primero o central), LUT 3D, EDL para ColorTrace, ALE e informe. El EDL lleva los CDL dentro (ASC_SOP y ASC_SAT como comentarios, con el rollo, el timecode y `FROM CLIP NAME`), por defecto uno por cámara y rollo; en DaVinci se carga con «ColorTrace from CDL», que según su manual admite EDL, CCC y CDL, no ALE. Sin probar con DaVinci. Si DaVinci pide después un CCC, se cancela, porque los valores van en el EDL. El ALE es sobre todo para Avid. El CSV de metadatos es para DaVinci (File → Import Metadata To → Media Pool): una fila por clip con el nombre de archivo y el timecode de entrada y salida para emparejar, y escena, plano, toma, día, localización, look, LUT u ODT, filtros, comentario, bandera y etiqueta; EI y lente solo si se pide «Todo». Muestras reales en el zip privado (`muestras/`, con nombres y proyectos: no subirlas). **La referencia es el CSV de 89 clips**, que él ya usa para llevar metadatos a DaVinci: 150 columnas, UTF-8, separadas por punto y coma, valores entre comillas, TC con punto en los fotogramas y salida exclusiva. Columnas útiles: `Name` (sin extensión), `Reel/Tape`, `TC Start`, `TC End`, `Scene`, `Shot`, `Take`, `Camera`, `Flag/Circled`, `Rating`, `Comment`, `Label`, `Int/Ext`, `Day/Night`, `Location`, `Crew Unit`, `Shooting Day`, `EI/ISO (clip)`, `WB (clip)`, `Lens Model`, `Lens Filter`, `ND Filter`, `Look Info`, `LUT Nodes`, `ACES Output Transform`, `CDL Nodes`, `SAT Nodes`. Se le añade `Clip Color` con el color de la etiqueta, nombre tomado del CSV exportado de DaVinci (UTF-16, comas; otros nombres: `File Name`, `Reel Name`, `Start TC`, `End TC`, `LUT Used`). Probar pronto en DaVinci que `Clip Color` entra dentro de ese formato. El look entra como metadato personalizado.
- Al importar en DaVinci usa estas opciones: emparejar por nombre, por timecode y por Reel Name, e «Import additional metadata fields as custom metadata». Se puede exportar también solo las columnas de la vista elegida.
- CSV, si DaVinci ya tiene el dato: «Sobrescribir» (la opción por defecto de DaVinci, que respeta lo que llega vacío) o «Solo rellenar vacíos». DaVinci no tiene esta segunda: se le pide el CSV actual de DaVinci y el programa deja fuera los campos que allí ya están puestos. El nombre de los archivos se monta con campos que se añaden y se ordenan (clip, día, escena, plano, toma, cámara, look, LUT u ODT, pipeline, EI, lente, filtros, timecode, fecha, proyecto, texto libre) y un separador; los repetidos se numeran. El nombre del clip va siempre dentro del CDL y del AMF.
- Los CDL y AMF solo se crean al exportar. Los looks viven en el archivo del proyecto; para pasarlo a otra persona se copia la carpeta, con clips o sin ellos.
- «AMF · DaVinci workflow» es una casilla de la ventana de Exportar. Copia cada .amf y sus .clf junto a su original de cámara, siempre con el nombre del clip, y dice cuántos originales ha encontrado y cuáles faltan. Siempre a mano: el programa no puede saber con seguridad si una tarjeta ya está descargada. En DaVinci: «Automatically Link AMF → All Clips». Método ya resuelto en https://github.com/Pepillow/AMF_RESOLVE (`src/AMF_Manager.py`).
- «Quitar N AMF de los originales»: clic derecho en un clip, una selección o un grupo (un día entero). Solo sale si hay AMF copiados y borra solo los .amf y .clf que copió el programa.
- Ajustes › DaVinci tiene tres cosas: carpeta de originales, subcarpeta (como `01_OCF`) y qué AMF copiar si hay SDR y HDR. Si el nombre se puso a mano y está incompleto (sin metadatos por SDI), se busca el único original que empiece así y se corrige el nombre dentro del AMF, sin ajuste; si hay más de uno, se avisa.
- La API de scripting de DaVinci no parece permitir asignar ni consultar AMF. Crear un timeline por rollo con ella es una idea para más adelante.
- Los AMF que exporta DaVinci se llaman Proyecto_Timeline_Clip_N: usar siempre el `clipName` de dentro, no el nombre del archivo.
- Varias salidas por look (SDR y HDR), cada una con su ODT. Cada nodo dice en qué salidas va: «Las dos» (por defecto), «Solo SDR» o «Solo HDR», y puede ir antes o después de la ODT. Así cada salida puede llevar su propio LUT 3D. La lista enseña la salida elegida y marca los nodos que son solo de ella. El orden de los nodos comunes es el mismo en todas; un nodo común queda antes de todas las ODT o detrás de todas. Un LUT antes de la ODT trabaja en ACEScct y viaja en el AMF como CLF; detrás, recibe la imagen ya convertida y solo va al vivo y al LUT exportado. El mismo CDL vale para las dos; si una salida lleva además un CDL propio, se une al común y sale un segundo CDL, solo para esa salida. Sale un AMF por salida. Cada LUT box y cada monitor (cada uno en su salida SDI de la tarjeta) elige cuál recibe; para tener SDR y HDR a la vez de una cámara hacen falta dos cajas o dos canales.
- El proyecto no tiene pipeline, ODT ni FPS. El pipeline va en el look; el formato y los FPS, en la entrada de cada cámara (Montaje); el códec, en Ajustes › Grabación.
- Proyectos (`diseño/Proyectos.dc.html`): carpeta raíz y una carpeta por proyecto con todo dentro (proyecto, Clips por día, Capturas, Looks y LUT, Importar, Exportar, Copias), con rutas relativas para poder copiarla entera.
- «Cargar CDL, ALE, EDL o AMF…» está también en el clic derecho de un clip, una selección o un grupo: se reparte solo entre esos clips. Abre el buscador de archivos del sistema. Si todo cuadra, se aplica y sale un aviso; solo si hay dudas se abre una ventana pequeña con esos clips.
- Un solo catálogo de campos para las columnas, los grupos inteligentes (niveles y condición) y el nombre de los archivos. Solo campos que ya existen en DaVinci o en los programas habituales de set; no se pueden inventar campos propios.
- Tabla de clips: todas las columnas, también el thumbnail, se pueden quitar, añadir y ordenar arrastrando la cabecera. El botón «Columnas» abre el modo de edición: «×» en cada una y «+ Columna» con el resto del catálogo. La selección y el orden se guardan como vistas con nombre (de fábrica: Rodaje, Cámara y Color), que valen para todos los proyectos. La bandera se pone con un clic; la etiqueta abre la lista de colores; con varios clips elegidos, se aplica a todos.
- LUT y ODT van en columnas separadas. LUT es el nodo LUT 3D o CLF del look y, si no hay, el look que lleva cargado la cámara (por ejemplo `Default.ALF4`), con una línea que dice de dónde sale.
- Etiquetas (Ajustes › Etiquetas, por proyecto): siete colores con nombre editable y, al lado, el color que se escribe en la columna `Clip Color` del CSV de DaVinci (muestra real: `Orange`).
- Clip corto (Ajustes › Grabación): si el trigger dura menos de X segundos, el clip se guarda igual y no sube la toma. Por proyecto se elige qué es: «Clip falso» o «Claqueta de una serie». Cada uno tiene su regla para escena y plano y para la toma: «-», vacío o como estaban (de fábrica, el falso pone «-» y la claqueta lo deja como está). Las mismas reglas valen al marcarlos a mano con clic derecho. Medir el tiempo real del trigger, no el timecode: a 75 fps el clip dura en TC el triple. Con dos cámaras, la toma sube si alguna ha grabado un clip bueno. Al desmarcar recupera los datos y no renumera las demás.
- La toma puede ser texto (en publicidad, `SRS` para una serie, `PLATE`, `VFX`): entonces no sube sola.
- Ejemplo real de publicidad (89 clips): casi todo son series con una claqueta corta al principio o al final. De los 12 clips de menos de 3 s, 9 eran claquetas y ninguno falso; el único falso duró 18,5 s. En ficción puede ser al revés, por eso es configurable.
- Importar CDL en lote (Proyectos, se abre pulsando el nombre del rodaje): carpeta vigilada, «Importar» o la que se elija. Lee .cdl, .cc, .ccc, .ale, .edl y .amf. Empareja por nombre de clip (los de ALEXA 35 en DaVinci son largos, tipo `A_0011C011_260706_160525_a1CNY`; comparar también cámara, rollo y número). Si no, por timecode, pero solo dentro de la misma cámara y el mismo rollo: con las cámaras sincronizadas dos clips comparten timecode. Con más de un candidato, no se aplica y queda por revisar. Lee ALE y EDL directamente, sin pasar antes a CDL. Una vez aplicado, el archivo pasa a Importar/Hechos (o se borra, o se queda): el programa ya no lo necesita. Se aplica solo; queda por revisar lo retocado a mano, lo que llega con dos CDL distintos y lo que no tiene clip. Siempre se puede deshacer. El CDL no dice su espacio: usar el del clip salvo que se indique; el AMF sí lo dice.
- La lectura de ALE y EDL de DaVinci ya está resuelta y probada en el repo privado CDL-EXTRACT (`cdl_core.py`): el EDL lleva 6 decimales y el ALE 4.
- Las LUT boxes solo aparecen en Montaje. En la pantalla principal, solo un aviso si una falla.
- Mesas de color: Tangent manda incrementos de los parámetros que define la aplicación, así que el LGG y su conversión a CDL son cosa del programa. Blackmagic Micro Color Panel: sin soporte oficial para terceros, pero hay protocolo USB y Bluetooth documentado por la comunidad (github.com/Bipedal/BMD-MicroColorPanel-Tools, CC0; probado por su autor solo en Windows). Mini Panel y Micro Panel antigua: sin documentación conocida.
- Precisión medida en la carta LogC4, error medio sobre 1023: 33 puntos, 2 a 4; 26 puntos, 3 a 5; 17 puntos, 6 a 11. Pendiente: probar el LUT 1D de entrada de la BoxIO para mejorar los 17.

## Relación con Rotato
https://github.com/Pepillow/Rotato, C++17, Dear ImGui, CMake, D3D11 y Metal. Reutilizable: `Compositor*`, `Shaders*`, `VideoIO`, `DeckLinkIO`, `AjaIO`, `FileInput` y decodificadores, `Scopes`, `FalseColor`, `Levels`, `Lut`, `Platform*`, y sus workflows de GitHub Actions. `App.cpp` (7.000 líneas) mezcla interfaz y lógica: no copiarlo, sacar de ahí solo lo necesario. Lo que se arregle en piezas comunes debe llegar a los dos programas; falta decidir cómo se comparten.

## Cambiar el boceto
- Es un artefacto de tipo Design: archivos `project/Main`, `Puestos` (Montaje), `Proyectos` y `Ajustes` `.dc.html`, y `canvas.json`. Leer la versión viva antes de editar, porque él también lo toca; publicar solo los archivos cambiados y copiarlos a `diseño/`.
- Con cada decisión nueva: actualizar el boceto, el documento de diseño y este archivo.
- Decirle «actualizado», no «publicado».

## Por decidir
- Cómo se comparte el código común con Rotato.
- Dónde vive el código de las LUT boxes: aquí, en público, enseñaría los protocolos.
- Si tiene o puede pedir prestado un panel de Blackmagic.

## Por dónde empezar (fase 1)
1. Ventana con la interfaz del boceto y datos de prueba, sin tarjeta.
2. Cadena de color LogC4 → ACEScct → CDL → salida, en GPU, comparada con OpenColorIO.
3. Entradas y salidas SDI con el núcleo de Rotato, una transformación por salida.
4. LUT boxes, cuando lleguen los registros de las pruebas reales.

## Herramientas
- `herramientas/cartas/hacer.py`: genera las cartas TIFF y las tablas ACES (pip: opencolorio numpy tifffile pillow). Ejecutar desde su carpeta, con `out/` creada.

## GitHub Actions
Compilar a mano (`workflow_dispatch`) o al terminar un bloque de trabajo, no en cada cambio pequeño.
