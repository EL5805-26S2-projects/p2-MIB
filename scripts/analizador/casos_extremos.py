# Casos extremos: vistas de 20 Hz, vistas anchas con P pequeño y eje log.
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
"""Casos extremos del analizador: vistas angostas (20 Hz, la del informe),
vistas anchas con P pequeño (dFr grande, NFR-15 más ajustado) y eje
logarítmico desde 10 Hz.  Avance entre cuadros: el del prototipo.

Uso:  METODOS=fft,czt,hibrido Z=4 python3 casos_extremos.py
"""
import os
from concurrent.futures import ProcessPoolExecutor

import numpy as np

import escenarios as esc
import evaluar_nfr as ev

SCENARIOS = esc.seleccionar(
    "lin 990-1010 Hz P=2000 48k",
    "lin 9990-10010 Hz P=640 96k",
    "lin 275-325 Hz P=1000 44.1k",
    "lin 0-Fs/2 P=128 96k",
    "lin 0-Fs/2 P=1000 16k",
    "log 10 Hz-Fs/2 P=2000 48k",
    "log 10-100 Hz P=1000 44.1k",
)

METHODS = os.environ.get("METODOS", "fft,czt,hibrido").split(",")


def run(args):
    test, seed, e, method = args
    return test(np.random.default_rng(seed), e.fs, e.p, e.log, method,
                view=e.view)


def main(cases=40):
    for name, e in SCENARIOS.items():
        print(f"\n== {name}")
        tests = [ev.t_amplitude, ev.t_resolution, ev.t_dynamic]
        if not e.log:
            tests.append(ev.t_reaction)
        for method in METHODS:
            jobs = [(t, 1000 + i, e, method)
                    for t in tests for i in range(cases)]
            with ProcessPoolExecutor() as ex:
                res = list(ex.map(run, jobs))
            print(f"  {method:7s} {ev.format_summary(res)}")


if __name__ == "__main__":
    main()
