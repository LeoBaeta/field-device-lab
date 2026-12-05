#!/usr/bin/env bash
# Static-analysis gate: clang-tidy and cppcheck over a configured build's compile
# database. Any finding fails (exit 1). CI runs exactly this script.
#
# Usage: tools/static-analysis.sh [build-dir]
#   build-dir  a configured preset's folder (default: build/clang/Debug, from
#              "cmake --preset clang-debug"). Clang's own flags suit clang-tidy best.
#
# Configuration: .clang-tidy (and tests/.clang-tidy), cppcheck-suppressions.txt.
set -euo pipefail

cd "$(dirname "$0")/.."

build_dir="${1:-build/clang/Debug}"
database="${build_dir}/compile_commands.json"
if [[ ! -f "${database}" ]]; then
    echo "error: ${database} not found; configure a preset first" >&2
    exit 2
fi

status=0

echo "== clang-tidy ($(clang-tidy --version | grep -m1 -o 'version [0-9.]*'))"
# Every file in the database is ours: dependencies come prebuilt from Conan.
run-clang-tidy -quiet -p "${build_dir}" || status=1

echo "== cppcheck ($(cppcheck --version))"
cppcheck \
    --project="${database}" \
    --std=c++20 \
    --library=googletest \
    --enable=warning,style,performance,portability \
    --inline-suppr \
    --suppressions-list=cppcheck-suppressions.txt \
    --error-exitcode=1 \
    --quiet \
    --template=gcc ||
    status=1

if [[ ${status} -ne 0 ]]; then
    echo "static analysis: findings above" >&2
else
    echo "static analysis: clean"
fi
exit "${status}"
