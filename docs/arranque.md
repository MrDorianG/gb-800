# Fase 3: el firmware 1.03 arranca

17/12/2026.

El programa principal original corre sobre la CPU H8/532 de JADE. La ROM interna que falta está reemplazada por un sistema operativo propio, en [emulador/src/nucleo.cpp](../emulador/src/nucleo.cpp). JADE no se modificó.

```
 src/consola.cpp   muestra el LCD y aprieta botones
 src/placa.cpp     memoria, LCD, panel, pila (chips del 800)
 src/nucleo.cpp    sistema operativo de reemplazo (TRAPA)
 JADE              CPU H8/532 y controlador del LCD
```

## Compilar y correr

```powershell
cmake -S emulador -B build/emulador -G "Visual Studio 17 2022" -A x64
cmake --build build/emulador --config Release -- -m:1 -p:CL_MPCount=3
build/emulador/Release/prueba_nucleo.exe
build/emulador/Release/jd800_consola.exe "roms/JD-800 (1.03).bin" 10 --prueba
```

`--prueba` entra al modo de prueba de fábrica, que es donde el firmware muestra `Roland JD-800   ver 1.03`. En el arranque normal muestra `Roland Synthesizer JD-800`.

## Cómo funciona una llamada

```
 tarea del firmware           página 0 (nuestra)          C++
 TRAPA #2  ─────────────►  guarda PC, CP y SR en la pila
                           TRAPA #15  ─────────────────►  guarda registros,
                                                          atiende la llamada,
                                                          elige la próxima tarea
 sigue la tarea elegida ◄── RTE  ◄──────────────────────  y carga sus registros
```

## Qué se comprobó

| Prueba | Resultado |
|---|---|
| Arranque hasta la pantalla normal | Sí |
| Versión en el LCD | `Roland JD-800   ver 1.03` |
| Carga de los 64 patches de fábrica por el propio firmware | Sí, el primero es `I-11:Millennium` |
| Los 64 números de botón, uno por uno | Ningún error del núcleo |
| 10 minutos emulados sin tocar nada | Ningún error del núcleo |
| Pruebas propias del núcleo | Reloj, prioridades, suspensión, secciones cerradas, MIDI |

## Supuestos del núcleo

| Supuesto | Apoyo |
|---|---|
| Gana la tarea de número más bajo | Así es en el 990. Además, el firmware lee la respuesta del motor de voces justo después de mandarle el mensaje: tiene que ejecutarse en el acto |
| El reloj cuenta de a 1 ms y es periódico | Las esperas del LCD y los 250 ms del *active sensing* MIDI dan valores normales |
| `#3` recibe y `#4` manda un byte MIDI | Probado en la fase 4: el editor web conversa con el firmware, ver [control.md](control.md) |
| Con varios eventos pendientes, se entrega el de número más bajo | Ninguno |
| Panel = tarea 3, tarea vacía = 6, recepción MIDI = 1 | Ninguno directo. Nadie les manda eventos por número en el código visible |
| `#7` y `#8` | Sin implementar: se cuentan y se ignoran |
| Ubicación de las pilas | Nuestra. Ninguna pasó de la mitad de su tamaño |

## Datos nuevos del hardware

- **Dos pantallas, un controlador:** 22 × 2 a la izquierda y 16 × 2 a la derecha (desde la columna 24).
- **Teclado:** `0:C000-C209`. El firmware le carga tablas de velocidad al arrancar. 🟡 Es el SSC1000.
- **Pila interna:** canal 0 del conversor A/D. La da por buena entre 2,7 y 3,5 V, con 🟡 fondo de escala de 5 V.
- **Panel:** en `A001` la cantidad de bytes y desde `A002` los datos. Un botón son dos bytes: `B0` apretado o `B1` suelto, y el número.
- **Memoria virgen:** si la suma de los primeros 32 bytes no coincide con `C:7544`, ofrece cargar los patches de fábrica.

### Botones identificados por lo que hacen en pantalla

| Números | Función |
|---|---|
| `0B 23 0A 09 21 08 0C` | Bancos 2 a 8 |
| `3E 3B 22 3A 39 20 38` | Patches 2 a 8 |
| `2C` | Multi |
| `10` / `11` | Patch Effect / Patch Common |
| `05` / `15` | MIDI / Tune-Function |
| `0D` / `3C` / `3D` | Copy / Write / Data transfer |
| `25` | Manual |
| `19` / `30` | + (Yes) / − (No) |
| `2E 2F 37` | LFO1: forma, offset, key trigger |
| `32 36 33` | LFO2: forma, offset, key trigger |
| `16` / `31` / `17` | WG: bender / aftertouch / tarjeta de ondas |
| `1A` / `1B` | TVF: modo / selección de LFO |
| `1C` / `1D` | TVA: dirección del bias / selección de LFO |
| `34` / `35` | Curva de velocidad / Hold |
| `0F` + `27`, y después `18` | Modo de prueba, sólo desde Multi |

## Qué falta

- Motor de voces: la tarea 4 sólo anota los mensajes.
- Bender, aftertouch y encoder. Los sliders están en [control.md](control.md).
- Guardar la memoria con batería: resuelto en la fase 7, ver [plugin.md](plugin.md).
