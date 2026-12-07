#!/usr/bin/env bash
# Corre el estudio del analizador y guarda las salidas en resultados/, junto
# con los datos de la máquina, para que los documentos citen cifras propias.
#
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: M2-01, reproducir la evidencia en la máquina del grupo.
#
# Modificación: paso 7, comparación de reglas de avance entre cuadros
#               (comparar_avance.py).
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: #22: elegir el avance del analizador con evidencia, usando el
#             costo medido en el paso 6.
#
# Modificación: pasos seleccionables y pasos 8 y 9 para las decisiones de
#               #25 (agrupación de celdas angostas y planificación de FFTW).
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: correr solo lo nuevo sin repetir el estudio completo, y sin
#             duplicar los comandos en otro script (DRY).
#
# Modificación: costo_metodos.cpp se compila con las clases del programa, y
#               el costo de la agrupación pasa del paso 8 a un paso 10
#               propio.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: #25, decisión 7; repetir solo las mediciones de costo cuando
#             cambia el programa de costo, sin repetir las de exactitud,
#             que no dependen de él.
#
# Modificación: paso 11, aceptación del analizador en C++ y costo por
#               cuadro, con compilación release.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: #29, decisión 3: que las cifras medidas del analizador salgan
#             de un solo lugar, reproducible en la máquina del grupo (DRY).
#
# Modificación: alimentación y perfil de energía en maquina.txt.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: #29: en un portátil el costo por cuadro cambia con la
#             alimentación y el perfil de energía, así que cada corrida
#             registra en qué condición se midió.
#
# Uso (desde cualquier carpeta):
#   scripts/analizador/correr_todo.sh            todos los pasos (unos 40 min)
#   scripts/analizador/correr_todo.sh 8 9        solo los pasos indicados
# Los datos de la máquina se registran siempre.

set -euo pipefail
cd "$(dirname "$0")"
out=resultados
mkdir -p "${out}"

paso() { echo; echo "== $(date +%H:%M:%S) $*"; }

compilar_costo() {
  g++ -O2 -std=c++20 -I../../include costo_metodos.cpp \
    ../../src/dsp/real_fft.cpp ../../src/dsp/chirp_z.cpp \
    ../../src/dsp/fft_size.cpp -lfftw3f -o /tmp/costo_metodos
}

# Alimentación: "corriente" si algún adaptador reporta online = 1.
alimentacion() {
  local f estado=""
  for f in /sys/class/power_supply/*/online; do
    [ -r "${f}" ] || continue
    if [ "$(cat "${f}")" = "1" ]; then
      echo "corriente"
      return
    fi
    estado="batería"
  done
  echo "${estado:-desconocida}"
}

# Perfil de energía: el de la plataforma (si existe), el gobernador y la
# preferencia de energía del procesador 0.
perfil_energia() {
  local cpu=/sys/devices/system/cpu/cpu0/cpufreq
  local plataforma gobernador preferencia
  plataforma=$(cat /sys/firmware/acpi/platform_profile 2>/dev/null || echo "-")
  gobernador=$(cat "${cpu}/scaling_governor" 2>/dev/null || echo "-")
  preferencia=$(cat "${cpu}/energy_performance_preference" 2>/dev/null || echo "-")
  echo "plataforma ${plataforma}, gobernador ${gobernador}, preferencia ${preferencia}"
}

maquina() {
  paso "Datos de la máquina"
  {
    echo "fecha    : $(date '+%Y-%m-%d %H:%M %Z')"
    echo "sistema  : $(uname -srm)"
    echo "cpu      : $(lscpu | sed -n 's/^Model name:[[:space:]]*//p' | head -1)"
    echo "nucleos  : $(nproc)"
    echo "energia  : $(alimentacion)"
    echo "perfil   : $(perfil_energia)"
    echo "python   : $(python3 --version 2>&1)"
    echo "numpy    : $(python3 -c 'import numpy; print(numpy.__version__)')"
    echo "scipy    : $(python3 -c 'import scipy; print(scipy.__version__)')"
    echo "g++      : $(g++ --version | head -1)"
    echo "fftw3f   : $(pkg-config --modversion fftw3f 2>/dev/null || echo '?')"
  } | tee "${out}/maquina.txt"
}

