# Las 108 ondas del JD-800 en las ROMs del JD-990

Fase 2, terminada el 17/12/2026: 9 ondas exportadas, escuchadas y aprobadas.

## Resultado

Las ondas 1 a 108 del directorio del 990 son las 108 del 800, con la misma numeración.

| Prueba | Resultado |
|---|---|
| Números de onda en los 64 patches del **firmware del 800** | Siempre entre 0 y 107 (el firmware cuenta desde 0) |
| Nombres contra patches | Encajan: "Stratomaster" usa Strat Sust y Strat Atk, "Doo Pipes" usa Doo y Pan Pipe |
| Nombres contra la lista de JDTools | Iguales, salvo una errata de ellos (`Start Atk`) |
| Tamaño de los samples que usan | 2,96 MiB. El 800 tiene 3 MiB de ROM de ondas |
| Loops en el EP emulado | 669 de 669 se repiten idénticos. Si se corren una muestra a propósito, fallan 610 |
| Afinación de los loops cortos | 411 de 417 a menos de 1 cent |
| Notas exportadas con altura clara | 74 de 76 a menos de 10 cents, sin verificar la octava |

Digi Bell (+21 cents) y Piano Atk (+28 cents) se apartan más. No investigué la causa.

**Confirmado en la fase 8** contra grabaciones, por la forma de onda: [comparacion.md](comparacion.md).

**Lo que no está probado:** que cada sample sea idéntico bit a bit al del 800. Para eso haría falta un volcado de sus ROMs de ondas.

**La tabla no está en el firmware del 800.** No hay nombres de ondas ahí. En el 990 el directorio vive en las propias ROMs de ondas, y lo razonable es que en el 800 también.

## Cómo está guardado

```
 onda (1-108)          sample (tabla de 1.096)        audio
 ┌──────────────┐      ┌────────────────────┐        ┌───────────────┐
 │ nombre       │      │ inicio, loop, fin  │        │ 1 byte por    │
 │ 16 zonas de  │ ───► │ modo de loop       │ ─────► │ muestra, más  │
 │ teclado      │      │ nota base, ajuste  │        │ un exponente  │
 └──────────────┘      └────────────────────┘        │ cada 16       │
                                                     └───────────────┘
```

Números en big-endian, sobre la imagen ya descifrada.

**Encabezado:** cantidad de samples en `0x60`, cantidad de ondas en `0x62`, tabla de samples en `0x80`, tabla de ondas en `0x84`.

**Onda, 60 bytes**

| Byte | Contenido |
|---|---|
| 0-11 | Nombre |
| 12-27 | Nota más alta de cada zona |
| 28-59 | Número de sample de cada zona (`FFFF` = vacía) |

**Sample, 18 bytes**

| Byte | Contenido |
|---|---|
| 0 | Nivel (deducido, el exportador no lo aplica) |
| 1-3 | Inicio. El primer dígito hexadecimal es el banco |
| 4-6 | Inicio del loop |
| 7-9 | Fin, incluido |
| 10-11 | El 11 es casi siempre 0. Desconocido |
| 12 | 0 = loop normal, 1 = ida y vuelta, 2 = sin loop |
| 13 | Nota base |
| 14-15 | Ajuste de afinación, en décimas de cent, centrado en 1024 |
| 16-17 | Segundo ajuste, que se suma al anterior |

**Audio (DPCM):** cada byte no guarda el valor de la onda sino **cuánto cambia** respecto de la muestra anterior. El exponente dice cuánto agrandar ese cambio. Por eso la suma de un loop tiene que dar cero: si no, la onda se iría corriendo en cada vuelta.

## Exportar

Compilar:

```powershell
cmake -S herramientas/exportar_ondas -B build/exportar_ondas -G "Visual Studio 17 2022" -A x64
cmake --build build/exportar_ondas --config Release
```

Verificar los loops:

```powershell
build/exportar_ondas/Release/exportar_ondas.exe "roms/roms del 990" --verificar
```

Exportar todas:

```powershell
build/exportar_ondas/Release/exportar_ondas.exe "roms/roms del 990" salida/ondas todas
```

Cada onda genera dos archivos: `_sample.wav`, a velocidad original y con los puntos de loop adentro, y `_nota60.wav`, el Do central durante 4 segundos. `salida/` no se versiona.
