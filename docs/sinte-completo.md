# Fase 6: sinte completo

17/12/2026.

Los 64 patches internos suenan sin colgarse, con sus tones, 24 voces, filtro, envolventes, LFOs y efectos. Para escucharlos: `salida/fase6/escuchar.html`.

El motor de sonido es el JD-990 de JADE (`motor-de-voces.md`). Esta fase agregó al puente el Master Tune, la recarga de efectos que se explica abajo y el envío de un patch por vez. También tres pruebas.

## Los 64 patches (`prueba_patches`)

Cada patch recibe un Do y después un acorde de 4 notas.

| Prueba | Resultado |
|---|---|
| Suenan | 64 de 64 |
| Cada tone activo enciende una voz con la muestra que pide el patch, y no sobra ninguna | 64 de 64 |
| Se apagan al soltar | 64 de 64. El más largo, `2-way Slide`, tarda unos 9 s |
| No saturan | 64 de 64 |

Dos cosas que parecían errores y no lo son:

- **Portamento** (`Wet Bass`, `Face Bass`): la nota arranca a la altura de la anterior y usa la muestra de esa zona.
- **Zumbido a -77 dB** en `Rockin' Wire` y `Backwards *60's`: lo hace la cadena de efectos, también antes de tocar. No sabemos si un 800 real lo tiene.

## Cada parte del motor (`prueba_sinte`)

Los cambios se hacen por SysEx en el 800, y el resultado se mide en el 990 o en el audio.

| Parte | Medido |
|---|---|
| Master Tune en 30, 50 y 70 | La a 434,9, 439,9 y 445,0 Hz. El LCD del 800 dice 445,1 con 70 |
| Voces | 24 a la vez, afinadas. La nota 25 reemplaza a una sola |
| Filtro | Pasabajos -55 dB en agudos, pasaaltos -29 dB en graves, pasabanda y resonancia responden |
| Envolventes | Ataque y release se alargan con el valor. La del filtro y la de altura responden |
| LFO 1 y 2 | Mueven altura. El LFO 1 se probó además en volumen y filtro |
| Modulación y aftertouch | 0 cents en reposo, vibrato a fondo |
| Distorsión, phaser, espectro, enhancer, chorus, delay, reverb | Cada uno cambia el sonido, y al apagarlos vuelve a ser idéntico |

Esto prueba que cada parámetro **llega y actúa**. No prueba que suene igual que un 800: eso es la fase 8.

## Resistencia (`prueba_larga`)

Notas, cambios de patch, ediciones y controles al azar, sin parar. Cada 10 s se sueltan las manos y se revisa.

Cuatro corridas con semillas distintas (990, 2, 3 y 4), 196 minutos emulados en total:

| | Resultado |
|---|---|
| Notas / cambios de patch / ediciones | 62.369 / 13.571 / 29.341 |
| Notas pegadas | 0 en 960 revisiones |
| Patches perdidos | 0 |
| Veces que quedó mudo | 0 |

`ctest` corre una versión de 3 minutos.

## El sonido que quedaba trabado

Las primeras corridas largas fallaron: cada tanto quedaba un valor constante en la salida y el canal derecho sonaba mal, aunque se cambiara de patch.

✅ Causa, seguida instrucción por instrucción: una carrera dentro del firmware 1.05 del 990. Dos tareas usan la misma variable, `8:8094`.

```
tarea que carga el patch            tarea de efectos
8094 = 5      (banda 5)
8093 = 52     (qué hay que hacer)
── se le acaba el turno ──────►
                                    8094 = 7   (3:8C6F, interruptores del grupo A)
◄─────────────────────────────
TRAPA #2      (avisa)
                                    lee 8094: banda 7   (3:6D0F)
```

Las bandas van de 0 a 5. Con 7, la tabla `4:724A` devuelve la lista de otro efecto (`0DD 0DE 0DF 0D8 ...`) y el firmware escribe encima de su programa. Esas instrucciones se cargan sólo al arrancar, así que el daño no se va.

🟡 Un 990 real debería poder hacer lo mismo, porque es su firmware. No hay cómo comprobarlo acá.

**Solución**, en `Puente::atenderEfectos`:

1. De las 768 instrucciones del primer chip de efectos, 688 no cambian nunca (medido con 4500 ediciones). Si cambia una, hubo daño.
2. El puente espera a que no haya teclas apretadas, 5 s como máximo.
3. Pasa el 990 a modo Performance y vuelve a modo Patch. Eso recarga el programa. Tarda 1,4 s, y las notas que lleguen se tocan al terminar.

Verificado forzando la carrera en una copia instrumentada: 40 daños, 40 recargas, ninguno quedó mal. En las cuatro corridas largas de arriba el daño no apareció. JADE y el firmware no se modifican.

Límite: sólo se detecta el daño en instrucciones fijas. Si la carrera deja otra cosa mal, por ejemplo una banda del espectro con el nivel de otra, no se nota hasta el próximo cambio de patch.

## Qué falta

- Modo Multi y Special: resueltos después, ver [multi.md](multi.md).
- Los patches contra un 800 real: ver [comparacion.md](comparacion.md), que cuenta qué se pudo comparar.
- El ecualizador general: resuelto en la fase 8. Es el filtro de MIX OUT.
- Si dos cambios de patch llegan muy seguidos, el 990 recibe sólo el último. Antes se le armaba una cola de segundos que demoraba las notas.
- Con muchas notas fuertes a la vez la salida puede llegar al tope (pico 1,00 en la prueba larga).
- Guardar la memoria con batería: resuelto en la fase 7, ver [plugin.md](plugin.md).
