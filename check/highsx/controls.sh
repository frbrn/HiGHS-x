#!/bin/sh
set -eu
src=$1
build=$2
out=$3
cd "$out"
compile_control() {
    "${CXX:-c++}" -std=c++11 -O3 -DNDEBUG -ffp-contract=off \
        -I"$out/control" -I"$src/highs" -I"$src/extern" -I"$build" \
        "$src/check/highsx/controls.cpp" "$@" "$build/lib/libhighs.a" -lz -pthread -ldl
}
models=$src/check/instances
compile_control fixed.cpp -o pricing-control
timeout 60 ./pricing-control "$models" padded 2>padded.log
awk '$1=="AUDIT" && $3>0 && $4>0 && $2==$18 {seen=1} END{exit !seen}' padded.log
# Deliberately restore unconditional truncation in an isolated translation unit.
mkdir -p control/qpsolver
header=control/qpsolver/feasibility_highs.hpp
sed '0,/if (!num_row_infeasibilities) {/s//if (true) {/' \
    "$src/highs/qpsolver/feasibility_highs.hpp" > "$header"
compile_control "$src/highs/qpsolver/a_quass.cpp" -o trim-control
timeout 30 ./trim-control "$models" broken-trim
