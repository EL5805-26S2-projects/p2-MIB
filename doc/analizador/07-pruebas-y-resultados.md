# Pruebas y resultados

[← Índice](README.md)

## Cómo se prueba

- **Pruebas unitarias, una por componente** (NFR-22), en `tests/`:

  | Archivo | Qué verifica |
  |---|---|
  | `test_frequency_grid.cpp` | Puntos uniformes en la escala del eje con F1 y F2 exactos, celdas que cubren el eje, límites de FR-12, para varias Fs |
  | `test_analysis_window.cpp` | Coeficientes de Blackman, calibración 2/Σw y relación ΔF·T |
  | `test_fft_size.cpp` | Regla de tamaño de las FFT (factores 2, 3, 5 y 7) |
  | `test_chirp_z.cpp` | Igualdad con la DTFT directa, también con el tamaño del analizador |
  | `test_evaluation_plan.cpp` | Cada celda recibe al menos un punto fino y solo los suyos, en 200 vistas aleatorias |
  | `test_cell_peaks.cpp`, `test_spectrum_estimator.cpp` | Rejilla fina igual a la DTFT calibrada (fase incluida) y amplitud de un tono en su celda |
  | `test_spectrum_analyzer_policy.cpp` | ΔFr, T, N, avance e historial |
  | `test_spectrum_frames.cpp` | Un cuadro por avance con cualquier troceo, X, Y y ambos, reconfiguración, NFR-15 desde el inicio |
  | `test_instrument_link.cpp`, `test_magnitude_scale.cpp`, `test_frequency_navigation.cpp` | Enlace con la GUI (también con el hilo real), escala de magnitud, autoescala y navegación |

- **Pruebas de aceptación** en `tests/test_spectrum_analyzer.cpp`: como el
  arnés de evaluación, usan **solo la interfaz** creada por la factory. Malla
  fija: Fs de 16; 44,1; 48 y 96 kHz, y en cada una cinco vistas (lineal
  0-Fs/2, 1-3 kHz y 990-1010 Hz; logarítmica 10 Hz-Fs/2 y 100 Hz-10 kHz),
  con frecuencias, amplitudes y fases sorteadas con semilla fija. Las
  definiciones de cada medición son las del estudio
  (`scripts/analizador/evaluar_nfr.py`). El enunciado acepta el 90 % de los
  casos; las pruebas exigen el 100 %.
- **Benchmark** en `benchmarks/bm_dsp.cpp`: `BM_SpectrumAnalyzer_Frame`,
  el costo de un cuadro con ambos espectros.

Todo pasa con `-Werror`, ASan y UBSan (`scripts/check.sh`).

## Resultados medidos

Cifras de `scripts/analizador/resultados/aceptacion.txt` y
`costo_cuadro.txt`, generadas con `correr_todo.sh 11` (compilación
*release*) en la máquina descrita en `resultados/maquina.txt`: Intel Core
i7-1355U, en batería, con la preferencia de energía del procesador en
`performance`.

| Requisito | Pide | Casos | Peor caso |
|---|---|---|---|
| NFR-9 | Dos tonos a ΔFr: caída ≥ 3 dB | 40 de 40 | 4,40 dB |
| NFR-10 | Amplitud ±0,5 dB, 20 Hz-0,45 Fs | 80 de 80 | 0,066 dB |
| NFR-11 | Máximo a ≤ 1 punto | 80 de 80 | 1 punto |
| NFR-12 | Tono 60 dB más débil, ±1 dB | 32 de 32 | 0,069 dB |
| NFR-15 | Reacción ≤ 3/ΔFr + 0,1 s (lineal) | 24 de 24 | margen de 66 ms |
| NFR-16 | Un cuadro cada ≤ 100 ms | 30 de 30 | 92,9 ms (bloques de 2048 a 44,1 kHz) |

Costo de un cuadro con ambos espectros (mediana de 5 repeticiones) y carga
con un cuadro cada 50 ms:

| Vista | Mediana | Carga de un núcleo |
|---|---|---|
| lin 0-Fs/2, P = 1000, 48 kHz | 0,084 ms | 0,2 % |
| lin 990-1010 Hz, P = 1000, 48 kHz | 3,4 ms | 7 % |
| log 10 Hz-Fs/2, P = 1000, 48 kHz | 8,1 ms | 16 % |
| log 10 Hz-Fs/2, P = 2000, 96 kHz | 12,4 ms | 25 % |

En la aplicación (`--pipewire`, compilación *release*), la pantalla mostró
20 cuadros por segundo en logarítmico 20 Hz-20 kHz y entre 30 y 32 en
lineal (NFR-3 pide 10). La prueba manual completa está en la [sección de la
interfaz gráfica del
estudio](../design/analizador-metodo.md#interfaz-gráfica-27-y-28).

El estudio en Python, con 150 casos aleatorios por requisito y los casos
extremos, también cumple el 100 % ([resultados del
estudio](../design/analizador-metodo.md#resultados-del-método-elegido)).

## Cómo reproducir

```bash
scripts/check.sh develop                     # formato, compilación y pruebas con ASan
./build-asan/test_pds --gtest_filter='SpectrumAnalyzerAcceptance*'
scripts/analizador/correr_todo.sh 11         # aceptación y costo en release, guarda los resultados
```

Para medir tiempos conviene que la carga de la máquina (`uptime`) esté por
debajo de 1.

## Preguntas para la defensa

- **¿Cómo saben que cumple cada requisito?** Una prueba por requisito, por
  la misma interfaz que usa la evaluación, en 20 combinaciones de Fs y
  vista, exigiendo el 100 %; las cifras salen de un script que cualquiera
  puede volver a correr.
- **¿Cuál es el caso más ajustado?** NFR-16 con bloques de 2048 muestras a
  44,1 kHz (92,9 ms contra 100): el avance de 50 ms más el tamaño del
  bloque.
- **¿Cuánta CPU usa?** Hasta un 25 % de un núcleo en la vista más cara
  (logarítmica a 96 kHz con P = 2000); en vistas lineales anchas, casi
  nada.
- **¿Las señales de prueba son realistas?** Son tonos sin ruido, que es lo
  que piden los requisitos; las definiciones de "máximo local" y de la
  caída de 3 dB son las del grupo, documentadas en el estudio.
