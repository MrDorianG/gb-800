# Emulador JD-800

Emulador personal del Roland JD-800 como plugin (VST3 + standalone, Windows 11). Corre el firmware original (v1.03) sobre hardware emulado, partiendo del código de JADE (emulador GPL v3 del JD-990, de The Usual Suspects: https://theusualsuspects.io/downloads/jade).

## Cómo trabajamos

- Hablame en español rioplatense. Explicame los conceptos de bajo nivel cuando aparezcan (registros, memoria, DSP), con diagramas. Me cuesta la notación matemática en texto plano.
- Vamos por las fases de abajo, en orden. No pases de fase hasta cumplir su criterio de terminado y mostrármelo funcionando.
- Pasos chicos y verificables. Antes de un cambio grande, decime el plan.
- Separá siempre lo verificado de lo supuesto. Si algo del hardware no está confirmado por el firmware, las service notes o el código de JADE, decilo.
- Si algo no es viable, avisame apenas lo veas.

## Reglas

- El firmware y las ROMs están en `roms/` y son de Roland. Nunca los commitees, subas, copies a otro lado ni los incrustes en el código o en los tests.
- `roms/` y `*.bin` van en `.gitignore` antes del primer commit. El emulador los carga en runtime.
- Conservá licencia y créditos de JADE. No copies código sin licencia compatible con GPL v3 (por ejemplo, el editor de midilifecrisis.co.uk es All rights reserved).

## JD-800 contra JD-990

| Parte | JD-800 | JD-990 | Qué implica |
|---|---|---|---|
| CPU | Hitachi H8/532 | Hitachi H8/570 | Hay que cambiar la CPU de JADE. Evaluar el core H8/532 de Nuked-SC55 (https://github.com/jcmoyer/Nuked-SC55, GPL v2 o posterior) |
| Waveforms | 108 | 195, incluidos los 108 del 800 | El material sonoro está en las ROMs del 990 |
| Filtro (TVF) | Fujitsu MB87424A | El mismo | Reutilizable de JADE |
| Reproductor de samples y efectos | A confirmar con las service notes | EP de Fujitsu + dos DSP CSP de Toshiba | Posible reutilización, no darla por hecha |
| Firmware | 1.03, 256 KiB | 1.05, 512 KiB | No son intercambiables |
| Formato de patch | Propio | Propio | sagamusix/JDTools documenta las diferencias |

No está probado que los 108 waveforms estén en las mismas direcciones, con el mismo orden de bytes o los mismos loops. Probablemente haya que escribir una capa que traduzca del mapa del 800 al del 990.

No está verificado que `roms/JD-800_1.03.bin` sea un dump fiel. SHA-256: `7c1f7f42a476a26944734f7b6dc02b37f40bdc1cb3c9a4b3b5565256fa40d7d7`

## Alcance

- Entra: modo Single primero, los 64 patches internos, SysEx, VST3 y standalone en Windows.
- Más adelante: modo Multi, panel con sliders propio, otros formatos.
- No entra: distribuir el plugin armado con material de Roland, tarjetas de expansión SO-JD80.
- Sería un fracaso: un sinte que "suena parecido" a fuerza de ajustar valores a oído, sin correr el firmware.

## Fases

Las fases 1 y 2 deciden si el proyecto es viable.

1. **Reconocimiento.** Compilar JADE, leer su arquitectura, armar el mapa de memoria del 800 con las service notes. *Terminada cuando:* JADE compila y existe `docs/hardware.md` con qué se reutiliza y qué no.
2. **Prueba de las ROMs.** Encontrar la tabla de waveforms en el firmware del 800 y ubicar esos samples en las ROMs del 990. *Terminada cuando:* se exportan a WAV al menos 5 waveforms del 800 leídos desde las ROMs del 990 y suenan bien, loop incluido.
3. **Boot.** Correr el firmware 1.03 sobre el H8/532 emulado. *Terminada cuando:* un LCD virtual muestra `Roland JD-800   ver 1.03`.
4. **Control.** Botones, menús y SysEx. *Terminada cuando:* muevo el cutoff en https://midilifecrisis.co.uk/JD800-editor/ (con loopMIDI) y cambia el valor dentro del emulador.
5. **Primer sonido.** Una voz, un tone, sin efectos. *Terminada cuando:* una nota MIDI produce audio con el waveform correcto y afinada.
6. **Sinte completo.** 4 tones, 24 voces, filtro, envolventes, LFOs, efectos. *Terminada cuando:* los 64 patches internos suenan sin colgarse.
7. **Plugin.** VST3 y standalone. *Terminada cuando:* abre en mi DAW, guarda el estado con el proyecto y rinde en tiempo real.
8. **Ajuste y panel.** Comparar con grabaciones de un 800 real y hacer el panel con sliders.

## Referencias

- Service notes del JD-800: https://www.manualslib.com/download/1013091/Roland-Jd-800.html
- Manual del JD-800 (parámetros e implementación MIDI): https://archive.org/download/JD800OM/JD-800_OM_text.pdf
- Emulación de H8/532: https://github.com/jcmoyer/Nuked-SC55
- Patches 800 y 990: https://github.com/sagamusix/JDTools
