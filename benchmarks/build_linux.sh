#!/usr/bin/env bash
# Build the v2 benchmark binaries on Linux with g++.
#
# The Windows record is compiled with clang/LLVM 19 via llvm-mingw.  Rebuilding
# the same harness under a different compiler and OS and re-running a reduced
# matrix is a toolchain-robustness cross-check: if the crossover S* and the
# method ordering survive the change, neither is an artefact of one code
# generator.  It is not a second copy of the record -- the two are not directly
# comparable in absolute time.
#
# There is no cmake in this WSL image, so the sources are compiled directly.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT}"

OUT_DIR="${1:-build-linux}"
CXX="${CXX:-g++}"
FLAGS="-O3 -std=c++17"

SAIS_INC="$(dirname "$(find build-win build-linux -name libsais.h 2>/dev/null | head -1)")"
SAIS_LIB="$(find "${OUT_DIR}" build-linux -name 'liblibsais.a' 2>/dev/null | head -1)"

if [ -z "${SAIS_INC}" ] || [ -z "${SAIS_LIB}" ]; then
  echo "libsais header or archive not found" >&2
  exit 1
fi

SOURCES="src/enumeration.cc
src/run_structure/repetition.cpp
src/string_utils/KMP_LP.cpp
src/string_utils/KMP_unbordered.cpp
src/string_utils/nielsen_unbordered.cpp
src/string_utils/sa_construction.cpp
src/string_utils/suffix_tree.cpp"

mkdir -p "${OUT_DIR}"

echo "building scan_sweep_bench"
${CXX} ${FLAGS} -Isrc -Ibenchmarks -I"${SAIS_INC}" \
  benchmarks/scan_sweep_bench.cpp ${SOURCES} "${SAIS_LIB}" \
  -o "${OUT_DIR}/scan_sweep_bench"

echo "building scan_sweep_bench_counted"
${CXX} ${FLAGS} -DBENCH_COUNTERS -Isrc -Ibenchmarks -I"${SAIS_INC}" \
  benchmarks/scan_sweep_bench.cpp ${SOURCES} "${SAIS_LIB}" \
  -o "${OUT_DIR}/scan_sweep_bench_counted"

echo "building nielsen_amortized"
${CXX} ${FLAGS} -Isrc -Ibenchmarks -I"${SAIS_INC}" \
  benchmarks/nielsen_amortized.cpp ${SOURCES} "${SAIS_LIB}" \
  -o "${OUT_DIR}/nielsen_amortized"

echo "building scan_sweep_bench_original from 6195eca"
WORKTREE="${ROOT}/.worktrees/original"
if [ ! -d "${WORKTREE}" ]; then
  git worktree add "${WORKTREE}" 6195eca
fi
# g++ has <bits/stdc++.h>, so only the empty divsufsort shim is needed here.
${CXX} ${FLAGS} -DORIGINAL_BACKEND \
  -I"${WORKTREE}/src" -Isrc -Ibenchmarks -I"${SAIS_INC}" -Ibenchmarks/compat \
  benchmarks/scan_sweep_bench.cpp \
  "${WORKTREE}/src/enumeration.cc" \
  "${WORKTREE}/src/run_structure/repetition.cpp" \
  "${WORKTREE}/src/string_utils/KMP_LP.cpp" \
  "${WORKTREE}/src/string_utils/KMP_unbordered.cpp" \
  "${WORKTREE}/src/string_utils/sa_construction.cpp" \
  "${WORKTREE}/src/string_utils/suffix_tree.cpp" \
  "${SAIS_LIB}" \
  -o "${OUT_DIR}/scan_sweep_bench_original"

echo "done; run ${OUT_DIR}/scan_sweep_bench validate next"
