# HiGHS-x Python candidate 1.16.1.post1

This branch combines the solver performance and correctness branches for testing.
It preserves the core version 1.16.1. Python uses pybind11 with a statically linked
HiGHS library in `highspy_x._core`. The standard distribution is separate.

Run `bash packaging/build_highspy_x.sh` in a fresh checkout on each native Linux
runner, x86_64 and aarch64. Use cibuildwheel 4.3.5 with Docker. Both runners must
use the same Git commit. Tests include a PuLP MIP and the Python binding suite.
In an exported source tree, supply the full 40-character Git SHA in
`HIGHS_X_COMMIT`. Always use a clean build directory for each revision.

Extract just the matching CPython 3.10 wheel into an empty directory and add it
to the front of the Python path before importing any solver client. In each fresh
worker process run the following code, with the expected revision pinned separately.

```python
import highspy_x
if (highspy_x.HIGHS_X_VERSION, highspy_x.HIGHS_X_COMMIT) != ("1.16.1.post1", expected_sha):
    raise RuntimeError("Unexpected HiGHS-x build")
highspy_x.alias_as_highspy()
import highspy
assert highspy is highspy_x
```

The helper also maps `.highs`, `._core`, `._core.cb` and
`._core.simplex_constants`. Use independent processes to compare builds.
These wheels implement a general solver API. Application-specific optimisation
algorithms have their own distribution.
