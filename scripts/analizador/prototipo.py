# Prototipo del algoritmo del analizador (no es código de producción).
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir y justificar el método del analizador de
#             espectro con evidencia numérica antes de implementarlo.
#
# Modificación: toda ventana sale de get_window, sin un caso especial para
#               Hann; comentario del avance actualizado a la decisión 1.4.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: la misma definición de ventana que los demás scripts (SSOT).
#
# Modificación: opción AGRUPACION para comparar dos formas de agrupar las
#               celdas angostas en tramos de chirp-z.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: #25, decisión 4, medida en la máquina del grupo.
"""Prototipo del analizador de espectro (M2-01).

Modela el algoritmo completo de un cuadro de magnitud:

    eje (P puntos, celdas)  ->  ventana de duración T = max(C/dFr, T_MIN)
        ->  DTFT en una rejilla fina  ->  máximo por celda

con cuatro formas de obtener la rejilla fina:

    "hibrido" bins de la FFT con relleno de ceros (Z veces N) en las celdas
              que contienen al menos un bin, y chirp-z por tramos en las
              celdas más angostas que un bin.
    "czt"     chirp-z por tramos en todo el eje: en cada tramo la rejilla es
              lineal, con separación s = min(ancho de celda, 1/(Z T)).
    "fft"     FFT real con relleno de ceros (bins de 1/(Z T)); en celdas
              más angostas que un bin se interpola linealmente la magnitud.
    "puntos"  DTFT evaluada solo en los P puntos (sin sobremuestreo ni
              máximo por celda): referencia para mostrar el scalloping.

No es código de producción: sirve para decidir el método.
"""
from __future__ import annotations

import os
from dataclasses import dataclass

import numpy as np
from scipy.fft import next_fast_len, rfft
from scipy.signal import CZT, get_window

# ---------------------------------------------------------------- parámetros
# Decisiones de Isaac (M2-01).  Se pueden cambiar con variables de entorno
# para comparar alternativas: VENTANA, C, T_MIN, Z.
WINDOW = os.environ.get("VENTANA", "blackman")  # 1.1: Blackman
C_RES = float(os.environ.get("C", 3.5))          # 1.2: T = C_RES / dFr
T_MIN = float(os.environ.get("T_MIN", 0.0625))   # 1.2: s, imagen en -f a 20 Hz
Z = int(os.environ.get("Z", 4))                  # 1.3: sobremuestreo de la rejilla
HOP_MAX = 0.05     # 1.4: avance = min(HOP_MAX, T/4)
# #25, decisión 4: cómo agrupar en tramos de chirp-z las celdas más angostas
# que un bin.  "duplicacion": tramo nuevo cada vez que el ancho deseado se
# duplica (la usada en M2-01).  "contiguo": un tramo por grupo contiguo de
# celdas angostas, con la separación de la más angosta del grupo.
AGRUPACION = os.environ.get("AGRUPACION", "duplicacion")


# ---------------------------------------------------------------- eje
@dataclass
class Axis:
    points: np.ndarray   # P frecuencias (Hz)
    edges: np.ndarray    # P+1 bordes de celda (Hz)
    delta: np.ndarray    # separación local entre puntos vecinos (Hz)


def make_axis(f1: float, f2: float, p: int, log: bool, fs: float) -> Axis:
    u = np.linspace(0.0, 1.0, p)
    if log:
        pts = f1 * (f2 / f1) ** u
        pts[0], pts[-1] = f1, f2
        lp = np.log(pts)
        mid = np.exp(0.5 * (lp[1:] + lp[:-1]))
        step = lp[1] - lp[0]
        first, last = np.exp(lp[0] - step / 2), np.exp(lp[-1] + step / 2)
    else:
        pts = f1 + (f2 - f1) * u
        pts[0], pts[-1] = f1, f2
        mid = 0.5 * (pts[1:] + pts[:-1])
        step = pts[1] - pts[0]
        first, last = pts[0] - step / 2, pts[-1] + step / 2
    edges = np.concatenate(([max(first, 0.0)], mid, [min(last, fs / 2)]))
    d = np.diff(pts)
    delta = np.concatenate(([d[0]], 0.5 * (d[1:] + d[:-1]), [d[-1]]))
    return Axis(pts, edges, delta)


def resolution_target(ax: Axis) -> float:
    """dFr más exigente de la vista: max(4 delta_min, 2 Hz)."""
    return max(4.0 * ax.delta.min(), 2.0)


def hop_seconds(ax: Axis, fs: float) -> float:
    """Avance entre cuadros: min(50 ms, T/4)."""
    return min(HOP_MAX, window_length(ax, fs) / fs / 4)


def window_length(ax: Axis, fs: float) -> int:
    t = max(C_RES / resolution_target(ax), T_MIN)
    return int(round(t * fs))


# ---------------------------------------------------------------- rejillas
def czt_segments(ax: Axis, t_win: float):
    """Tramos [a, b] con separación lineal s <= ancho de celda y <= 1/(Z T).
    Un tramo nuevo empieza cuando la separación deseada se duplica."""
    widths = np.diff(ax.edges)
    want = np.minimum(widths, 1.0 / (Z * t_win))
    segs = []
    k0 = 0
    p = len(ax.points)
    while k0 < p:
        s = want[k0]
        k1 = k0
        while k1 + 1 < p and want[k1 + 1] <= 2.0 * s:
            k1 += 1
        a, b = ax.edges[k0], ax.edges[k1 + 1]
        m = int(np.ceil((b - a) / s)) + 1
        segs.append((a, b, m))
        k0 = k1 + 1
    return segs


