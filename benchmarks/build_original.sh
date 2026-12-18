#!/usr/bin/env bash
# Rebuild the Original comparison binary from the pre-optimization sources.
#
# The v1 Original numbers came from a binary compiled against uncommitted
# sources, measured in its own process, outside the shuffled task list -- so the
# paper's central claim ("we improved on the original") was the least controlled
# comparison in the set.  This script rebuilds it from commit 6195eca with the
# same compiler and flags as the optimized binary, so both can run inside one
# shuffled protocol and cross-check output hashes.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${1:-build-win}"
case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*) EXE_SUFFIX=".exe" ;;
  *) EXE_SUFFIX="" ;;
esac
OUT="${2:-${BUILD_DIR}/scan_sweep_bench_original${EXE_SUFFIX}}"
ORIGINAL_COMMIT="6195eca"
WORKTREE="${ROOT}/.worktrees/original"

cd "${ROOT}"

if [ ! -d "${WORKTREE}" ]; then
  git worktree add "${WORKTREE}" "${ORIGINAL_COMMIT}"
fi

SAIS_INC="$(dirname "$(find "${BUILD_DIR}" -name libsais.h | head -1)")"
SAIS_LIB="$(find "${BUILD_DIR}" -name 'liblibsais.a' -o -name 'libsais.a' | head -1)"

if [ -z "${SAIS_INC}" ] || [ -z "${SAIS_LIB}" ]; then
  echo "libsais not found under ${BUILD_DIR}; configure and build it first" >&2
  exit 1
fi

# benchmarks/compat supplies <bits/stdc++.h> and an empty <divsufsort.h>; the
# old sources include both, and call nothing from divsufsort (verified by
# grepping for divsufsort and saidx across the worktree).
clang++ -O3 -std=c++17 -DORIGINAL_BACKEND \
  -I"${WORKTREE}/src" -Isrc -Ibenchmarks -I"${SAIS_INC}" -Ibenchmarks/compat \
  benchmarks/scan_sweep_bench.cpp \
  "${WORKTREE}/src/enumeration.cc" \
  "${WORKTREE}/src/run_structure/repetition.cpp" \
  "${WORKTREE}/src/string_utils/KMP_LP.cpp" \
  "${WORKTREE}/src/string_utils/KMP_unbordered.cpp" \
  "${WORKTREE}/src/string_utils/sa_construction.cpp" \
  "${WORKTREE}/src/string_utils/suffix_tree.cpp" \
  "${SAIS_LIB}" \
  -o "${OUT}"

echo "built ${OUT} from ${ORIGINAL_COMMIT}"
