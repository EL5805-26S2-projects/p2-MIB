# Pruebas y resultados

[← Índice](README.md)

## Cómo se prueba

- **Pruebas unitarias**, una por componente (NFR-22): cada clase nueva tiene
  su archivo en `tests/` (`test_sample_history.cpp`,
  `test_trigger_detector.cpp`, `test_adaptive_trigger.cpp`,
  `test_crossing_refiner.cpp`, `test_bin_extrema.cpp`,
  `test_windowed_sinc_interpolator.cpp`, `test_scope_trace_builder.cpp`,
  `test_scope_trigger.cpp`, `test_scale_sequence.cpp`,
  `test_scope_autoscaler.cpp`, `test_triple_buffer.cpp`,
  `test_scope_link.cpp`, …).
- **Pruebas de aceptación** en
  [`tests/test_oscilloscope.cpp`](../../tests/test_oscilloscope.cpp): como el
  arnés del profesor, usan **solo la interfaz** creada por la factory, con
  señales sintéticas y varias Fs, anchos P y escalas. El enunciado acepta 90 %
  de casos; las pruebas exigen 100 %.
- **Benchmark** en [`benchmarks/bm_dsp.cpp`](../../benchmarks/bm_dsp.cpp):
  `BM_Oscilloscope_Frame`.

Todo pasa con `-Werror`, ASan y UBSan (`scripts/check.sh`).

```bash
./build-asan/test_pds --gtest_filter='Oscilloscope*'
./build-release/bm_dsp --benchmark_filter=Oscilloscope
```

## Resultados medidos

| Requisito | Pide | Cómo se midió | Resultado |
|---|---|---|---|
| NFR-4 | Error ≤ 1 % de la amplitud, F ≤ 0,4·Fs, menos de P muestras | 36 casos: Fs 22,05–96 kHz, P 640/1000/1920, F/Fs 0,05/0,2/0,4 | Peor error del interpolador: **0,011 %** (≈1·10⁻⁴ A) |
| NFR-5 | Pulso de una muestra a ± 1 % en cualquier escala | 16 escalas × P 640/1920 × Fs 44,1/48 kHz | **0 %**: el vértice vale exactamente la amplitud |
| NFR-6 | Cruce a ≤ 1 µs, 1–10 kHz, SNR 60 dB, 100 cuadros | 144 casos (3 Fs, 4 frecuencias, 2 amplitudes, 3 niveles, 2 pendientes) × 100 cuadros | Peor: **4,7 ns** |
| NFR-7 | Disparo a < 10 % del periodo, 50 Hz–1 kHz, SNR 20 dB | 216 casos por la interfaz (3 Fs, 4 frecuencias, 3 niveles, 2 pendientes, 3 semillas) | Peor: **4,7 %** del periodo |
| NFR-8 | Ocupación 30–80 %, 2–6 periodos, nivel en el 50 % central | 384 señales (3 Fs, 8 frecuencias de 20 Hz a 10 kHz, 4 amplitudes, 4 formas) | Ocupación 30–75 %, 2,4–6 periodos por construcción; todas cumplen |
| NFR-16 | Un cuadro cada ≤ 50 ms de señal (inactivo y automático) | Bloques de 64, 480 y 2048 muestras, Fs 44,1 y 96 kHz | Peor separación: **46,4 ms** (bloques de 2048 a 44,1 kHz; con bloques pequeños ≈ 25 ms) |

## Costo por cuadro (NFR-22)

Empujar 50 ms de A y B más `render()`, compilación *release*, P = 1000:

| Escala | Muestras en pantalla | Traza | Sin disparo | Con disparo |
|---|---|---|---|---|
| 100 µs/div | 480 | sinc | 194 µs | 193 µs |
| 10 ms/div | 4 800 | mín/máx | 83 µs | 82 µs |
| 1 s/div | 480 000 | mín/máx | 1 378 µs | 1 380 µs |

Incluso el peor caso (10 s en pantalla) cuesta 1,4 ms por cuadro, unas 36
veces menos que los 50 ms entre cuadros. El disparo apenas cambia el costo:
lo que domina es recorrer las muestras en pantalla.

## Fallas que encontraron las pruebas de aceptación

Vale la pena contarlo en la defensa, porque muestra para qué sirven:

1. **Pulso más bajo con traza interpolada (NFR-5):** a 1 ms/div un pulso de
   0,7 FS se veía de 0,575 FS. Se corrigió agregando cada muestra como
   vértice ([Traza](04-traza.md)).
2. **Disparos falsos al arrancar (NFR-7):** antes de medir la excursión la
   histéresis era 0; errores de hasta 99 % del periodo en los primeros
   cuadros. Se corrigió con el calentamiento de 0,1 s
   ([Disparo](03-disparo.md)).
3. **Traza atenuada al inicio del historial (NFR-4):** puntos interpolados con
   muestras faltantes. Se corrigió interpolando solo con el kernel completo.
