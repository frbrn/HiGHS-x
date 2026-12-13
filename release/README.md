# HiGHS-x 1.16.1.post1 candidate

The full solver source commit for these wheels is `56f69e00550217f0f3cc207ca30f29b93b90e5ef`. The binaries are in an isolated distribution branch. They target CPython 3.10 on glibc 2.28 or later. Verify both downloads with `sha256sum -c SHA256SUMS` inside this directory. The SHA-256 file covers the two wheels.

These builds used GCC 13.4 and glibc 2.28 sysroots with scikit-build-core, pybind11 and auditwheel. The ARM build was cross-compiled. The 80 binding tests and a PuLP binary MIP passed on x86-64 and under AArch64 emulation. See [usage and native rebuild instructions](../packaging/README.md).

This trial has no effect on the default branch. Its binaries are intentionally separate from the source branch.
