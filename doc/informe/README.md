# Gráficas del informe

<!--
Generado por: Claude Opus 5.5 (Anthropic)
Guiado por: Isaac Vanderlucht
Razón guía: #54 y #55, documentar cómo se generan y se usan las gráficas
  1 a 3 del informe (sección 4.1 del enunciado).
-->

Datos y fragmentos LaTeX de las gráficas 1 a 3 del informe. El documento
principal se edita en Prism; aquí quedan los archivos que ese documento
incluye y la forma de regenerarlos.

Como pide el enunciado, **las gráficas se construyen con cuadros de
nuestros instrumentos**. `tools/informe_graficas.cpp` crea el analizador
con `instruments::make_spectrum_analyzer()`, igual que el arnés de
evaluación, le entrega señales sintéticas y guarda los cuadros que produce
en CSV. Las definiciones de la caída (NFR-9), del error de amplitud
(NFR-10) y de H (NFR-14) son las mismas de las pruebas de aceptación.

## Archivos

| Archivo | Contenido |
|---|---|
| `figuras/grafica1.tex` | Gráfica 1: espectro en dB de dos senoidales separadas ΔFr, en tres vistas lineales (20 Hz, 2 kHz y 24 kHz) |
| `figuras/grafica2.tex` | Gráfica 2: error de amplitud de una senoidal que recorre cinco intervalos del eje en la vista fija de 1–3 kHz |
| `figuras/grafica3.tex` | Gráfica 3: magnitud y fase de H medidas con el ecualizador no plano, frente a la respuesta calculada |
| `datos/grafica1_vista{1,2,3}.csv` | Cuadro completo de cada vista: `f_hz`, `magnitud_db` |
| `datos/grafica1_tonos.csv` | Por vista: ancho, ΔFr, frecuencias de los tonos, caída y rango del acercamiento |
| `datos/grafica2_error.csv` | `f_hz`, `error_db` de cada uno de los 101 tonos |
| `datos/grafica2_puntos.csv` | Los seis puntos del eje que recorre el barrido |
| `datos/grafica3_h.csv` | `f_hz`, H medida (`med_db`, `med_grados`) y calculada (`teo_db`, `teo_grados`) |

## Condiciones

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

## Uso en el documento

En el preámbulo del documento principal:

```latex
\usepackage{pgfplots}
\usepackage{pgfplotstable}
\usepgfplotslibrary{groupplots}
\pgfplotsset{compat=1.18}
\newcommand{\datosinforme}{datos}   % carpeta de los CSV
```

En el cuerpo, donde va cada gráfica:

```latex
\input{figuras/grafica1}
```

En Prism hay que subir las carpetas `figuras/` y `datos/` junto al
documento principal, con esos mismos nombres.

## Regenerar los datos

Desde la raíz del repositorio:

```bash
meson compile -C build informe_graficas
./build/informe_graficas doc/informe/datos
```

La herramienta imprime las caídas de la gráfica 1, el error máximo de la
gráfica 2 y la lista de archivos escritos. Los datos son deterministas: la
misma compilación genera siempre los mismos CSV. Las pruebas están en
`tests/test_figure_data.cpp` y `tests/test_csv_writer.cpp`
(`--gtest_filter='Report*'`).
