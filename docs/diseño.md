# Programa de color en set: documento de diseño

Copia del 25/12/2026

## Objetivo y alcance

Un programa de etalonaje en directo para el DIT, independiente de Rotato: varias cámaras, CDL sobre ACES, una salida por monitor o caja LUT, clips grabados para reetalonar y una biblioteca de planos con sus metadatos.

**Entra en la primera versión completa:**

- Cadena de color por nodos, con ACES por defecto (lo que se usa el 90 % de las veces) y una plantilla de cámara + LUT para el resto.
- Varias salidas, cada una con su transformación de pantalla.
- Multiview con planos de referencia para dar continuidad a una secuencia.
- Grabación y reproducción de clips para retocar su CDL.
- Metadatos de la señal (timecode, trigger, datos de cámara a través del transmisor).
- Biblioteca de planos: día, escena, plano, toma, filtros, looks.
- Cajas LUT, panel Tangent Ripple y compartir señal con Rotato.

**Fuera por ahora:** procesadores LED, incrustación de croma, streaming y apps para iPad.

## Flujo de trabajo en rodaje

Un día de rodaje recorre seis pasos; el programa tiene que hacer cada uno sin salir de él.

1. **Montaje:** proyecto y día de rodaje, cámaras (modelo, curva, gamut, EI), cadena de color de cada una y a qué salida o caja LUT va.
2. **Monitorado:** cada monitor recibe su señal con su transformación de pantalla (Rec 709, P3, HDR).
3. **Etalonaje en directo:** CDL por cámara con el panel o el ratón, con planos de referencia de la secuencia al lado en el multiview.
4. **Tomas:** al grabar la cámara (trigger), se crea el clip con su timecode, los metadatos de la señal y los datos de claqueta.
5. **Reetalonado:** se reproduce un clip grabado por la misma cadena y se retoca su CDL.
6. **Entrega:** CDL/CCC por clip, LUT .cube, ALE para el laboratorio y la etalonadora, capturas e informe del día.

El orden y los nombres de los pasos están por validar con tu forma de trabajar.

## Arquitectura: núcleo común con Rotato y señal compartida

El programa nuevo y Rotato son dos aplicaciones independientes. El programa nuevo parte de una copia de las piezas de Rotato que ya funcionan, y desde ahí sigue su camino: ninguno depende del otro.

*Diagram: Los dos programas comparten núcleo y señal; solo cambia la interfaz (arquitectura · dos programas sobre un núcleo común)*

Rotato · multiview, scopes, False Color · ventanas virtuales\
Programa de color · CDL sobre ACES, looks, salidas · biblioteca, grabación, metadatos\
señal compartida\
Syphon · Spout\
Núcleo común (el código de Rotato que ya funciona)\
Tarjetas E/S · AJA y DeckLink · VANC, timecode\
Compositor GPU · D3D11 y Metal · LUT 3D, escalado\
Color y medida · curvas, EI, OCIO · scopes, False Color\
Archivos · lectura y grabación · FFmpeg / sistema\
Tarjetas de vídeo · AJA KONA 5 · DeckLink Duo 2\
Aparatos externos · cajas LUT, monitores, Tangent Ripple

El núcleo ya existe dentro de Rotato y tiene sus autopruebas en Windows y Mac. Lo nuevo es el programa de color, su base de datos de tomas y la conexión con los aparatos externos.

## Cadena de color por nodos, ACES por defecto

Cada cámara pasa por una cadena fija de nodos en la GPU; las plantillas solo cambian qué nodos están activos.

1. **Entrada:** de la curva y el gamut de la cámara a ACES (AP0 lineal), según modelo y EI.
2. **Espacio de trabajo:** ACEScct, donde se aplica el CDL.
3. **CDL:** slope, offset, power y saturación, guardado por cámara y por clip.
4. **Look opcional:** curvas o un LUT de look del director de fotografía.
5. **Salida:** transformación de salida ACES 2.0, distinta en cada salida (Rec 709 100 nits, P3, HDR PQ).

