# Planificación de FFTW: ESTIMATE contra MEASURE en los escenarios del costo.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: #25, decisión 6: elegir cómo planifica FFTW el estimador a
#             partir de lo que tarda configure() y lo que tarda cada cuadro.
"""Mide, por escenario y por agrupación de celdas angostas, el tiempo de
crear los planes de un cuadro del híbrido (configure()) y el de ejecutarlos
(render()), con FFTW_ESTIMATE y con FFTW_MEASURE.

Los tamaños son los que usará el estimador (decisión 5): el menor par con
factores 2, 3, 5 y 7 para la FFT real, y el menor con esos factores para
cada chirp-z.  Cada medición corre en un proceso nuevo para que FFTW no
reutilice lo que ya planificó.

Uso:  python3 medir_planificacion.py <ejecutable planificacion_fftw>
"""
import subprocess
import sys

import numpy as np

import prototipo as ap
import tamanos_escenarios as te

GROUPINGS = ["duplicacion", "contiguo"]
MODES = ["estimate", "measure"]


def fft_size(n, even=False):
    """Menor m >= n con factores 2, 3, 5 y 7 (par si @p even)."""
    m = max(int(n), 1)
    while True:
        r = m
        for f in (2, 3, 5, 7):
            while r % f == 0:
                r //= f
        if r == 1 and (not even or m % 2 == 0):
            return m
        m += 1


def sizes(e, grouping):
    """(nfft, [L de cada tramo de chirp-z]) de un cuadro del híbrido."""
    ap.AGRUPACION = grouping
    ax = ap.make_axis(e.f1, e.f2, e.p, e.log, e.fs)
    n = ap.window_length(ax, e.fs)
    nfft = fft_size(ap.Z * n, even=True)
    _, segs = ap.hybrid_plan(ax, n / e.fs, nfft, e.fs)
    return nfft, [fft_size(n + m - 1) for _, _, m in segs]


def run(exe, mode, nfft, ls):
    out = subprocess.run([exe, mode, str(nfft), *map(str, ls)],
                         capture_output=True, text=True, check=True).stdout
    plan_ms, frame_ms = map(float, out.split())
    return plan_ms, frame_ms


def main():
    exe = sys.argv[1]
    for grouping in GROUPINGS:
        print(f"\n### AGRUPACION={grouping}")
        print(f"{'escenario':32s} {'nfft':>7s} {'tramos L':>16s}   "
              f"{'ESTIMATE plan/cuadro [ms]':>26s}   "
              f"{'MEASURE plan/cuadro [ms]':>26s}")
        for name, e in te.SCENARIOS.items():
            nfft, ls = sizes(e, grouping)
            res = [run(exe, m, nfft, ls) for m in MODES]
            ltxt = ",".join(map(str, ls)) or "-"
            cells = "   ".join(f"{p:12.1f} / {f:9.3f}" for p, f in res)
            print(f"{name:32s} {nfft:7d} {ltxt:>16s}   {cells}")
    print("\nplan: crear todos los planes de un cuadro (configure()).")
    print("cuadro: ejecutar la FFT real y las chirp-z de un cuadro (render()).")


if __name__ == "__main__":
    np.seterr(all="ignore")
    main()
