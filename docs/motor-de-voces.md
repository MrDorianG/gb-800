# Estudio: qué motor de voces usar (fase 5)

Fecha: 2026-12-17. El estudio usó código descartable. **Decidido: opción 2b.** Lo construido está en `sonido.md`.

**Recomendación: usar el JD-990 de JADE entero como placa de sonido** (opción 2b).

## El problema

El motor de voces del 800 (armar la nota, envolventes, LFOs, filtro) está en la ROM interna de la CPU, que no tenemos. Ver `rom-interna.md`.

## Las opciones

| | Qué es | Veredicto |
|---|---|---|
| 1 | Escribir el motor en C++ | Sin la ROM interna no hay de dónde sacar las curvas. Habría que inventarlas o ajustarlas a oído |
| 2a | Trasplantar sólo el motor del 990 | Mismo motor que 2b con mucho más trabajo: depende de su sistema operativo y del coprocesador ISP |
| **2b** | **990 completo, manejado por el 800** | **Funciona en la prueba, sin modificar JADE** |

```
 MIDI / panel
      |
      v
+-------------------+  buzón 0:8024   +----------+  notas (MIDI)   +--------------------+
| JD-800            |---------------->|  puente  |---------------->| JD-990 (JADE)      |
| firmware 1.03     |  patch editado  |          |  patch (SysEx)  | firmware 1.05      |--> audio
| LCD, menús, SysEx |---------------->|          |---------------->| motor, EP, TVF, FX |
+-------------------+                 +----------+                 +--------------------+
```

## Verificado

**Los datos encajan.** Roland puso en el 990 algunos patches del 800. Se convirtieron los 64 del 800 con JDTools (casi una copia campo por campo) y se compararon con los de fábrica del 990:

- 15 tienen el mismo nombre.
- `Harlequin` e `Invocation` dan **los 486 bytes idénticos**, efectos incluidos.
- `Wailing Guitar`, `Swimotion`, `Ming Dynasty`, `Pulse Pad` y `Velo-Crunch` difieren en 3 a 5 bytes.
- Los otros 8 difieren en 17 bytes o más. Parecen retocados (supuesto).

**Las notas encajan.** Buzón del 800, con `8024` como base:

| Dato | Dónde |
|---|---|
| Evento 0 / 1 / 2 | Apretar / soltar / cortar todas las notas de la parte |
| Parte | `802A` (0 en modo Single) |
| Nota | `802C` |
| Velocidad (al apretar o al soltar) | `802D` |

Se midieron los eventos 0 y 1. El 2 se deduce del código.

**Suena la muestra correcta y afinada.** Se armó un tone neutro editando el 800 por SysEx, con los dos firmwares corriendo a la vez. 108 ondas x 7 notas (36 a 84):

| Prueba | Resultado |
|---|---|
| Muestra que lee el EP contra el directorio de `ondas.md` | 756 de 756 |
| Afinación según el registro del EP | 722 de 756 a menos de 5 cents |
| Los 34 restantes | 2 son ruidos en la nota 84, 500 cents abajo (parece el tope de transposición del EP, supuesto). Los otros 32 se desvían hasta 27 cents (`Doo`) y casi todos repiten el mismo valor dentro de cada sample: puede ser un ajuste del 990 que nuestra lectura del directorio no contempla |
| Afinación por audio, 5 ondas x 7 notas | 35 de 35 a menos de 10 cents |
| Demora entre la tecla y el sonido | 4 a 13 ms según el patch |
| Velocidad con los dos corriendo | 360 % de tiempo real o más |

En las 108 ondas, la medida por audio sólo da menos de 10 cents en 499 de 756. No sirve como prueba ahí: hay ruidos, ataques y sonidos sin altura definida.

## Lo que no es igual a un JD-800

1. **Los sliders responden a saltos.** Un cambio suelto tarda unos 30 ms, pero un barrido de 1 s (100 mensajes) llegó al filtro en 13 pasos, uno cada 80 ms aproximadamente. Es una característica del firmware del 990. No sabemos cuánto tarda un 800 real. El filtro suaviza entre paso y paso, pero un movimiento rápido puede notarse. **Es el punto débil principal.**
2. **Los efectos son los del 990.** Los parámetros son los mismos, los chips no (`hardware.md`). Se podrían cambiar más adelante tomando la señal a la salida del TVF.
3. **Las envolventes y los LFOs son los del 990.** Que Roland copiara los valores sin tocarlos sugiere que se comportan parecido, no lo demuestra.
4. **JDTools documenta diferencias**: un error del 800 con el LFO del filtro en profundidad negativa, y la distorsión con drive menor a 15.
5. **Seguimiento de teclado del filtro.** En varios de esos 15 patches el 800 usa valores de 18 a 29, y el 990 de fábrica trae siempre 15 (+25 %). El 990 acepta hasta 40 y otros patches suyos los usan. No sabemos por qué Roland lo bajó. Propuesta: mandar el valor del 800 tal cual.

## Sin probar

- Pedal, bender, modulación y aftertouch por el puente.
- Modo Multi y Special: resuelto con el modo Performance del 990, ver [multi.md](multi.md).
- Cómo reparte las 24 voces cada uno cuando se acaban.
- Comparación con grabaciones de un 800 real (fase 8).

## Corrección al criterio de fracaso

Las dos máquinas corren firmware original de Roland y ningún valor se ajusta a oído. Pero el sonido sale del motor del **990**, no del 800. Es la mejor aproximación posible sin la ROM interna, y hay que decirlo así.
