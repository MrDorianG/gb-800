# Garyware GB-800: nombre y aspecto

> El aspecto de este diseño (panel plateado y botón de color) fue reemplazado el mismo día por uno más fiel al original: ver `docs/panel.md`.

## Para qué
El emulador ya suena y funciona bien. Ahora se trata de presentarlo: que tenga nombre propio, una marca para los próximos sintes, y que la ventana se sienta como tocar el JD-800 y no como una herramienta de prueba. La idea final es publicarlo en GitHub, sin ROMs ni firmware.

## Decidido con Gary
- **Marca:** Garyware. **Producto:** GB-800.
- **Sin marca de Roland:** ni el logo ni la palabra "Roland" en la ventana. El parecido va por la disposición y los colores.
- **Aspecto:** el del 800, con las pantallas LCD naranjas.
- **Botón de color de LCD:** naranja, verde y azul.

## Diseño
- **Nombre:** "Garyware" como fabricante y "GB-800" como producto: en FL, en el título de la ventana, en el standalone y en la carpeta de configuración.
- **Códigos internos:** quedan iguales (`Ejdx` y `Jd80`), así los proyectos de FL guardados siguen abriendo.
- **ROMs:** la ruta guardada se muda de la carpeta vieja a la nueva la primera vez que se abre, así no se vuelve a pedir.
- **Panel:** fondo plateado. Sliders en canaletas oscuras, con tapa gris oscura y una raya clara. Títulos blancos sobre una banda oscura, algunos rótulos en naranja como en el original, y luces rojas chicas.
- **Franja de menús:** a la izquierda, gris oscura e inclinada, con los botones de menú en bloques. Si la inclinación complica los clics, va recta.
- **Banda de abajo:** gris oscura, con "Garyware" chico sobre "GB-800" grande donde el original tiene su logo, el botón de color de LCD, VALUE con ▲ ▼, el display rojo de dos dígitos, las dos LCD, los bancos y números, y la cruz de cursores.
- **Color de LCD:** el botón recorre naranja, verde y azul en las dos LCD, y se guarda con el proyecto. El display de dos dígitos queda rojo.
- **Todo dibujado con código:** sin fotos ni imágenes de Roland.
- **Para GitHub:** un README con qué es, los créditos y la licencia de JADE (GPL v3), y la aclaración de que las ROMs y el firmware no se incluyen y hay que conseguirlos aparte.

## Lo que no cambia
Qué hace cada control, las luces que maneja el firmware, la automatización, el teclado y el tamaño escalable.

## No entra
- El modo Multi.
- Subir a GitHub: el repositorio se arma más adelante, cuando Gary lo pida.

## Enfoques considerados
- **Dibujado con código (elegido):** no usa material de terceros, escala sin perder nitidez, y el color de las LCD se cambia sin esfuerzo.
- **Imágenes de fondo:** harían falta fotos del 800 (de terceros o de Roland), pixelan al escalar y complican el cambio de color. Descartado.

## Verificación
- La prueba del plugin pasa, con el nuevo nombre del fabricante y del producto.
- El proyecto de la fase 8 abre en FL con el patch y la automatización.
- El color de LCD se guarda y vuelve al reabrir el proyecto.
- La ruta de las ROMs no se vuelve a pedir.

## Queda a criterio de quien lo construya
Medidas exactas, tonos de gris y fuente, siempre que sigan las fotos del original.