paso_1() {
  paso "1 Estudio de ventanas"
  python3 estudio_ventanas.py | tee "${out}/estudio_ventanas.txt"
}

paso_2() {
  paso "2 T mínima: Hann y Blackman"
  { VENTANA=hann python3 imagen_baja_frecuencia.py; echo
    VENTANA=blackman python3 imagen_baja_frecuencia.py; } |
    tee "${out}/imagen_baja_frecuencia.txt"
}

paso_3() {
  paso "3 Combinaciones de c y T mínima (Blackman, híbrido)"
  VENTANA=blackman python3 combinaciones_c_tmin.py |
    tee "${out}/combinaciones_c_tmin.txt"
}

paso_4() {
  paso "4 Casos aleatorios: métodos con Z=4 e híbrido con Z=2"
  { echo "### Z=4"; METODOS=puntos,fft,czt,hibrido Z=4 python3 evaluar_nfr.py 150 1
    echo; echo "### Z=2 (solo híbrido)"; METODOS=hibrido Z=2 python3 evaluar_nfr.py 150 1; } |
    tee "${out}/evaluar_nfr.txt"
}

paso_5() {
  paso "5 Casos extremos (Z=4)"
  METODOS=fft,czt,hibrido Z=4 python3 casos_extremos.py |
    tee "${out}/casos_extremos.txt"
}

paso_6() {
  paso "6 Costo en C++ con FFTW (Z=4 y Z=2)"
  compilar_costo
  { for z in 4 2; do
      echo "### Z=${z}"; Z=${z} python3 tamanos_escenarios.py | /tmp/costo_metodos
    done; } | tee "${out}/costo_metodos.txt"
}

paso_7() {
  paso "7 Reglas de avance entre cuadros (usa el costo del paso 6)"
  python3 comparar_avance.py | tee "${out}/comparar_avance.txt"
}

paso_8() {
  paso "8 Agrupación de celdas angostas: exactitud (#25)"
  { for g in duplicacion contiguo; do
      echo "### AGRUPACION=${g}"
      echo "--- casos aleatorios"
      METODOS=hibrido AGRUPACION=${g} python3 evaluar_nfr.py 150 1
      echo "--- casos extremos"
      METODOS=hibrido AGRUPACION=${g} python3 casos_extremos.py
      echo
    done; } | tee "${out}/agrupacion.txt"
}

paso_9() {
  paso "9 Planificación de FFTW: ESTIMATE contra MEASURE (#25)"
  g++ -O2 -std=c++20 -I../../include planificacion_fftw.cpp -lfftw3f \
    -o /tmp/planificacion_fftw
  python3 medir_planificacion.py /tmp/planificacion_fftw |
    tee "${out}/planificacion.txt"
}

paso_10() {
  paso "10 Agrupación de celdas angostas: costo (#25)"
  compilar_costo
  { for g in duplicacion contiguo; do
      echo "### AGRUPACION=${g}"
      AGRUPACION=${g} python3 tamanos_escenarios.py | /tmp/costo_metodos
      echo
    done; } | tee "${out}/costo_agrupacion.txt"
}

paso_11() {
  paso "11 Aceptación del analizador y costo por cuadro, release (#29)"
  local build=../../build-release
  if [ ! -d "${build}" ]; then
    meson setup "${build}" ../.. --buildtype=release
  fi
  ninja -C "${build}" test_pds bm_dsp
  "${build}/test_pds" --gtest_filter='SpectrumAnalyzerAcceptance*' |
    grep -E "RESUMEN|PASSED|FAILED" | tee "${out}/aceptacion.txt"
  "${build}/bm_dsp" --benchmark_filter=SpectrumAnalyzer \
    --benchmark_repetitions=5 --benchmark_report_aggregates_only=true |
    tee "${out}/costo_cuadro.txt"
}

pasos=("$@")
if [ ${#pasos[@]} -eq 0 ]; then
  pasos=(1 2 3 4 5 6 7 8 9 10 11)
fi
maquina
for p in "${pasos[@]}"; do
  "paso_${p}"
done
paso "Listo. Salidas en scripts/analizador/${out}/"
