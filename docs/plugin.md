# Plugin: VST3 y standalone (fase 7)

✅ verificado · 🟡 supuesto

## Cómo está armado

```
 DAW ─ processBlock ─► Procesador ──pide muestras──► hilo "JD800" (BoardThread, de JADE)
        (JUCE)            │   ▲                           │
                          │   └── audio a 44100 Hz ◄──────┤  Motor: Placa (800) + Puente + Jade (990)
                          └── convierte a la frecuencia   │
 Ventana ─ botones y LCD ─────────────────────────────────┘
```

| Archivo | Qué hace |
|---|---|
| `emulador/src/motor.*` | El sinte entero sin JUCE: arranque, MIDI, guardar y recuperar |
| `plugin/src/procesador.*` | Audio, MIDI y estado hacia el DAW |
| `plugin/src/ventana.*` | El panel: sliders, luces, LCD, botones y teclado ([panel.md](panel.md)) |
| `plugin/tests/prueba_plugin.cpp` | Carga el VST3 compilado como lo haría un DAW |
| `plugin/tests/prueba_ventana.cpp` | Lo que un DAW no ve: ajustes, estado y panel |

JUCE 7.0.10 es el que trae JADE, usado bajo GPL v3. JADE sigue sin modificar.

## Compilar e instalar

Desde la raíz, con JADE ya compilado en Release (`hardware.md`):

```
cmake -S plugin -B build/plugin
cmake --build build/plugin --config Release --target JD800_VST3 JD800_Standalone prueba_plugin -- -m:1 -p:CL_MPCount=2
```

✅ FL Studio 20 no encontró el VST3 en una carpeta agregada a mano. Hay que copiar `GB-800.vst3` a `C:\Program Files\Common Files\VST3`, con FL cerrado.

La primera vez el plugin pide la carpeta de las ROMs. Las reconoce por contenido, hasta dos subcarpetas adentro. Guarda sólo la ruta, en `%APPDATA%\Garyware`. Si encuentra la de antes (`GD-800.ajustes` en esa carpeta, o `%APPDATA%\Emulador JD-800`), la pasa sola.

## Nombre

Se llama **Garyware GB-800**. Antes fue Emulador JD-800 y, hasta la versión 0.9.0, GD-800. Los códigos internos (`Ejdx` y `Jd80`) no cambiaron, así los proyectos guardados lo siguen encontrando. ✅ En FL hace falta buscar plugins una vez (Options, Manage plugins, Find plugins): antes de eso, un proyecto viejo avisa que falta "Emulador JD-800"; después abre entero.

## Qué se guarda en el proyecto

✅ Delante de la memoria del 800 van 5 bytes: `G D 8 01` (quedó así del nombre GD-800, y no se cambia para que los proyectos abran) y el color de las pantallas (0 naranja, 1 verde, 2 azul). Un proyecto sin esa marca es de antes del cambio de nombre y abre en naranja.


✅ La memoria con batería del 800 (`C:0000-7FFF`) conserva los 64 patches, el patch elegido, la afinación y los ajustes MIDI. No conserva el patch que se está editando.

```
 proyecto = diferencias con la memoria de fábrica + diferencias del patch en edición
 al abrir:  firmware ─► memoria de fábrica ─► + diferencias ─► arranca el 800 ─► + edición
```

- Los 64 patches están desde `C:15A4`, de 382 bytes cada uno. El que se edita está en `D:3DA4`, en el mismo orden.
- El proyecto no lleva los patches de fábrica: se recalculan con el firmware. ✅ Buscados en el `.flp` guardado, no aparecen.
- No se guarda en qué menú estaba la pantalla: abre en la principal.
- ✅ Desde el modo Multi el estado es la versión 2: suma un byte con el reparto MIDI y el modo. Si está en Multi, lleva también las diferencias de los 5 patches y del kit. Los proyectos de antes abren igual.

## El colchón de 10 ms

✅ Al cambiar de patch, JADE recompila los programas de los chips de efectos en otro hilo. Mientras tanto, unos 20 ms, los corre con un intérprete que cuesta unas cuatro veces más.

| Bloque | Sin colchón | Con 10 ms |
|---|---|---|
| 128 | 41 de 2757 tarde | 0 |
| 256 | 18 de 1379 tarde | 0 |
| 512 | 1 de 690 tarde | 0 |

El sinte corre 10 ms adelantado en su propio hilo. El plugin le avisa esa demora al DAW.

## Qué se comprobó

`ctest`: 10 de 10, contando las dos pruebas que sumó la fase 8 y la del modo Multi. `prueba_plugin`, con el VST3 compilado:

| Prueba | Resultado |
|---|---|
| 44,1 / 48 / 88,2 / 96 / 192 kHz | La a 440,1-440,3 Hz |
| Bloques de 1 a 8192 | Audio idéntico, muestra por muestra |
| Guardar y reabrir | Mismo estado y mismo sonido |
| Estado dañado | Avisa, no se cuelga, y después abre uno bueno |
| Una instancia en tiempo real | 0 bloques tarde de 937 |
| Abrir y cerrar 20 veces | Bien |

Varias instancias, bloques de 512 a 48 kHz, en esta PC (i5-1155G7). Dos corridas:

| Instancias | Bloques tarde |
|---|---|
| 2 | 0 de 1874 en las dos |
| 3 | 0 y 4 de 2811 |
| 4 | 4 y 15 de 3748 |

En FL Studio 20.6.2: lo reconoce como sintetizador, toca, guarda el proyecto, lo reabre en un FL recién abierto con un cambio que no se había grabado con WRITE, y exporta a WAV. CPU entre 9 y 18 %.

**Defecto encontrado ahí y corregido:** la primera nota salía 30 ms tarde. Al dar play, FL reinicia el plugin, y éste mandaba 32 mensajes de silencio por el cable MIDI emulado, que lleva uno por ms. Ahora suelta sólo las teclas apretadas.

**Otro defecto encontrado en FL y corregido:** un clic muy rápido contaba dos veces, y Part > saltaba de la parte 1 a la 3. JUCE vuelve a hundir el botón para que el clic se vea, y eso llegaba al 800 como otro clic. Lo cubre `prueba_ventana`.

## Límites

- En FL, con el canal en el Master, las notas salen unos 18,5 ms después de la grilla. Son 10 del colchón y el resto del propio sinte. FL no los compensó. No se probó en una pista del mezclador.
- Con 3 o más instancias y cambios de patch puede haber cortes. Conviene subir el buffer o pasar pistas a audio.
- El plugin recibe en el canal MIDI que tenga puesto el 800: 1, salvo que se cambie en su menú MIDI.
- Se automatizan los 55 sliders (desde la fase 8, ver [panel.md](panel.md)). Los botones, PALETTE, VALUE y la perilla de ondas no.
- El standalone se probó abriendo la ventana y usando los botones. No se midió su salida de audio, ni se probó con el editor web.
- Modo Multi: una sola salida estéreo, y el ecualizador del patch sólo actúa en la parte 1. Ver [multi.md](multi.md).
- Al exportar por línea de comandos, FL se trabó 2 veces el 19/12/2026, siempre con el mismo proyecto de prueba. Después salieron 60 exportaciones seguidas sin trabarse, 23 de ese proyecto. Causa desconocida: no se sabe si es de FL o del plugin.
- A batería rinde menos: hubo bloques tarde ya con 2 instancias, igual en la versión de antes de Multi.
- Sin ASIO en el standalone: el SDK de Steinberg no viene con JADE. Usa el audio de Windows.
