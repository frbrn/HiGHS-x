"""Generate a diagnostic translation unit, leaving the solver source intact."""

from pathlib import Path
import sys

src = Path(sys.argv[1])
p = "highs/simplex/HEkkPrimal.cpp"
s = (src / p).read_text()
stock = (Path(sys.argv[3]) / p).read_text()
start = "    // Choose any attractive nonbasic free column"
stop = "    analysis->simplexTimerStop(ChuzcPrimalClock);"
assert s.count(start) == s.count(stop) == 1
ref = stock[stock.index(start) : stock.index(stop)]
# Same function, same arrays and temporary taboo mask, before unmasking.
decl = r"""
#include <cstdio>
#include <cstring>
#include <cstdlib>
namespace {
struct AuditCounts {
  long long calls=0, cached=0, reuse=0, refreshed=0, mixed=0, ties=0;
  long long none=0, flips=0, pivots=0, rebuilds=0, devex=0, rejected=0;
  long long phase1=0, freevar=0, steep=0, taboo=0, checks=0, rowwins=0;
  ~AuditCounts() {
    std::fprintf(stderr, "AUDIT %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld\n",
    calls,cached,reuse,refreshed,mixed,ties,none,flips,pivots,rebuilds,devex,
    rejected,phase1,freevar,steep,taboo,checks,rowwins);
  }
} traceC;
void failC(const char* why, long long idx) {
  std::fprintf(stderr,"CACHE_MISMATCH %s at %lld\n", why,idx);
  std::exit(93);
}
}
"""
s = s.replace("using std::min;", decl + "\nusing std::min;")


def edit(a, b):
    global s
    assert s.count(a) == 1, a
    s = s.replace(a, b)


edit(
    (
        "    if (local_use_hyper_chuzc) {"
        if "    if (local_use_hyper_chuzc) {" in s
        else "  if (local_use_hyper_chuzc) {"
    ),
    '  if (local_use_hyper_chuzc) {\n    failC("unexpected hyper path",0);',
)
edit(
    "      if (price_blocks_.empty())",
    "      ++traceC.cached;\n      if (price_blocks_.empty())",
)
edit(
    "        if (block.dirty) {",
    "        bool wasDirty = block.dirty;\n        if (block.dirty) {",
)
edit(
    "        if (block.unit) {",
    r"""        if (block.unit) {
          if (wasDirty) ++traceC.refreshed;
          else ++traceC.reuse;
          // Check the entire block even when it cannot win globally.
          HighsInt fresh = -1;
          double score = 0.0;
          for (HighsInt k=begin;k<end;++k) {
            if (edge_weight_[k]!=1.0) failC("nonunit",k);
            const double d = -nonbasicMove[k]*workDual[k];
            if (d>dual_feasibility_tolerance) {
              if(d*d == score && score>0) ++traceC.ties;
              if (d*d>score*edge_weight_[k]) {
                fresh=k; score=d*d/edge_weight_[k];
              }
            }
          }
          if (fresh!=block.winner || std::memcmp(&score,&block.score,sizeof(double)))
            failC("stale summary",begin);
        } else ++traceC.mixed;
        if (block.unit) {""",
)
edit(
    stop,
    r"""    ++traceC.calls;
    traceC.phase1 += solve_phase==kSolvePhase1;
    traceC.freevar += num_free_col!=0;
    traceC.steep += edge_weight_mode == EdgeWeightMode::kSteepestEdge;
    traceC.taboo += ekk_instance_.tabooBadBasisChange();
    traceC.none += variable_in == -1;
    traceC.rowwins += variable_in >= num_col;
    const HighsInt cachedColumn=variable_in;
    const double cachedBest=best_measure;
    {
      HighsInt variable_in=-1;
      double best_measure=0;
"""
    + ref
    + r"""
      if (variable_in!=cachedColumn ||
          std::memcmp(&best_measure,&cachedBest,sizeof(double)))
        failC("full scan",cachedColumn);
      ++traceC.checks;
    }
"""
    + stop,
)
for a, b in [
    ("void HEkkPrimal::rebuild() {", "rebuilds"),
    ("void HEkkPrimal::initialiseDevexFramework() {", "devex"),
    ("  if (!useVariableIn()) {", "rejected"),
    ("    info.primal_bound_swap++;", "flips"),
    ("void HEkkPrimal::updateDual() {", "pivots"),
]:
    edit(a, a + "\n    ++traceC." + b + ";")
if len(sys.argv) > 4:
    if sys.argv[4] == "flip":
        s = s.replace("invalidatePrice(variable_in);", "(void)0;")
    elif sys.argv[4] == "pivot":
        s = s.replace("invalidatePrice(iCol);", "(void)0;")
    else:
        raise ValueError("invalid mutation")
Path(sys.argv[2]).write_text(s)
