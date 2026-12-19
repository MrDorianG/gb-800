# GD-800: modo Multi

✅ verificado · 🟡 supuesto

## Para qué
Completar el 800: además de Single, que funcione Multi, con 5 partes (un patch cada una) y la Special Part (un sonido por tecla, para batería).

## Lo que pidió Gary
- Tocar **de a una parte**, la elegida, como con el teclado del original.
- Poder usar también un canal MIDI específico.

## Lo que se comprobó (prueba descartable con los dos firmwares, 19/12/2026)
- ✅ El firmware del 800 entra en Multi y separa las notas: canales 1 a 5 a las partes 1 a 5, y canal 10 a la Special Part. En el buzón `0:8024` la parte va de 1 a 6; en Single es 0.
- ✅ Pedal y bender se guardan por parte en `0:9360`.
- ✅ Se leen del 800, por su propio SysEx, los 5 patches en edición, los ajustes de cada parte y el kit. Los patches están en `D:3F22`, uno cada `17E`.
- ✅ El 990 en modo Performance recibe los 5 patches y toca cada uno por su canal. También recibe el kit (6524 bytes, 0 diferencias) y suena por el canal 10.
- ✅ Si los datos van muy seguidos, el 990 pierde tramos: con 30 ms entre mensajes faltaron 17 teclas del kit, con 80 ms ninguna.

## Diseño
**En la ventana**
- Cinco botones del 800 que hoy faltan: MULTI, PART ◄, PART ►, PART EDIT y SPECIAL SETUP. Los maneja el firmware, igual que el resto.
- Un botón propio, que sólo actúa en Multi, con dos posiciones:
  - **PARTE** (la de arranque): todo lo que llega, por cualquier canal, toca la parte elegida.
  - **CANALES**: cada canal toca su parte, como el MIDI IN del 800.

**En el sonido**
- Nivel, paneo, modo y nivel de efectos de cada parte pasan al 990. Chorus, delay y reverb son los de Multi; los del patch se ignoran, como en el 800.
- Los sliders editan la parte elegida.
- Single sigue exactamente igual que ahora.

**En el proyecto de FL**
- Se guardan el modo, la parte elegida, los patches y ajustes de cada parte, el kit y el botón PARTE/CANALES. Los proyectos viejos abren como siempre.

## Límites conocidos
- 24 voces entre todas las partes. Cómo las reparte el 800 no se comparó.
- Al entrar en Multi hay que mandarle todo al 990: a 80 ms por mensaje son unos 6 segundos. Al construir quedó así: la parte elegida suena a los 1,6 s y el kit termina a los 6.
- Una sola salida estéreo. La salida directa (DIR) suena sin efectos por la misma salida.

## No entra
- "Todas juntas" (los 5 patches con una tecla), salidas separadas para el mezclador y tarjetas.

## Riesgos por revisar al construir
- El arreglo actual de los efectos del 990 recarga su programa pasando por Performance. En Multi hay que hacerlo al revés, y después volver a mandar las partes.
- Los efectos por parte funcionan. El ecualizador del patch sólo actúa en la parte 1: es un límite del firmware del 990, encontrado al construir. Detalle en `docs/multi.md`.
- El color de nota como canal MIDI en FL 20 hay que probarlo.

## Enfoques considerados
- **Un solo 990 en modo Performance (propuesto):** es su modo de varias partes, y ya anduvo en la prueba.
- **Un 990 por parte:** más simple de manejar, pero son seis emuladores a la vez. Con cuatro instancias del plugin ya hay bloques tarde. Descartado.

## Verificación
- Cada parte suena con su patch y sólo con su canal; en PARTE suena la elegida desde cualquier canal.
- Cada tecla del kit usa la onda que le corresponde.
- Nivel, paneo y efectos de una parte no cambian las otras.
- Pasar de Single a Multi y volver muchas veces no cuelga nada ni cambia el sonido de Single.
- Guardar y reabrir en Multi devuelve lo mismo.
- Pasan las pruebas existentes y se prueba en FL.
