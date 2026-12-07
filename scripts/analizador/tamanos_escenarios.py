# Tamaños de FFT y tramos de chirp-z por escenario, para medir el costo.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir y justificar el método del analizador de
#             espectro con evidencia numérica antes de implementarlo.
#
# Modificación: el cálculo pasa a main(), de modo que importar el módulo no
# imprime nada.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: #22: comparar_avance.py importa este módulo para reutilizar
#             los tamaños de cada escenario (DRY).
#
# Modificación: escenarios tomados de escenarios.py.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: un solo lugar para cada escenario (SSOT), en vez de
#             repetirlos en cada script.
#
# Modificación: exporta Z·N en lugar del tamaño de la FFT, que ahora
# calcula costo_metodos.cpp con dsp::real_fft_size.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: #25, decisión 5: una sola regla de tamaño (SSOT), la del
#             programa; la de SciPy puede dar tamaños impares, que
#             dsp::real_fft no acepta.
"""Exporta, por escenario, el largo de ventana N, el largo mínimo Z·N de la
FFT con relleno de ceros y los tramos (M) del chirp-z, para medir el costo en
C++.  Los tramos del híbrido los decide el prototipo con su propio tamaño de
FFT (SciPy); el programa usa uno hasta 0,4 % menor, lo que puede mover en una
celda el límite entre celdas angostas y anchas.

Salida (stdout), una línea por escenario:
    nombre;fs;N;Z*N;M1,M2,...;hibrido_usa_fft;Mh1,Mh2,...
"""
import escenarios as esc
import prototipo as ap
from scipy.fft import next_fast_len

SCENARIOS = esc.seleccionar(
    "lin 0-Fs/2 P=1000 48k",
    "lin 0-Fs/2 P=2000 96k",
    "lin 1-3 kHz P=1000 48k",
    "lin 900-1100 Hz P=1000 48k",
    "lin 990-1010 Hz P=1000 48k",
    "lin 9990-10010 Hz P=2000 96k",
    "log 10 Hz-Fs/2 P=1000 48k",
    "log 10 Hz-Fs/2 P=2000 96k",
    "log 100 Hz-10 kHz P=1000 48k",
)


def main():
    for name, e in SCENARIOS.items():
        fs = e.fs
        ax = ap.make_axis(e.f1, e.f2, e.p, e.log, fs)
        n = ap.window_length(ax, fs)
        nfft = next_fast_len(ap.Z * n, real=True)
        segs = ap.czt_segments(ax, n / fs)
        ms = ",".join(str(m) for _, _, m in segs)
        use_fft, hsegs = ap.hybrid_plan(ax, n / fs, nfft, fs)
        hms = ",".join(str(m) for _, _, m in hsegs) or "-"
        print(f"{name};{fs:.0f};{n};{ap.Z * n};{ms};{int(use_fft)};{hms}")


if __name__ == "__main__":
    main()
