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
- Compilaciones de prueba: de momento solo Windows; el código se escribe siempre para Windows y macOS. Más adelante, también Mac Intel.
- No nombrar programas de la competencia en la interfaz, el código, los commits ni los textos del repositorio.

## Equipo
Mac Studio, un Mac Intel para pruebas y un PC (Ryzen 9 7950X3D, RTX 3070). AJA KONA 5, DeckLink Duo 2, Tangent Ripple, Stream Deck. Cámara habitual: ARRI Alexa 35 (LogC4, AWG4). LUT boxes solo en préstamo.

## Fuentes de verdad
- `docs/diseño.md` es una copia del 23/12/2026. El original vivo: https://claude.ai/artifact/J7SmE7mAYNMEmcJguu1By7
- Boceto de pantalla (copia en `diseño/`): https://claude.ai/artifact/UM9W1bQsvsTG1GLJkjbK7d

## Decisiones tomadas
- Montaje habitual: dos cámaras. La señal con look sale de la LUT box, entra en un router (AJA Kumo o Videohub) y desde ahí se reparte a monitores y video assist. El programa no configura ese reparto. La LUT box es el camino principal; la tarjeta captura la entrada de cámara.
- Pantalla principal (`diseño/Main.dc.html`, aprobada por Edu el 23/12/2026): biblioteca arriba, a lo ancho; debajo, entradas, layouts con sus capas y salidas; a la izquierda, grupos o looks y la claqueta del próximo clip; a la derecha, el color. Nada abajo: los menús van arriba (Archivo, Edición, Ver, Herramientas, Ajustes). La raya entre la biblioteca y los layouts se arrastra. En pantallas estrechas, capas y salidas comparten columna.
- Barras de desplazamiento discretas, casi del color del fondo, nunca blancas.
- Entradas: hasta ocho cámaras (A a H), cada una por una toma SDI, un archivo o la carta. Todo lo de una cámara se configura en su «•••»: por qué toma entra (viendo la imagen), modelo, curva y EI a mano, porque la señal muchas veces no trae metadatos (si los trae, solo confirman o avisan de que no cuadran), rango y LUT box con IP. Con esto la pantalla Montaje (`diseño/Puestos.dc.html`) no existe en el programa: propuesta de Claude, pendiente de que Edu la confirme. En ACES, la IDT sale sola del modelo y la curva.
- La LUT box recibe siempre el log de la cámara, así que no se elige si «recibe SDR o HDR». Solo si el look tiene las dos salidas se elige qué LUT se le manda.
- Salidas: una o varias, cada una por una toma SDI de la tarjeta o en una ventana, con su layout, su formato (automático: el de la primera cámara con señal) y su color, SDR o HDR. El hueco de cada cámara enseña su directo, su playback o sus pruebas en privado.
- Layouts, traídos de Rotato: capas de imagen o scope de cualquier cámara, con mover, cambiar de tamaño, girar, imantar, recortar, dividir un multiview, False Color con leyenda, marcadores y cuentagotas (Alt), ver solo una capa (doble clic), copiar y pegar, plantillas y rejillas. Cada capa elige qué enseña: con look, sin CDL o limpia.
- Reescalado por capa, igual que en Rotato: automático (no toca nada a 1:1 y añade nitidez según cuánto se amplía o se reduce), presets y ajuste a mano de filtro, nitidez y anti-ringing.
- Playback: doble clic en la miniatura del clip, nunca con un clic, porque el DIT edita metadatos mientras mira el directo. Un clic selecciona; doble clic en un campo lo edita. Si el clip se grabó con el trigger junto al de la otra cámara, salen los dos en sync por timecode, cada uno en el hueco de su cámara. Si solo hay uno, la otra cámara sigue en directo.
- En playback se carga el pipeline del clip para modificar su look y dar continuidad a la secuencia. No toca el directo ni la LUT box. Los cambios hay que guardarlos en el clip; al salir sin guardar conserva el look que tenía, con un aviso que permite recuperarlos.
- Las acciones de look van en el clic derecho del clip o del directo, no en botones: usar look en directo, copiar, pegar, «Reset color» (CDL y curvas a cero; deja IDT, LUT y ODT), cargar CDL o AMF, guardar en Looks, exportar. Simplificar siempre que se pueda.
- Modo de vista por cámara: con look, sin CDL (solo el paso a Rec 709 o el LUT) y limpio (la señal log). Solo cambia el monitor del DIT, nunca la LUT box.
- Color: dos juegos de mandos sobre el mismo CDL, los dos a la vista: arriba las ruedas de lift, gamma y gain (en Ajustes se podrá cambiar a slope, offset y power) y debajo los ajustes (exposición, contraste con pivote en gris medio, temperatura, tinte, saturación). Todo lo que se puede modificar lleva al lado su flecha ↺ para restablecerlo: cada rueda, cada ajuste, cada curva y cada nodo.
- El nodo LUT tiene «Buscar LUT…», que abre el buscador de archivos, y la lista de los ya cargados. También se puede arrastrar un .cube a la ventana.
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
- Modo privado por cámara: un botón en Color, debajo de «Directo». El DIT ve sus pruebas en su monitor y la LUT box sigue con el look enviado. Al volver a pulsarlo se desactiva y se envía lo cambiado; «Descartar» vuelve a lo enviado.
- Grupos inteligentes: varios a la vez, cada uno con su árbol. Cada grupo tiene niveles ordenables (por defecto día, escena, plano, toma y cámara) y una condición opcional. El árbol y la tabla siguen ese orden.
- Exportar: uno o varios clips (Mayúsculas, Cmd/Ctrl, Cmd/Ctrl + A) o un grupo entero con clic derecho. Ventana con CDL (.cdl, .cc, .ccc), AMF con sus CLF, imagen de referencia (fotograma aleatorio, primero o central), LUT 3D, EDL para ColorTrace, ALE e informe. El EDL lleva los CDL dentro (ASC_SOP y ASC_SAT como comentarios, con el rollo, el timecode y `FROM CLIP NAME`), por defecto uno por cámara y rollo; en DaVinci se carga con «ColorTrace from CDL», que según su manual admite EDL, CCC y CDL, no ALE. **Probado con DaVinci el 23/12/2026.** Si DaVinci pide después un CCC, se cancela, porque los valores van en el EDL. El ALE es sobre todo para Avid. El CSV de metadatos es para DaVinci (File → Import Metadata To → Media Pool): una fila por clip con el nombre de archivo y el timecode de entrada y salida para emparejar, y escena, plano, toma, día, localización, look, LUT u ODT, filtros, comentario, bandera y etiqueta; EI y lente solo si se pide «Todo». Muestras reales en el zip privado (`muestras/`, con nombres y proyectos: no subirlas). **El CSV va en el formato propio de DaVinci, probado con él el 23/12/2026**: UTF-16 con BOM, comas, CRLF, `File Name` con extensión, `Reel Name` con el nombre entero del clip, `Start TC` y `End TC` con dos puntos y salida exclusiva, `Clip Color`, `Shot`, `Scene`, `Take`, `Day / Night`, `Location`, `Unit Name` y `Comments`. Las columnas que DaVinci no conoce entran como metadatos personalizados. El primer intento, con las columnas del CSV de 89 clips (150 columnas, punto y coma, `Name`, `TC Start`), no emparejó ningún clip («No matching media pool entries were found»): ese archivo sirve solo para saber qué campos usa él en rodaje. El look entra como metadato personalizado.
- Al importar en DaVinci usa estas opciones: emparejar por nombre, por timecode y por Reel Name, e «Import additional metadata fields as custom metadata». Se puede exportar también solo las columnas de la vista elegida.
- CSV, si DaVinci ya tiene el dato: «Sobrescribir» (la opción por defecto de DaVinci, que respeta lo que llega vacío) o «Solo rellenar vacíos». DaVinci no tiene esta segunda: se le pide el CSV actual de DaVinci y el programa deja fuera los campos que allí ya están puestos. El nombre de los archivos se monta con campos que se añaden y se ordenan (clip, día, escena, plano, toma, cámara, look, LUT u ODT, pipeline, EI, lente, filtros, timecode, fecha, proyecto, texto libre) y un separador; los repetidos se numeran. El nombre del clip va siempre dentro del CDL y del AMF.
- Los CDL y AMF solo se crean al exportar. Los looks viven en el archivo del proyecto; para pasarlo a otra persona se copia la carpeta, con clips o sin ellos.
- «AMF · DaVinci workflow» es una casilla de la ventana de Exportar. Copia cada .amf y sus .clf junto a su original de cámara, siempre con el nombre del clip, y dice cuántos originales ha encontrado y cuáles faltan. Siempre a mano: el programa no puede saber con seguridad si una tarjeta ya está descargada. En DaVinci: «Automatically Link AMF → All Clips». Método ya resuelto en https://github.com/Pepillow/AMF_RESOLVE (`src/AMF_Manager.py`).
- «Quitar N AMF de los originales»: clic derecho en un clip, una selección o un grupo (un día entero). Solo sale si hay AMF copiados y borra solo los .amf y .clf que copió el programa.
- Ajustes › DaVinci tiene tres cosas: carpeta de originales, subcarpeta (como `01_OCF`) y qué AMF copiar si hay SDR y HDR. Si el nombre se puso a mano y está incompleto (sin metadatos por SDI), se busca el único original que empiece así y se corrige el nombre dentro del AMF, sin ajuste; si hay más de uno, se avisa.
- La API de scripting de DaVinci no parece permitir asignar ni consultar AMF. Crear un timeline por rollo con ella es una idea para más adelante.
- Los AMF que exporta DaVinci se llaman Proyecto_Timeline_Clip_N: usar siempre el `clipName` de dentro, no el nombre del archivo.
- Varias salidas por look (SDR y HDR), cada una con su ODT. Cada nodo dice en qué salidas va: «Las dos» (por defecto), «Solo SDR» o «Solo HDR», y puede ir antes o después de la ODT. Así cada salida puede llevar su propio LUT 3D. La lista enseña la salida elegida y marca los nodos que son solo de ella. El orden de los nodos comunes es el mismo en todas; un nodo común queda antes de todas las ODT o detrás de todas. Un LUT antes de la ODT trabaja en ACEScct y viaja en el AMF como CLF; detrás, recibe la imagen ya convertida y solo va al vivo y al LUT exportado. El mismo CDL vale para las dos; si una salida lleva además un CDL propio, se une al común y sale un segundo CDL, solo para esa salida. Sale un AMF por salida. Cada LUT box y cada monitor (cada uno en su salida SDI de la tarjeta) elige cuál recibe; para tener SDR y HDR a la vez de una cámara hacen falta dos cajas o dos canales.
- El proyecto no tiene pipeline, ODT ni FPS. El pipeline va en el look; el formato y los FPS, en la entrada de cada cámara; el códec, en Ajustes › Grabación.
- Proyectos (`diseño/Proyectos.dc.html`): carpeta raíz y una carpeta por proyecto con todo dentro (proyecto, Clips por día, Capturas, Looks y LUT, Importar, Exportar, Copias), con rutas relativas para poder copiarla entera.
- Ficha del rodaje (en Proyectos): título, productora, unidad, temporada, episodio, equipo y logo para los informes. Se rellena una vez y cada clip nuevo la hereda. En el equipo se añaden solo los puestos que se usan, siempre campos que existen en DaVinci. Cambiarla no toca los clips ya grabados; «Completar los clips ya grabados» rellena solo lo vacío. De momento se guarda en `rodaje.txt`, en la carpeta de ajustes, hasta que se guarde el proyecto.
- Campos de DaVinci: el CSV completo tiene más de 200 columnas y la mayoría no hacen falta. Muchos los pone la cámara (códec, resolución, FPS, obturador, ISO, blanco, lente, número de serie): DaVinci los lee del original, así que no se escriben en el CSV. Nombres exactos que usamos además de los ya apuntados: `Flags` (`Red`), `Rating`, `Shoot Day`, `Environment` (INT/EXT, aparte de `Day / Night`), `Series #`, `Episode #`, `Production Name`, `Production Company`, `Producer`, `Director`, `Assistant Director`, `DOP`, `Camera Operator`, `Focus Puller`, `Camera Assistant`, `Key Grip`, `Digital Technician`, `Data Wrangler`, `Sound Mixer`, `Script Supervisor` y `Colorist`. Importar estos nuevos en DaVinci está sin probar.
- «Cargar CDL, ALE, EDL o AMF…» está también en el clic derecho de un clip, una selección o un grupo: se reparte solo entre esos clips. Abre el buscador de archivos del sistema. Si todo cuadra, se aplica y sale un aviso; solo si hay dudas se abre una ventana pequeña con esos clips.
- Un solo catálogo de campos para las columnas, los grupos inteligentes (niveles y condición) y el nombre de los archivos. Solo campos que ya existen en DaVinci o en los programas habituales de set; no se pueden inventar campos propios.
- Tabla de clips: todas las columnas, también el thumbnail, se pueden quitar, añadir y ordenar arrastrando la cabecera. El ancho se cambia arrastrando el borde. Un clic en la cabecera ordena de mayor a menor; otro, de menor a mayor. «Columnas» abre la lista de todo el catálogo por orden alfabético, con un buscador que va acotando. La selección y el orden se guardan como vistas con nombre (de fábrica: Rodaje, Cámara y Color), que valen para todos los proyectos. La bandera se pone con un clic, la valoración son estrellas de 1 a 5 y la etiqueta abre la lista de colores; con varios clips elegidos, se aplica a todos.
- LUT y ODT van en columnas separadas. LUT es el nodo LUT 3D o CLF del look y, si no hay, el look que lleva cargado la cámara (por ejemplo `Default.ALF4`), con una línea que dice de dónde sale.
- Etiquetas (Ajustes › Etiquetas, por proyecto): siete, con nombre editable. Se elige directamente el color, y ese mismo es el que se escribe en la columna `Clip Color` del CSV de DaVinci, sin desplegable de nombres. Son los 16 colores de DaVinci y además `Red`, que no sale en su menú pero Edu lo ha visto cargar: **pendiente de que lo compruebe** con el CSV de prueba que se le envió.
- Clip corto (Ajustes › Grabación): si el trigger dura menos de X segundos, el clip se guarda igual y no sube la toma. Por proyecto se elige qué es: «Clip falso» o «Claqueta de una serie». Cada uno tiene su regla para escena y plano y para la toma: «-», vacío o como estaban (de fábrica, el falso pone «-» y la claqueta lo deja como está). Las mismas reglas valen al marcarlos a mano con clic derecho. Medir el tiempo real del trigger, no el timecode: a 75 fps el clip dura en TC el triple. Con dos cámaras, la toma sube si alguna ha grabado un clip bueno. Al desmarcar recupera los datos y no renumera las demás.
- La toma puede ser texto (en publicidad, `SRS` para una serie, `PLATE`, `VFX`): entonces no sube sola.
- Ejemplo real de publicidad (89 clips): casi todo son series con una claqueta corta al principio o al final. De los 12 clips de menos de 3 s, 9 eran claquetas y ninguno falso; el único falso duró 18,5 s. En ficción puede ser al revés, por eso es configurable.
- Importar CDL en lote (Proyectos, se abre pulsando el nombre del rodaje): carpeta vigilada, «Importar» o la que se elija. Lee .cdl, .cc, .ccc, .ale, .edl y .amf. Empareja por nombre de clip (los de ALEXA 35 en DaVinci son largos, tipo `A_0011C011_260706_160525_a1CNY`; comparar también cámara, rollo y número). Si no, por timecode, pero solo dentro de la misma cámara y el mismo rollo: con las cámaras sincronizadas dos clips comparten timecode. Con más de un candidato, no se aplica y queda por revisar. Lee ALE y EDL directamente, sin pasar antes a CDL. Una vez aplicado, el archivo pasa a Importar/Hechos (o se borra, o se queda): el programa ya no lo necesita. Se aplica solo; queda por revisar lo retocado a mano, lo que llega con dos CDL distintos y lo que no tiene clip. Siempre se puede deshacer. El CDL no dice su espacio: usar el del clip salvo que se indique; el AMF sí lo dice.
- La lectura de ALE y EDL de DaVinci ya está resuelta y probada en el repo privado CDL-EXTRACT (`cdl_core.py`): el EDL lleva 6 decimales y el ALE 4.
- Las LUT boxes solo aparecen en el «•••» de cada cámara. En la pantalla principal, solo un aviso si una falla.
- Mesas de color: Tangent manda incrementos de los parámetros que define la aplicación, así que el LGG y su conversión a CDL son cosa del programa. Blackmagic Micro Color Panel: sin soporte oficial para terceros, pero hay protocolo USB y Bluetooth documentado por la comunidad (github.com/Bipedal/BMD-MicroColorPanel-Tools, CC0; probado por su autor solo en Windows). Mini Panel y Micro Panel antigua: sin documentación conocida.
- Precisión medida en la carta LogC4, error medio sobre 1023: 33 puntos, 2 a 4; 26 puntos, 3 a 5; 17 puntos, 6 a 11. Pendiente: probar el LUT 1D de entrada de la BoxIO para mejorar los 17.

