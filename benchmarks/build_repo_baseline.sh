#!/usr/bin/env bash
# Build repo_baseline.cpp against a checkout of the repository's own commit.
#
# The working tree has been changed during optimisation work -- reusable
# scratch, a uint8_t coverage array, zero-fills removed from KMP_LP, an added
# NSS backend.  Measuring "the repository's method" against that tree would
# measure this session's edits instead.  This builds the same benchmark file
# against src/ as it stands at REPO_COMMIT, so only the benchmark harness comes
# from the working tree.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_COMMIT="${REPO_COMMIT:-master}"
BUILD_DIR="${1:-build-win}"
case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*) EXE=".exe" ;;
  *) EXE="" ;;
esac
OUT="${2:-${BUILD_DIR}/repo_baseline${EXE}}"
WORKTREE="${ROOT}/.worktrees/repo"

cd "${ROOT}"
if [ ! -d "${WORKTREE}" ]; then
  git worktree add "${WORKTREE}" "${REPO_COMMIT}"
fi

SAIS_INC="$(dirname "$(find "${BUILD_DIR}" -name libsais.h | head -1)")"
SAIS_LIB="$(find "${BUILD_DIR}" -name 'liblibsais.a' -o -name 'libsais.a' | head -1)"
if [ -z "${SAIS_INC}" ] || [ -z "${SAIS_LIB}" ]; then
  echo "libsais not found under ${BUILD_DIR}" >&2
  exit 1
fi

# The checkout's src/ comes first so its headers win; the working tree's src is
# only there for bench_counters.h, which these commits predate.  compat/ carries
# <bits/stdc++.h> and an empty <divsufsort.h>, both of which master's
# sa_construction.cpp includes and libc++ does not provide.
#
# Commits from e1cde9a onward expose RepetitionAlgorithm; select one with
#   REPO_COMMIT=0ac6377 REPO_FLAGS=-DREPO_HAS_ALGORITHM benchmarks/build_repo_baseline.sh
clang++ -O3 -std=c++17 ${REPO_FLAGS:-} \
  -I"${WORKTREE}/src" -Isrc -Ibenchmarks -I"${SAIS_INC}" -Ibenchmarks/compat \
  benchmarks/repo_baseline.cpp \
  "${WORKTREE}/src/enumeration.cc" \
  "${WORKTREE}/src/run_structure/repetition.cpp" \
  "${WORKTREE}/src/string_utils/KMP_LP.cpp" \
  "${WORKTREE}/src/string_utils/KMP_unbordered.cpp" \
  "${WORKTREE}/src/string_utils/sa_construction.cpp" \
  "${WORKTREE}/src/string_utils/suffix_tree.cpp" \
  "${SAIS_LIB}" \
  -o "${OUT}"

echo "built ${OUT} from ${REPO_COMMIT}"
