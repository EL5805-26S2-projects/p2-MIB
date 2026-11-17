# Comparación de reglas de avance entre cuadros (decisión 1.4 de M2-01).
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir el avance entre cuadros con evidencia medida
#             en la máquina del grupo.
#
# Modificación: escenarios tomados de escenarios.py; la vista y el avance
#               se pasan como parámetros a la prueba de reacción.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: un solo lugar para cada escenario (SSOT) y sin sustituir
#             funciones de otros módulos (DRY, sin acoplamiento oculto).
"""Compara cuatro reglas de avance entre cuadros del analizador:

    a   50 ms fijo
    b   min(50 ms, T/4)
    c   25 ms fijo
    d   como (b) con eje lineal, 100 ms fijo con eje logarítmico

Parte 1, NFR-15 (solo eje lineal): peor tiempo de reacción frente al límite
3/dFr + 0,1 s en los escenarios más ajustados.  Con eje lineal (d) es igual
a (b), así que no se repite.

Parte 2, carga de CPU: cuadros por segundo de cada regla por el costo por
cuadro del híbrido medido en esta máquina (resultados/costo_metodos.txt,
sección Z=4), con dos canales.  Se expresa en % de un núcleo.

Parte 3, NFR-16 (un cuadro por cada 100 ms o menos): avance máximo de cada
regla.

Uso:  python3 comparar_avance.py      (requiere haber corrido el paso 6 de
                                       correr_todo.sh)
"""
import re
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

import escenarios as esc
import evaluar_nfr as ev
import prototipo as ap
import tamanos_escenarios as te

RULES = ["a", "b", "c", "d"]
RULE_TXT = {
    "a": "50 ms fijo",
    "b": "min(50 ms, T/4)",
    "c": "25 ms fijo",
    "d": "(b) lineal, 100 ms log",
}

REACTION_SCEN = esc.seleccionar(   # todos con eje lineal
    "lin 0-Fs/2 P=128 96k",
    "lin 0-Fs/2 P=1000 48k",
    "lin 0-Fs/2 P=1000 16k",
    "lin 1-3 kHz P=1000 48k",
    "lin 990-1010 Hz P=2000 48k",
)


def is_log(ax):
    d = np.diff(ax.points)
    return not np.allclose(d, d[0], rtol=1e-6)


def hop_for(rule, ax, fs):
    t = ap.window_length(ax, fs) / fs
    if rule == "a":
        return 0.05
    if rule == "c":
        return 0.025
    if rule == "d" and is_log(ax):
        return 0.1
    return min(0.05, t / 4)          # b, y d con eje lineal


def run_reaction(args):
    rule, seed, e = args
    ax = ap.make_axis(e.f1, e.f2, e.p, False, e.fs)
    return ev.t_reaction(np.random.default_rng(seed), e.fs, e.p, False,
                         "hibrido", view=e.view, hop=hop_for(rule, ax, e.fs))


def read_costs(path):
    """Costo del híbrido (ms) por escenario, sección Z=4."""
    costs, section = {}, None
    for line in Path(path).read_text().splitlines():
        if line.startswith("###"):
            section = line.strip()
            continue
        if section != "### Z=4" or not re.search(r"\d+\.\d+\s*$", line):
            continue
        name = line[:34].strip()
        costs[name] = float(line.split()[-1])
    return costs


def main(cases=30):
    print("Parte 1: NFR-15 (eje lineal), peor tiempo de reacción medido\n")
    print(f"{'escenario':28s} {'límite':>7s}  " +
          "  ".join(f"{r}: peor (margen)" for r in ["a", "b", "c"]))
    for name, e in REACTION_SCEN.items():
        cells, limit = [], None
        for rule in ["a", "b", "c"]:
            jobs = [(rule, 3000 + i, e) for i in range(cases)]
            with ProcessPoolExecutor() as ex:
                res = [r for r in ex.map(run_reaction, jobs) if r]
            limit = res[0]["lim15"]
            worst = max(r["t15"] for r in res)
            ok = all(r["nfr15"] for r in res)
            cells.append(f"{1e3 * worst:5.0f} ({1e3 * (limit - worst):4.0f})"
                         + ("" if ok else " FALLA"))
        print(f"{name:28s} {1e3 * limit:5.0f} ms  " + "  ".join(
            f"{c:>17s}" for c in cells))
    print("(d) con eje lineal es igual a (b).  Tiempos en ms.\n")

    cost_file = Path(__file__).with_name("resultados") / "costo_metodos.txt"
    if not cost_file.exists():
        sys.exit(f"Falta {cost_file}: corre antes el paso 6 de correr_todo.sh")
    costs = read_costs(cost_file)
    print("Parte 2: carga de CPU con dos canales (% de un núcleo)\n")
    print(f"{'escenario':32s} {'hibr[ms]':>8s}  " +
          "  ".join(f"{r:>12s}" for r in RULES))
    for name, e in te.SCENARIOS.items():
        if name not in costs:
            continue
        ax = ap.make_axis(e.f1, e.f2, e.p, e.log, e.fs)
        row = []
        for rule in RULES:
            hop = hop_for(rule, ax, e.fs)
            load = 2 * costs[name] / (1e3 * hop) * 100
            row.append(f"{load:5.1f}% ({1e3 * hop:3.0f})")
        print(f"{name:32s} {costs[name]:8.3f}  " + "  ".join(
            f"{c:>12s}" for c in row))
    print("Entre paréntesis: avance en ms.\n")

    print("Parte 3: NFR-16 exige un cuadro por cada 100 ms o menos")
    for rule in RULES:
        worst = max(hop_for(rule, ap.make_axis(e.f1, e.f2, e.p, e.log, e.fs),
                            e.fs) for e in te.SCENARIOS.values())
        print(f"  {rule} ({RULE_TXT[rule]:24s}): avance máximo "
              f"{1e3 * worst:5.1f} ms -> margen {100 - 1e3 * worst:5.1f} ms")


if __name__ == "__main__":
    main()