Las transformaciones se toman de OpenColorIO: desde la 2.5 trae configuraciones ACES 2.0 integradas, con las transformaciones de salida como vistas ([OCIO 2.5](https://opencolorio.readthedocs.io/en/latest/releases/ocio_2_5.html)). Su licencia permite usarlo en un programa cerrado.

**Pipeline y nodos:** cada clip guarda su pipeline: ACES 2.0, ACES 1.3 o sin ACES. Dentro, los nodos se añaden y se arrastran para ordenarlos, incluso después de la ODT. La IDT y la ODT se eligen en un desplegable. Cada nodo muestra dónde viaja al exportar.

**SDR y HDR a la vez:** un look puede tener varias salidas. Cada una lleva su ODT, y cada nodo va en las dos, solo en SDR o solo en HDR, antes o después de la ODT. Así cada salida puede tener su propio LUT 3D. Cada LUT box y cada monitor elige cuál recibe. El mismo CDL vale para las dos; si se retoca solo el HDR, sale un segundo CDL para HDR. Para ver las dos a la vez en una cámara hacen falta dos cajas, o dos canales. En los monitores del DIT, dos salidas SDI de la tarjeta.

| Nodo | Dónde está | Viaja en |
| --- | --- | --- |
| CDL | Antes de la primera curva o LUT | El CDL del clip, el AMF y el LUT |
| CDL | Detrás de una curva o un LUT, en ACES | El AMF (como CLF) y el LUT |
| Curvas de hue, curvas RGB, LUT 3D | Antes de la ODT, en ACES | El AMF (como CLF) y el LUT |
| Cualquiera | Después de la ODT | Solo el LUT y el vivo |
| Curvas o LUT | Sin ACES | Solo el LUT y el vivo |

**Un solo CDL por clip:** todos los nodos CDL seguidos se unen en uno, y la imagen se calcula con ese CDL unido. Así lo que se ve es lo que se exporta.

**Apagar un nodo (25/12/2026):** el punto de cada nodo lo apaga sin perder lo que lleva; apagado, ni se ve ni se exporta. No es lo mismo que «Sin CDL», que solo cambia el monitor del DIT. La intensidad por nodo se ha quitado: un LUT tiene que ser el mismo que usan el laboratorio o el data wrangler.

**Copiar un nodo a varios clips (25/12/2026):** clic derecho en el nodo, «Copiar nodo»; clic derecho en los clips elegidos o en un grupo, «Pegar nodo». Se añade a lo que ya lleva cada clip, sin tocar su igualación, y un CDL se une a los demás CDL. Los clips que ya lo tienen no lo repiten: se puede cambiar o quitar en todos a la vez. La IDT, la ODT y el LUT de salida van con el look entero.

**Nodos sueltos en Looks (26/12/2026):** clic derecho en un nodo, «Guardar en Looks». Después, un clic en él lo añade al look de la cámara o del clip elegido, sin cambiar el resto.

AMF (el archivo de metadatos de ACES) y CLF (el formato común de LUT) son estándares de ACES: llevan a postproducción la cadena entera, no solo el CDL.

**El pipeline va con el clip:** al grabar, el clip se queda con el modo activo, su CDL y su LUT, y al cargarlo vuelve con ellos. Se puede cambiar en un desplegable o pegando el look de otro clip, que trae las tres cosas. Si se pasa de ACES a log o al revés, el CDL se conserva y el programa avisa de que no se verá igual.

El CDL se aplica y se exporta en el espacio del modo: ACEScct en los modos ACES y el log de la cámara en los modos CDL. La versión de ACES (1.3 o 2.0) se elige al crear el proyecto, después de acordarla con laboratorio y postproducción; cada vez más proyectos piden 2.0.

## Señal y metadatos

Los datos viajan en el espacio auxiliar del SDI (VANC y HANC) y cada fabricante los manda a su manera. La KONA 5 da acceso a los dos; la DeckLink Duo 2, solo al VANC, así que no lee el REC de las ARRI.

| Dato | Dónde viaja | Para qué | Estado |
| --- | --- | --- | --- |
| Timecode | ATC (RP 188) | Nombrar y localizar clips | Estándar |
| Grabando sí o no (trigger) | Metadatos del fabricante o bandera del timecode | Arrancar y parar la grabación del clip | ARRI y RED, hechas con sus documentos y sin probar con cámara; Sony, Canon y Panasonic, por descubrir |
| Modelo, EI, balance, lente, nombre del clip | Metadatos del fabricante (ARRI, Sony, RED) | Elegir la entrada de color sola y rellenar la biblioteca | ARRI, hecho y sin probar con cámara; RED, solo el nombre del clip |
| Lo anterior a través del transmisor | Lo que el Teradek deje pasar del SDI de la cámara | Lo mismo sin cable | Probar con el equipo |

Cada cámara que se añada necesita una grabación de su señal con metadatos para desarrollarla y una prueba en set.

## Grabación, reproducción y reetalonado

Se graba la señal de la cámara sin etalonar, para poder rehacer el CDL después sobre la misma imagen.

- **Formato:** ProRes con su timecode, la señal tal como llega, en log y sin el look; en ProRes 4444 si es RGB. La calidad (Proxy, LT, 422 o HQ) y la carpeta se eligen en el proyecto. En Mac lo graba el sistema; en Windows, FFmpeg.
- **Arranque:** con el trigger de la cámara, si está armado, o a mano con «Grabar». El trigger necesita que la cámara mande el REC por SDI y que la tarjeta lo deje leer; por eso el botón solo sale con una entrada SDI. Un clic en «Trigger» lo arma o lo desarma, y al volver a abrir sigue como se dejó. El clip empieza en el mismo cuadro en que la cámara entra en REC y toma su nombre.
- **Reproducción:** el clip entra por la misma cadena de color que la señal en directo, y puede salir por las mismas salidas.
- **Reetalonado:** el CDL nuevo se guarda con el clip, sin tocar el de la cámara en directo, y queda como versión para comparar.
- **Disco:** una carpeta por día de rodaje, con aviso de espacio libre.

* **Ajustes:** el formato (ProRes LT, 422 o HQ) y la carpeta se eligen por proyecto, con varios discos posibles y uno marcado para grabar; las preferencias generales dan los valores por defecto.
* **Varias cámaras:** «Grabar» arranca y para todas a la vez, y cada cámara tiene además su botón en Entradas para grabar sola. Los clips que se graban a la vez se reproducen juntos, cada uno en su momento, aunque no arrancaran a la vez. La toma sube cuando para la última.
* **Después de grabar:** sube solo el número de toma. En Ajustes se elige si se sigue en directo o se pasa a playback con lo recién grabado, desde su in. Un clip corto se queda en directo.

Rotato ya lee y reproduce archivos; lo nuevo es el grabador y guardar el CDL por clip.

## Biblioteca de planos

Cada toma es una fila con sus datos, su look y su captura, y la lista se filtra y ordena por cualquier campo.

| Campo | Lo rellena |
| --- | --- |
| Día de rodaje, escena, plano, toma | El DIT (con avance automático de toma) |
| Cámara, clip, timecode de entrada y salida | La señal |
| EI, balance, lente, óptica | La señal, o el DIT si no llega |
| Filtros (ND, pola, difusión) | El DIT, de una lista propia |
| Look (CDL, LUT, plantilla) y sus versiones | El programa |
| Captura del fotograma | El programa, al grabar; a mano, un JPG en la carpeta Capturas (tecla S) |
| Valoración y notas | El DIT |

Los datos van en dos grupos, y cuantos más haya, mejor:

- **Globales, del rodaje:** temporada, episodio, unidad, día, escena, plano, toma, descripción, localización, INT/EXT y día/noche, más los campos propios que se añadan.
- **Por cámara:** todo lo que envíe la cámara (nombre del clip, FPS del sensor y del proyecto, resolución, grabando, EI, obturador, balance, lente), y a mano lo que no envía: rollo, filtros, comentarios.

**Looks preestablecidos:** una biblioteca de looks con nombre por proyecto, que se aplican a una cámara o a un plano y se pueden copiar entre cámaras.

**Referencias:** cualquier captura o clip de la biblioteca se puede llevar al multiview como referencia del plano que se etalona.

**Grupos inteligentes:** puede haber varios a la vez, cada uno con su árbol. En cada grupo se elige el orden de los niveles (por defecto día, escena, plano, toma y cámara) y, si hace falta, una condición sobre cualquier metadato. Con clic derecho se edita o se exporta un grupo entero. Con Alt o Mayúsculas y clic se eligen varios grupos, y la biblioteca enseña los clips de todos, sin repetir.

**Exportar:** uno o varios clips, o un grupo. Una ventana pregunta la carpeta y qué sale: CDL, AMF con sus CLF, imagen de referencia, LUT 3D, EDL para ColorTrace (por defecto, uno por cámara y rollo), ALE, CSV de metadatos para DaVinci e informe. El nombre de los archivos se monta con los metadatos que se quieran, en el orden que se quiera. Los CDL y AMF solo se crean aquí: hasta entonces, los looks están en el archivo del proyecto.

**Etiquetas y clips falsos:** cada clip puede llevar bandera, comentario, de una a cinco estrellas y una etiqueta de color, con el significado que se le dé en los ajustes. El color se elige directamente y es el mismo que sale en DaVinci: sus 16 colores y además el rojo, que está por comprobar. Si el trigger dura menos de los segundos elegidos, no sube la toma y el clip se marca como clip falso o como claqueta de una serie, según el proyecto; cada uno tiene su regla para escena, plano y toma. Se puede corregir a mano.

**Columnas de la biblioteca:** se añaden, se quitan y se ordenan arrastrando, también el thumbnail, y cada combinación se guarda como una vista con nombre. El ancho se cambia arrastrando el borde, y un clic en la cabecera ordena los clips: el primero de mayor a menor y el siguiente al revés. La lista para añadir columnas va por orden alfabético y se acota escribiendo. Los mismos campos sirven para los grupos inteligentes, y son los que ya usan DaVinci y los programas de set. LUT y ODT van separadas; la LUT es la del look o, si no hay, la que lleva la cámara.

**Elegir varios clips:** arrastrando desde el fondo de la biblioteca, o desde el negro de una fila, sale un recuadro que elige los clips que toca. Si se llega al borde, la lista se mueve sola. Con Ctrl o Mayúsculas se suman a los ya elegidos. Una miniatura o un texto se cogen para arrastrar el clip.

**Eliminar clips:** con clic derecho o con la tecla Supr. Antes pregunta si solo de la biblioteca o también del disco. Del disco se borra solo lo que ha grabado el programa, y va a la papelera.

**AMF para DaVinci:** la casilla «AMF · DaVinci workflow» de Exportar copia cada AMF y sus CLF junto a su original de cámara, con el nombre del clip, como hace [AMF\_RESOLVE](https://github.com/Pepillow/AMF_RESOLVE). Dice cuántos originales ha encontrado y cuáles faltan. En DaVinci se enlazan todos de una vez. Cuando ya no hacen falta, un clic derecho en el día o en los clips quita solo los AMF y CLF que copió el programa. En Ajustes se eligen la carpeta de originales, la subcarpeta y si se copia el AMF de SDR o el de HDR.

**Proyectos:** una carpeta raíz y, dentro, una por proyecto con todo lo suyo: clips por día, capturas, looks, importar, exportar y copias. Para pasar el proyecto a otra persona se copia la carpeta, con clips o sin ellos. El pipeline no es del proyecto, sino de cada look; los FPS se eligen en la entrada de cada cámara.

**Autoguardado:** no hay opción de guardar. Cada cambio se guarda solo y, al abrir el programa, sigue como se dejó, también después de un cuelgue o de un corte de luz: clips, looks, color del directo, modo privado, layouts, cámaras, salidas y la propia pantalla. Se abre siempre en directo; el look de un playback sin guardar se puede recuperar. Si se estaba grabando, los datos del clip quedan en la biblioteca hasta donde llegó. Además, cada cinco minutos se guarda una copia del proyecto.

**Ficha del rodaje:** título, productora, unidad, temporada, episodio y equipo técnico se rellenan una vez en Proyectos y cada clip nuevo los hereda. En el equipo se añaden solo los puestos que se usan. Un cambio en la ficha no toca los clips ya grabados: «Completar» rellena solo lo que tengan vacío. El logo sale en los informes.

**CDL y AMF que llegan:** lo que se deja en la carpeta «Importar», o en otra que se elija, se aplica solo a su clip. Lee CDL, ALE, EDL y AMF, y reconoce el clip por el nombre; en los AMF usa el que llevan dentro, porque DaVinci cambia el del archivo. Si no puede, usa el timecode, pero solo dentro de la misma cámara y el mismo rollo, porque dos cámaras sincronizadas lo comparten. Lo dudoso queda por revisar, y todo se puede deshacer. Una vez aplicado, el archivo pasa a «Hechos», se borra o se queda, según se elija. También se cargan a mano, en un clip, varios o un grupo: si alguno no está claro, se pregunta a qué clip va.

**Informe:** un PDF con la ficha y el logo y, por días, una fila por clip: miniatura, escena, plano y toma, timecode, lente, look, CDL y comentarios.

## Salidas y aparatos externos

Cada salida es un destino con su propia vista (una cámara, el multiview o un clip) y su transformación de pantalla; puede ser una salida de tarjeta, una caja LUT por red o la señal compartida con Rotato.

**Montaje habitual:** la cámara entra en la tarjeta para capturarla y en la LUT box para verla con look. La salida de la LUT box va a un router (AJA Kumo o Videohub), que reparte a los monitores y al video assist. El programa mueve ese router solo con «Privado» (ver «Router de vídeo»).

**Varios aparatos por cámara (25/12/2026; de momento solo se conecta la cámara):** en el «•••» de cada entrada va una lista de aparatos, cada uno con su IP: LUT boxes, la propia cámara por red y monitores SmallHD. Todos reciben el look de esa cámara, y cada uno elige si el SDR o el HDR. Enlazar cámaras es otra cosa: cada una tiene su look y se mueve lo mismo en las dos. Un puente de red como BitBox, Spudnik o Set Link Nano hace de cable, así que no hay que configurarlo aquí.

**Look en la cámara:** queda dentro del clip, así que una vez grabado no se retoca: en playback sus mandos salen apagados y se dice por qué. En la ALEXA 35 hay dos formas. «CDL y LUT, en log»: el CDL viaja como CDL y el resto, en un LUT de LogC4 a LogC4; la conversión a pantalla la pone la cámara. «Todo en un LUT»: el look entero, con ACES, va como transformación de pantalla; el CDL del clip queda neutro y mientras graba no se puede cambiar. La cámara necesita un look editable, no el de fábrica. En RED solo se manda el CDL. Para ARRI hace falta la especificación de CAP, que da su programa de socios.

**La cámara por red (25/12/2026; probada con cámaras simuladas):** con su IP, el programa sabe si está grabando, su nombre de clip, EI, ND, obturador, FPS y blanco, y eso arranca y para la grabación con cualquier tarjeta de vídeo. Como el aviso llega hasta un segundo tarde, se guardan siempre los últimos segundos de imagen y el clip empieza un poco antes. El orden de lo que manda es la señal SDI, luego la imagen y luego la red. ARRI, por la web que lleva dentro la cámara; RED KOMODO y V-RAPTOR, por RCP2; Sony VENICE, por su Web Remote, con usuario y contraseña y un solo programa conectado a la vez. Todas se sueltan solas al pasar a otro programa y se conectan al volver, salvo si están grabando o si el trigger armado depende de ellas; en Ajustes › General se cambia para que sigan conectadas. También se suelta una a mano, con su botón, para usarla desde otro aparato. La FX9 va por el mismo camino que la VENICE, pero sus mandos solo se ven, porque no se ha probado con ninguna.

**FX3, FX6 y BURANO (25/12/2026; probadas con una simulada y con datos grabados de cámaras reales):** usan otro sistema de Sony, «Camera Remote». Su licencia obliga a avisar de que la cámara queda fuera de la garantía del fabricante y a que se acepte antes de conectar la primera; se puede releer en Ajustes › General. Con «Access Authentication» encendido en la cámara, hacen falta su usuario y su contraseña; apagado, se acepta «Project X» una vez en su pantalla. Dan el REC, el nombre del clip y los mandos. Solo dejan entrar a un programa a la vez.

**REC leído en la imagen (25/12/2026; probado con señal simulada):** si la cámara saca sus datos en la imagen, se pone un recuadro sobre donde dice si está grabando y se le enseña cómo se ve en espera y grabando. Desde ahí compara cada cuadro, así que el clip lleva los mismos cuadros que la cámara. Sirve con cualquier tarjeta. El recuadro se guarda para cada modelo de cámara, porque cada fabricante pone el REC en un sitio y a su manera: se enseña una vez y sale puesto en las demás de ese modelo.

**Mandos de cámara (25/12/2026; probados con cámaras simuladas):** abajo en la columna de Color, con EI, ND, obturador, FPS, blanco y tinte. Solo salen si la cámara está puesta por red, y hay que activarlos con un botón, porque cambian la cámara de verdad. Grabando no se tocan obturador ni FPS. En RED, el obturador y el ND solo se leen.

**Leer la imagen: REC, clipname y metadata (26/12/2026; sin probar con una cámara conectada):** para cuando los datos no llegan por SDI. Una opción lee el REC y el clipname; aparte se añade la metadata que se quiera leer (EI, ND, blanco, obturador, diafragma, focal, FPS, timecode). El programa busca cada dato por su etiqueta en toda la imagen, pone los recuadros solo, los guarda para ese modelo de cámara y vuelve a buscar si dejan de leerse. Si no encuentra alguno, lo dice y se arrastra su recuadro a mano. Los recuadros solo se ven al configurar la cámara, nunca en la imagen en directo ni en los monitores. En espera, la ALEXA 35 enseña el último clip grabado, así que el próximo es el siguiente; el nombre definitivo se lee al grabar. Medido con cuatro capturas de una ALEXA 35: los cuatro nombres, los cuatro estados y 36 de 36 datos, bien leídos. Otras marcas, sin probar. Cuando ya ha leído las dos palabras, la de espera y la de grabando, el trigger pasa a comparar ese recuadro en cada cuadro, así que no llega tarde. Lee siempre la señal entera, así que recortar una capa no le afecta.

**Sin menú (26/12/2026):** se trabaja con los datos de la cámara a la vista. La primera vez que se pulsa «Sin menú» en una capa, se arrastra un recuadro encima de la imagen para dejar dentro solo la imagen, sin menú ni líneas de encuadre. Esa zona es de la cámara: sirve para todas sus capas, en todos los layouts, y sus scopes miden solo ahí, aunque la imagen enseñe el menú. Se puede cambiar. Los clips se graban siempre con la señal entera, menú incluido, y cada uno guarda la zona que tenía al grabarse: en playback también se puede ver con menú o sin él. En Ajustes › Grabación se elige si el playback lo enseña (igual que en directo, siempre o nunca) y si sale en las capturas, las miniaturas y las imágenes exportadas.

**Monitores SmallHD:** reciben el log de la cámara y ponen el look ellos mismos con un LUT 3D, por Ethernet. No se ha encontrado su protocolo: hay que pedírselo al fabricante.

**Router de vídeo (25/12/2026; probado con routers simulados):** Videohub y Kumo, por red. Para cada cámara se dice cuál es el monitor del DIT y por qué entradas del router llegan su LUT box y la tarjeta. En privado y en playback ese monitor pasa a la tarjeta; al salir, vuelve a la LUT box. Los demás destinos no se tocan, así que el del DOP sigue en directo. Al conectar no se mueve nada, y si se cambia algo a mano en el router se respeta. La ventana enseña además qué recibe cada destino y guarda combinaciones con nombre, también en el Stream Deck y en los atajos.

**Salidas a los monitores del DIT:** hay una entrada por cámara, pero las salidas van aparte. Pueden ser una o varias, cada una por una toma SDI o en una ventana, con su layout (por defecto, A | B), su formato y su color, SDR o HDR. El hueco de cada cámara enseña su directo, su playback o sus pruebas en privado.

**Layouts y capas:** el motor de Rotato. Cada capa es una imagen o un scope de cualquier cámara, y se mueve, gira, recorta y cambia de tamaño en el lienzo, con False Color, marcadores y cuentagotas. Cada una elige si enseña la imagen con look, sin CDL o limpia. Con clic derecho se cambia su entrada, y también soltando encima un clip de la biblioteca: sigue siendo el mismo tipo de capa, con sus ajustes. En el mismo menú está «Tipo», para pasarla a imagen, False Color o cualquier scope, y al elegir una capa se elige también su cámara o su referencia, en Color y en la mesa. Suprimir, copiar, pegar y elegir todo actúan solo donde se hizo el último clic: la capa, los clips o las referencias. Lo elegido en las otras partes se queda en gris.

**Escalas de False Color:** una ventana enseña la barra de colores con la cámara que se elija. Un clic en un tramo permite cambiar su color, dividirlo, juntarlo con el de al lado o arrastrar sus bordes. Se pueden hacer escalas nuevas, importarlas y exportarlas como LUT para un monitor.

**Datos de la señal SDI:** en Herramientas, una ventana enseña todo lo que manda la cámara escondido en la señal y lo guarda en un archivo. Sirve para descubrir las cámaras de las que no hay documento.

**Reescalado:** por capa. En automático no toca nada a 1:1 y añade nitidez según cuánto se amplía o se reduce; también hay presets y ajuste a mano de filtro, nitidez y anti-ringing.

**Playback:** se lanza con doble clic en la miniatura de un clip; un solo clic selecciona, y doble clic en un campo lo edita. Los clips grabados con el mismo trigger salen a la vez, cada uno en el hueco de su cámara, aunque sus timecodes no cuadren; también se pueden enlazar a mano, y entonces empiezan juntos en su in. Se carga el pipeline del clip para retocar su look y dar continuidad a la secuencia, y esos cambios no llegan a las LUT boxes. Con el trigger activado, si la cámara empieza a grabar, el programa graba y vuelve a directo; se puede desactivar en Ajustes.

**Línea de tiempo:** sale entre la biblioteca y los layouts durante el playback. Tiene pausa, cuadro a cuadro, in y out y varias marcas, con botones y con el teclado, y un botón grande para volver al directo. El playback empieza siempre en el in. Mientras se graba, «Inicio aquí» pone el in en vivo: en los retakes sin cortar se pulsa en cada «acción» y se queda el último. Con J, K y L se reproduce hacia atrás, se para y se reproduce hacia delante; cada pulsación de más dobla la velocidad, hasta 8×, y se ve al lado del timecode. Con clic derecho en una marca se le pone una de las etiquetas del proyecto.

**Exportar marcas (26/12/2026):** saca una imagen de cada marca, para dar referencias al DOP. Está en el clic derecho de un clip, de varios o de un grupo, por ejemplo un día entero. Se elige de qué clips (todos, la última toma de cada plano, los que tienen bandera o los de una etiqueta), qué marcas (todas, las de una etiqueta o las que no la tienen), si salen con look, en log o las dos, con el menú de la cámara o sin él, el formato (JPG, PNG o TIFF de 16 bits) y el nombre. Antes de exportar enseña cuántas imágenes van a salir.

**Ensayos (26/12/2026):** en los ensayos la cámara no suele grabar, así que se graban a mano, con un solo toque: el botón «Ensayo», la tecla E o el Stream Deck. El clip queda marcado como ensayo, no sube la toma ni gasta número de clip, y al parar todo vuelve a como estaba. Si la cámara entra en REC, o se pulsa «Grabar», el ensayo se cierra solo y empieza la toma buena. Como no existe original de cámara, los ensayos no van en lo que se exporta para DaVinci.

**Guardar el montaje (26/12/2026):** en Archivo, un archivo con las cámaras, las salidas, los layouts, el router, las mesas, los atajos y los ajustes, para otro ordenador o para otra persona. No lleva contraseñas, ni las huellas de las cámaras, ni la aceptación de las condiciones de Sony: eso lo pone cada uno en el suyo. Si en el otro ordenador falta una tarjeta o una toma, se dice y se elige otra.

**Menú del botón derecho en un clip (26/12/2026):** lo que se repetía va en desplegables: «Cargar en», «Comparar con», «Usar look en directo», «Look», «Marcar como» (ensayo, claqueta o clip falso) y «Exportar».

**Referencias en los layouts:** clic derecho en un clip lo carga como Ref 1, Ref 2…; también se arrastra a Entradas, o encima de una referencia para cambiarla. Se pone en cualquier layout, como una cámara más, para igualar sin salir del directo. Se pueden elegir varias, con Alt o Mayúsculas y clic, y con clic derecho pegar un look o un nodo en todas, restablecer su color, cargar un CDL, hacer un layout con ellas, exportarlas o quitarlas. El look nuevo se ve al momento, pero en la biblioteca no cambia hasta que se guarda. En la versión final, los vídeos y las imágenes de fuera se importarán a la biblioteca y servirán solo de referencia: no habrá archivos como entrada (26/12/2026; sin programar).

**Cortinilla:** compara una cámara con una referencia u otra cámara, en el mismo sitio y con el mismo recorte; también una referencia con otra. Vertical, horizontal o mezcla, y la división se arrastra en la imagen. Se pone con la tecla W, con clic derecho en la capa o desde el Stream Deck. También con clic derecho en un clip de la biblioteca o en una referencia: «Comparar con» abre la lista de cámaras y referencias. La comparación va con la cámara o la referencia, no con la capa: sale en cualquier capa donde se ponga. El monitor «siempre en directo» no la enseña.

**Guías de encuadre:** varias a la vez, por proyecto, y cada capa dice si las enseña (tecla G). De cada una se elige la proporción, el tamaño, la posición, el color y la zona segura; para todas, el grosor, cuánto se oscurece lo de fuera y una cruz en el centro. Se importan del XML de ARRI y del FDL de la ASC.

**Monitor siempre en directo:** cada salida puede enseñar lo mismo que ve el DIT o seguir siempre la cámara con el último look enviado. Así el DOP no ve los playbacks ni las pruebas en privado.

**LUT de calibración de cada monitor (26/12/2026; sin probar con un monitor):** cada salida puede llevar un .cube para corregir su monitor. Es lo último que se aplica y solo va en esa salida: no está en el look, ni en los clips, ni en lo que se exporta. Es del ordenador, no del proyecto.

**Configuración de cámara:** el modelo, la curva y el EI los pone el DIT, porque la señal muchas veces no trae metadatos. En ACES, la IDT sale sola de esos datos. Si la señal trae metadatos, el programa los confirma o avisa de que no cuadran.

**Letra, reel, clip y clipname (26/12/2026):** la letra de cada cámara la elige el DIT (A, B, C…) y no se puede repetir; en playback, cada clip va a la cámara que lleva su letra. El clipname es el nombre entero, `A_0011C001`; el reel, `A_0011`; el clip, `C001`. DaVinci escribe igual el reel de la ALEXA 35, con una raya entre la letra y el número; en las cámaras que no la llevan, el reel es `A011`. Si la cámara manda su nombre por SDI, se usa ese. Si no, cada cámara lo compone de una de estas tres maneras: con el reel y el clip, que se escriben en la propia entrada, sin abrir nada, y el clip sube solo; con los campos que se elijan (escena, plano, toma, letra…), en el orden que se quiera; o leyéndolo en la imagen. Al cambiar de tarjeta, el reel sube y el clip vuelve a C001. En la biblioteca, el clipname, el reel y el clip se cambian con doble clic, y el vídeo grabado por el programa cambia de nombre con él.

**Metadata de cada entrada (26/12/2026):** debajo de la imagen de cada cámara se lee el próximo clipname y los campos que se elijan; el reel y el clip van los primeros. Lo que manda la cámara solo se lee; lo que no llega por SDI (reel, clip, EI, obturador, blanco, lente, filtros…) se escribe ahí mismo. Hay tres tamaños: oculta, una línea (solo el reel y el clip) o completa.

**Guardar un look:** lo que se cambia en un clip hay que guardarlo; si se sale sin guardar, el clip conserva el look que tenía y un aviso permite recuperar los cambios. Con clic derecho en un clip se usa su look en el directo, se copia, se pega o se exporta. «Reset color» pone el CDL y las curvas a cero y deja IDT, LUT y ODT.

**Mandos de color:** hay dos juegos sobre el mismo CDL. Primero sale lift, gamma y gain, que es también lo que mueven las mesas de color; el otro, «Ajustes», tiene exposición, contraste, temperatura, tinte y saturación. En los ajustes del programa se puede elegir slope, offset y power. Los colores están donde en las ruedas de DaVinci, con el rojo arriba, un poco a la izquierda, y las bolas de la mesa se mueven igual. En la Ripple, lo que hace cada bola, cada aro y cada botón se elige en Ajustes, y hacia la derecha los aros suben. Los botones A y B vienen sin uso. Cada uno puede cambiar lo que mueven bolas y aros, o hacer otra cosa, y funcionar como botón (mientras se aprieta) o como interruptor (una pulsación lo pone y otra lo quita). Arriba se ve cuál está puesto (26/12/2026; sin probar con la mesa). El programa lo convierte a slope, offset y power sin perder precisión. Se pueden añadir nodos de CDL, curvas o LUT.

**Cámaras enlazadas:** con la cadena puesta en dos o más cámaras, lo que se mueve en una se mueve igual en las demás, y cada una conserva su diferencia. Restablecer o pegar un look las deja iguales.

**Compresión de gama:** en ACES 1.3, una casilla en el nodo IDT activa la compresión de gama de referencia de la Academia, para neones y LED muy saturados. Va en el AMF. En ACES 2.0 no hace falta: ya va dentro de la ODT.

**Modos de vista:** con look, sin CDL (solo el paso a Rec 709 o el LUT) y limpio (la señal log). Cambian el monitor del DIT, nunca la LUT box.

| Aparato | Para qué | Disponible para probar | Cómo se integra |
| --- | --- | --- | --- |
| AJA KONA 5 | Entradas, salidas, VANC/HANC | Sí | SDK de AJA, ya usado en Rotato |
| DeckLink Duo 2 | Entradas, salidas, VANC | Sí | SDK de Blackmagic, ya usado en Rotato |
| Tangent Ripple | Control de CDL con bolas y aros | Sí | Tangent Hub, que habla con el programa por red local ([protocolo documentado por terceros](https://docs.w3cub.com/hammerspoon/hs.tangent)) |
| Cajas LUT (Teradek COLR, FSI BoxIO, IS-Mini, AJA ColorBox) | Aplicar el look en la cadena del monitor | Con préstamo | ColorBox: API pública de AJA. BoxIO, IS-Mini (por red) y COLR: protocolo leído, pendiente de probar con cada caja |
| Monitores con LUT por red (FSI, SmallHD) | Lo mismo sin caja | Con préstamo | Protocolo de cada fabricante, por conseguir |

A las cajas LUT se les manda el look ya cocinado en un LUT 3D (entrada de cámara + CDL + salida), porque no ejecutan la cadena de nodos.

Cada salida puede fijar su propio modo de vista (por ejemplo, el monitor de cámara siempre sin etalonar), elegir entre cadena HDR o SDR con su espacio de pantalla (P3-D65 PQ, Rec 709) y bloquear lo que muestra para que no cambie al moverse por el programa.

**Primeros aparatos a probar, en préstamo:** AJA ColorBox, FSI BoxIO y monitor SmallHD OLED. Cámaras prioritarias para metadatos y trigger: ARRI, Sony y RED, y después todas las que lo permitan.

**Modo privado:** se activa por cámara, con un botón en el panel de color. Mientras está activo, los cambios de color solo salen por la salida del DIT; las cajas LUT y el video assist mantienen el último look enviado. Al volver a pulsarlo se desactiva y se envía lo cambiado; «Descartar» vuelve a lo enviado. Así se prueban looks sin molestar a dirección.

**Cajas LUT virtuales:** cada salida de la tarjeta funciona como una caja LUT por software, sin el límite de 33 puntos. El CDL y las transformaciones de ACES se calculan exactos en cada píxel, sin cocinarlos en un LUT; solo un LUT creativo pasa por una tabla, de 65 puntos o más. El modo privado funciona igual desde la tarjeta: el grade en pruebas sale solo por la salida del DIT, sin necesidad de caja.

Las cajas de hardware se reservan para donde importa no depender del ordenador o la latencia mínima: la cadena del transmisor, el video assist o los monitores lejos del carro. Al enviarles el look, el programa lo cocina en el tamaño máximo que admite cada modelo (33 o 65 puntos).

**Puestos con o sin caja:** un puesto funciona sin caja LUT; la tarjeta aplica la cadena exacta. Al añadirle una caja se elige cómo trata la tarjeta ese puesto:

- **Igual que la caja:** la tarjeta aplica el mismo LUT cocinado que recibe la caja (17, 33 o 65 puntos según el modelo). El monitor del DIT ve exactamente lo que ve dirección, errores de interpolación incluidos.
- **Dos cadenas:** la tarjeta sigue con la cadena exacta y la caja recibe su LUT cocinado. Más precisión en la tarjeta, a cambio de posibles diferencias pequeñas en looks extremos.

**Rango de entrada y salida:** en cada caja se elige quién manda. Por defecto manda el programa: se indica qué entra de la cámara y qué sale al monitor (legal, extendido o full), y eso se impone sobre lo que tuviera la caja.

- **Entrada y salida iguales:** el programa pone la caja en ese rango.
- **Entrada y salida distintas** (full a legal, por ejemplo): la caja se deja en un rango que no toque la señal y la conversión va dentro del LUT.
- **Manda la caja:** el programa lee su rango, lo enseña y no lo cambia.
- **Vigilancia:** el rango se vuelve a leer al conectar y cada cierto tiempo. Si otra aplicación lo ha cambiado, el puesto avisa y ofrece reponerlo.

**Look a salvo en la caja:** si el ordenador se apaga o se reinicia, la caja tiene que seguir con el último look y no volver a log.

- **Se cierra el programa o se reinicia el ordenador:** la caja sigue sola con el último LUT recibido. Al volver, el programa recupera el look de cada puesto y no manda nada a la caja hasta tenerlo.
- **Se apaga la caja:** al reconectarla, el programa le reenvía solo el look actual del puesto. En modo privado reenvía el último look dado por bueno, no el que está en pruebas.
- **Se apaga la caja y no hay programa conectado:** arranca con el último look guardado en su memoria fija.
- Ese guardado se hace a mano, con un botón y desde el Stream Deck, y al cerrar el programa. No se guarda en cada toma.
- En modo privado nunca se guarda en la caja el look en pruebas.

**Envío a cada caja:** en directo, con cada cambio, o solo al pulsar «subir look». Es independiente del modo privado.

**Layouts:** como en Rotato, se crean varios (A grande, A | B, cuadrícula con referencia, etalonada junto a log) y cada uno se manda con un clic a la salida que se quiera. La interfaz solo enseña miniaturas para comprobar que entra y sale señal: la imagen se juzga en los monitores.

**Stream Deck:** imprescindible. Cada botón hace una acción: privado, enviar look, grabar, captura, sin grade, elegir puesto, copiar grade entre cámaras y mandar un layout a una salida. Las mismas acciones tienen atajo de teclado. Va con el programa de Elgato, mediante un plugin de Project X que convive con los demás (25/12/2026). Cada tecla enseña cómo está lo suyo, y las ruedas del modelo + mueven exposición, contraste, saturación, temperatura, tinte y cuadro a cuadro. También elige qué layout o qué cámara enseña cada salida. Todos los atajos de teclado se pueden cambiar en Ajustes.

**Señal compartida con Rotato:** cada programa abre sus propias tarjetas y comparte la imagen con el otro dentro del mismo ordenador (Syphon en Mac, Spout en Windows, o memoria compartida propia en los dos), sin gastar entradas ni salidas.

## Herramientas a incorporar

Primero van las que ahorran tiempo en cada toma; las demás se añaden cuando la fase correspondiente esté probada.

| Herramienta | Qué hace | Fase |
| --- | --- | --- |
| Configuraciones del carro | Guardan y recuperan de golpe puestos, cajas, entradas, salidas y looks | 1 |
| Aviso de espacio de color | Avisa si la salida del look no coincide con la del proyecto | 1 |
| Formato de salida fijo | La salida se mantiene estable aunque la cámara se apague o el transmisor falle | 1 |
| Exposición por cámara | False Color según la curva de cada cámara, en un puesto o fijo en una salida | 1 |
| Líneas de encuadre | Hasta cuatro, a mano o importadas de ARRI (XML) y ASC FDL | 1 |
| Recorte y datos en pantalla | Quita los datos quemados de la cámara y añade solo los elegidos, por salida | 1 |
| Nodos enlazados | Un ajuste mueve a la vez el mismo nodo en varias cámaras o tomas | 2 |
| Retocar una secuencia | Las tomas de la escena en cuadrícula, con su look editable ahí mismo | 3 |
| Otros disparadores de grabación | Timecode que solo corre al grabar, o cambio de nombre de clip en Sony | 5 |
| Look dentro de la cámara ARRI | El look viaja en la cabecera de cada clip y se ve en el visor | 6 |
| BoxIO en dos canales | Dos cámaras, o HDR y SDR de la misma, con LUT de 17 puntos | 6 |
| Matriz de vídeo | Cambia rutas de AJA Kumo y Videohub, a mano o al elegir un puesto | 6 |
| Unidades separadas | Grupos de cámaras con su propia claqueta y sus propias tomas | 7 |

## Interfaz: boceto

Una sola pantalla, con el mismo estilo que Rotato (etiqueta gris sobre cada control, explicaciones en tooltips, pocos botones) y los menús arriba: Archivo, Edición, Ver, Herramientas y Ajustes. Abajo no hay ninguna barra.

- **Arriba, biblioteca:** la lista de clips a lo ancho, con sus campos, filtros y búsqueda. Doble clic en la miniatura reproduce el clip por la cadena.
- **Debajo, el directo:** entradas (hasta ocho cámaras, cada una por una toma SDI, un archivo o la carta), layouts con sus capas y salidas a los monitores.
- **Izquierda:** grupos o looks y, debajo, la claqueta del próximo clip.
- **Derecha, color:** el modo privado, la vista, los nodos, las tres ruedas del CDL y los ajustes, todo a la vez.

Cada cámara es un **puesto** con tres fuentes: la señal en directo, un clip cargado para reproducir y una referencia. Un conmutador pasa de directo a reproducción, y el modo de vista elige entre imagen etalonada, sin etalonar o sin ningún proceso.

Los ajustes van en dos niveles: los del **proyecto** (cámaras, modo de etalonaje, versión de ACES, carpeta de grabación), que se crean al empezar un rodaje, y las **preferencias generales** del programa (calidad de los proxies, discos por defecto), que valen para todos.

**Restablecer:** todo lo que se puede modificar (cada rueda, cada ajuste, cada curva, cada nodo, el escalado de una capa) lleva al lado una flecha ↺ para volver a su valor.

**Estado de cada entrada:** el recuadro es rojo cuando graba, verde en playback y azul en directo.

**Reparto:** la raya entre la biblioteca y los layouts se arrastra. En pantallas estrechas, capas y salidas comparten columna. Las barras de desplazamiento son casi del color del fondo.

**Todo lo de una cámara en un sitio:** el botón «•••» de cada entrada abre su toma SDI, modelo, curva, EI, rango y dispositivos. Los ajustes del programa y los proyectos se abren en una ventana centrada, encima de la pantalla.

El boceto de esta pantalla se aprobó el 23 de diciembre de 2026 y el programa ya la sigue.

## Fases y pruebas

Cada fase deja un programa usable en set, y se prueba con el equipo que haya antes de pasar a la siguiente.

1. **Núcleo y color:** separar el núcleo común de Rotato, interfaz nueva, cadena ACES con CDL, varias salidas, multiview de referencias y señal compartida con Rotato. Prueba: KONA 5 y DeckLink Duo 2, cámaras en log.
2. **Panel y looks:** Tangent Ripple, biblioteca de looks, exportación de CDL, CCC y LUT .cube. Prueba: la Ripple y una sesión de etalonaje en directo.
3. **Biblioteca y entrega:** tomas con datos de claqueta, capturas, filtros, ALE e informe del día. Prueba: importar el ALE y los CDL en la etalonadora.
4. **Grabación y reetalonado:** grabador ProRes, trigger manual, reproducción por la cadena, versiones de CDL por clip. Prueba: un día simulado de rodaje.
5. **Metadatos de cámara:** timecode, trigger y datos del fabricante, cámara a cámara, también a través del Teradek. Prueba: grabaciones de señal de cada cámara.
6. **Cajas LUT y monitores:** aparato a aparato, según se consigan sus protocolos y un préstamo para probar.

Después, como fase 7: **compartir proyectos entre unidades.** Un puesto por DIT, pero con la opción de pasar un proyecto con sus clips grabados al DIT de otra unidad, o unir el material de varias unidades en un mismo proyecto de forma sencilla.

## Ideas: qué se hace y qué falta (25/12/2026)

### Hecho

- Cortinilla para comparar con una referencia u otra cámara.
- Guías de encuadre, con importación de ARRI y del FDL de la ASC.
- Compresión de gama de referencia en ACES 1.3, también en el AMF.
- La cámara por red: ARRI, RED y Sony (VENICE, FX3, FX6 y BURANO), con trigger, datos y mandos; la FX9, solo mirar. Falta probarla con cámaras de verdad.
- REC leído en la imagen, para las tarjetas que no lo dan.
- Router de vídeo que sigue a «Privado», con combinaciones.
- Apagar un nodo, y copiar uno para pegarlo en varios clips.
- Guardar un nodo suelto en Looks.
- Leer el nombre del clip y más datos en la imagen.
- Exportar marcas, ensayos, J K L con velocidades, montaje en un archivo y desplegables en el botón derecho.
- LUT de calibración en cada salida.

### Lo siguiente (dibujado en el boceto)

- Varios aparatos por cámara, cuando haya LUT boxes para probar.
- Que una sola cámara pueda arrancar la grabación de todas.

### Por decidir

- Enlazar un solo nodo entre cámaras.
- Foto: una entrada en la biblioteca con la imagen en log y su look, sin grabar vídeo.
- Elegir el cuadro de la miniatura.
- Medir el retraso de la tarjeta, con un cable de una salida a una entrada.

### Más adelante

- Streaming.
- Croma, con una captura, un JPG o un clip como fondo o como primer plano, para ver cómo quedaría.
- Superponer una captura o un clip con opacidad sobre el directo, para casar un plano ya rodado, preparar una transición o un salto, o juntar dos planos en uno. La mezcla de la cortinilla es el primer paso.
- En cada salida: desanamorfizar, espejo y poner los datos que se elijan. Casi siempre la imagen ya sale desanamorfizada de la cámara.

### No

- Trigger por timecode que corre (Rec Run): en set no se usa.
- Etalonar a la vez varios clips de la biblioteca: basta con pegar un nodo en todos, y las cámaras en playback se enlazan con la cadena.

## Preguntas abiertas

- [ ] ¿Nombre del programa? Todavia es pronto
- [ ] ¿Qué versión de ACES pide la postproducción: 1.3 o 2.0? ¿Hace falta poder elegir por proyecto? Si se suele elegir en una conversacion con laboratorio y postproduccion antes de empezar el rodaje, hasta ahora usabamos la  version de ACES 1.3 pero cada vez mas se esta adoptando la v2.0
- [ ] ¿En qué espacio se entrega el CDL (ACEScct o log de cámara) y qué espera el laboratorio de dailies? Normalmente si trabajamos en Aces pues la cdl sera en CCT obvio y si seteamos el proyecto en cdl advanced pues sera cdl en log de camara...
- [ ] ¿Qué cámaras son prioritarias para los metadatos y el trigger (ARRI, Sony, RED)? En realidad todas las que lo permitan, pero si ARRI, SONY y RED serian las tres mas importantes
- [ ] ¿Qué cajas LUT y monitores se pueden conseguir en préstamo, y en qué orden? colorbox, boxio, smallhd oled.
- [ ] ¿Calidad de grabación por defecto (ProRes LT, 422 o HQ) y dónde se guarda? Habria que poder elegir la calidad de la grabacion y tambien elegir donde se guarda. Habria que tener configuraciones por proyecto, es decir, cuando empiezas un proyecto creas uno nuevo y cuando acabas abres otro nuevo y vuelves a empezar. Cosas como la compresion de los proxies y donde se guardan etc...irian en unas preferencias generales para todo el programa
- [ ] ¿Qué campos de la biblioteca sobran o faltan para tu forma de trabajar? nunca sobran cuantos mas metadatos se puedan mejor, todo lo que sean capaces de enviar las camaras y algunos como filtros externos, localizacion etc...que tienen que ser manuales.
- [ ] ¿Un solo puesto, o varios DIT trabajando sobre el mismo proyecto? La idea es uno, pero seria interesante que se pudiera compartir proyectos junto con la media grabada a dits de otras unidades. O poder compartir o añadir el proyecto entre varias unidades de rodaje para que todos puedan tener el material del dit de la otra unidad de forma sencilla.
