"""Exercise an installed or directly extracted HiGHS-x wheel in a fresh Python."""
import argparse
import importlib
import os
from pathlib import Path
import sys


def check():
    import highspy_x as hx

    assert hx.HIGHS_X_VERSION == "1.16.1.post1"
    assert hx.HIGHS_X_COMMIT == os.environ.get("HIGHS_X_COMMIT", hx.HIGHS_X_COMMIT)
    assert hx.Highs().version() == "1.16.1"
    assert hx._core.__name__ == "highspy_x._core"
    assert "highspy" not in sys.modules
    hx.alias_as_highspy()
    hx.alias_as_highspy()
    for suffix in ("", ".highs", "._core", "._core.cb", "._core.simplex_constants"):
        assert importlib.import_module("highspy" + suffix) is importlib.import_module(
            "highspy_x" + suffix
        )
    import pulp

    solver = pulp.HiGHS(msg=False, threads=1)
    assert solver.available()
    problem = pulp.LpProblem("wheel_check", pulp.LpMaximize)
    x = pulp.LpVariable("x", cat=pulp.LpBinary)
    y = pulp.LpVariable("y", cat=pulp.LpBinary)
    problem += 2 * x + 3 * y
    problem += x + y <= 1
    assert problem.solve(solver) == pulp.LpStatusOptimal
    assert (x.value(), y.value()) == (0.0, 1.0)
    hx.Highs.resetGlobalScheduler(True)
    print("PuLP and highspy_x", hx.HIGHS_X_VERSION, hx.HIGHS_X_COMMIT, "OK")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--suite", action="store_true")
    args = parser.parse_args()
    if not __debug__:
        raise SystemExit("Run without -O")
    check()
    if args.suite:
        import pytest

        root = Path(__file__).resolve().parents[1]
        raise SystemExit(pytest.main(["-q", str(root / "highspy/tests/test_highspy.py")]))
