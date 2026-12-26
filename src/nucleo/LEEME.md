# Piezas que vienen de Rotato

Copiadas de https://github.com/Pepillow/Rotato en el commit `7b9be78`. Desde entonces son código de Project X: se adaptan aquí con libertad y ninguno de los dos programas depende del otro. Si un arreglo afecta también a Rotato, avisar a Edu y que decida.

| Piezas | Cambios respecto a Rotato |
| --- | --- |
| `Compositor*`, `Shaders*` | `SetExternalInput`: usa como entrada una imagen ya hecha en la GPU. Varias salidas a la vez, cada una con su tamaño (`SelectOutput`, `DropOutput`), y matriz de Rec 2020 para una ODT en ese espacio. En cada capa, `corte` y `mezcla` (cortinilla) y `relleno` (guías de encuadre). En cada salida, `lut`: el de calibración de su monitor, lo último de todo |
| `DeckLinkCompat`, `LevelTracker` | Ninguno |
| `DeckLinkIO` | Lee los datos auxiliares (VANC, y HANC en las que lo entregan) y los user bits del timecode |
| `AjaIO` | Firma y registro de canales propios, para no liberar nunca los de Rotato. Lee los datos auxiliares (HANC y VANC) y el timecode |
| `Config` | `vista` en cada capa: con look, sin CDL o limpia. `fcIre`: la escala de False Color para una imagen ya convertida. `guias`: si enseña las de encuadre. `sinMenu`: solo la zona de la imagen, sin el menú de la cámara |
| `FileInput`, `FileDecoder*` | Reproduce solo un tramo (`SetRange`), dice si aún está yendo a un punto (`Seeking`) y lee el timecode de inicio del archivo (de momento, solo en Windows) |
| `Lut`, `Scopes`, `FalseColor`, `Levels`, `VideoIO` | Ninguno |

`Anc` es nuevo, no viene de Rotato.

`../PlatformWin.cpp` y `../PlatformMac.mm` también salen de Rotato, con nombre, carpeta de ajustes y clases de ventana propios. El vigilante que deja las tarjetas AJA en negro si el programa muere también viene de allí. `../Layouts.cpp` (capas, scopes, false color y leyendas) y `../InterfazLayouts.cpp` (editor de capas, recorte y reescalado) están reescritos a partir de su `App.cpp`.
