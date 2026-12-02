# Error de amplitud a baja frecuencia por la imagen en -f (NFR-10), según T.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, elegir y justificar el método del analizador de
#             espectro con evidencia numérica antes de implementarlo.
"""NFR-10 a baja frecuencia: la imagen del tono en -f cae cerca del tono y el
error de amplitud depende de la fase.  Barre la duración T de la ventana
para encontrar la T mínima que deja el error de un tono de 20 Hz por debajo
de 0,5 dB.

Uso:  VENTANA=blackman python3 imagen_baja_frecuencia.py
"""
import os

import numpy as np
from scipy.signal import get_window

FS = 48000.0
WINDOW = os.environ.get("VENTANA", "blackman")
T_LIST = [0.03125, 0.04, 0.045, 0.05, 0.055, 0.0625, 0.075]
F_LIST = [20, 25, 30, 40]

print(f"ventana {WINDOW}, Fs = {FS:.0f} Hz, 16 fases por caso")
for T in T_LIST:
    n_win = int(round(T * FS))
    n = np.arange(n_win)
    w = get_window(WINDOW, n_win, fftbins=False)
    row = []
    for f in F_LIST:
        errs = []
        for ph in np.linspace(0, 2 * np.pi, 16, endpoint=False):
            x = np.cos(2 * np.pi * f * n / FS + ph)
            ff = np.linspace(max(f - 30, 0), f + 30, 1201)
            X = np.abs(np.exp(-2j * np.pi * np.outer(ff, n) / FS) @ (w * x))
            errs.append(20 * np.log10(X.max() * 2 / w.sum()))
        row.append(max(abs(min(errs)), abs(max(errs))))
    print(f"T={T * 1e3:6.1f} ms  " + "  ".join(
        f"{f} Hz: {e:4.2f} dB" for f, e in zip(F_LIST, row)))
