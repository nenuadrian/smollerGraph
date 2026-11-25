#!/bin/sh
# Measures which of smollerGraph's lines and branches the tests run, with
# Clang's source-based coverage: builds the code with counters in
# build-coverage, runs the tests, and writes llvm-cov's report to the folder
# it's given, or to coverage/: a table in report.txt, the totals in
# summary.json, and a page for each file in llvm-cov/.
#
#   tools/coverage.sh [folder]
#
# It needs Clang, with LLVM's llvm-profdata and llvm-cov, which a Mac has with
# Xcode's command line tools, through xcrun. The Dockerfile's coverage stage
# runs it with Clang 18.
set -eu
out=${1:-coverage}
build=build-coverage
export CXX="${CXX:-clang++}"
if command -v xcrun >/dev/null 2>&1; then llvm="xcrun "; else llvm=; fi

# Clang puts a counter on each piece of our code, and a program writes its
# counts to a file as it exits. CMake passes these flags to the linker too,
# which links in the code that writes them. coverage.list, beside this script,
# leaves out the libraries we fetch. A build without optimizations keeps each
# line where it's written.
list="$(cd "$(dirname "$0")" && pwd)/coverage.list"
cmake -S . -B $build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fprofile-instr-generate -fcoverage-mapping -fprofile-list=$list"
cmake --build $build

# %p is the process's id, so each program the tests run writes a file of its
# own, and llvm-profdata adds them up.
rm -rf $build/profiles
LLVM_PROFILE_FILE="$PWD/$build/profiles/%p.profraw" \
  ctest --test-dir $build --output-on-failure
${llvm}llvm-profdata merge -o $build/tests.profdata $build/profiles/*.profraw

# What counts is the code of the library and of sg, so the libraries we fetch
# and the tests themselves are left out.
set -- -instr-profile $build/tests.profdata \
  -ignore-filename-regex '_deps|tests/' \
  $build/smollergraph_tests -object $build/sg
mkdir -p "$out"
${llvm}llvm-cov show "$@" -format html -output-dir "$out/llvm-cov" \
  -show-line-counts-or-regions -show-branches=count
${llvm}llvm-cov report "$@" -show-region-summary=false > "$out/report.txt"
${llvm}llvm-cov export "$@" -summary-only > "$out/summary.json"
cat "$out/report.txt"
