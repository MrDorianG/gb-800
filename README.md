# Garyware GD-800

Emulador del sintetizador digital de 1991 que inspira su nombre. No imita el sonido a oído: corre el **firmware original 1.03 del JD-800** sobre una CPU H8/532 emulada, y el firmware maneja un **JD-990 completo** emulado por [JADE](https://theusualsuspects.io/downloads/jade). Viene como VST3 y como programa independiente, para Windows.

![Panel del GD-800](docs/imagenes/panel.png)

> Proyecto personal sin relación con Roland Corporation. "JD-800" y "JD-990" se nombran sólo para decir qué se emula.

## Qué necesitás conseguir aparte

Este repositorio **no incluye** ningún material de Roland. Para que suene hacen falta:

- El firmware 1.03 del JD-800 (256 KiB).
- Las ROMs del JD-990: firmware 1.05 y las ROMs de ondas.

Al abrir el plugin por primera vez, el botón **ROMs** de la franja izquierda pide la carpeta donde están. Las reconoce por su contenido, en esa carpeta o hasta dos subcarpetas adentro. Sólo se guarda la ruta, en `%APPDATA%\Garyware`.

## Descargar

La versión compilada para Windows de 64 bits está en [Releases](https://github.com/MrDorianG/gd-800/releases). El ZIP trae el VST3 y el programa independiente, sin ROMs. No están firmados, así que Windows puede mostrar un aviso la primera vez.

## Compilar

Hace falta Visual Studio 2022 con C++, CMake y Git.

1. Clonar JADE adentro de este repositorio, en `gearmulator/`, sin modificarlo:
   ```
   git clone https://github.com/dsp56300/gearmulator.git gearmulator
   git -C gearmulator checkout 5be43379
   ```
2. Compilar JADE en Release, en `gearmulator/temp/cmake_vs22`. Los pasos, y cómo limitar los procesos si la máquina tiene poca memoria, están en [`docs/hardware.md`](docs/hardware.md).
3. Compilar el plugin:
   ```
   cmake -S plugin -B build/plugin
   cmake --build build/plugin --config Release --target JD800_VST3 JD800_Standalone
   ```
4. Las pruebas del sinte están en `emulador/` (`ctest`), y las del plugin en `prueba_plugin` y `prueba_ventana`. Todas necesitan las ROMs.

## Instalar en FL Studio

Con FL cerrado, copiá `GD-800.vst3` a `C:\Program Files\Common Files\VST3`. FL 20 no lo encuentra en otras carpetas.

## Qué tiene

- Los 64 patches internos, modo Single, SysEx.
- El panel del 800 con sus sliders y luces. 55 sliders se pueden automatizar desde el DAW.
- Pantallas en naranja, verde o azul: se cambia con un clic en ellas, y el color se guarda con el proyecto.
- Modo Multi: 5 partes y la Special Part. Cómo se usa y qué límites tiene: [docs/multi.md](docs/multi.md).

La documentación técnica está en [`docs/`](docs/), en castellano.

## Créditos y licencia

- [JADE / gearmulator](https://github.com/dsp56300/gearmulator), de The Usual Suspects: la emulación del JD-990, usada como biblioteca y sin cambios. GPL v3.
- [JUCE](https://juce.com) 7, la copia que trae JADE, usada bajo GPL v3.
- Letra [Barlow](https://github.com/jpt/barlow), de Jeremy Tribby, bajo SIL OFL 1.1 ([licencia](plugin/src/fuentes/OFL.txt)).
- Formato de patches: [JDTools](https://github.com/sagamusix/JDTools), como referencia.

GD-800 se distribuye bajo la **GNU GPL v3**: ver [LICENSE.md](LICENSE.md).
