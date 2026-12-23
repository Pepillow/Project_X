# Programa de color en set: documento de diseño

Dec 16, 2026

## Objetivo y alcance

Un programa de etalonaje en directo para el DIT, separado de Rotato pero construido sobre su mismo núcleo: varias cámaras, CDL sobre ACES, una salida por monitor o caja LUT, clips grabados para reetalonar y una biblioteca de planos con sus metadatos.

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

El programa nuevo y Rotato son dos aplicaciones con interfaz propia sobre un mismo núcleo, en el mismo repositorio; lo que se arregla en el núcleo llega a los dos.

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

**Modos de etalonaje:** cada clip guarda su modo, y el puesto en directo tiene uno activo que se puede cambiar entre tomas; el modo fija qué nodos hay, en qué orden y qué se puede exportar. Un CDL solo se puede exportar como CDL si la cadena tiene un orden fijo.

| Modo | Nodos | Orden | Exporta |
| --- | --- | --- | --- |
| CDL + LUT | CDL, saturación y un LUT 3D | Fijo | CDL, CDL + LUT, LUT 3D |
| CDL avanzado | Varios CDL, saturación, curvas y LUT | Fijo | CDL, CDL + LUT, LUT 3D |
| ACES CDL | CDL y saturación en ACEScct | Fijo | CDL, AMF, LUT 3D |
| ACES avanzado | Varios CDL, saturación, curvas y LMT | Fijo | CDL, AMF, AMF + CLF, LUT 3D |
| Libre (con o sin ACES) | Cualquiera | Libre | LUT 3D |

AMF (el archivo de metadatos de ACES) y CLF (el formato común de LUT) son estándares de ACES: llevan a postproducción la cadena entera, no solo el CDL.

El CDL se aplica y se exporta en el espacio del modo: ACEScct en los modos ACES y el log de la cámara en los modos CDL. La versión de ACES (1.3 o 2.0) se elige al crear el proyecto, después de acordarla con laboratorio y postproducción; cada vez más proyectos piden 2.0.

## Señal y metadatos

Los datos viajan en el espacio auxiliar del SDI (VANC y HANC); la KONA 5 y la DeckLink Duo 2 dan acceso a él, y lo difícil es leer el formato de cada fabricante.

| Dato | Dónde viaja | Para qué | Estado |
| --- | --- | --- | --- |
| Timecode | ATC (RP 188) | Nombrar y localizar clips | Estándar |
| Grabando sí o no (trigger) | Metadatos del fabricante o bandera del timecode | Arrancar y parar la grabación del clip | Por investigar por cámara |
| Modelo, EI, balance, lente, nombre del clip | Metadatos del fabricante (ARRI, Sony, RED) | Elegir la entrada de color sola y rellenar la biblioteca | Por investigar por cámara |
| Lo anterior a través del transmisor | Lo que el Teradek deje pasar del SDI de la cámara | Lo mismo sin cable | Probar con el equipo |

Cada cámara que se añada necesita una grabación de su señal con metadatos para desarrollarla y una prueba en set.

## Grabación, reproducción y reetalonado

Se graba la señal de la cámara sin etalonar, para poder rehacer el CDL después sobre la misma imagen.

- **Formato:** ProRes con su timecode y los metadatos de la toma; la calidad (LT, 422, HQ) se elige en el proyecto. En Mac lo graba el sistema; en Windows, FFmpeg (falta confirmar que su codificador ProRes entra en la licencia de los DLL que ya usa Rotato).
- **Arranque:** con el trigger de la cámara, o a mano si la cámara no lo envía.
- **Reproducción:** el clip entra por la misma cadena de color que la señal en directo, y puede salir por las mismas salidas.
- **Reetalonado:** el CDL nuevo se guarda con el clip, sin tocar el de la cámara en directo, y queda como versión para comparar.
- **Disco:** una carpeta por día de rodaje, con aviso de espacio libre.

* **Ajustes:** el formato (ProRes LT, 422 o HQ) y la carpeta se eligen por proyecto, con varios discos posibles y uno marcado para grabar; las preferencias generales dan los valores por defecto.
* **Varias cámaras:** las cámaras armadas graban y paran juntas con el trigger, o cada una con el suyo.
* **Después de grabar:** sube solo el número de toma, y opcionalmente el clip queda cargado para reproducir.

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
| Captura del fotograma | El programa, al grabar o a mano |
| Valoración y notas | El DIT |

