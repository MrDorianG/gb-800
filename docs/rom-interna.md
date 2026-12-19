# Qué falta en la ROM interna y cómo se comunica con el resto

17/12/2026. Análisis de sólo lectura del firmware 1.03. Las marcas (✅ FW, 🟡, ❓) son las de [hardware.md](hardware.md).

**Decisión:** no se consulta a The Usual Suspects, porque las reglas de su Discord no permiten preguntar por firmware. Se va por el camino B: escribir un reemplazo.

**Actualización:** el sistema operativo ya está reemplazado y el firmware arranca, ver [arranque.md](arranque.md).

## El hueco está bien delimitado

```
            NUESTRA ROM (firmware original)                  FALTA
 ┌──────────────────────────────────────────┐     ┌─────────────────────┐
 │ MIDI · panel · menús · LCD · patches     │     │ Sistema operativo   │
 │ (8 tareas)                               │◄───►│ (llamadas TRAPA)    │
 │                                          │     ├─────────────────────┤
 │            buzón en la RAM compartida ───┼────►│ Motor de voces      │
 │                                          │     │ (tarea 4)           │
 │ Código de efectos (página 3) ◄───────────┼─────┤   │                 │
 └──────────────────────────────────────────┘     └───┼─────────────────┘
                                                      ▼
                                                  EP y TVF
```

## Sistema operativo

✅ FW: el código trazado hace unas 110 llamadas `TRAPA`.

| Llamada | Qué hace | Usos |
|---|---|---|
| `#0` | Esperar eventos. Recibe una máscara y devuelve el **número** del evento. El bit 7 acepta vencimiento, que vuelve como 7 | 40 |
| `#1` | Programar el vencimiento de la tarea | 20 |
| `#2` | Mandar un evento: tarea en R0, número de evento en R1 | 41 |
| `#3` | ✅ Recibir un byte MIDI (estado en R0, byte en R1) | 1 |
| `#4` | ✅ Mandar un byte MIDI (byte en R1) | 1 |
| `#5` / `#6` | Suspender / reanudar una tarea | 4 |
| `#7` / `#8` | ❓ Siempre de a pares con R0 = 8, al cambiar entre Single y Multi | 4 |
| `#11` | No existe: era un desensamblado corrido (`0x11D47` es un salto de 3 bytes) | 1 |

### Las tareas

| Entrada | Nº | Función |
|---|---|---|
| `1:0000` | ❓ | Arranque y después recepción MIDI |
| `1:0004` | 2 | Transmisión MIDI |
| `1:0008` | ❓ | Datos del panel (H8/330) |
| `1:000C` | ❓ | No hace nada: espera en bucle |
| `1:0010` | 7 | 🟡 Interpretar MIDI y teclado |
| `1:0014` | B | 🟡 Entrada del panel hacia los menús |
| `1:0018` | C | 🟡 Menús |
| `1:001C` | D | LCD |
| **No está** | **4** | 🟡 **Motor de voces**: recibe mensajes, pero ninguna tarea visible los atiende |

Los números salen de cruzar a quién se le mandan eventos con qué eventos espera cada tarea.

**El teclado propio también falta:** la lectura de las teclas está en la ROM interna. ✅ Le llega a la tarea 7 por una cola en `D:2300`, y ahí las escribe el emulador. El formato está en [multi.md](multi.md).

## Motor de voces: el buzón

✅ FW el formato; 🟡 el significado de los campos. El programa escribe en la página 0 y después avisa a la tarea 4.

| Evento | Datos | Significado |
|---|---|---|
| 0 | `802A`: palabra con dos valores de 7 bits | 🟡 Nota |
| 1 | `802A` y `802C`: dos palabras | 🟡 Nota, otra variante |
| 2 | `802A`: parte en el byte alto, 0 o 1 en el bajo | 🟡 Cortar notas de una parte |
| 3 | `8037`: comando 2 o 3, más dos palabras. El comando 3 devuelve dos bytes en `803C` | ❓ |
| 4 | `803E`: número de función, con argumentos en `803F-8041` | Cambio de parámetro |

Los controles van aparte, en un bloque de 22 bytes por parte desde `9360`: byte 1 pedal y palabras en 2, 4 y 6 🟡 (bender, modulación, aftertouch).

### La tabla de funciones (evento 4)

✅ FW: `803E` es el desplazamiento dentro de una tabla de 57 direcciones al principio de la página 3.

- **44 funciones de efectos están en nuestra ROM**, desde `3:838B`.
- **13 apuntan por debajo de `8000`.** En esa zona de la página 3 hay datos, no código, así que 🟡 son direcciones de la ROM interna: `12BA`, `2E3E`, `2EC9`, `2F52`, `1298` (tres veces), `130C`, `1396`, `2D0A`, `138C`, `2D61` (dos veces).
- Justo después hay una fila de entradas desde `3:0076` que terminan en retorno lejano (`PRTS`). Nadie las llama en el código visible: 🟡 las llama la ROM interna.

**Consecuencia:** el control de efectos es original. Corrige la idea de que todo el sonido dependía de la ROM que falta.

## Qué es original y qué sería nuestro

| Parte | Origen |
|---|---|
| Menús, LCD, MIDI, SysEx, patches | Firmware original |
| Control de efectos y su microcódigo | Firmware original. Falta emular el chip |
| Sistema operativo | Nuestro, con el 990 como referencia |
| Asignación de voces, envolventes, LFOs | **Nuestro**, con el 990 como referencia |
| EP y TVF | Emulación de JADE |

## Tablas compartidas con el 990

✅ FW: dos tablas de 242 y 201 bytes son idénticas en los dos firmwares (`3:5550` y `3:5444` en el 800). El código visible que las usa es el de efectos. Eso apoya el parentesco entre los dos equipos, pero **no prueba** que los motores de voces sean iguales.

## Regla para no "ajustar a oído"

Cada comportamiento del motor de voces tiene que citar su origen: firmware del 800, código del 990, o registros del EP y TVF capturados con JADE. Lo que no tenga origen se marca como supuesto.