## Pruebas hechas con DaVinci (23/12/2026)
Con 11 clips de ALEXA 35 y ACES 2.0 · Rec 709. Diferencias sobre 1023 entre lo que exporta DaVinci y lo calculado con OpenColorIO:
- EDL para ColorTrace, CDL en log: 11 de 11, error medio de 0,5 o menos. Con ASC CDL v1.2, recortado a 0..1 y luma Rec 709.
- AMF v2 con CDL en ACEScct: 8 de 8, error medio de 0,5 a 1,1. Con LUT 3D como CLF detrás del CDL: 3 de 3, de 0,8 a 0,9.
- AMF de vuelta, exportado por DaVinci: mismos CDL (redondea a 6 cifras), mismo CLF byte a byte, mismos identificadores.
- El CLF: `urn:AMPAS:CLF:v3.0`, de ACES2065-1 a ACEScct, LUT 3D tetraédrico y vuelta a ACES2065-1.
- CSV de metadatos: entran escena, plano, toma, localización, unidad, comentario con acentos, `Clip Color` (nombres de color de DaVinci) y campos personalizados.
- Falta: AMF en ACES 1.3 y HDR, y repasar qué otros campos de DaVinci interesan.

## Relación con Rotato
Son dos programas independientes. Rotato puede acabar simplificado o desapareciendo, así que Project X no depende de él: las piezas que ya funcionan allí se copiaron a `src/nucleo/` y desde entonces son código de Project X, que se cambia con libertad. En `src/nucleo/LEEME.md` pone de qué versión salió cada una y qué se le ha cambiado. No tocar Rotato sin preguntar; si un arreglo también le afecta, avisar y que Edu decida. `AjaIO` lleva su propio registro de canales, para que ninguno libere los del otro.

