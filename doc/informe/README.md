# Gráficas del informe

<!--
Generado por: Claude Opus 5.5 (Anthropic)
Guiado por: Isaac Vanderlucht
Razón guía: #54 y #55, documentar cómo se generan las gráficas del informe
  (sección 4.1 del enunciado) y el patrón que sigue cada instrumento para
  agregar las suyas.
-->

Datos y fragmentos LaTeX de las gráficas del informe. El documento
principal se edita en Prism; esta carpeta refleja las dos carpetas que ese
documento usa, `figuras/` y `datos/`, compartidas por todos los
instrumentos. El nombre de cada archivo empieza con el instrumento
(`analizador_`, `espectrograma_`, …).

Como pide el enunciado, **las gráficas se construyen con cuadros de
nuestros instrumentos**: cada herramienta crea el instrumento con la
factory, igual que el programa de evaluación, le entrega señales
sintéticas y guarda en CSV los cuadros que produce.

## Uso en el documento

El preámbulo del documento principal ya tiene lo necesario:

```latex
\usepackage{float}          % las figuras usan [H]
\usepackage{pgfplots}
\usepackage{pgfplotstable}
\usepgfplotslibrary{groupplots}
\pgfplotsset{compat=1.18}
\newcommand{\datosinforme}{datos}   % carpeta de los CSV
```

Cada gráfica se incluye en su subsección con `\input{figuras/<archivo>}`.
En Prism hay que subir los `.tex` de `figuras/` y los CSV de `datos/` a
carpetas con esos mismos nombres, junto al documento principal.

## Cómo agregar las gráficas de un instrumento

Se usa como ejemplo el espectrograma (`spectrogram` en el código y
`espectrograma` en los archivos del informe).

| Archivo nuevo | Contenido |
|---|---|
| `include/report/spectrogram_figures.h`, `src/report/spectrogram_figures.cpp` | Funciones que crean el instrumento con la factory, le entregan las señales y devuelven filas de datos. Sin E/S, para poder probarlas |
| `tests/test_spectrogram_figures.cpp` | Pruebas de esas funciones: que las filas sean los cuadros del instrumento y que cumplan el requisito que ilustran |
| `tools/informe_graficas_espectrograma.cpp` | `main` que llama a las funciones y escribe los CSV con `report::write_csv` |
| `doc/informe/figuras/espectrograma_<gráfica>.tex` | Figura `pgfplots` que lee `\datosinforme/espectrograma_*.csv` |
| `doc/informe/datos/espectrograma_*.csv` | Generados por la herramienta; se agregan al repositorio |

En `meson.build`:

1. Declarar `spectrogram_figure_sources = files('src/report/spectrogram_figures.cpp')`
   junto a `spectrum_analyzer_figure_sources` y agregarla a
   `report_figure_sources`, que entra en `test_pds`.
2. Agregar el ejecutable `informe_graficas_espectrograma` copiando el de
   `informe_graficas_analizador`, con `report_sources`, su
   `*_figure_sources` y su herramienta.
3. Agregar `tests/test_spectrogram_figures.cpp` a `test_sources`.

Reglas comunes:

- El instrumento se crea con las funciones de `src/instruments/factory.cpp`
  y se usa solo por su interfaz pública, como lo hace la evaluación.
- Los CSV se escriben con `report::write_csv` (punto decimal sin importar
  el locale; primera fila con los nombres de las columnas).
- Los datos deben ser deterministas, con semillas fijas, para que
  regenerarlos no cambie los archivos si el código no cambió.
- Cada `.tex` empieza con `\providecommand{\datosinforme}{datos}`, usa
  `\begin{figure}[H]`, lleva un `\label{fig:espectrograma_<gráfica>}` y un
  pie con las condiciones de la medición (F_s, vista, señal), sin marco
  teórico.
- Los archivos nuevos llevan la atribución de IA del repositorio y se
  registran en `IA_MANIFEST.txt` en el mismo PR.