Los datos van en dos grupos, y cuantos más haya, mejor:

- **Globales, del rodaje:** temporada, episodio, unidad, día, escena, plano, toma, descripción, localización, INT/EXT y día/noche, más los campos propios que se añadan.
- **Por cámara:** todo lo que envíe la cámara (nombre del clip, FPS del sensor y del proyecto, resolución, grabando, EI, obturador, balance, lente), y a mano lo que no envía: rollo, filtros, comentarios.

**Looks preestablecidos:** una biblioteca de looks con nombre por proyecto, que se aplican a una cámara o a un plano y se pueden copiar entre cámaras.

**Referencias:** cualquier captura o clip de la biblioteca se puede llevar al multiview como referencia del plano que se etalona.

**Grupos inteligentes:** la biblioteca se organiza sola por día, escena, plano y toma, por cámara y por look, y se pueden crear grupos con reglas sobre cualquier metadato (EI, lente, filtro, localización) para encontrar referencias rápido.

## Salidas y aparatos externos

Cada salida es un destino con su propia vista (una cámara, el multiview o un clip) y su transformación de pantalla; puede ser una salida de tarjeta, una caja LUT por red o la señal compartida con Rotato.

| Aparato | Para qué | Disponible para probar | Cómo se integra |
| --- | --- | --- | --- |
| AJA KONA 5 | Entradas, salidas, VANC/HANC | Sí | SDK de AJA, ya usado en Rotato |
| DeckLink Duo 2 | Entradas, salidas, VANC | Sí | SDK de Blackmagic, ya usado en Rotato |
| Tangent Ripple | Control de CDL con bolas y aros | Sí | Tangent Hub, que habla con el programa por red local ([protocolo documentado por terceros](https://docs.w3cub.com/hammerspoon/hs.tangent)) |
| Cajas LUT (Teradek COLR, FSI BoxIO, IS-Mini, AJA ColorBox) | Aplicar el look en la cadena del monitor | Con préstamo | ColorBox: API pública de AJA. Las demás, pendientes de probar con cada caja |
| Monitores con LUT por red (FSI, SmallHD) | Lo mismo sin caja | Con préstamo | Protocolo de cada fabricante, por conseguir |

A las cajas LUT se les manda el look ya cocinado en un LUT 3D (entrada de cámara + CDL + salida), porque no ejecutan la cadena de nodos.

Cada salida puede fijar su propio modo de vista (por ejemplo, el monitor de cámara siempre sin etalonar), elegir entre cadena HDR o SDR con su espacio de pantalla (P3-D65 PQ, Rec 709) y bloquear lo que muestra para que no cambie al moverse por el programa.

**Primeros aparatos a probar, en préstamo:** AJA ColorBox, FSI BoxIO y monitor SmallHD OLED. Cámaras prioritarias para metadatos y trigger: ARRI, Sony y RED, y después todas las que lo permitan.

**Modo privado:** mientras está activo, los cambios de color solo salen por la salida del DIT; las cajas LUT y el video assist mantienen el último look enviado. Al darlo por bueno, un botón lo envía a todas. Así se prueban looks sin molestar a dirección. Cada salida marca si recibe el grade en privado o no.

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

**Stream Deck:** imprescindible. Cada botón hace una acción: privado, enviar look, grabar, captura, sin grade, elegir puesto, copiar grade entre cámaras y mandar un layout a una salida. Las mismas acciones tienen atajo de teclado.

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

Una sola pantalla con cuatro zonas, con el mismo estilo que Rotato (etiqueta gris sobre cada control, explicaciones en tooltips, pocos botones) pero con otro reparto pensado para etalonar.

- **Izquierda, cámaras:** una ficha por cámara con su miniatura, EI, plantilla de color y a qué salidas va.
- **Centro, visor:** la cámara activa grande; alrededor, el multiview de referencias y los scopes que se elijan.
- **Derecha, color:** las tres ruedas del CDL, saturación, los nodos de la cadena y la biblioteca de looks.
- **Abajo, biblioteca:** la lista de tomas con sus campos, filtros y búsqueda; doble clic reproduce la toma por la cadena.

Cada cámara es un **puesto** con tres fuentes: la señal en directo, un clip cargado para reproducir y una referencia. Un conmutador pasa de directo a reproducción, y el modo de vista elige entre imagen etalonada, sin etalonar o sin ningún proceso.

Los ajustes van en dos niveles: los del **proyecto** (cámaras, modo de etalonaje, versión de ACES, carpeta de grabación), que se crean al empezar un rodaje, y las **preferencias generales** del programa (calidad de los proxies, discos por defecto), que valen para todos.

**Zonas que cambian de herramienta:** cada zona de la pantalla tiene pestañas y hace una cosa u otra según la que esté elegida. Izquierda: grupos o looks. Centro: biblioteca, layouts, metadatos o scopes. Derecha: color, salida o puesto. Los ajustes del programa (sensibilidad de la Tangent, Stream Deck, dispositivos, carpeta y códec de grabación, exportación) van en una ventana de Ajustes aparte.

El siguiente paso es un boceto visual de esta pantalla para revisarlo antes de programar.

## Fases y pruebas

Cada fase deja un programa usable en set, y se prueba con el equipo que haya antes de pasar a la siguiente.

1. **Núcleo y color:** separar el núcleo común de Rotato, interfaz nueva, cadena ACES con CDL, varias salidas, multiview de referencias y señal compartida con Rotato. Prueba: KONA 5 y DeckLink Duo 2, cámaras en log.
2. **Panel y looks:** Tangent Ripple, biblioteca de looks, exportación de CDL, CCC y LUT .cube. Prueba: la Ripple y una sesión de etalonaje en directo.
3. **Biblioteca y entrega:** tomas con datos de claqueta, capturas, filtros, ALE e informe del día. Prueba: importar el ALE y los CDL en la etalonadora.
4. **Grabación y reetalonado:** grabador ProRes, trigger manual, reproducción por la cadena, versiones de CDL por clip. Prueba: un día simulado de rodaje.
5. **Metadatos de cámara:** timecode, trigger y datos del fabricante, cámara a cámara, también a través del Teradek. Prueba: grabaciones de señal de cada cámara.
6. **Cajas LUT y monitores:** aparato a aparato, según se consigan sus protocolos y un préstamo para probar.

Después, como fase 7: **compartir proyectos entre unidades.** Un puesto por DIT, pero con la opción de pasar un proyecto con sus clips grabados al DIT de otra unidad, o unir el material de varias unidades en un mismo proyecto de forma sencilla.

## Preguntas abiertas

- [ ] ¿Nombre del programa? Todavia es pronto
- [ ] ¿Qué versión de ACES pide la postproducción: 1.3 o 2.0? ¿Hace falta poder elegir por proyecto? Si se suele elegir en una conversacion con laboratorio y postproduccion antes de empezar el rodaje, hasta ahora usabamos la  version de ACES 1.3 pero cada vez mas se esta adoptando la v2.0
- [ ] ¿En qué espacio se entrega el CDL (ACEScct o log de cámara) y qué espera el laboratorio de dailies? Normalmente si trabajamos en Aces pues la cdl sera en CCT obvio y si seteamos el proyecto en cdl advanced pues sera cdl en log de camara...
- [ ] ¿Qué cámaras son prioritarias para los metadatos y el trigger (ARRI, Sony, RED)? En realidad todas las que lo permitan, pero si ARRI, SONY y RED serian las tres mas importantes
- [ ] ¿Qué cajas LUT y monitores se pueden conseguir en préstamo, y en qué orden? colorbox, boxio, smallhd oled.
- [ ] ¿Calidad de grabación por defecto (ProRes LT, 422 o HQ) y dónde se guarda? Habria que poder elegir la calidad de la grabacion y tambien elegir donde se guarda. Habria que tener configuraciones por proyecto, es decir, cuando empiezas un proyecto creas uno nuevo y cuando acabas abres otro nuevo y vuelves a empezar. Cosas como la compresion de los proxies y donde se guardan etc...irian en unas preferencias generales para todo el programa
- [ ] ¿Qué campos de la biblioteca sobran o faltan para tu forma de trabajar? nunca sobran cuantos mas metadatos se puedan mejor, todo lo que sean capaces de enviar las camaras y algunos como filtros externos, localizacion etc...que tienen que ser manuales.
- [ ] ¿Un solo puesto, o varios DIT trabajando sobre el mismo proyecto? La idea es uno, pero seria interesante que se pudiera compartir proyectos junto con la media grabada a dits de otras unidades. O poder compartir o añadir el proyecto entre varias unidades de rodaje para que todos puedan tener el material del dit de la otra unidad de forma sencilla.