## El programa
- `Modelo`: looks, nodos, clips, grupos y campos, sin interfaz. `Motor`: cámaras, playback, grabación, tomas y salidas. `Layouts`: capas, scopes y false color listos para dibujar. `Exportar`: CDL, EDL, AMF y CSV. `Interfaz`, `InterfazLayouts` y `Ui`: pantallas y piezas visuales. `ColorGpu`: cadena de color (`ColorD3D11.cpp`, `ColorMetal.mm`). `Simulada`: tarjetas de mentira para la autoprueba.
- La interfaz publica una «foto» de lo que hay que enseñar, y cada salida SDI se dibuja desde su propio hilo a partir de ella: si la interfaz se atasca, las salidas siguen. La GPU se comparte con `Motor::gpu`; nunca parar una salida con él cogido.
- Si una salida pierde cuadros, primero bajan los scopes a resolución normal y después se añade un cuadro de cola.
- Cámaras, salidas y layouts se guardan entre sesiones en la carpeta de ajustes (`montaje.txt` y `layouts.ini`). Los clips y los looks, todavía no.
- De una toma SDI, el trigger guarda los datos del clip, pero aún no la imagen: al reproducirlo se avisa.
- Color: OpenColorIO no va dentro del programa. `herramientas/color/hacer.py` saca de él los shaders de cada IDT y ODT, para Direct3D y Metal, y los guarda en `recursos/color.pak` con valores de referencia calculados en la CPU. La autoprueba compara la GPU con esos valores (menos de 1 sobre 1023; parte es el redondeo de la imagen final a 16 bits en coma flotante, que habrá que mirar al sacar la señal por SDI). Al cambiar IDT u ODT, volver a ejecutarlo.
- LogC3 está solo a EI 800, que es lo que trae OpenColorIO.
- Señal simulada: un archivo de vídeo o la carta hacen de cámara, y el botón del trigger crea clips con el tramo que dure. Es solo para probar el flujo sin tarjeta ni LUT boxes; se quitará en la versión final.
- En la versión final se podrán importar archivos de vídeo como clips y poner los metadatos a mano; el programa solo rellenará el nombre del clip.
- Todo lo que aún no funciona se dice en pantalla («Aún no»), nunca se deja un botón que no haga nada sin avisar.
- Compilar: un commit en `main` con `[compilar]` en el mensaje, o a mano desde Actions.