Las herramientas de cada instrumento son independientes: agregar una no
modifica las de los demás.

## Gráficas del analizador de espectro (1 a 3)

Código: `include/report/spectrum_analyzer_figures.h`,
`src/report/spectrum_analyzer_figures.cpp` y
`tools/informe_graficas_analizador.cpp`. Las definiciones de la caída
(NFR-9), del error de amplitud (NFR-10) y de H (NFR-14) son las mismas de
las pruebas de aceptación.

| Archivo | Contenido |
|---|---|
| `figuras/analizador_resolucion.tex` | Gráfica 1: espectro en dB de dos senoidales separadas ΔFr, en tres vistas lineales (20 Hz, 2 kHz y 24 kHz); arriba la vista completa y abajo el acercamiento a los tonos |
| `figuras/analizador_amplitud.tex` | Gráfica 2: error de amplitud de una senoidal que recorre cinco intervalos del eje en la vista fija de 1–3 kHz |
| `figuras/analizador_respuesta_h.tex` | Gráfica 3: magnitud y fase de H medidas con el ecualizador no plano, frente a la respuesta calculada |
| `datos/analizador_resolucion_vista{1,2,3}.csv` | Cuadro completo de cada vista: `f_hz`, `magnitud_db` |
| `datos/analizador_resolucion_tonos.csv` | Por vista: ancho, ΔFr, frecuencias de los tonos, caída, rango del acercamiento y límites de la vista |
| `datos/analizador_amplitud_error.csv` | `f_hz`, `error_db` de cada uno de los 101 tonos |
| `datos/analizador_amplitud_puntos.csv` | Los seis puntos del eje que recorre el barrido |
| `datos/analizador_respuesta_h.csv` | `f_hz`, H medida (`med_db`, `med_grados`) y calculada (`teo_db`, `teo_grados`) |

## Espectrograma de ambos canales con ecualizador

`tools/informe_graficas_espectrograma.cpp` procesa un barrido logarítmico
ascendente en A y descendente en B con `dsp::equalizer<float>` activo y
entrega sus muestras procesadas a `instruments::make_spectrogram()`. La
figura `figuras/espectrograma_barrido.tex` lee
`datos/espectrograma_barrido.csv`, que contiene los valores de frecuencia y
magnitud de cada cuadro de ambos canales. Se usan $T_w=40$ ms y 75\% de
traslape (avance de 10 ms), con $F_s=48$ kHz.

Regenerar desde la raíz:

```bash
meson compile -C build informe_graficas_espectrograma
./build/informe_graficas_espectrograma doc/informe/datos
```

Condiciones:

| Gráfica | F_s | P | Señal |
|---|---|---|---|
| 1 | 48 kHz | 1000 | Dos senoidales de 0,3 FS centradas en la vista, separadas ΔFr = máx(4δ, 2 Hz) |
| 2 | 48 kHz | 1000 | Senoidal de 0,5 FS desde el punto 499 del eje (≈ 1999 Hz), 20 pasos por intervalo, un analizador nuevo por tono |
| 3 | 48 kHz | 1000 (logarítmico, 20 Hz–24 kHz) | 5 s de ruido blanco (σ = 0,05 FS, semilla 21) a través de `dsp::equalizer` con ganancias +6, −6, +12, −12, … dB |

Resultados con los datos actuales:

- Gráfica 1: caídas de 9,94; 4,39 y 10,63 dB (NFR-9 pide ≥ 3 dB).
- Gráfica 2: error máximo de 0,067 dB (NFR-10 pide ±0,5 dB).
- Gráfica 3: desde 100 Hz, H medida y calculada difieren a lo sumo
  0,18 dB y 1,1°.

Regenerar los datos, desde la raíz del repositorio:

```bash
meson compile -C build informe_graficas_analizador
./build/informe_graficas_analizador doc/informe/datos
./build/test_pds --gtest_filter='SpectrumAnalyzerFigures*:ReportCsvWriter*'
```
