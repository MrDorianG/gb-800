# Modo Multi

✅ medido con los firmwares corriendo · 🟡 supuesto

Cinco partes, cada una con un patch, y la Special Part, con un sonido por tecla. El firmware del 800 decide qué suena; el 990 pone el sonido.

```
            firmware 1.03 (800)                      firmware 1.05 (990)
 MIDI IN ─► reparte por canal ─┐                    modo Performance
                               ├─► parte 1 a 5 ───► partes 1 a 5 (canales 1 a 5)
 teclado ─► parte elegida ─────┘   Special ───────► parte de ritmo (canal 6)
```

Los canales del 990 son internos. A qué canal responde cada parte se elige en el 800, con PART EDIT.

## Cómo se usa

- **MULTI** y **SINGLE** cambian de modo. **Part <** y **Part >** eligen la parte, que es la que muestran y mueven los sliders.
- **MIDI IN**, sólo en Multi:
  - **Parte elegida** (al arrancar): todo lo que llega toca esa parte, por cualquier canal.
  - **Por canales**: cada canal toca su parte. De fábrica, 1 a 5 y 10 para la Special.
- **Special setup** edita el kit. Para elegir una tecla, tocala, con MIDI IN en "Parte elegida".

Como en el 800 original, al volver a Single se pierden los cambios de patch y de kit que no se guardaron con WRITE. Los ajustes de PART EDIT se guardan solos.

### En FL Studio

✅ El color de la nota en el piano roll es su canal MIDI. Con "Por canales", los colores 1 a 5 tocan las partes 1 a 5, el 10 toca la Special, y uno sin parte queda mudo. Da igual si "MIDI channel through" está prendido o apagado. Medido exportando a WAV con FL 20.6.2.

✅ Con "Parte elegida", las notas de 8 canales distintos tocaron todas la Special, con el mismo sonido que por el canal 10.

✅ El proyecto vuelve en Multi, con la misma parte y el mismo reparto.

## El teclado propio

✅ En el 800 las teclas las lee la ROM interna que no tenemos, pero se sabe dónde las deja. La tarea 7 lee una cola de 256 bytes en `D:2300`, con la posición de lectura en `D:49C6` y la de escritura en `D:49C8`. Cada movimiento son dos bytes:

| | bit 7 | bit 6 | bits 0 a 5 |
|---|---|---|---|
| Primero | apretada | es el pedal | tecla, 0 = C2 |
| Segundo | apretada | velocidad | velocidad |

`Placa::tecla()` escribe ahí, y el firmware hace el resto: parte elegida, transposición, soltar en la parte donde se apretó. Suena aunque el canal de la parte esté en OFF.

El teclado del 800 tiene 61 teclas, de C2 a C7. Las notas de afuera van por el canal de la parte elegida, igual que bender, modulación y aftertouch. Si ese canal está en OFF, esas no llegan.

## Memoria

**Del 800** ✅

| Dirección | Qué hay |
|---|---|
| `D:2801`, `D:2802` | Modo (1 = Multi) y parte elegida (1 a 6) |
| `D:2830` + 16 por parte | Patch, nivel, pan, canal, salida, modo y nivel de efectos |
| `D:3F22` + `17E` por parte | Patch en edición |
| `D:2890` | Kit en edición, 5378 bytes |
| `C:1592` | Efectos de Multi: delay, chorus y reverb |
| `C:7525` | Modo con que se apagó: vuelve a arrancar en el mismo |

**Del 990** ✅

| Dirección | Qué hay |
|---|---|
| `CCFE` | Performance: 47 bytes comunes y 11 por parte |
| `CD90` + `1E6` por parte | Patches |
| `DADA` | Kit |

## Cómo se copia

`Multi` (`emulador/src/multi.cpp`) arma lo que el 990 tendría que tener, lo compara con su memoria y manda por SysEx sólo lo distinto. Espera a que cada tramo aparezca en la memoria antes de mandar el siguiente, y lo repite si no llega. Primero van los ajustes y la parte elegida; el kit, al final.

Al entrar en Multi, la parte elegida suena a los 1,6 s y todo está listo a los 6 s. Mientras el kit llega, las teclas que faltan no suenan: es mejor que suenen con otro sonido. Un proyecto guardado en Multi abre con todo cargado.

## Lo que hace distinto el 990

1. ✅ **El ecualizador del patch sólo actúa en la parte 1.** El firmware del 990 recibe el de las demás y no lo aplica. En el 800 forma parte del patch, así que 🟡 debería actuar en todas. Resolverlo pide un ecualizador propio por parte, y el 990 entrega las partes ya mezcladas. **Es la mayor diferencia que se conoce con un 800.**
2. ✅ **A la parte 1 le aplica distorsión, phaser, spectrum y enhancer.** En Multi el 800 no los usa, así que se mandan apagados.
3. ✅ **El tipo de reverb de cualquier patch pisa el de Multi.** Por eso ese bloque del patch no se manda.

## Otros límites

- 24 voces entre todas las partes. 🟡 Cómo las reparte el 800 no se pudo comparar.
- Una sola salida estéreo. Una parte en DIR suena por ahí, sin efectos.
- 🟡 El nivel general del kit (80) es el que pone JDTools. No se pudo comparar con un 800.

## Prueba

`emulador/tests/prueba_multi.cpp`: cada parte usa las ondas de su patch y sólo responde a su canal, las 61 teclas del kit usan su onda, nivel, pan, efectos y bender no afectan a otra parte, y 150 cambios al azar no rompen el programa de efectos. Guardar y abrir: `prueba_estado.cpp`. Botones: `prueba_ventana.cpp`.
