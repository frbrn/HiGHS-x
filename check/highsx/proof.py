"""Inductive lemmas for pricing. A model of the algorithm, not a C++ verifier."""

from z3 import *

print("Z3", get_version_string())


def prove(name, assumptions, bad):
    s = Solver()
    s.set(timeout=25000)
    s.add(*assumptions, bad)
    r = s.check()
    print(name, r, flush=True)
    if r != unsat:
        if r == sat:
            print(s.model())
        raise RuntimeError(name)


F = Float64()
x, y, z = FPs("x y z", F)
one = FPVal(1.0, F)
zero = FPVal(0.0, F)


# Nonnegative scores, excluding NaNs. Z3 structural equality distinguishes signed zeros.
def valid(v):
    return And(Not(fpIsNaN(v)), fpGEQ(v, zero))


prove("binary64 multiply by 1 preserves score", [valid(x)], fpMul(RNE(), x, one) != x)
prove("binary64 divide by 1 preserves score", [valid(x)], fpDiv(RNE(), x, one) != x)
# Scores are already rounded. Ineligible candidates are represented by +0.
i, j, k = Ints("i j k")


def pick(a, b):
    choose = fpGT(b[0], a[0])
    return (If(choose, b[0], a[0]), If(choose, b[1], a[1]))


def diff(a, b):
    return Or(a[0] != b[0], a[1] != b[1])


a, b, c = (x, i), (y, j), (z, k)
prove(
    "strict left-first max associative incl. index",
    [valid(x), valid(y), valid(z)],
    diff(pick(pick(a, b), c), pick(a, pick(b, c))),
)
prove("initial (+0,-1) is a right identity", [valid(x)], diff(pick(a, (zero, -1)), a))
ok = Bool("eligible")
prove(
    "predicate mask matches strict update",
    [valid(x), valid(y)],
    diff(
        pick(a, (If(ok, y, zero), j)),
        (If(And(ok, fpGT(y, x)), y, x), If(And(ok, fpGT(y, x)), j, i)),
    ),
)
# Symbolic write to any block. An arbitrary block is represented by an
# uninterpreted content ID, changed only by writes to the block.
old, new, saved, block, col = Ints("old new saved block col")
dirty, unit, reset = Bools("dirty unit reset")
invariant = Implies(And(Not(dirty), unit), saved == old)
hit = block == col / 128
prove(
    "invalidation preserves arbitrary clean unit block",
    [invariant, block >= 0, col >= 0, Implies(Not(hit), new == old)],
    And(Not(Or(reset, dirty, hit)), unit, saved != new),
)
# A sweep replaces stale summary with the current one if marked dirty.
prove(
    "refresh or reuse before consumption",
    [invariant, unit],
    If(dirty, old, saved) != old,
)
for width in [32, 64]:
    n, t = Ints("n t")
    limit = 2 ** (width - 1) - 1
    end = t + If(n - t < 128, n - t, 128)
    prove(
        "clamped loop, signed " + str(width),
        [0 <= t, t < n, n <= limit, t % 128 == 0],
        Or(
            end <= t,
            end > n,
            end > limit,
            t / 128 >= 1 + (n - 1) / 128,
            And(end < n, end % 128 != 0),
        ),
    )
    last = limit // 128 * 128
    assert last < limit and last + 128 > limit
    print(
        "old loop overflow witness",
        width,
        "n",
        limit,
        "begin",
        last,
        "next",
        last + 128,
    )
