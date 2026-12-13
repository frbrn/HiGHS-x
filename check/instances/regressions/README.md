# Solver regression fixtures

The models come from public ERGO-Code/HiGHS reports. The tests use local data and do not download or execute attachments.

| Files | Source and interpretation |
|---|---|
| 3331.mps | [#3331](https://github.com/ERGO-Code/HiGHS/issues/3331). The derivative in y is 1e-8 y − 1e-6, so the optimum is y = 100. |
| 3393a.lp, 3393b.lp | [#3393](https://github.com/ERGO-Code/HiGHS/issues/3393). The first objective is a square. In the second problem x0 can decrease without limit. |
| 3894.lp | [#3894](https://github.com/ERGO-Code/HiGHS/issues/3894). Agricultural planning maximisation with an independently reported reference optimum. |
| small.mps, small.bas | [#3818](https://github.com/ERGO-Code/HiGHS/issues/3818). The original LP and starting basis. |
| infeasible.mps, unbounded.mps, start.bas | [#3394](https://github.com/ERGO-Code/HiGHS/issues/3394). A contradiction in the first model and a free improving direction in the second. The basis belongs to the second model. |
| phase.mps | [#3769](https://github.com/ERGO-Code/HiGHS/issues/3769). Increasing x3 from a feasible point improves the objective indefinitely. |
| diagonal.dat | 240 generated KKT test cases, NumPy default_rng seed 29. Each line contains eight diagonal entries, a 3×8 matrix in row order, eight primal coordinates and three equality multipliers. Even-numbered cases have bounds ±5, odd-numbered cases use free variables. |
