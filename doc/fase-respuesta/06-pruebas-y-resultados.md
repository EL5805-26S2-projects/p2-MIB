# Pruebas y resultados

[← Índice](README.md)

## Cómo se prueba

- **Pruebas unitarias, una por componente** (NFR-22), en `tests/`:

  | Archivo | Qué verifica |
  |---|---|
  | `test_spectrum_frame_gate.cpp` | Ventana desde la primera muestra posterior al cruce, cruce más reciente en modo normal sin repetir eventos, modo único con rearme, canal fuente y cambios de ajustes |
  | `test_trigger_phase.cpp` | Fase con la senoidal en un punto fino y a medio paso (donde la corrección ingenua falla), convención coseno, parte fraccionaria del disparo, frecuencia refinada y envolvente |
  | `test_cell_peaks.cpp` | La sobrecarga que entrega el punto fino elegido |
  | `test_cross_spectrum_average.cpp` | Ganancia y fase de H, arranque rápido, olvido exponencial, reinicio y entrada sin energía |
  | `test_response_estimator.cpp` | Ventana mínima, independencia del troceo, ventanas desde un instante y asentamiento del promedio |
  | `test_equalizer_design.cpp` | H plana con 0 dB, una banda en +20 dB, bandas fuera de rango, coincidencia con el ecualizador real y con H medida |
  | `test_phase_display.cpp` | Reglas de la gráfica de fase y unidades de magnitud |

- **Pruebas de aceptación por la interfaz**, creando el analizador con la
  factory como el arnés de evaluación:

  | Archivo | Qué verifica |
  |---|---|
  | `test_spectrum_trigger_analysis.cpp` | FR-15: modos inactivo, normal y único, rearme, fuente A y B, ambas pendientes, troceo, retraso acotado en modo normal y robustez al ruido (SNR 20 dB) |
  | `test_spectrum_phase.cpp` | NFR-13 en una malla, fase oculta sin disparo, ambos canales con el mismo disparo, retardo de B como diferencia de fase |
  | `test_spectrum_response.cpp` | CE-3, NFR-14 en una malla, un cuadro de H cada ≤ 100 ms, H con disparo y H en modo único con rearme |

  **Mallas:**
  - **NFR-13:** Fs de 16, 32, 44,1, 48 y 96 kHz; vistas lineal 0–Fs/2,
    lineal 0–5 kHz y logarítmica 10 Hz–Fs/2; P de 500, 1000 y 2000;
    senoidales de 20 Hz a 10 kHz; ambas pendientes y niveles −0,25A, 0 y
    0,25A; X sola o ambos espectros, con B igual a A retrasada.
  - **NFR-14:** las mismas Fs, vistas y P; los tres modos de disparo; 5 s de
    ruido blanco a través de tres sistemas con h de menos de 10 ms: un
    retardo de 9,5 ms con ganancia 0,8 (peor caso de alineación), un filtro
    de pico de +6 dB en 1 kHz y un FIR pasa bajos de 3 ms con banda de
    rechazo bajo −20 dB.

  Como el arnés, aceptan el 90 % de los casos e imprimen el peor.

Todo pasa con `-Werror`, ASan y UBSan.

## Resultados medidos

Cifras de las pruebas de aceptación en la compilación de pruebas
(`build/`, *debugoptimized*):

| Requisito | Pide | Casos | Peor caso |
|---|---|---|---|
| NFR-13 | Fase en el disparo ±5° | 158 de 162 (97,5 %) | 9,3° (20 Hz, vista 0–Fs/2) |
| NFR-14, magnitud | ±0,5 dB | 45 de 45 | 0,16 dB |
| NFR-14, fase | ±5° | 45 de 45 | 3,3° |
| CE-3 | \|H\| dentro de ±3 dB con la misma señal | 3 de 3 Fs | — |
| FR-15 | Modos, rearme y ventana posterior al cruce | todas las pruebas | — |

Los 4 casos de NFR-13 que fallan son de 20 Hz en la vista 0–Fs/2: la
ventana tiene 1,3 ciclos y la imagen en −f₀ se superpone al pico (ver la
[limitación](02-fase-referida-al-disparo.md#limitación)).

H del ecualizador real (ganancias ±6 y ±12 dB alternadas, 48 kHz) frente a
la respuesta teórica: **0,19 dB y 0,98°** desde 100 Hz (ver [respuesta
teórica](04-respuesta-teorica.md)).

## Prueba manual en la aplicación

La primera prueba, con un tono de 500 Hz en el micrófono, mostró la fase
del ruido tapando la del tono; de ahí salieron el rango de "Fase visible" y
la frecuencia refinada en el máximo del lóbulo. Lista, a registrar al
repetirla:

- [ ] X y Y sin disparo: la fase está oculta y aparece el aviso.
- [ ] X con disparo normal y un tono: un solo trazo plano en el tono, cerca
  de −90° con nivel 0; con nivel 0,25 FS y un tono de 0,5 FS, cerca de
  −60°.
- [ ] "Fase visible": con 80 dB reaparece la fase del ruido; con 20 dB solo
  queda la punta del tono.
- [ ] Modo único: el cuadro se congela; "Rearmar" toma uno nuevo; el botón
  está desactivado en los otros modos.
- [ ] H con la ruta plana y ruido blanco: magnitud en la ganancia del
  volumen, en dB y en veces, y fase cerca de 0°, con y sin disparo.
- [ ] Osciloscopio: fuente, pendiente y nivel del disparo funcionan igual
  que antes.

H con el ecualizador no plano en la aplicación queda para cuando la ruta
tenga controles en la GUI (M5-01); mientras tanto, la comparación con la
respuesta teórica está en `test_equalizer_design.cpp`.

## Cómo reproducir

```bash
scripts/check.sh develop     # formato, compilación y pruebas con ASan
./build/test_pds --gtest_filter='SpectrumPhase*:SpectrumResponse*:SpectrumTrigger*:SpectrumFrameGate*:EqualizerDesign*'
```

Las líneas `[ RESUMEN  ]` de la salida son las cifras de la tabla.
