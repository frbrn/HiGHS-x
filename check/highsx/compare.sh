#!/bin/sh
# Standalone differential and fault-injection suite for Linux static builds.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "$here/../.." && pwd)
build=$(cd "$1" && pwd)
stock=$(cd "$2" && pwd)
base=$(cd "$3" && pwd)
out=$4
mkdir -p "$out"
out=$(cd "$out" && pwd)
cd "$out"
unset PYTHONOPTIMIZE
compile() {
    source_dir=$1
    build_dir=$2
    shift 2
    "${CXX:-c++}" -std=c++11 -O3 -DNDEBUG -ffp-contract=off \
        -I"$source_dir/highs" -I"$source_dir/extern" -I"$build_dir" "$@" \
        "$build_dir/lib/libhighs.a" -lz -pthread -ldl
}
compile "$stock" "$base" "$here/solve.cpp" -o solve-base
compile "$src" "$build" "$here/solve.cpp" -o solve-fast
python3 "$here/validate.py" "$src" "$out"
compile "$stock" "$base" "$here/case.cpp" -o stock
"${CXX:-c++}" -std=c++11 -O3 -DNDEBUG -ffp-contract=off -I"$src/highs" \
    -I"$src/extern" -I"$build" -c "$here/case.cpp" -o case.o
compile "$src" "$build" case.o -o release
for variant in fixed flip pivot; do
    mutation=""
    if [ "$variant" != fixed ]; then mutation=$variant; fi
    python3 "$here/instrument.py" "$src" "$variant.cpp" "$stock" $mutation
    compile "$src" "$build" case.o "$variant.cpp" -o "$variant"
done
python3 "$here/pricing.py" "$src" "$out" "$out"
sh "$here/reject.sh" "$src" "$build" "$out"
sh "$here/controls.sh" "$src" "$build" "$out"
