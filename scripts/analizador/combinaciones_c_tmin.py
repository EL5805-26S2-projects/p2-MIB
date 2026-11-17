# Combinaciones de c y T mínima en los escenarios más ajustados.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir y justificar el método del analizador de
#             espectro con evidencia numérica antes de implementarlo.
"""Combinaciones de c y T mínima en los escenarios más ajustados (híbrido).

Uso:  VENTANA=blackman python3 combinaciones_c_tmin.py
"""
from concurrent.futures import ProcessPoolExecutor

import numpy as np

import prototipo as ap
import evaluar_nfr as ev

SCEN = {
    "ancha P=128 96k": (96000.0, 128, (0.0, 48000.0), False),
    "ancha P=1000 16k": (16000.0, 1000, (0.0, 8000.0), False),
    "angosta 20 Hz P=2000 48k": (48000.0, 2000, (990.0, 1010.0), False),
    "log 10 Hz-Fs/2 P=2000 48k": (48000.0, 2000, (10.0, 24000.0), True),
}


def run(args):
    test, seed, fs, p, view, log, c, tmin = args
    ap.C_RES, ap.T_MIN = c, tmin
    f1, f2 = view
    ev.random_view = lambda _r, _fs, _l: (f1, f2, max(f1, 20.0),
                                           min(f2, 0.45 * fs))
    return test(np.random.default_rng(seed), fs, p, log, "hibrido")


def main(cases=30):
    for c in [3.0, 3.5, 4.0]:
        for tmin in [0.0625, 0.075]:
            print(f"\n== {ap.WINDOW} c={c}  T_min={tmin * 1e3:.1f} ms")
            for name, (fs, p, view, log) in SCEN.items():
                tests = [ev.t_resolution, ev.t_amplitude, ev.t_dynamic]
                if not log:
                    tests.append(ev.t_reaction)
                jobs = [(t, 2000 + i, fs, p, view, log, c, tmin)
                        for t in tests for i in range(cases)]
                with ProcessPoolExecutor() as ex:
                    res = list(ex.map(run, jobs))
                s = ev.summarize(res)
                txt = " ".join(f"{k.upper()} {100 * v:3.0f}%"
                               for k, (v, n) in s.items())
                t15 = [(r["t15"], r["lim15"]) for r in res if r and "t15" in r]
                extra = ""
                if t15:
                    extra = (f" | NFR-15 límite {1e3 * t15[0][1]:.0f} ms,"
                             f" peor {1e3 * max(t for t, _ in t15):.0f} ms")
                print(f"  {name:26s} {txt}{extra}")


if __name__ == "__main__":
    main()
