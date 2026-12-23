# Piezas que vienen de Rotato

Copiadas de https://github.com/Pepillow/Rotato en el commit `7b9be78`. Desde entonces son código de Project X: se adaptan aquí con libertad y ninguno de los dos programas depende del otro. Si un arreglo afecta también a Rotato, avisar a Edu y que decida.

| Piezas | Cambios respecto a Rotato |
| --- | --- |
| `Compositor*` | `SetExternalInput`: usa como entrada una imagen ya hecha en la GPU |
| `FileInput`, `FileDecoder*` | Reproduce solo un tramo (`SetRange`) y lee el timecode de inicio del archivo (de momento, solo en Windows) |
| `Shaders*`, `Lut`, `Scopes`, `FalseColor`, `Config`, `Levels`, `VideoIO` | Ninguno |

`../PlatformWin.cpp` y `../PlatformMac.mm` también salen de Rotato, con nombre, carpeta de ajustes y clases de ventana propios. Aún no están traídas `DeckLinkIO` ni `AjaIO`: llegarán con el SDI. El registro de canales de AJA tendrá que ser propio, para no liberar los de Rotato.
