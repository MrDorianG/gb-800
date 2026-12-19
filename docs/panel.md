# Panel: sliders, luces y automatización (fase 8)

17/12/2026. ✅ verificado · 🟡 supuesto

La ventana tiene los grupos del panel del 800 en el mismo orden, con sus luces, el display de dos dígitos y el LCD.

**Aspecto (19/12/2026, segunda versión):** dibujado con código, sin logos ni imágenes de Roland. La forma sale del plano del panel en las service notes (página 1) y de las fotos de `docs/diseno/referencias/`:

- Chapa gris oscura con cortes inclinados y un filo claro donde dobla. A la izquierda quedan dos franjas, con los botones girados igual que el corte: los menús, y LAYER, ACTIVE y MANUAL.
- Rótulos arriba de cada tecla, slider y perilla. Títulos en barras negras.
- Arriba de las tres envolventes, su curva, que sigue a los sliders (abajo).
- Cursores en rombo, INC/DEC y PART con teclas en forma de flecha. Se puede hacer clic en todo el rectángulo de cada flecha.
- El display y las dos pantallas en un solo marco, con TONE A a D debajo de la segunda.
- **Un clic en las pantallas cambia el color** (naranja, verde, azul).

Lo que difiere del original: la inclinación es de 11 grados (en el 800 es mayor), LAYER y ACTIVE tienen cada uno sus cuatro botones, el grupo SOLO/PORTA está en la banda de abajo, el teclado ocupa todo el ancho y los colores son a ojo de las fotos. Letra Barlow (SIL OFL 1.1), incluida en el plugin.

## Cómo hablan el panel y la CPU

En el 800 el panel tiene su propio procesador, un H8/330 cuya ROM no tenemos. ✅ El protocolo salió del firmware principal.

```
 panel ──► CPU                              CPU ──► panel
 A001 = cuántos bytes                       A001 = cuántos bytes
 A002… = datos                              A002… = de a dos: estado y número de luz
   B0/B1 + número            botón          A00F = "ya está"
   80 + número + valor       slider           80 apagada, 81 prendida, 82 titila
   C0+n / C8+n               perilla de ondas
```

Los nombres los dio el propio firmware: tiene un **modo de prueba** que escribe en el LCD qué botón o slider se tocó. Se entra en modo Multi, manteniendo los dos cursores y apretando EXIT.

## LAYER y ACTIVE

Un patch tiene cuatro tones, y cada uno tiene dos llaves distintas:

```
            A    B    C    D
 LAYER      ●    ○    ●    ●     cuáles SUENAN
 ACTIVE     ○    ○    ●    ○     cuáles EDITÁS con los sliders
```

✅ El 800 guarda las dos cosas por separado, pero tiene un solo juego de botones: LAYER/ACTIVE cambia para qué sirve. Las luces quedan fijas en LAYER y titilan en ACTIVE.

Acá están los dos grupos a la vez y las luces salen de la memoria del patch. Al tocar uno, el motor se fija en qué modo está el 800, aprieta LAYER/ACTIVE si hace falta, y después el botón del tone (`Motor::tone`). Por eso no hay botón LAYER/ACTIVE. Cuando las cuatro luces están apagadas, el modo se lee en `D:4E2A` (1 LAYER, 5 ACTIVE, ✅ medido).

Con varios activos, los sliders los mueven a todos pero muestran el primero. En la Special Part no hay LAYER ni ACTIVE: las luces quedan apagadas, como en el 800.

## Las curvas de las envolventes

- La blanca es la del tone que muestran los sliders. Si hay otros activos, van atrás en gris.
- ✅ Los niveles están a escala. Los tiempos no: cada uno estira su tramo según el slider, y la tecla apretada es un tramo fijo.
- ✅ PITCH ENV: medido con el emulador, T2 vuelve a la nota y, al soltar, T3 lleva a L2.
- No cuentan la velocidad, el key follow ni cuánto aplica el filtro (TVF Env).

## Reglas del firmware con los sliders

- ✅ Cuando se pasa a otro slider, o se cambia de patch, la primera posición sólo la anota. Hace caso recién si después se mueve 2 pasos o más. Es para ignorar el temblor. El emulador manda antes una posición vecina, para que no se pierda nada.
- ✅ Mueven los **tones activos**, los prendidos en ACTIVE.
- ✅ Los cuatro de **PALETTE** mueven el último parámetro que se tocó, un tone por slider. No son de volumen.
- ✅ La posición no es el valor: cada slider tiene su curva. Se mide con el firmware al cargar las ROMs (0,5 s la primera vez).

**Una diferencia a propósito con el 800:** acá los sliders se acomodan solos al cambiar de patch. En el real quedan donde estaban, porque no tienen motor.

## Automatización desde el DAW

Los 55 sliders son parámetros. Muestran el mismo número que el LCD, menos los que no se leen como un número directo, que muestran la posición.

```
 DAW ─ valor ─► pedido (uno por slider, sin esperar a nadie) ─► hilo del sinte ─► firmware
 DAW ◄─ "cambiaron" ─ 10 veces por segundo ◄─ patch en edición ◄──────────────────┘
```

- Se automatiza el slider, no el parámetro: si cambian los tones activos, cambia a quién mueve.
- Acomodarse a un patch no lo modifica, y reabrir un proyecto tampoco. ✅ Probado.
- PALETTE, VALUE, la perilla de ondas y los botones no se automatizan, porque lo que hacen depende de lo que esté elegido.

## Qué se comprobó

