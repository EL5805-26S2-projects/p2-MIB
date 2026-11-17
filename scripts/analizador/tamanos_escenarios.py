# Tamaños de FFT y tramos de chirp-z por escenario, para medir el costo.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir y justificar el método del analizador de
#             espectro con evidencia numérica antes de implementarlo.
"""Exporta, por escenario, el largo de ventana N, el tamaño de la FFT con
relleno de ceros y los tramos (M) del chirp-z, para medir el costo en C++.

Salida (stdout), una línea por escenario:
    nombre;fs;N;nfft_real;M1,M2,...;hibrido_usa_fft;Mh1,Mh2,...
"""
import prototipo as ap
from scipy.fft import next_fast_len

SCENARIOS = [
    # nombre, fs, P, F1, F2, log
    ("lin completa P=1000 48k", 48000.0, 1000, 0.0, 24000.0, False),
    ("lin completa P=2000 96k", 96000.0, 2000, 0.0, 48000.0, False),
    ("lin 2 kHz P=1000 48k", 48000.0, 1000, 1000.0, 3000.0, False),
    ("lin 200 Hz P=1000 48k", 48000.0, 1000, 900.0, 1100.0, False),
    ("lin 20 Hz P=1000 48k", 48000.0, 1000, 990.0, 1010.0, False),
    ("lin 20 Hz P=2000 96k", 96000.0, 2000, 9990.0, 10010.0, False),
    ("log 10 Hz-Fs/2 P=1000 48k", 48000.0, 1000, 10.0, 24000.0, True),
    ("log 10 Hz-Fs/2 P=2000 96k", 96000.0, 2000, 10.0, 48000.0, True),
    ("log 100 Hz-10 kHz P=1000 48k", 48000.0, 1000, 100.0, 10000.0, True),
]



def main():
    for name, fs, p, f1, f2, log in SCENARIOS:
        ax = ap.make_axis(f1, f2, p, log, fs)
        n = ap.window_length(ax, fs)
        nfft = next_fast_len(ap.Z * n, real=True)
        segs = ap.czt_segments(ax, n / fs)
        ms = ",".join(str(m) for _, _, m in segs)
        use_fft, hsegs = ap.hybrid_plan(ax, n / fs, nfft, fs)
        hms = ",".join(str(m) for _, _, m in hsegs) or "-"
        print(f"{name};{fs:.0f};{n};{nfft};{ms};{int(use_fft)};{hms}")


if __name__ == "__main__":
    main()
