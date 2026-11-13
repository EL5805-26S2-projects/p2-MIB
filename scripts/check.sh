#!/usr/bin/env bash
# Revisión local antes de abrir un PR: lo mismo que pide el CI.
#  1. Formato de los archivos C++ cambiados respecto a develop.
#  2. Compilación sin advertencias (-Werror) con ASan y UBSan.
#  3. Pruebas unitarias bajo los sanitizers.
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
if [ ! -d "${build_dir}" ]; then
  meson setup "${build_dir}" -Dbuildtype=debug -Dwerror=true \
    -Db_sanitize=address,undefined -Db_lundef=false
fi
meson compile -C "${build_dir}"

echo "== Pruebas"
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  meson test -C "${build_dir}" --print-errorlogs

echo "Todo en orden."