# Combinaciones de c y T mínima en los escenarios más ajustados.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir y justificar el método del analizador de
#             espectro con evidencia numérica antes de implementarlo.
#
# Modificación: escenarios tomados de escenarios.py y vista pasada como
#               parámetro a las pruebas.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: un solo lugar para cada escenario (SSOT) y sin sustituir
#             funciones de otros módulos (DRY, sin acoplamiento oculto).
"""Combinaciones de c y T mínima en los escenarios más ajustados (híbrido).

c y T mínima son los parámetros que este estudio barre, así que se fijan
en el prototipo (ap.C_RES, ap.T_MIN) antes de cada caso.

Uso:  VENTANA=blackman python3 combinaciones_c_tmin.py
"""
from concurrent.futures import ProcessPoolExecutor

import numpy as np

import escenarios as esc
import evaluar_nfr as ev
import prototipo as ap

SCENARIOS = esc.seleccionar(
    "lin 0-Fs/2 P=128 96k",
    "lin 0-Fs/2 P=1000 16k",
    "lin 990-1010 Hz P=2000 48k",
    "log 10 Hz-Fs/2 P=2000 48k",
)


def run(args):
    test, seed, e, c, tmin = args
    ap.C_RES, ap.T_MIN = c, tmin
    return test(np.random.default_rng(seed), e.fs, e.p, e.log, "hibrido",
                view=e.view)


def main(cases=30):
    for c in [3.0, 3.5, 4.0]:
        for tmin in [0.0625, 0.075]:
            print(f"\n== {ap.WINDOW} c={c}  T_min={tmin * 1e3:.1f} ms")
            for name, e in SCENARIOS.items():
                tests = [ev.t_resolution, ev.t_amplitude, ev.t_dynamic]
                if not e.log:
                    tests.append(ev.t_reaction)
                jobs = [(t, 2000 + i, e, c, tmin)
                        for t in tests for i in range(cases)]
                with ProcessPoolExecutor() as ex:
                    res = list(ex.map(run, jobs))
                print(f"  {name:28s} {ev.format_summary(res)}")


if __name__ == "__main__":
    main()
