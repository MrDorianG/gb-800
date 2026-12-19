# Hardware del JD-800 y qué se reutiliza de JADE

Fase 1, reconocimiento. 16/12/2026.

**Cómo leer las marcas**

| Marca | Significa |
|---|---|
| ✅ FW | Lo vi en el firmware 1.03 desensamblado |
| ✅ SN | Está en las service notes (esquema) |
| ✅ JADE | Está en el código de JADE |
| 🟡 | Deducción razonable, sin prueba directa |
| ❓ | No se sabe |

## 1. Lo más importante: falta una ROM

El H8/532 del JD-800 tiene **32 KiB de ROM adentro del propio chip**. Ese contenido no está en `roms/`.

- ✅ SN: los pines de modo (MD0 y MD1 a masa, MD2 a +5 V) eligen el modo 4, que usa la ROM interna.
- ✅ FW: nuestro dump no tiene vectores de arranque. En el offset 0 hay canciones demo.
- ✅ FW: el programa llama al sistema operativo con `TRAPA` (más de 100 llamadas en el código trazado). Ese sistema operativo no está en el dump.
- ✅ FW: en el código trazado nadie programa las voces del EP ni del TVF. 🟡 Entonces el motor de voces también estaría en la ROM interna.
- MAME registra esa ROM (`r15199765.ic36`) como no volcada.

**Consecuencia:** hace falta reemplazarla. Desde el 17/12/2026 el firmware arranca con un sistema operativo propio, ver [arranque.md](arranque.md).

### Cómo se reemplaza

No tenemos acceso a un JD-800 real ni hay volcado publicado, al menos hasta el 16/12/2026. El 17/12/2026 se eligió escribir un reemplazo. El inventario de lo que falta está en [rom-interna.md](rom-interna.md):

- **Sistema operativo:** reconstruible.
- **Control de efectos:** no falta, está en nuestra ROM.
- **Motor de voces** (asignación, envolventes, LFOs): hay que reconstruirlo con el 990 como referencia. No va a ser el código original del 800.

## 2. Mapa de memoria de la CPU

Las direcciones son `página:offset`.

| Dirección | Qué hay | Estado |
|---|---|---|
| `0:0000-7FFF` | ROM interna del H8/532: vectores, sistema operativo, 🟡 motor de voces. **Falta** | ✅ SN que existe |
| `0:8000-9FFF` | RAM compartida entre las dos ROMs (hay estructuras de 42 bytes) | ✅ FW que se usa; 🟡 tamaño, chip y que sea compartida |
| `0:A000-A00F` | H8/330 del panel, por su RAM de doble puerto | ✅ FW + SN (4 líneas de dirección) |
| `0:B000-B07F` | EP (MB87731A), reproductor de samples | ✅ FW: `B03C-B03E` y `B007` coinciden con los registros de lectura de ondas de JADE |
| `0:C000-C209` | Teclado (🟡 SSC1000): el arranque le carga tablas de velocidad, ver [arranque.md](arranque.md) | ✅ FW el acceso |
| `0:E000-E007` | DSP de efectos: coeficientes | ✅ FW el acceso; 🟡 el significado |
| `0:E010-E017` | DSP de efectos: carga de microcódigo (dirección, 3 bytes de dato, bit de ocupado) | ✅ FW |
| `0:F103-F113` | Registros del gate array IC13 | ✅ FW que se inicializan; ❓ función de cada uno |
| `0:F104` / `0:F105` | LCD: datos / comandos | ✅ FW: secuencia de inicio de un HD44780 |
| `0:FB80-FF7F` | RAM interna de la CPU | ✅ JADE |
| `0:FF80-FFFF` | Registros internos de la CPU | ✅ JADE + FW |
| `1:0000-FFFF` | ROM, offset `0x10000`: programa principal | ✅ FW |
| `2:0000-FFFF` | ROM, offset `0x20000`: patches y datos | ✅ FW |
| `3:0000-FFFF` | ROM, offset `0x30000`: tablas, microcódigo y código de efectos | ✅ FW |
| `4:0000-FFFF` | ROM, offset `0x00000`: canciones demo | ✅ FW: los punteros caen justo en cada canción |
| `C:0000-7FFF` | SRAM con batería: patches del usuario | ✅ FW el uso; 🟡 el rango |
| `D:0000-7FFF` | RAM de trabajo | ✅ FW: el arranque la borra entera |
| `E:0000-` | Tarjeta DATA | ✅ FW: ahí busca el texto `RolandJD-800` |
| TVF | ❓ Dirección desconocida | Probablemente sólo la use la ROM interna |

