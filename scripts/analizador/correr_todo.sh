#!/usr/bin/env bash
# Corre todo el estudio de M2-01 y guarda las salidas en resultados/, junto
# con los datos de la máquina, para que el documento cite cifras propias.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, reproducir la evidencia en la máquina del grupo.
#
# Uso (desde cualquier carpeta):  scripts/analizador/correr_todo.sh
# Duración aproximada: 25 a 35 minutos.

set -euo pipefail
cd "$(dirname "$0")"
out=resultados
mkdir -p "${out}"

paso() { echo; echo "== $(date +%H:%M:%S) $*"; }

paso "Datos de la máquina"
{
  echo "fecha    : $(date '+%Y-%m-%d %H:%M %Z')"
  echo "sistema  : $(uname -srm)"
  echo "cpu      : $(lscpu | sed -n 's/^Model name:[[:space:]]*//p' | head -1)"
  echo "nucleos  : $(nproc)"
  echo "python   : $(python3 --version 2>&1)"
  echo "numpy    : $(python3 -c 'import numpy; print(numpy.__version__)')"
  echo "scipy    : $(python3 -c 'import scipy; print(scipy.__version__)')"
  echo "g++      : $(g++ --version | head -1)"
  echo "fftw3f   : $(pkg-config --modversion fftw3f 2>/dev/null || echo '?')"
} | tee "${out}/maquina.txt"

paso "1/7 Estudio de ventanas"
python3 estudio_ventanas.py | tee "${out}/estudio_ventanas.txt"

paso "2/7 T mínima: Hann y Blackman"
{ VENTANA=hann python3 imagen_baja_frecuencia.py; echo
  VENTANA=blackman python3 imagen_baja_frecuencia.py; } |
  tee "${out}/imagen_baja_frecuencia.txt"

paso "3/7 Combinaciones de c y T mínima (Blackman, híbrido)"
VENTANA=blackman python3 combinaciones_c_tmin.py |
  tee "${out}/combinaciones_c_tmin.txt"

paso "4/7 Casos aleatorios: métodos con Z=4 e híbrido con Z=2"
{ echo "### Z=4"; METODOS=puntos,fft,czt,hibrido Z=4 python3 evaluar_nfr.py 150 1
  echo; echo "### Z=2 (solo híbrido)"; METODOS=hibrido Z=2 python3 evaluar_nfr.py 150 1; } |
  tee "${out}/evaluar_nfr.txt"

paso "5/7 Casos extremos (Z=4)"
METODOS=fft,czt,hibrido Z=4 python3 casos_extremos.py |
  tee "${out}/casos_extremos.txt"

paso "6/7 Costo en C++ con FFTW (Z=4 y Z=2)"
g++ -O2 -std=c++20 costo_metodos.cpp -lfftw3f -o /tmp/costo_metodos
{ for z in 4 2; do
    echo "### Z=${z}"; Z=${z} python3 tamanos_escenarios.py | /tmp/costo_metodos
  done; } | tee "${out}/costo_metodos.txt"

paso "7/7 Reglas de avance entre cuadros (usa el costo del paso 6)"
python3 comparar_avance.py | tee "${out}/comparar_avance.txt"

paso "Listo. Salidas en scripts/analizador/${out}/"
