# Evaluación del prototipo contra NFR-9, 10, 11, 12 y 15 con casos aleatorios.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir y justificar el método del analizador de
#             espectro con evidencia numérica antes de implementarlo.
#
# Modificación: las pruebas reciben la vista y el avance como parámetros.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: que los demás scripts no sustituyan funciones de este módulo
#             (acoplamiento oculto) ni repitan ese código (DRY).
"""Evaluación del prototipo contra NFR-9, 10, 11, 12 y 15 con casos
aleatorios (Fs, P, vista y señales no anunciadas), como la evaluación
automática del profesor.  Un criterio se cumple con >= 90 % de los casos.

Uso:  METODOS=fft,czt,hibrido Z=4 python3 evaluar_nfr.py [casos] [semilla]
"""
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

import prototipo as ap

FS_SET = [16000.0, 32000.0, 44100.0, 48000.0, 96000.0]
P_SET = [128, 300, 640, 1000, 1500, 2000]
METHODS_LIN = os.environ.get("METODOS", "puntos,fft,czt,hibrido").split(",")
METHODS_LOG = [m for m in METHODS_LIN if m != "puntos"]


# ---------------------------------------------------------------- casos
def random_view(rng, fs, log):
    while True:
        if log:
            f1 = float(np.exp(rng.uniform(np.log(10), np.log(fs / 8))))
            f2 = float(np.exp(rng.uniform(np.log(f1 + 20), np.log(fs / 2))))
        else:
            s = float(np.exp(rng.uniform(np.log(20), np.log(fs / 2))))
            f1 = float(rng.uniform(0, fs / 2 - s))
            f2 = f1 + s
        limits = view_limits(f1, f2, fs)
        if limits[3] - limits[2] > 1e-3:
            return limits


def view_limits(f1, f2, fs):
    """(F1, F2, lo, hi): la vista y el rango de tonos de prueba dentro de
    ella, entre 20 Hz y 0,45 Fs (NFR-10)."""
    return f1, f2, max(f1, 20.0), min(f2, 0.45 * fs)


def pick_view(rng, fs, log, view):
    """La vista fija @p view = (F1, F2) si se da; si no, una al azar."""
    if view is not None:
        return view_limits(view[0], view[1], fs)
    return random_view(rng, fs, log)


def rand_freq(rng, lo, hi, log):
    if log:
        return float(np.exp(rng.uniform(np.log(lo), np.log(hi))))
    return float(rng.uniform(lo, hi))


def tones(fs, n, specs):
    t = np.arange(n) / fs
    return sum(a * np.cos(2 * np.pi * f * t + ph) for a, f, ph in specs)


def db(v):
    return 20 * np.log10(np.maximum(v, 1e-12))


def nearest(ax, f):
    return int(np.argmin(np.abs(ax.points - f)))


def local_dfr(ax, f):
    return max(4.0 * ax.delta[nearest(ax, f)], 2.0)


# ---------------------------------------------------------------- pruebas
def t_amplitude(rng, fs, p, log, method, view=None):
    """NFR-10 y NFR-11 con una senoidal estacionaria."""
    f1, f2, lo, hi = pick_view(rng, fs, log, view)
    ax = ap.make_axis(f1, f2, p, log, fs)
    f = rand_freq(rng, lo, hi, log)
    a = float(np.exp(rng.uniform(np.log(0.01), 0.0)))
    n = ap.window_length(ax, fs)
    mag = ap.frame(tones(fs, n, [(a, f, rng.uniform(0, 2 * np.pi))]),
                   fs, ax, method)
    dfr = local_dfr(ax, f)
    near = np.abs(ax.points - f) <= 2 * dfr
    near[nearest(ax, f)] = True
    k = np.flatnonzero(near)[np.argmax(mag[near])]
    err = db(mag[k]) - db(a)
    return {"nfr10": abs(err) <= 0.5, "nfr11": abs(k - nearest(ax, f)) <= 1,
            "err10": err}


def two_peaks(mag, ia, ib):
    """¿Hay máximos locales cerca de ia e ib con >= 3 dB de caída?"""
    lo, hi = max(ia - 1, 0), min(ib + 1, len(mag) - 1)
    ka = lo + int(np.argmax(mag[lo:min(ia + 2, len(mag))]))
    kb = max(ib - 1, 0) + int(np.argmax(mag[max(ib - 1, 0):hi + 1]))
    if kb <= ka + 1:
        return False
    valley = mag[ka:kb + 1].min()
    return db(valley) <= min(db(mag[ka]), db(mag[kb])) - 3.0


def t_resolution(rng, fs, p, log, method, view=None):
    """NFR-9: dos senoidales iguales separadas dFr."""
    for _ in range(50):
        f1, f2, lo, hi = pick_view(rng, fs, log, view)
        ax = ap.make_axis(f1, f2, p, log, fs)
        fa = rand_freq(rng, lo, hi, log)
        fb = fa + local_dfr(ax, fa)
        if fb <= hi:
            break
    else:
        return None
    n = ap.window_length(ax, fs)
    x = tones(fs, n, [(0.3, fa, rng.uniform(0, 2 * np.pi)),
                      (0.3, fb, rng.uniform(0, 2 * np.pi))])
    mag = ap.frame(x, fs, ax, method)
    return {"nfr9": two_peaks(mag, nearest(ax, fa), nearest(ax, fb))}


