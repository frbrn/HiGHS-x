#!/bin/sh
# Artificially force a zero recomputed reduced cost once. Check the retry.
set -eu
src=$1
b=$2
out=$3
for v in retry broken-retry; do
  sed '/ekk_instance_\.debugUpdatedDual(updated_theta_dual, computed_theta_dual);/i\  static bool injected=false; if(!injected \&\& !price_blocks_.empty()) {computed_theta_dual=0.0; injected=true;}' "$out/fixed.cpp" > "$out/$v.cpp"
  if [ "$v" = broken-retry ]; then
    sed -i '0,/invalidatePrice(variable_in);/s/invalidatePrice(variable_in);/(void)0;/' "$out/$v.cpp"
  fi
  "${CXX:-g++}" -std=c++11 -O3 -DNDEBUG -ffp-contract=off -I"$src/highs" -I"$src/extern" -I"$b" "$out/$v.cpp" "$out/case.o" "$b/lib/libhighs.a" -lz -pthread -ldl -o "$out/$v"
  echo "$v"
  rc=0
  "$out/$v" rank 4300 32 123 1 5000 2 0 2>&1 || rc=$?
  if [ "$v" = retry ]; then test "$rc" -eq 0; else test "$rc" -eq 93; fi
done
