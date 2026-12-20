# Modo Multi: plan de construcción

**Objetivo:** que el GB-800 toque las 5 partes y la Special Part, manejado por el firmware.
**Diseño:** [2026-12-19-modo-multi-design.md](../specs/2026-12-19-modo-multi-design.md). Se construye acá, tarea por tarea.
**Reglas:** JADE no se modifica. Single suena igual que antes. Los proyectos viejos abren. No hay commits (no es un repo git).

## Memoria del 800 (✅ medida el 19/12/2026)

| Dirección | Qué hay |
|---|---|
| `D:2801`, `D:2802` | Modo (0 Single, 1 Multi) y parte elegida (1 a 5, 6 = Special) |
| `D:2830` + 16 por parte | Patch, nivel, pan, canal, salida, modo y nivel de efectos. La Special: sólo nivel (1), canal (3) y salida (4) |
| `D:3F22` + `17E` por parte | Patch en edición de cada parte, 382 bytes |
| `D:2890` | Kit en edición, 5378 bytes en el orden del SysEx. Copia guardada: `C:0090` |
| `C:1592` | Efectos de Multi: delay 7, chorus 5, reverb 6 |
| `D:2300`, `D:49C6`, `D:49C8` | Teclas del teclado propio: cola de 256 bytes, lectura y escritura. Evento 1 a la tarea 7 |

## Memoria del 990 (✅ medida)

| Dirección | Qué hay |
|---|---|
| `CCFE` | Performance: 47 bytes comunes y 11 por parte, sin los de relleno |
| `CD90` + `1E6` por parte | Patches de las partes, con el mismo orden interno que el patch suelto |
| `DADA` | Kit |

## Tareas

1. **Placa** (`placa.h/.cpp`): leer modo, parte, ajustes, patches, kit y efectos; `tecla()` y `pedal()` por la cola del teclado. Prueba: `prueba_multi`, primera parte.
2. **Espejo** (`multi.h/.cpp`, nuevo): arma lo que el 990 tiene que tener, lo compara con su memoria y manda sólo lo distinto, de a un tramo y con reintentos. Primero la parte elegida, al final el kit.
3. **Puente**: cambio de modo del 990, voces y controles por parte. Un cambio de patch retiene sólo las notas de su parte. Una tecla del kit que todavía no llegó no suena, en vez de sonar con otro kit.
4. **Medición**: cada parte con su patch, nivel, pan y efectos sin tocar a las demás; teclas del kit con su onda; ida y vuelta a Single idéntica; programa de efectos sano después de muchos cambios.
5. **Motor**: PARTE/CANALES, estado versión 2 (lee la 1), panel de la parte elegida. Prueba: `prueba_estado`.
6. **Ventana**: MULTI, PART ◄ ►, PART EDIT, SPECIAL SETUP y PARTE/CANALES. Prueba: `prueba_ventana`.
7. **Cierre**: todas las pruebas, documentación, y con permiso, instalar y probar en FL.

## Casos que hay que cubrir
- Cambiar de parte con una nota apretada: se suelta en la parte original.
- Canal de una parte en OFF: en PARTE suena igual.
- Entrar y salir de Multi rápido varias veces.
- Guardar mientras todavía se está cargando.
- Dos partes con el mismo canal: en PARTE suena sólo la elegida.
