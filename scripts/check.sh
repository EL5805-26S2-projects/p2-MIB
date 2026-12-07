#!/usr/bin/env bash
# Revisión local antes de abrir un PR: lo mismo que pide el CI.
#  1. Formato de los archivos C++ cambiados respecto a develop.
#  2. Compilación sin advertencias (-Werror) con ASan y UBSan.
#  3. Pruebas unitarias bajo los sanitizers.
#
# Modificación: compilación debugoptimized para que la suite no exceda el
#   tiempo límite de meson.
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: José Barquero
# Razón guía: con debug (-O0) y sanitizers la suite tardaba unos 9 min.
#
# Uso: scripts/check.sh [rama-base]   (por defecto: develop)

set -euo pipefail

base="${1:-develop}"
build_dir="build-asan"

echo "== Formato (clang-format) contra ${base}"
files=$(git diff --name-only --diff-filter=ACMR "${base}" -- \
          '*.h' '*.hpp' '*.cpp' '*.cc' || true)
if [ -n "${files}" ]; then
  echo "${files}" | xargs clang-format --dry-run --Werror
else
  echo "Sin archivos C++ cambiados."
fi

echo "== Compilación con -Werror, ASan y UBSan (${build_dir})"
# debugoptimized (-O2 -g) mantiene ASan y UBSan y corre la suite unas
# cuatro veces más rápido que debug (-O0); ver doc/development/ci-workflow.md.
build_options=(-Dbuildtype=debugoptimized -Dwerror=true
               -Db_sanitize=address,undefined -Db_lundef=false)
if [ ! -d "${build_dir}" ]; then
  meson setup "${build_dir}" "${build_options[@]}"
else
  # Un directorio creado con opciones anteriores pasa a las actuales.
  meson configure "${build_dir}" "${build_options[@]}"
fi
meson compile -C "${build_dir}"

echo "== Pruebas"
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  meson test -C "${build_dir}" --print-errorlogs

echo "Todo en orden."