def t_dynamic(rng, fs, p, log, method, view=None):
    """NFR-12: 0,5 FS y otra 60 dB más débil, a >= 10 dFr."""
    for _ in range(50):
        f1, f2, lo, hi = pick_view(rng, fs, log, view)
        ax = ap.make_axis(f1, f2, p, log, fs)
        fs_ = rand_freq(rng, lo, hi, log)
        sep = rng.uniform(10, 20) * local_dfr(ax, fs_)
        fw = fs_ + sep if rng.random() < 0.5 else fs_ - sep
        if lo <= fw <= hi:
            break
    else:
        return None
    aw = 0.5 * 10 ** (-60 / 20)
    n = ap.window_length(ax, fs)
    x = tones(fs, n, [(0.5, fs_, rng.uniform(0, 2 * np.pi)),
                      (aw, fw, rng.uniform(0, 2 * np.pi))])
    mag = ap.frame(x, fs, ax, method)
    k = nearest(ax, fw)
    lo_k, hi_k = max(k - 1, 1), min(k + 1, len(mag) - 2)
    kk = lo_k + int(np.argmax(mag[lo_k:hi_k + 1]))
    is_max = mag[kk] >= mag[kk - 1] and mag[kk] >= mag[kk + 1]
    return {"nfr12": bool(is_max and abs(db(mag[kk]) - db(aw)) <= 1.0)}


def t_reaction(rng, fs, p, log, method, view=None, hop=None):
    """NFR-15 (eje lineal): tono que aparece en t0, un cuadro por avance.

    @p hop reemplaza la regla de avance del prototipo (ap.hop_seconds).
    """
    f1, f2, lo, hi = pick_view(rng, fs, False, view)
    ax = ap.make_axis(f1, f2, p, False, fs)
    f = rand_freq(rng, lo, hi, False)
    dfr = local_dfr(ax, f)
    limit = 3.0 / dfr + 0.1
    n = ap.window_length(ax, fs)
    hop = ap.hop_seconds(ax, fs) if hop is None else hop
    t0 = n / fs + rng.uniform(0, hop)               # aparece tras llenar
    total = int((t0 + limit + 0.5) * fs) + n
    t = np.arange(total) / fs
    x = 0.5 * np.cos(2 * np.pi * f * t + rng.uniform(0, 2 * np.pi))
    x[t < t0] = 0.0
    k = nearest(ax, f)
    final = ap.frame(x, fs, ax, method)[k]
    ends = np.arange(n, total, int(round(hop * fs)))
    vals = np.array([ap.frame(x[:e], fs, ax, method)[k] for e in ends])
    ok = np.abs(db(vals) - db(final)) <= 1.0
    times = ends / fs - t0
    # primer instante a partir del cual todos los cuadros quedan en +-1 dB
    bad = np.flatnonzero(~ok)
    first = times[bad[-1] + 1] if len(bad) else times[0]
    return {"nfr15": first <= limit, "t15": first, "lim15": limit}


TESTS = [t_amplitude, t_resolution, t_dynamic]


def run_case(args):
    test, seed, log, method = args
    rng = np.random.default_rng(seed)
    fs = float(rng.choice(FS_SET))
    p = int(rng.choice(P_SET))
    return test(rng, fs, p, log, method)


def summarize(results):
    keys = sorted({k for r in results if r for k in r if k.startswith("nfr")})
    out = {}
    for k in keys:
        v = [r[k] for r in results if r and k in r]
        out[k] = (np.mean(v), len(v))
    return out


def format_summary(results):
    """Una línea con el % de cumplimiento de cada NFR y, si hay pruebas de
    reacción, el límite y el peor tiempo de NFR-15."""
    s = summarize(results)
    txt = "  ".join(f"{k.upper()} {100 * v:5.1f}%" for k, (v, n) in s.items())
    t15 = [(r["t15"], r["lim15"]) for r in results if r and "t15" in r]
    if t15:
        txt += (f"  | NFR-15 límite {1e3 * t15[0][1]:.0f} ms,"
                f" peor {1e3 * max(t for t, _ in t15):.0f} ms")
    return txt

def main():
    cases = int(sys.argv[1]) if len(sys.argv) > 1 else 100
    seed0 = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    jobs = []
    for log, methods in [(False, METHODS_LIN), (True, METHODS_LOG)]:
        for m in methods:
            for test in TESTS:
                for i in range(cases):
                    # misma semilla para todos los métodos: mismos casos
                    jobs.append((test, seed0 * 100000 + i, log, m))
            if not log:
                for i in range(max(cases // 3, 10)):
                    jobs.append((t_reaction, seed0 * 100000 + 50000 + i,
                                 log, m))
    with ProcessPoolExecutor() as ex:
        res = list(ex.map(run_case, jobs, chunksize=4))
    table = {}
    for (test, _, log, m), r in zip(jobs, res):
        table.setdefault((log, m), []).append(r)
    print(f"casos por prueba: {cases}   (umbral de la rúbrica: 90 %)")
    for (log, m), rs in table.items():
        s = summarize(rs)
        txt = "  ".join(f"{k.upper()}: {100 * v:5.1f}% (n={n})"
                        for k, (v, n) in s.items())
        print(f"{'log' if log else 'lin'}  {m:7s} {txt}")
        errs = [r["err10"] for r in rs if r and "err10" in r]
        if errs:
            print(f"{'':13s}error NFR-10: peor {max(map(abs, errs)):.2f} dB,"
                  f" p95 {np.percentile(np.abs(errs), 95):.2f} dB")
        t15 = [(r["t15"], r["lim15"]) for r in rs if r and "t15" in r]
        if t15:
            marg = min(l - t for t, l in t15)
            print(f"{'':13s}NFR-15: menor margen {1e3 * marg:.0f} ms")


if __name__ == "__main__":
    main()
