# Comparación de reglas de avance entre cuadros (decisión 1.4 de M2-01).
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir el avance entre cuadros con evidencia medida
#             en la máquina del grupo.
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

REACTION_SCEN = {
    # nombre: (fs, P, (F1, F2))   todos con eje lineal
    "ancha completa P=128 96k": (96000.0, 128, (0.0, 48000.0)),
    "ancha completa P=1000 48k": (48000.0, 1000, (0.0, 24000.0)),
    "ancha completa P=1000 16k": (16000.0, 1000, (0.0, 8000.0)),
    "2 kHz P=1000 48k": (48000.0, 1000, (1000.0, 3000.0)),
    "angosta 20 Hz P=2000 48k": (48000.0, 2000, (990.0, 1010.0)),
}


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
    rule, seed, fs, p, view = args
    ap.hop_seconds = lambda ax, fs_: hop_for(rule, ax, fs_)
    f1, f2 = view
    ev.random_view = lambda _r, _fs, _l: (f1, f2, max(f1, 20.0),
                                           min(f2, 0.45 * fs))
    return ev.t_reaction(np.random.default_rng(seed), fs, p, False,
                         "hibrido")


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
    for name, (fs, p, view) in REACTION_SCEN.items():
        cells, limit = [], None
        for rule in ["a", "b", "c"]:
            jobs = [(rule, 3000 + i, fs, p, view) for i in range(cases)]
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
    for name, fs, p, f1, f2, log in te.SCENARIOS:
        if name not in costs:
            continue
        ax = ap.make_axis(f1, f2, p, log, fs)
        row = []
        for rule in RULES:
            hop = hop_for(rule, ax, fs)
            load = 2 * costs[name] / (1e3 * hop) * 100
            row.append(f"{load:5.1f}% ({1e3 * hop:3.0f})")
        print(f"{name:32s} {costs[name]:8.3f}  " + "  ".join(
            f"{c:>12s}" for c in row))
    print("Entre paréntesis: avance en ms.\n")

    print("Parte 3: NFR-16 exige un cuadro por cada 100 ms o menos")
    for rule in RULES:
        worst = max(hop_for(rule, ap.make_axis(f1, f2, p, log, fs), fs)
                    for _, fs, p, f1, f2, log in te.SCENARIOS)
        print(f"  {rule} ({RULE_TXT[rule]:24s}): avance máximo "
              f"{1e3 * worst:5.1f} ms -> margen {100 - 1e3 * worst:5.1f} ms")


if __name__ == "__main__":
    main()
