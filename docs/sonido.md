# Fase 5: primer sonido

17/12/2026.

Una nota MIDI suena con la onda correcta y afinada. Corren a la vez el firmware del 800 (1.03) y el del 990 (1.05), y entre los dos hay un puente nuestro. Por qué se hizo así: `motor-de-voces.md`.

```
            Placa (JD-800)                     Puente                      Jade (JD-990)
 nota ──► 0:8024  buzón de voces  ──► nota, soltar, cortar todo ──► MIDI  ─┐
          0:9360  pedal, bender…  ──► control MIDI              ──► MIDI  ─┼─► audio
          D:3DA2  patch editado   ──► convertir, mandar cambios ──► SysEx ─┘
```

## Cómo usarlo

Con loopMIDI abierto:

```powershell
& "build/emulador/Release/jd800_vivo.exe" "roms/JD-800 (1.03).bin" "roms/roms del 990"
```

La barra espaciadora toca un Do. También suena con lo que llegue al puerto `JD800 IN`, por el canal 1. `--grabar archivo.wav` guarda lo que se oyó.

## Decisiones del puente

- **Patch:** cada ms se compara el patch en edición con el último convertido. Si cambió poco, se mandan sólo esos bytes. Si cambió mucho, va entero.
- **Notas detrás del patch:** en JADE las notas se adelantan al SysEx. El puente las retiene hasta que el 990 tiene el patch nuevo, 1 segundo como máximo.
- **Patch en memoria:** la parte común empieza con dos bytes propios. Los bytes 49 y 95 del SysEx no se guardan y el firmware manda 0.

| Dirección | Contenido | Valores |
|---|---|---|
| `0:9361` | Pedal | 0 o 1 |
| `0:9362` | Bender | -255 a 255, palabra con signo |
| `0:9364` | Aftertouch | 0 a 127, palabra |
| `0:9366` | Modulación | 0 a 127, palabra |

Son de la parte 1. Las siguientes están cada 22 bytes.

## Qué se comprobó

`prueba_sonido`, con los dos firmwares reales (tarda unos 15 s):

| Prueba | Resultado |
|---|---|
| Muestra que lee el chip, 108 ondas x 3 notas | 324 de 324 |
| Afinación por registro, las mismas | Todas a menos de 22 cents. Los desvíos se explican en `motor-de-voces.md` |
| Afinación por audio, Syn Saw 1, notas 36 a 84 | Menos de 1 cent |
| Demora de la nota, sin contar la placa de audio | 4 a 5 ms |
| Los 64 patches de fábrica llegan enteros al 990 | 64 de 64 |
| Pedal, bender a ±12 semitonos, cortar notas, cutoff con la nota sonando | Bien |
| Nota pegada a un cambio de patch | Espera y suena |

`prueba_control` compara además el patch leído de la memoria con el que manda el firmware por SysEx: 64 de 64.

En vivo, por loopMIDI, con arpegio y acorde de 4 notas: 6 corridas de 16 s sin cortes, con 45 ms de cola de audio. Con 30 ms había un corte cada tanto.

## Qué falta

- Modo Multi y Special: resueltos después, ver [multi.md](multi.md).
- Master Tune, modulación, aftertouch y efectos: resueltos en la fase 6, ver `sinte-completo.md`.
- Los sliders avanzan cada 80 ms aproximadamente (`motor-de-voces.md`).
- El puente enlaza las bibliotecas de JADE ya compiladas en `gearmulator/temp`. Hay que compilar JADE en Release antes.