**Contradicción con MAME:** MAME ubica esta ROM en `C0000-FFFFF`. El firmware no cierra con eso: escribe variables en la página D y lee sus propias tablas de saltos desde la página 1.

### El archivo `JD-800 (1.03).bin`

262.144 bytes. El SHA-256 coincide con el de `CLAUDE.md` (que lo nombra `JD-800_1.03.bin`).

| Offset | Contenido |
|---|---|
| `00000-077FF` | Canciones demo |
| `08000-0FFFF` | Vacío (`FF`) |
| `10000-1F0BF` | Programa y textos. En `1EBA8`: `Roland JD-800   ver 1.03`. Arranca con 8 saltos, 🟡 uno por tarea |
| `20000-2B7FF` | 64 patches, setups y patches de demo |
| `2B800-2FFFF` | Vacío |
| `30000-3A5FF` | Tablas, dos programas del DSP (desde `30FC8` y `31400`) y código |
| `3A600-3FFFF` | Vacío |

Cobertura: seguí unas 10.000 instrucciones desde los 8 puntos de entrada y la tabla de la página 3. Es parcial, y alguna tabla de saltos quedó mal delimitada. Que algo "no aparezca" no prueba que no exista.

## 3. Los chips

| Chip | Parte | Función | En JADE |
|---|---|---|---|
| IC36 | H8/532, cristal de 20 MHz | CPU principal | Sí, el núcleo `H8_532` |
| IC5 | H8/330, ROM interna de 16 KiB sin volcar | Sliders, botones, encoder, LEDs, bender | No |
| IC13 | HG62E11B23FS | Gate array: direcciones, interrupciones, LCD | No |
| IC24 | MB87731A | EP, reproductor de samples | **Sí, mismo número de parte** |
| IC23 | MB87424A | TVF, filtro | **Sí, mismo número de parte** |
| IC22 | TC24SC220AF-001 | Mezcla y ecualizador | No |
| IC21 | TC23SC260AF-002 | DSP de efectos, con 64K × 24 bits de RAM | No |
| IC11 | SSC1000 | Escaneo del teclado | No |
| IC28 | HG62E11B24FS | Interfaz de tarjeta DATA | No |
| 3 × MB838000 | 3 MiB | ROMs de ondas | Se usan las del 990, ver [ondas.md](ondas.md) |

El camino del audio: EP → TVF → IC22 → IC21 (ida y vuelta) → DAC. IC22 está en el medio, así que hace falta al menos un reemplazo simple para el primer sonido.

**Corrección a `CLAUDE.md`:** el EP es el mismo chip, pero los efectos **no** son los dos CSP del 990.

### Efectos: mejor de lo esperado

- ✅ FW: el microcódigo del DSP está en nuestra ROM, en palabras de 24 bits. No hay que inventar los algoritmos.
- ✅ JADE: el CSP del 990 también usa instrucciones de 24 bits y coeficientes aparte.
- ❓ No está probado que los dos entiendan el mismo juego de instrucciones. El protocolo de carga es distinto.

### Ondas

Resuelto en la fase 2, ver [ondas.md](ondas.md). Las 108 ondas del 800 están en las ROMs del 990, con la misma numeración.

## 4. Qué se reutiliza de JADE

