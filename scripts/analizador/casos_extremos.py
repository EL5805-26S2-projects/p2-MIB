# Casos extremos: vistas de 20 Hz, vistas anchas con P pequeño y eje log.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir y justificar el método del analizador de
#             espectro con evidencia numérica antes de implementarlo.
"""Casos extremos del analizador: vistas angostas (20 Hz, la del informe),
vistas anchas con P pequeño (dFr grande, NFR-15 más ajustado) y eje
logarítmico desde 10 Hz.  Avance entre cuadros: min(50 ms, T/4).

Uso:  METODOS=fft,czt,hibrido Z=4 python3 casos_extremos.py
"""
import os
from concurrent.futures import ProcessPoolExecutor

import numpy as np

import prototipo as ap
import evaluar_nfr as ev


def run(args):
    test, seed, fs, p, view, log, method, hop = args
    ap.HOP_MAX = hop
    rng = np.random.default_rng(seed)
    f1, f2 = view

    def fixed_view(_rng, _fs, _log):
        return f1, f2, max(f1, 20.0), min(f2, 0.45 * fs)

    ev.random_view = fixed_view
    return test(rng, fs, p, log, method)


SCENARIOS = {
    # nombre: (fs, P, (F1, F2), log)
    "angosta 20 Hz @1 kHz, P=2000, 48k": (48000.0, 2000, (990.0, 1010.0), False),
    "angosta 20 Hz @10 kHz, P=640, 96k": (96000.0, 640, (9990.0, 10010.0), False),
    "angosta 50 Hz @300 Hz, P=1000, 44.1k": (44100.0, 1000, (275.0, 325.0), False),
    "ancha completa, P=128, 96k": (96000.0, 128, (0.0, 48000.0), False),
    "ancha completa, P=1000, 16k": (16000.0, 1000, (0.0, 8000.0), False),
    "log 10 Hz-Fs/2, P=2000, 48k": (48000.0, 2000, (10.0, 24000.0), True),
    "log 10-100 Hz, P=1000, 44.1k": (44100.0, 1000, (10.0, 100.0), True),
}


METHODS = os.environ.get("METODOS", "fft,czt,hibrido").split(",")


def main(cases=40):
    for name, (fs, p, view, log) in SCENARIOS.items():
        print(f"\n== {name}")
        for method in METHODS:
            for hop in ["T/4"]:
                ax = ap.make_axis(view[0], view[1], p, log, fs)
                hop_v = ap.hop_seconds(ax, fs)
                tests = [ev.t_amplitude, ev.t_resolution, ev.t_dynamic]
                if not log:
                    tests.append(ev.t_reaction)
                jobs = [(t, 1000 + i, fs, p, view, log, method, hop_v)
                        for t in tests for i in range(cases)]
                with ProcessPoolExecutor() as ex:
                    res = list(ex.map(run, jobs))
                s = ev.summarize(res)
                txt = "  ".join(f"{k.upper()} {100 * v:5.1f}%"
                                for k, (v, n) in s.items())
                t15 = [(r["t15"], r["lim15"]) for r in res
                       if r and "t15" in r]
                extra = ""
                if t15:
                    extra = (f"  | NFR-15 límite {1e3 * t15[0][1]:.0f} ms,"
                             f" peor {1e3 * max(t for t, _ in t15):.0f} ms")
                hop_txt = hop if isinstance(hop, str) else f"{1e3 * hop:.0f} ms"
                print(f"  {method:4s} avance {hop_txt:6s} {txt}{extra}")


if __name__ == "__main__":
    main()