| Prueba | Resultado |
|---|---|
| `prueba_panel`: cada uno de los 55 sliders llega exacto y no toca nada más | Bien |
| `prueba_panel`: los 55 juntos, seis veces | Bien |
| `prueba_panel`: luces, display, PALETTE y perilla de ondas | Bien |
| `prueba_plugin`: los 55 sliders movidos desde el DAW llegan al patch | Bien |
| `prueba_plugin`: los parámetros siguen al patch, cambian el sonido y no pisan el proyecto | Bien |
| FL Studio 20.6.2 | Abre un proyecto de la fase 7 con su patch. Arrastrar el cutoff cambia el LCD. Un clip de automatización lo mueve en vivo (43, 93, 46, 89 en el LCD) |

## Sliders

| Nº | | Nº | | Nº | |
|---|---|---|---|---|---|
| `16` | LFO1 Rate | `0F` | LFO1 Delay | `14` | LFO1 Fade |
| `15` | LFO2 Rate | `22` | LFO2 Delay | `21` | LFO2 Fade |
| `25` | WG Pitch coarse | `24` | WG Pitch fine | `1F` | WG Pitch random |
| `26` | WG Key follow | `20` | WG LFO1 | `2C` | WG LFO2 |
| `2E` | WG Lever | `23` | WG A-touch mod | `03` | Pitch env Velocity |
| `05` | Pitch env Time velocity | `06` | Pitch env Time key follow | `04` | Pitch env L0 |
| `2D` | Pitch env T1 | `2B` | Pitch env L1 | `29` | Pitch env T2 |
| `28` | Pitch env T3 | `2A` | Pitch env L2 | `08` | TVF Cutoff |
| `0A` | TVF Resonance | `0C` | TVF Key follow | `0B` | TVF A-touch |
| `09` | TVF LFO | `0E` | TVF Env | `1C` | TVF env Velocity |
| `19` | TVF env Time velocity | `1B` | TVF env Time key follow | `17` | TVF env T1 |
| `1D` | TVF env L1 | `1E` | TVF env T2 | `1A` | TVF env L2 |
| `18` | TVF env T3 | `30` | TVF env Sustain | `32` | TVF env T4 |
| `31` | TVF env L4 | `0D` | TVA Bias point | `36` | TVA Bias level |
| `07` | TVA Level | `34` | TVA A-touch | `35` | TVA LFO |
| `33` | TVA env Velocity | `2F` | TVA env Time velocity | `3A` | TVA env Time key follow |
| `38` | TVA env T1 | `3E` | TVA env L1 | `3C` | TVA env T2 |
| `39` | TVA env L2 | `3B` | TVA env T3 | `37` | TVA env Sustain |
| `3D` | TVA env T4 |  |  |  |  |

Además: `10` `13` `12` `11` PALETTE A, B, C y D. `27` VALUE. `02` pedal de expresión, `40` aftertouch, `41` modulación.

## Botones

| Nº | | Nº | | Nº | | Nº | |
|---|---|---|---|---|---|---|---|
| `00` | PORTAMENTO | `01` | SOLO | `02` | KEY TRANSPOSE | `03` | EFFECTS |
| `04` | PART RIGHT | `05` | MIDI | `06` | PART EDIT | `07` | PCM CARD |
| `08` | BANK 7 | `09` | BANK 5 | `0A` | BANK 4 | `0B` | BANK 2 |
| `0C` | BANK 8 | `0D` | COPY | `0E` | BANK 1 | `0F` | CURSOR izquierda |
| `10` | PATCH EFFECT | `11` | PATCH COMMON | `12` | LAYER/ACTIVE | `13` | SPECIAL SETUP |
| `14` | PART LEFT | `15` | TUNE/FUNC | `16` | WG BENDER | `17` | WG SOURCE |
| `18` | EXIT | `19` | INC/YES | `1A` | TVF MODE | `1B` | TVF LFO SELECT |
| `1C` | TVA BIAS DIR | `1D` | TVA LFO SELECT | `1E` | PAGE UP | `1F` | PAGE DOWN |
| `20` | NUMBER 7 | `21` | BANK 6 | `22` | NUMBER 4 | `23` | BANK 3 |
| `24` | COMPARE | `25` | MANUAL | `26` | NUMBER 1 | `27` | CURSOR derecha |
| `28` | LAYER D | `29` | LAYER C | `2A` | LAYER B | `2B` | LAYER A |
| `2C` | MULTI | `2D` | SINGLE | `2E` | LFO1 WAVEFORM | `2F` | LFO1 OFFSET |
| `30` | DEC/NO | `31` | WG A-TOUCH BEND | `32` | LFO2 WAVEFORM | `33` | LFO2 KEY TRIG |
| `34` | VELOCITY CURVE | `35` | HOLD CONTROL | `36` | LFO2 OFFSET | `37` | LFO1 KEY TRIG |
| `38` | NUMBER 8 | `39` | NUMBER 6 | `3A` | NUMBER 5 | `3B` | NUMBER 3 |
| `3C` | WRITE | `3D` | DATA TRANSFER | `3E` | NUMBER 2 | `3F` | INT/CRD |

Los números de las luces están en `plugin/src/ventana.cpp`, al lado del control que les corresponde.

## Límites

- 🟡 Los dos puntos del display parecen avisar que el patch está editado: aparecieron al mover un slider.
- Al girar la perilla de ondas el LCD muestra el número pero no el nombre (`I-027:`). 🟡 Los nombres estarían en las ROMs de ondas del 800, que no tenemos.
- El arrastre se probó con el cutoff y la perilla de ondas. Los demás usan el mismo código, y todos se probaron por número.
- MULTI, PART, PART EDIT y SPECIAL SETUP están desde que hay modo Multi: ver [multi.md](multi.md). El botón MIDI IN es nuestro, no del 800.
