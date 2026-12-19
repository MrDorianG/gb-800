# Fase 4: control por MIDI y panel

17/12/2026.

El editor web de midilifecrisis se conecta al emulador como si fuera un JD-800 real. Al arrastrar el cutoff del tone C de 37 a 90, el valor dentro del firmware pasó por 48, 69 y 80 y quedó en 90.

```
 editor web ──► loopMIDI "JD800 IN"  ──► jd800_vivo ──► firmware 1.03
 (Chrome)   ◄── loopMIDI "JD800 OUT" ◄──            ◄── D:3DA2 patch en edición
```

Hacen falta **dos** puertos. Con uno solo, lo que manda el sinte le volvería a entrar.

## Cómo usarlo

1. Abrir loopMIDI, con los puertos `JD800 IN` y `JD800 OUT`.
2. Correr el emulador:

```powershell
& "build/emulador/Release/jd800_vivo.exe" "roms/JD-800 (1.03).bin"
```

3. En el editor, *MIDI Connection*: Output `JD800 IN`, Return `JD800 OUT`, Controller Input `No keyboard input`, y *Apply*.

Las teclas del panel aparecen en pantalla. `--puertos` lista los puertos, y `--entrada` y `--salida` eligen otros.

## Formato SysEx (leído del firmware, `0x11144` y `0x11222`)

```
 F0 41 10 3D 12 00 01 05 5A 20 F7
 │  │  │  │  │  └──┬───┘ │  │  └ fin
 │  │  │  │  │     │     │  └ suma de control
 │  │  │  │  │     │     └ dato: 90
 │  │  │  │  │     └ dirección: cutoff del tone A
 │  │  │  │  └ 12 = escribir, 11 = pedir
 │  │  │  └ modelo: JD-800
 │  │  └ unidad 17 (se cuenta desde 1; en el mensaje va 10 hexadecimal)
 │  └ Roland
 └ inicio
```

El patch en edición mide 384 bytes: 96 comunes y cuatro tones de 72. El cutoff es el byte `25` (hexadecimal) de cada tone.

| Tone | Dirección del cutoff | En memoria |
|---|---|---|
| A | `00 01 05` | `D:3E27` |
| B | `00 01 4D` | `D:3E6F` |
| C | `00 02 15` | `D:3EB7` |
| D | `00 02 5D` | `D:3EFF` |

**Comportamiento del original:** si la suma de control está mal, el firmware avisa y aplica el dato igual (`0x110D4`). No es un error del emulador.

## Panel

- **Sliders:** tres bytes, `80`, número y valor. El cutoff es el `08`. El primer movimiento puede no hacer nada: la regla exacta está en [panel.md](panel.md).
- **Botones nuevos:** `18` Exit, `19` + / Yes, `30` − / No, `1E` y `1F` parámetro siguiente y anterior, `2D` Single, `0E` banco 1, `26` patch 1.
- ✅ Todos los números de sliders, botones y luces se identificaron en la fase 8: [panel.md](panel.md).

## Qué se comprobó

| Prueba | Resultado |
|---|---|
| `prueba_nucleo`: velocidad del cable MIDI (3,125 bytes por ms) | Bien |
| `prueba_control`: SysEx, otra unidad, suma mal, slider, LCD, pedidos de datos | Bien |
| `prueba_puertos`: ida y vuelta por loopMIDI, tres veces seguidas con el editor cerrado | Bien |
| Editor web: conexión, nombre del patch, ondas, cutoff | Bien |

Con el editor abierto, `prueba_puertos` puede fallar: los dos hablan por el mismo cable y se mezclan las respuestas.

## Qué falta

- Guardar la memoria con batería: resuelto en la fase 7, ver [plugin.md](plugin.md).
- Transferencia de bancos completos, sin probar.
- El sonido: resuelto en la fase 5, ver `sonido.md`.
