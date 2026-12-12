# HiGHS-x correctness tests

## Standard suite

From the repository root, build the Catch tests and run the new regressions.

```sh
cmake -S . -B build-x -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=ON -DALL_TESTS=ON -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF
cmake --build build-x --parallel 4
build-x/bin/unit_tests '[highsx],[structured],*issue-*'
ctest --test-dir build-x --output-on-failure
```

[TestHighsX.cpp](../TestHighsX.cpp) runs the historical problem replays, 120,000 dense-reference ratio comparisons and 4,000 mixed sparse product and ratio cases. The tests check the original objective, bounds and row activities independently. The [fixture notes](../instances/highsx/README.md) identify the original and extended examples. The existing issue-specific tests remain enabled according to the build configuration.

For a 64-bit index build use a separate build directory and add `-DHIGHSINT64=ON`. For sanitizer testing with GCC or Clang add `-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"` and use a fresh build directory.

## Optional upstream comparisons

These tests need a separate unmodified upstream source and library, so they run explicitly. Use Linux, Python 3, GNU sed, timeout, zlib, and matching release static builds with 32-bit indices. Supply the upstream checkout at ae2dc9ee986af5687dc9c0bf2759f3d5e8b558da in ../HiGHS. Use the same compiler for both builds.

```sh
cmake -S ../HiGHS -B build-stock -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF
cmake --build build-stock --target highs --parallel 4
sh check/highsx/compare.sh build-x ../HiGHS build-stock build-x/comparison
```

- The first 89 paired runs compare status, objective, infeasibility and iteration data plus solution checksums. MIPs omit the dual infeasibility check.
- The pricing audit runs 72 configurations with 121 solves per build. An instrumented copy of the pricing source independently recomputes every choice and checks each reused block. Three deliberately broken copies must fail on flips, pivots and rejected entering columns.
- The controls repeat the padded basis under instrumentation and require a deliberately broken #3835 feasibility check to reproduce a solve error. Mutations are made in the output directory. Diagnostic messages from the broken controls are expected.
- For the independent cache model checks run `python3 check/highsx/proof.py` with the z3-solver Python package. These are lemmas about the model, not a formal verification of the C++ implementation.

The unpadded warm start for issue 3818 with seed zero still cycles on this branch. Its regression at three iteration limits lives with the simplex fix on the separate correctness branch.

## MIP shifting

A shift changes at most one variable. The candidate and its ordered list of
violations belong to a single invocation of the heuristic. With fixed bounds,
matrix and tolerance, every row outside the changed column has exactly the
same inputs. Recompute incident rows in their original order, retaining the
untouched violations. This avoids accumulating floating-point deltas.

When a column touches more than one eighth of the rows, recompute by column.
The transpose used for the full scan stores terms in that same column order.
Only exact zeros can be skipped. Multiplication by zero and compensated addition
of that zero leave the numerical sum unchanged for ordinary finite coefficients.
Signed zeros cannot affect either strict bound test. The full scan remains the
fallback for very wide matrices and coefficients that could overflow the split
in compensated multiplication. The one-eighth cutoff is a performance choice.
Neither path changes feasibility tolerances, row order or random choices.

The standard unit suite includes 4,000 seeded updates, cancellation and tolerance
boundary checks, two independent candidates, and the numerical models from
[issue 3387](https://github.com/ERGO-Code/HiGHS/issues/3387) and
[issue 3633](https://github.com/ERGO-Code/HiGHS/issues/3633). Both run with
default presolve and presolve disabled. The second also runs with presolve
reduction limits 7 and 8.

Use the release static build above to run the targeted tests and the optional
synthetic benchmark on Linux with GCC.

```sh
build-x/bin/unit_tests '[mipfast],issue-3478,test-substitute-zero-scale'
g++ -std=c++11 -O3 -DNDEBUG -ffp-contract=off -Ihighs -Iextern -Ibuild-x \
  check/highsx/shifting.cpp build-x/lib/libhighs.a -lz -pthread -ldl \
  -o build-x/shifting
build-x/shifting
```

The benchmark alternates execution order and compares the point and every
ordered violation after each of 960 local and 240 widespread changes. A mismatch
returns a nonzero exit status. Timings exclude initialisation and the comparisons.
They measure row checks only. There is no speed threshold in the test suite.