## Cambiar el boceto
- Es un artefacto de tipo Design: archivos `project/Main`, `Puestos` (Montaje), `Proyectos` y `Ajustes` `.dc.html`, y `canvas.json`. La pantalla principal antigua está en otra página del lienzo (`Anterior`), que no se copia aquí. Leer la versión viva antes de editar, porque él también lo toca; publicar solo los archivos cambiados y copiarlos a `diseño/`.
- Con cada decisión nueva: actualizar el boceto, el documento de diseño y este archivo.
- Decirle «actualizado», no «publicado».

## Por decidir
- Si se queda sin pantalla de Montaje (ver «Entradas»).
- Dónde vive el código de las LUT boxes: aquí, en público, enseñaría los protocolos.
- Si tiene o puede pedir prestado un panel de Blackmagic.

## Fase 1
1. Ventana con la interfaz del boceto y datos de prueba, sin tarjeta. **Hecha, con la pantalla nueva.** Faltan: curvas en la imagen, guardar el proyecto, cargar CDL/ALE/EDL/AMF, exportar CLF, LUT, ALE, imágenes e informe, y editar las escalas de False Color.
2. Cadena de color LogC4 → ACEScct → CDL → salida, en GPU, comparada con OpenColorIO. **Hecha en Windows; en macOS, escrita sin probar.**
3. Entradas y salidas SDI, una transformación por salida. **Escritas y probadas solo con tarjetas simuladas:** entrada, dos salidas a la vez de distinto tamaño, niveles (1 sobre 1023 como mucho) y negro al perder la señal. Falta probar con la DeckLink y la KONA, el HDR en Rec 2020 con un monitor real, y grabar la señal.
4. LUT boxes, cuando lleguen los registros de las pruebas reales.

## Herramientas
- `herramientas/cartas/hacer.py`: genera las cartas TIFF y las tablas ACES (pip: opencolorio numpy tifffile pillow). Ejecutar desde su carpeta, con `out/` creada.

## GitHub Actions
Compilar a mano (`workflow_dispatch`) o al terminar un bloque de trabajo (`[compilar]` en el mensaje del commit), no en cada cambio pequeño. La autoprueba deja sus capturas en `autoprueba-windows`.
