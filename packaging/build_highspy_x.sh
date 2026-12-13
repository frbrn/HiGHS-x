#!/usr/bin/env bash
# Run once on each native Linux runner with Docker and cibuildwheel installed.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
git diff --quiet HEAD -- || { echo 'Build requires a clean source revision' >&2; exit 1; }
arch=$(uname -m)
case "$arch" in x86_64|aarch64) ;; *) exit 2 ;; esac
export HIGHS_X_COMMIT=$(git rev-parse HEAD)
export CIBW_ENVIRONMENT_LINUX="HIGHS_X_COMMIT=$HIGHS_X_COMMIT CMAKE_BUILD_PARALLEL_LEVEL=3"
export CIBW_BUILD="cp310-manylinux_$arch"
export CIBW_REPAIR_WHEEL_COMMAND_LINUX="auditwheel repair --only-plat --plat manylinux_2_28_$arch -w {dest_dir} {wheel}"
python -m cibuildwheel --platform linux --output-dir wheelhouse
file="wheelhouse/highspy_x-1.16.1.post1-cp310-cp310-manylinux_2_28_$arch.whl"
test -s "$file"
(cd wheelhouse && sha256sum "$(basename "$file")")
