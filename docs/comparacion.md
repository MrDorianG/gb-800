# Fase 8: comparación con grabaciones y con el manual

17/12/2026. ✅ verificado · 🟡 supuesto

## Contra qué se comparó

**20 MP3 de polynominal.com** (`docs/referencias/polynominal/`, no se publican). La página es del JD-800, pero **no dice con qué aparato se grabó cada uno**, y hay pruebas de que no todos salen de un 800:

- `xplfo` recorre las formas de onda de un LFO. Entre ellas hay una senoidal y, al final, un movimiento errático suave. ✅ El 800 tiene cinco formas (TRI, SAW, SQU, S/H, RND) y ninguna es ésas. El 990 y otros Roland posteriores las tienen.
- 🟡 `XPlpf` comparte el prefijo "XP", así que tampoco se usó como referencia.

No encontramos los 64 patches grabados en limpio de un 800 real. Por eso **el sonido de un patch completo no se comparó con un 800**.

**El manual del JD-800**, que sí es una referencia segura: publica en Hz, ms, segundos y dB lo que hace cada parámetro.

## Las 108 ondas

`pcm1` a `pcm10` tocan las ondas de 1 a 108 en Do4. Se buscó la forma de onda de cada una de las nuestras dentro de la grabación de su grupo.

```
 firmware 800 ─► puente ─► 990 ─► onda N, Do4 ─┐
                                               ├─► ¿cuánto se parecen, punto por punto?
 grabación pcmN.mp3 ───────────────────────────┘     1 = iguales, 0 = nada que ver
```

| Medida | Resultado |
|---|---|
| Parecido de 0,99 o más | 86 ondas |
| De 0,97 o más | 99 ondas |
| Orden | El mismo que nuestra tabla, salvo el par 90-91, donde la 91 no se pudo ubicar |
| Afinación, con tramos de 100 ms | 0,06 cents de diferencia |
| Brillo, de 80 Hz a 16 kHz | Menos de 1 dB de diferencia en cada banda |

Esto confirma por un camino independiente lo que en la fase 2 se había deducido de los nombres: la numeración y los samples son los que corresponden. Límite: con tramos cortos, dos ondas simples distintas también pueden parecerse (mediana 0,81 con una onda equivocada). Con tramos de 100 ms la equivocada da 0,31.

## Cada diferencia

| Diferencia | Causa |
|---|---|
| Nada por encima de 16 kHz en la grabación | ✅ El MP3 corta ahí |
| Las ondas 80, 81, 83, 88, 91 y 93 dan entre 0,63 y 0,95 | 🟡 Son sonidos muy cortos: queda poco para comparar |
| La 98 da 0,76 | 🟡 Es ruido, que el MP3 no conserva punto por punto. **Sin confirmar** |
| Los primeros 8 ms de cada nota pasan acelerados en muchas ondas | **No explicada**, ver abajo |
| Reverb un 25 % más larga que lo que dice el manual, en todos los valores | **No explicada**, ver abajo |
| Chorus lento (0,5 y 1 Hz) un 5 % más rápido que lo que dice el manual | **No explicada** |

### El arranque de las notas en la grabación

Durante unos 8 ms la onda nueva se lee con la velocidad que tenía la anterior. Después salta a la suya y coincide con la nuestra.

```
 velocidad    onda 88 ──────┐
 de lectura                 │ 8 ms
                            └────── onda 89
              nota nueva ►│
```

✅ La aceleración medida es el cociente entre las velocidades de las dos ondas:

| Onda | Medida | Anterior / actual |
|---|---|---|
| 51 | 1,95 | 1,96 |
| 56 | 3,12 | 3,11 |
| 77 | 3,21 | 3,24 |
| 89 | 5,96 | 5,92 |
| 100 | 2,77 | 2,75 |
| 103 | 2,54 | 2,53 |

🟡 Parece una voz que se reutiliza antes de recibir su afinación nueva. Nuestro motor no lo hace, ni siquiera en modo Solo con las notas encadenadas. **No se corrigió**: no sabemos si esa grabación es de un 800, y copiarlo sería ajustar a oído. Entre notas de la misma onda y cercanas casi no se notaría.