def hybrid_plan(ax: Axis, t_win: float, nfft: int, fs: float):
    """Divide las celdas en dos grupos:
    - celdas con al menos un bin de la FFT (ancho >= fs/nfft): se usan
      los bins de la FFT con relleno de ceros;
    - celdas más angostas que un bin: chirp-z por tramos.
    Devuelve (usar_fft, tramos_czt)."""
    bin_w = fs / nfft
    widths = np.diff(ax.edges)
    narrow = widths < bin_w
    if not narrow.any():
        return True, []
    return (not narrow.all()), narrow_segments(ax, narrow, t_win)


def narrow_segments(ax: Axis, narrow: np.ndarray, t_win: float):
    """Tramos de chirp-z que cubren las celdas marcadas en @p narrow, según
    AGRUPACION."""
    idx = np.flatnonzero(narrow)
    if AGRUPACION == "duplicacion":
        # Bordes del subconjunto angosto (contiguo al inicio del eje en
        # todas las vistas medidas en M2-01).
        sub = Axis(ax.points[narrow], ax.edges[idx[0]:idx[-1] + 2],
                   ax.delta[narrow])
        return czt_segments(sub, t_win)
    if AGRUPACION != "contiguo":
        raise ValueError(f"AGRUPACION desconocida: {AGRUPACION}")
    widths = np.diff(ax.edges)
    segs = []
    runs = np.split(idx, np.flatnonzero(np.diff(idx) > 1) + 1)
    for run in runs:
        a, b = ax.edges[run[0]], ax.edges[run[-1] + 1]
        s = widths[run].min()
        segs.append((a, b, int(np.ceil((b - a) / s)) + 1))
    return segs


def eval_czt(xw: np.ndarray, fs: float, segs):
    grids, mags = [], []
    for a, b, m in segs:
        g = np.linspace(a, b, m)
        step = (b - a) / (m - 1) if m > 1 else 0.0
        t = CZT(len(xw), m, w=np.exp(-2j * np.pi * step / fs),
                a=np.exp(2j * np.pi * a / fs))
        grids.append(g)
        mags.append(np.abs(t(xw)))
    return np.concatenate(grids), np.concatenate(mags)


def max_per_cell(ax: Axis, grid: np.ndarray, mag: np.ndarray) -> np.ndarray:
    order = np.argsort(grid, kind="stable")
    grid, mag = grid[order], mag[order]
    idx = np.searchsorted(grid, ax.edges, side="left")
    idx[-1] = np.searchsorted(grid, ax.edges[-1], side="right")
    out = np.empty(len(ax.points))
    for k in range(len(ax.points)):
        lo, hi = idx[k], idx[k + 1]
        if hi > lo:
            out[k] = mag[lo:hi].max()
        else:  # celda sin puntos de la rejilla: interpolar en el punto
            out[k] = np.interp(ax.points[k], grid, mag)
    return out


# ---------------------------------------------------------------- cuadro
def frame(x: np.ndarray, fs: float, ax: Axis, method: str) -> np.ndarray:
    """Magnitud calibrada (lineal, A = amplitud) en los P puntos.
    `x` son las últimas muestras disponibles; se usan las N finales."""
    n = window_length(ax, fs)
    xs = x[-n:]
    w = get_window(WINDOW, n, fftbins=False)
    xw = xs * w
    gain = 2.0 / w.sum()
    if method == "czt":
        g, m = eval_czt(xw, fs, czt_segments(ax, n / fs))
        return gain * max_per_cell(ax, g, m)
    if method == "puntos":
        segs = [(ax.points[0], ax.points[-1], len(ax.points))]
        if np.allclose(np.diff(ax.points), ax.points[1] - ax.points[0]):
            _, m = eval_czt(xw, fs, segs)
            return gain * m
        e = np.exp(-2j * np.pi * np.outer(ax.points, np.arange(n)) / fs)
        out = np.abs(e @ xw)
        return gain * out
    if method == "fft":
        nfft = next_fast_len(Z * n, real=True)
        mag = np.abs(rfft(xw, nfft))
        grid = np.arange(len(mag)) * fs / nfft
        return gain * max_per_cell(ax, grid, mag)
    if method == "hibrido":
        nfft = next_fast_len(Z * n, real=True)
        use_fft, segs = hybrid_plan(ax, n / fs, nfft, fs)
        grids, mags = [], []
        if use_fft:
            mag = np.abs(rfft(xw, nfft))
            grids.append(np.arange(len(mag)) * fs / nfft)
            mags.append(mag)
        if segs:
            g, m = eval_czt(xw, fs, segs)
            grids.append(g)
            mags.append(m)
        return gain * max_per_cell(ax, np.concatenate(grids),
                                   np.concatenate(mags))
    raise ValueError(method)


def fft_sizes(fs: float, ax: Axis, method: str):
    """Tamaños de las FFT que necesita un cuadro (para estimar costo)."""
    n = window_length(ax, fs)
    if method == "fft":
        return [("real", next_fast_len(Z * n, real=True))]
    sizes = []
    for a, b, m in czt_segments(ax, n / fs):
        # Bluestein: FFT directa + inversa de tamaño >= n + m - 1
        L = next_fast_len(n + m - 1)
        sizes += [("complex", L), ("complex", L)]
    return sizes
