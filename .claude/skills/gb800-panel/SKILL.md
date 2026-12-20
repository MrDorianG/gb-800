---
name: gb800-panel
description: Identidad visual, paleta, reglas de arquitectura y checklist de revisión del panel del emulador JD-800 (Garyware GB-800). Usar al tocar cualquier pintura, tipografía, color o LookAndFeel de plugin/src/ventana.* o al revisar capturas del panel.
---

# Panel Garyware GB-800

La referencia es **el original**: el plano del panel de `docs/referencias/roland-jd800-service-manual.pdf` (página 1) y las fotos de `docs/diseno/referencias/`. Cómo quedó: `salida/gb800/panel-nuevo*.png` y `docs/panel.md`.
`docs/diseno/index.html` es la propuesta anterior (plateada, con botón LCD y a medio terminar): sirve de antecedente, no manda.

## Identidad

- Chapa gris oscura, rótulos claros arriba de cada control, teclas negras, luces rojas, pantallas con luz de fondo.
- Teclas en forma de flecha: cursores en rombo, INC/DEC y PART.
- El color de las pantallas se cambia con un clic en ellas. No hay botón LCD.
- LAYER (cuáles suenan) y ACTIVE (cuáles se editan) van en dos grupos separados: lo pidió el usuario para saber siempre qué edita.
- Las curvas de las envolventes siguen a los sliders.
- Marca «Garyware GB-800». Prohibido: logos o la palabra Roland, imágenes de terceros, copiar la letra del logo del 800.

## Dónde está cada cosa

- Todo en `plugin/src/ventana.*`. Los colores son las constantes de arriba de `ventana.cpp`; no repetirlos acá.
- `pintarFondo` dibuja lo que no cambia, una vez por tamaño de ventana. Lo que cambia va en cada componente.
- `pintarTecla`, `pintarPerilla`, `pintarLuz` y `fuente` son los únicos que dibujan esas piezas.
- Letra Barlow en TTF, en `plugin/src/fuentes/` con su `OFL.txt`.
- No tocar `emulador/`, `gearmulator/` ni `roms/` por un cambio visual. Si hace falta un dato nuevo del firmware, va en `Motor::estadoPanel` con su prueba en `prueba_panel`.
- Coordenadas lógicas de `Panel::Ancho` x `Panel::Alto`; la ventana abre a 1400 de ancho. `Ventana::resized` escala.

## Reglas que cuestan caro

- No cambiar los números de botones y sliders ni `Boton::mouseUp` (evita el clic doble).
- El color de las pantallas se guarda con el proyecto: no cambiar su orden.
- Texto con contraste de al menos 4.5 a 1.

## Antes de cerrar un cambio

1. Compilar `JD800_VST3 JD800_Standalone prueba_plugin prueba_ventana` en Release.
2. `prueba_ventana roms`: todo bien. Deja fotos en `%TEMP%\gb800*.png` (Single en los tres colores, y Multi). Mirarlas ampliadas.
3. `prueba_plugin <vst3> roms` sola, sin otra cosa corriendo. Si falla el rendimiento, medir alternado con la versión instalada.
4. Actualizar `docs/panel.md`.
