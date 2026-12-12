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