Base: [dsp56300/gearmulator](https://github.com/dsp56300/gearmulator), commit `5be4337`, GPL v3.

### Tal cual

| Pieza | Dónde (en `gearmulator/source/`) |
|---|---|
| CPU H8/532 con ROM interna, timers, serie y A/D | `cpu/h8500/` |
| EP | `ronaldo/custom_chips/ep/` |
| TVF | `ronaldo/custom_chips/tvf/` |
| Descifrado de ROMs de ondas | `ronaldo/common/romDescramble.h` |
| LCD HD44780 | `framework/hardwareLib/` |
| Audio, MIDI, VST3, standalone | `framework/` |

No hace falta portar Nuked-SC55: JADE ya trae el H8/532 y lo usa en `ronaldo/88emu`. Pendiente conocido de ese núcleo: no modela el DTC (copias automáticas de memoria).

### Hay que adaptar

| Pieza | Por qué |
|---|---|
| Placa (`jadeLib/jade.cpp`) | Otro mapa de memoria y otras interrupciones. `88emu/.../sc55Board` sirve de modelo por ser un H8/532 |
| Carga de ROMs | Firmware del 800 más ondas del 990 |
| SysEx, estado e importación | Otro formato de patch |
| Interfaz | Dos LCD (22 × 2 y 16 × 2) y sliders, no la pantalla gráfica del 990 |
| CSP | Sólo si se confirma parentesco con el DSP del 800 |

### Hay que escribir

- Gate array IC13.
- Reemplazo funcional del H8/330: hay que deducir su protocolo del firmware principal.
- Mezclador IC22 y DSP IC21.
- Teclado (SSC1000) y tarjeta DATA: se pueden dejar como "no conectado" al principio.

### No sirve

- El coprocesador ISP del H8/570: el H8/532 no lo tiene.
- Los `firmwareHacks` de JADE: están atados a direcciones del firmware del 990.

## 5. Estado de la compilación de JADE

Compilado con Visual Studio 2022 (MSVC 14.37) y CMake 4.4.4, sin modificar el código.

| Prueba | Resultado |
|---|---|
| Consola de prueba, VST3 y standalone | Compilan. El VST3 y el standalone todavía no se abrieron |
| Consola con las ROMs del 990 | Arranca el firmware 1.05 y genera 4 demos con audio |
| Velocidad | 402 % de tiempo real en un i5-1155G7 |
| Tests de la CPU H8/500 | 8 de 9 pasan |

El test que falla es `h8500_test_frt` (timers), con 10 errores. **Causa comprobada:** `cpu/common/device.hpp:16` lee los bytes alto y bajo en una misma expresión, y C++ no garantiza el orden. Con este compilador se lee primero el bajo, y estos timers necesitan lo contrario. En una copia temporal con el orden fijo pasan las 49 verificaciones. Hasta ahora no molesta: el sistema operativo de reemplazo no usa esos timers.

Para compilar con 8 GB de RAM hay que limitar los procesos: `/m:1 /p:CL_MPCount=3`. El plugin tarda unos 17 minutos.

## 6. Los 3 riesgos más grandes

| # | Riesgo | Prueba barata |
|---|---|---|
| 1 | **Falta la ROM interna del H8/532.** El motor de voces va a ser una reconstrucción | Reemplazar primero el sistema operativo y ver si el firmware arranca, ver [rom-interna.md](rom-interna.md) |
| 2 | **Los chips de efectos (IC21 e IC22) no están emulados** | Desensamblar los dos microprogramas con el decodificador del CSP de JADE y ver si el resultado tiene sentido |
| 3 | ~~Las ondas del 990 podrían no ser idénticas~~ | **Muy reducido en la fase 2.** Queda sin comparar contra un volcado de las ROMs de ondas del 800 |

Riesgo menor: el H8/330 del panel tampoco está volcado, pero su protocolo se puede deducir del firmware principal.

## 7. Fuentes

- [Página de Jade](https://theusualsuspects.io/downloads/jade): cuenta que abrieron el H8/570.
- Firmware `roms/JD-800 (1.03).bin`, sólo lectura.
- Service notes en `docs/referencias/` (no se versiona). La copia no incluye la lista de partes.
- Código de JADE, commit `5be4337`.
- [Driver del JD-800 en MAME](https://github.com/mamedev/mame/blob/master/src/mame/roland/roland_jd800.cpp): números de ROM y estado de los volcados.
