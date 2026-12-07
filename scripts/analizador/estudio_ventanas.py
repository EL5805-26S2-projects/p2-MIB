# Estudio de ventanas: resolución (NFR-9), reacción (NFR-15) y lóbulos (NFR-12).
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir y justificar el método del analizador de
#             espectro con evidencia numérica antes de implementarlo.
"""Estudio rápido: qué ventana y qué duración T = c / dFr cumplen a la vez
NFR-9 (resolución), NFR-10 (scalloping), NFR-12 (rango dinámico) y
NFR-15 (tiempo de reacción) del analizador.

Unidades: frecuencias en "bins" = 1/T.  c = T * dFr.
"""
import numpy as np
from scipy.signal import get_window

N = 4096          # muestras de la ventana (modelo casi continuo)
PAD = 64          # sobremuestreo de la DTFT para evaluarla fina

WINDOWS = {
    "hann": "hann",
    "hamming": "hamming",
    "blackman": "blackman",
    "blackmanharris": "blackmanharris",
    "nuttall": "nuttall",
    "kaiser b=8": ("kaiser", 8.0),
    "kaiser b=10": ("kaiser", 10.0),
    "flattop": "flattop",
}


def dtft(w, f_bins):
    """W(f) para f en bins (1/T), normalizada a W(0)=1."""
    n = np.arange(len(w))
    e = np.exp(-2j * np.pi * np.outer(f_bins, n) / len(w))
    return (e @ w) / w.sum()


def min_sep_for_dip(w, phases=np.linspace(0, 2 * np.pi, 24, endpoint=False),
                    frac=1.0):
    """Separación mínima c (bins) para que dos tonos iguales muestren dos
    máximos con >= 3 dB de caída, en la fracción `frac` de las fases."""
    for c in np.arange(1.0, 8.0, 0.05):
        f = np.linspace(-c, c, 801)
        wa = dtft(w, f + c / 2)
        wb = dtft(w, f - c / 2)
        ok = 0
        for ph in phases:
            mag = np.abs(wa + np.exp(1j * ph) * wb)
            mid = len(f) // 2
            left = mag[:mid].max()
            right = mag[mid:].max()
            dip = mag[np.argmax(mag[:mid]):mid + np.argmax(mag[mid:])].min()
            if dip <= min(left, right) / np.sqrt(2):
                ok += 1
        if ok >= frac * len(phases):
            return c
    return np.nan


def scallop_db(w, offset_bins):
    return 20 * np.log10(np.abs(dtft(w, np.array([offset_bins]))[0]))


def sidelobe_beyond_db(w, f0_bins):
    f = np.linspace(f0_bins, f0_bins + 40, 4000)
    return 20 * np.log10(np.abs(dtft(w, f)).max())


def reaction_fraction(w):
    """Fracción final de la ventana que debe tener el tono para quedar a
    -1 dB de su valor final."""
    cum = np.cumsum(w[::-1]) / w.sum()
    return (np.argmax(cum >= 10 ** (-1 / 20)) + 1) / len(w)


print(f"{'ventana':16s} {'c_todas':>7s} {'c_90%':>6s} {'c_max':>6s} "
      f"{'scal(c/8)':>9s} {'scal x2':>8s} {'lobulo@10c':>10s}")
for name, spec in WINDOWS.items():
    w = get_window(spec, N, fftbins=False)
    c_all = min_sep_for_dip(w)
    c_90 = min_sep_for_dip(w, frac=0.9)
    q = reaction_fraction(w)
    c_max = 3.0 / q                      # NFR-15 con avance <= 0.1 s
    c = c_all
    s1 = scallop_db(w, c / 8)            # punto a medio camino, dFr = 4 delta
    s2 = scallop_db(w, c / 16)           # evaluando 2x más fino + máximo
    sl = sidelobe_beyond_db(w, 10 * c)   # tono 60 dB más débil a 10 dFr
    print(f"{name:16s} {c_all:7.2f} {c_90:6.2f} {c_max:6.2f} "
          f"{s1:9.2f} {s2:8.2f} {sl:10.1f}")
