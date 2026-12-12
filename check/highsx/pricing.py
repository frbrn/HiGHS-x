from pathlib import Path
import subprocess, sys, csv, collections

src, binpath, out = map(lambda x: Path(x).resolve(), sys.argv[1:4])
out.mkdir(exist_ok=True)
fields = "calls cached reuse refreshed mixed ties none flips pivots rebuilds devex rejected phase1 freevar steep taboo checks rowwins".split()
cases = [("rank", 18000, 100, 123, 1, 5000, 2, 0)]
for total in [4095, 4096, 4097, 4223, 4224, 4225]:
    for rule in [0, 1]:
        cases.append(("ties", total - 33, 32, 123, rule, 20, 0, 0))
for i in range(12):
    for kind in ["phase", "mixed", "rank", "near"]:
        cases.append(
            (
                kind,
                4160 + 41 * i,
                25 + (i * 13) % 84,
                i + 1,
                i % 2,
                [3, 20, 100, 5000][(i // 2) % 4],
                2 if i % 3 else 0,
                1,
            )
        )
cases.extend(
    [
        ("mixed", 4400, 90, 11, 1, 16, 2, 1),
        ("free", 4200, 32, 1, 1, 100, 2, 0),
        ("rank", 4100, 20, 21, 2, 15, 0, 0),
    ]
)
for name in [
    "80bau3b",
    "greenbea",
    "25fv47",
    "stair",
    "adlittle",
    "afiro",
    "shell",
    "etamacro",
]:
    cases.append((name + ".mps", 0, 0, 1, 1, 5000, 2, 0))


def run(v, case, negative=False):
    args = list(case)
    if args[0].endswith(".mps"):
        args[0] = src / "check" / "instances" / args[0]
    r = subprocess.run(
        [binpath / v, *map(str, args)], text=True, capture_output=True, timeout=120
    )
    if negative:
        if r.returncode != 93 or "CACHE_MISMATCH" not in r.stderr:
            raise RuntimeError((v, r))
        return r.stderr
    if r.returncode:
        raise RuntimeError((v, r))
    lines = [x.split(",") for x in r.stdout.strip().splitlines()]
    assert len(lines) == 1 + case[-1] and all(
        len(x) == 8 and x[1:3] == ["0", "7"] for x in lines
    ), r
    c = {}
    if v == "fixed":
        a = r.stderr.strip().split()
        assert a[0] == "AUDIT" and len(a) == len(fields) + 1, r
        c = dict(zip(fields, map(int, a[1:])))
        assert c["calls"] == c["checks"]
    return lines, c


totals = collections.Counter()
with open(out / "mutations.txt", "w") as f:
    for v in ["flip", "pivot"]:
        f.write(v + " " + run(v, ("mixed", 4400, 90, 11, 1, 16, 2, 1), True))
with open(out / "counts.csv", "w") as f, open(out / "solutions.csv", "w") as g:
    w = csv.writer(f)
    w.writerow(
        "case kind cols groups seed rule update_limit scaling warm version".split()
        + fields
    )
    u = csv.writer(g)
    u.writerow(
        "case run version status model_status objective iterations primal_error dual_error checksum".split()
    )
    for i, case in enumerate(cases):
        for v in ["release", "fixed", "stock"]:
            a, c = run(v, case)
            if c:
                w.writerow([i, *case, v, *c.values()])
            if v == "release":
                expected = [x[1:] for x in a]
            if v == "fixed":
                totals.update(c)
            for j, x in enumerate(a):
                u.writerow([i, j, v, *x[1:]])
                assert expected[j] == x[1:], (case, j, v, expected[j], x)
        f.flush()
        g.flush()
print(
    len(cases),
    "cases,",
    sum(1 + c[-1] for c in cases),
    "solves per build. All three builds match.",
)
print("Per audited build", dict(totals))

assert totals["reuse"] and totals["checks"] and totals["cached"]
