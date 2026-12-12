"""Extra functional tests. Ignore timings, which are collected separately."""

import subprocess, sys, csv, math
from pathlib import Path

root = Path(sys.argv[1] if len(sys.argv) > 1 else "../HiGHS").absolute()
out = Path(sys.argv[2] if len(sys.argv) > 2 else "results")
out.mkdir(exist_ok=True)
cases = []
for seed in [1, 5, 26, 197]:
    for k in ["band", "active"]:
        for n, b in [(31, 1), (32, 1), (180, 17), (180, 45), (180, 46), (96, 95)]:
            cases.append([k, n, b, seed, "default"])
    cases.extend(
        [
            ["rank", 1300, 0, seed, "default"],
            ["unit", 2000, 0, seed, "default"],
            ["rank", 7000, 100, seed, "primal"],
            ["alloc", 5000, 50, seed, "primal"],
            ["unit", 6000, 25, seed, "raw"],
            ["alloc", 5500, 140, seed, "raw"],
        ]
    )
for model in [
    "primal1",
    "atwood0",
    "80bau3b",
    "greenbea",
    "p0548",
    "25fv47",
    "qjh",
    "2821-quadobj",
    "qjh_uncon",
    "small_mip",
    "stair",
    "adlittle",
    "shell",
    "afiro",
    "etamacro",
]:
    cases.append([model + ".mps", 0, 0, 123, "default"])
    if model in ["80bau3b", "greenbea"]:
        cases.append([model + ".mps", 0, 0, 123, "primal"])
with (out / "validation.csv").open("w", newline="") as fp:
    writer = csv.writer(fp)
    writer.writerow(
        "model n param seed strategy variant return status objective simplex_iters qp_iters nodes primal_inf dual_inf hash cols rows".split()
    )
    different = 0
    for case in cases:
        params = case[:]
        if params[0].endswith(".mps"):
            params[0] = root / "check" / "instances" / params[0]
        outputs = []
        for variant in ["base", "fast"]:
            data = (
                subprocess.check_output(
                    ["./solve-" + variant, *map(str, params)], text=True, timeout=90
                )
                .strip()
                .split(",")[1:]
            )
            outputs.append(data)
            writer.writerow([*case, variant, *data])
        # MIP runs do not return a dual infeasibility.
        checks = (6,) if case[0] in ("p0548.mps", "small_mip.mps") else (6, 7)
        if (
            outputs[0] != outputs[1]
            or any(o[:2] != ["0", "7"] for o in outputs)
            or any(not 0 <= float(o[j]) <= 1e-5 for o in outputs for j in checks)
            or not math.isclose(
                float(outputs[0][2]), float(outputs[1][2]), rel_tol=1e-8, abs_tol=1e-7
            )
        ):
            print(case, outputs, flush=True)
            different += 1
        fp.flush()
    print(f"{len(cases)} cases, {different} objective mismatches or non-optimal pairs.")
    if different:
        raise SystemExit(1)