### El tiempo de la reverb

El manual da el tiempo en segundos, pero no dice cómo lo mide. Lo habitual es el **TR60**: cuánto tarda el sonido en quedar 60 dB más bajo que al soltar la nota.

```
 nivel ─┐
        │╲   la reverb cae en línea recta en dB...
        │ ╲
        │  ╲ -5 dB ┐
        │   ╲      │ ...así que se mide un tramo de 30 dB (T30)
        │    ╲     │ y se estira a 60
        │     ╲-35 ┘
        │      ╲
        └───────╲──── piso de ruido
```

| Manual | Contando hasta -60, una nota | Contando, un acorde | Caída (T30), una nota | Caída (T30), un acorde |
|---|---|---|---|---|
| 1 s | 1,01 | 1,57 | 1,26 | 1,31 |
| 2 s | 1,95 | 2,84 | 2,49 | 2,51 |
| 4 s | 3,84 | 5,37 | 5,00 | 4,95 |
| 7 s | 6,99 | 9,17 | 8,90 | 8,73 |

- **Contar directo hasta -60** no da una medida firme. Con una nota coincide con el manual por casualidad: el piso de ruido de los 18 bits queda justo 60 dB abajo, así que la cuenta termina donde se acaba la señal. Con un acorde hay margen, pero el arranque incluye el sonido directo y el resultado depende de eso.
- **La velocidad de la caída** sale igual con una nota y con un acorde: siempre 1,25 veces el manual, entre 1,24 y 1,26, de 1 a 7 s.

✅ Cada paso del parámetro hace lo que el manual dice, con un factor fijo.
🟡 Un factor fijo apunta a que Roland mide de otra forma, por ejemplo hasta un umbral menor que 60 dB, y no a un parámetro mal pasado. Sin confirmar: no tenemos un 800 ni cómo midió Roland.

## Contra el manual (`prueba_manual`)

| Parámetro | Manual | Medido |
|---|---|---|
| Delay | 10, 40, 100, 200 y 600 ms | 0,05 ms más en todos |
| Reverb, Hall 1 | 1, 2, 4 y 7 s | 1,26, 2,52, 4,96 y 8,72 s |
| Chorus | 0,5, 1, 2 y 3 Hz | 0,53, 1,05, 2,00 y 3,03 Hz |
| Ecualizador, medios | ±12 dB | ±12,0 dB |
| Ecualizador, graves y agudos | ±12 dB | ±10,8 y ±10,2 dB en los extremos medibles. Son filtros de estante: el tope se alcanza más lejos |
| Master Tune en 70 | 445,1 Hz (LCD) | 445,0 Hz |

Con el chorus a 6 Hz el método de medición no alcanza.

## El ecualizador general

Estaba pendiente desde la fase 6. ✅ No es un ecualizador de los patches: es el **filtro de MIX OUT** (Bass, Mid y Treble, de -5 a +5), pensado para compensar el amplificador.

El 990 tiene el mismo control, así que el puente ahora lo pasa tal cual, sin agregar ningún filtro propio. También pasa las tres llaves maestras de efectos, que faltaban.

| | SysEx del 800 | Memoria del 800 | SysEx del 990 |
|---|---|---|---|
| Treble, Mid, Bass | `02 00 01` a `03` | `D:2806` a `2808` | `00 00 1A` a `1C` |
| Chorus, Delay, Reverb | `02 00 04` a `06` | `D:2809` a `280B` | `00 00 0B` a `0D` |

Medido con cada control a +5: Bass +3,0 dB en 262 Hz, Mid +5,0 dB en 1 kHz, Treble +3,8 dB en 8,4 kHz. Con -5, lo mismo hacia abajo. Se guarda con el proyecto.

## Repetir la medición

`grabar_ondas` genera nuestras ondas y `herramientas/comparar/ondas.py` las compara. Los MP3 se pasan antes a muestras `float` con la frecuencia y los canales adelante.

## Qué falta

- Grabaciones de origen seguro de un 800 real, si es posible de patches de fábrica con notas conocidas. Servirían para el arranque de las notas, la reverb, el chorus, los LFO, el filtro y las envolventes.
