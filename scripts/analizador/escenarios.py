# Escenarios de vista con nombre: única fuente para los scripts del estudio.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, definir cada escenario en un solo lugar (SSOT) en vez
#             de repetirlo en cada script.
"""Escenarios de vista con nombre.

Cada escenario fija la frecuencia de muestreo, el número de puntos P y la
vista [F1, F2] con su tipo de eje.  El nombre describe el rango explícito,
para que no haya dos escenarios distintos con el mismo nombre.  Cada script
elige los que necesita con seleccionar().
"""
from typing import NamedTuple


class Escenario(NamedTuple):
    fs: float
    p: int
    f1: float
    f2: float
    log: bool

    @property
    def view(self):
        """(F1, F2), como lo reciben las pruebas de evaluar_nfr."""
        return (self.f1, self.f2)


ESCENARIOS = {
    # Vistas lineales completas: dFr grande, NFR-15 más ajustado con P chico.
    "lin 0-Fs/2 P=128 96k": Escenario(96000.0, 128, 0.0, 48000.0, False),
    "lin 0-Fs/2 P=1000 16k": Escenario(16000.0, 1000, 0.0, 8000.0, False),
    "lin 0-Fs/2 P=1000 48k": Escenario(48000.0, 1000, 0.0, 24000.0, False),
    "lin 0-Fs/2 P=2000 96k": Escenario(96000.0, 2000, 0.0, 48000.0, False),
    # Vistas lineales intermedias.
    "lin 1-3 kHz P=1000 48k": Escenario(48000.0, 1000, 1000.0, 3000.0, False),
    "lin 900-1100 Hz P=1000 48k": Escenario(48000.0, 1000, 900.0, 1100.0,
                                            False),
    "lin 275-325 Hz P=1000 44.1k": Escenario(44100.0, 1000, 275.0, 325.0,
                                             False),
    # Vistas lineales de 20 Hz (la gráfica 1 del informe usa una).
    "lin 990-1010 Hz P=1000 48k": Escenario(48000.0, 1000, 990.0, 1010.0,
                                            False),
    "lin 990-1010 Hz P=2000 48k": Escenario(48000.0, 2000, 990.0, 1010.0,
                                            False),
    "lin 9990-10010 Hz P=640 96k": Escenario(96000.0, 640, 9990.0, 10010.0,
                                             False),
    "lin 9990-10010 Hz P=2000 96k": Escenario(96000.0, 2000, 9990.0,
                                              10010.0, False),
    # Vistas logarítmicas.
    "log 10 Hz-Fs/2 P=1000 48k": Escenario(48000.0, 1000, 10.0, 24000.0, True),
    "log 10 Hz-Fs/2 P=2000 48k": Escenario(48000.0, 2000, 10.0, 24000.0, True),
    "log 10 Hz-Fs/2 P=2000 96k": Escenario(96000.0, 2000, 10.0, 48000.0, True),
    "log 10-100 Hz P=1000 44.1k": Escenario(44100.0, 1000, 10.0, 100.0, True),
    "log 100 Hz-10 kHz P=1000 48k": Escenario(48000.0, 1000, 100.0, 10000.0,
                                              True),
}


def seleccionar(*nombres):
    """Los escenarios @p nombres, en ese orden."""
    return {n: ESCENARIOS[n] for n in nombres}
