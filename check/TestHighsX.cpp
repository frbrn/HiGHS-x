// Regression cases from ERGO-Code/HiGHS. See instances/highsx/README.md.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <numeric>
#include <random>

#include "HCheckConfig.h"
#include "Highs.h"
#include "catch.hpp"
#include "qpsolver/ratiotest.hpp"

namespace {
const std::string instances = std::string(HIGHS_DIR) + "/check/instances/";
const std::string cases = instances + "highsx/";

void setup(Highs& h, const std::string& presolve, HighsInt seed = 0) {
  REQUIRE(h.setOptionValue("output_flag", false) == HighsStatus::kOk);
  REQUIRE(h.setOptionValue("presolve", presolve) == HighsStatus::kOk);
  REQUIRE(h.setOptionValue("random_seed", seed) == HighsStatus::kOk);
  REQUIRE(h.setOptionValue("qp_iteration_limit", 10000) == HighsStatus::kOk);
  REQUIRE(h.setOptionValue("simplex_iteration_limit", 15000) ==
          HighsStatus::kOk);
}

// Re-evaluate constraints and the original objective independently of the
// working Hessian, the reported row activities and the termination test.
void optimal(Highs& h, double expected, double tolerance) {
  REQUIRE(h.run() == HighsStatus::kOk);
  REQUIRE(h.getModelStatus() == HighsModelStatus::kOptimal);
  const auto& s = h.getSolution();
  REQUIRE(s.value_valid);
  REQUIRE(s.dual_valid);
  for (auto* v : {&s.col_value, &s.row_value, &s.col_dual, &s.row_dual})
    REQUIRE(std::all_of(v->begin(), v->end(),
                        [](double x) { return std::isfinite(x); }));
  const auto& lp = h.getLp();
  const auto& q = h.getModel().hessian_;
  auto a = lp.a_matrix_;
  a.ensureColwise();
  std::vector<long double> rows(lp.num_row_, 0);
  long double obj = lp.offset_, violation = 0;
  for (HighsInt i = 0; i < lp.num_col_; i++) {
    const long double x = s.col_value[i];
    violation =
        std::max({violation, lp.col_lower_[i] - x, x - lp.col_upper_[i]});
    obj += lp.col_cost_[i] * x;
    for (HighsInt k = a.start_[i]; k < a.start_[i + 1]; k++)
      rows[a.index_[k]] += a.value_[k] * x;
    if (q.dim_)
      for (HighsInt k = q.start_[i]; k < q.start_[i + 1]; k++) {
        const HighsInt j = q.index_[k];
        obj += x * q.value_[k] * s.col_value[j] * (i == j ? 0.5L : 1.L);
      }
  }
  for (HighsInt i = 0; i < lp.num_row_; i++)
    violation = std::max({violation, lp.row_lower_[i] - rows[i],
                          rows[i] - lp.row_upper_[i],
                          std::abs(rows[i] - s.row_value[i])});
  REQUIRE(violation <= 1e-7);
  REQUIRE(std::abs(obj - expected) <= tolerance);
  REQUIRE(std::abs(h.getObjectiveValue() - expected) <= tolerance);
}

template <typename T>
void readVector(std::istream& in, std::vector<T>& v, size_t size) {
  size_t count = 0;
  REQUIRE(bool(in >> count));
  REQUIRE(count == size);
  v.resize(count);
  for (auto& x : v) in >> x;
  REQUIRE(bool(in));
}

void replay3453(Highs& h) {
  REQUIRE(h.setOptionValue("primal_feasibility_tolerance", 1e-9) ==
          HighsStatus::kOk);
  REQUIRE(h.setOptionValue("dual_feasibility_tolerance", 1e-8) ==
          HighsStatus::kOk);
  REQUIRE(h.setOptionValue("small_matrix_value", 1e-12) == HighsStatus::kOk);
  std::ifstream in(cases + "3453.dat");
  HighsModel m;
  auto& lp = m.lp_;
  lp.num_col_ = 26;
  lp.num_row_ = 986;
  std::vector<double> x;
  readVector(in, x, 26);
  readVector(in, lp.col_cost_, 26);
  lp.col_lower_.assign(26, -kHighsInf);
  lp.col_upper_.assign(26, kHighsInf);
  lp.row_lower_.assign(986, -kHighsInf);
  readVector(in, lp.row_upper_, 986);
  auto& a = lp.a_matrix_;
  a.format_ = MatrixFormat::kRowwise;
  readVector(in, a.start_, 987);
  readVector(in, a.index_, 9282);
  readVector(in, a.value_, 9282);
  auto& q = m.hessian_;
  q.dim_ = 26;
  q.format_ = HessianFormat::kTriangular;
  readVector(in, q.start_, 27);
  readVector(in, q.index_, 110);
  readVector(in, q.value_, 110);
  REQUIRE(h.passModel(m) != HighsStatus::kError);
  std::vector<HighsInt> index(26);
  std::iota(index.begin(), index.end(), 0);
  REQUIRE(h.setSolution(26, index.data(), x.data()) == HighsStatus::kOk);
}

void pad(Highs& h, HighsInt n) {
  for (HighsInt i = 0; i < n; i++)
    if (h.addRow(-1, 1, 0, nullptr, nullptr) != HighsStatus::kOk)
      FAIL("Cannot append redundant row");
}

TEST_CASE("HiGHS-x QP issue replays", "[highsx][qpsolver]") {
  for (const std::string ps : {"choose", "off"}) {
    for (const std::string name : {"3322.mps", "3835.mps", "3453"}) {
      for (const std::string mode : {"default", "zero", "extend"}) {
        bool original = name == "3322.mps" || name == "3835.mps";
        if (mode == "extend" && (ps != "off" || (!original && name != "3453")))
          continue;
        if (name == "3453" && mode == "zero") continue;
        CAPTURE(name, ps, mode);
        Highs h;
        setup(h, ps);
        REQUIRE(h.setOptionValue("solver", kQpAsmString) == HighsStatus::kOk);
        if (mode == "zero")
          REQUIRE(h.setOptionValue("qp_regularization_value", 0.0) ==
                  HighsStatus::kOk);
        if (name == "3453")
          replay3453(h);
        else
          REQUIRE(h.readModel((original ? instances : cases) + name) ==
                  HighsStatus::kOk);
        if (mode == "extend") pad(h, 1024);
        if (name == "3453")
          optimal(h, 233426.23517043353, 1e-4);
        else if (name == "3322.mps")
          optimal(h, -0.015339266953, 1e-8);
        else
          optimal(h, 49.99990000005, 1e-8);
      }
    }
  }
}

TEST_CASE("HiGHS-x 2821 banded input variants", "[highsx][qpsolver]") {
  for (const std::string name :
       {"duplicate.mps", "quadobj.mps", "qmatrix.mps"}) {
    CAPTURE(name);
    Highs h;
    setup(h, "off");
    REQUIRE(h.setOptionValue("qp_regularization_value", 0.0) ==
            HighsStatus::kOk);
    REQUIRE(h.readModel(cases + name) == HighsStatus::kOk);
    optimal(h, -68, 1e-10);
    for (double x : h.getSolution().col_value) REQUIRE(std::abs(x - 1) < 1e-10);
  }
}

TEST_CASE("HiGHS-x 3818 warm basis and pricing cache", "[highsx]") {
  for (const std::string ps : {"choose", "off"})
    for (HighsInt seed : {0, 1, 23}) {
      Highs h;
      setup(h, ps, seed);
      REQUIRE(h.readModel(cases + "small.mps") == HighsStatus::kOk);
      REQUIRE(h.setOptionValue("simplex_strategy", kSimplexStrategyPrimal) ==
              HighsStatus::kOk);
      for (const std::string mode : {"cold", "warm", "padded"}) {
        // The original, unpadded seed-zero basis requires the separate
        // dual cleanup fix. Exercise the padded cache case for every seed.
        if (mode == "warm" && seed == 0) continue;
        CAPTURE(ps, seed, mode);
        REQUIRE(h.clearSolver() == HighsStatus::kOk);
        if (mode != "cold")
          REQUIRE(h.readBasis(cases + "small.bas") == HighsStatus::kOk);
        if (mode == "padded") pad(h, 1600);
        optimal(h, 0, 1e-7);
      }
    }
}

// Dense two-pass reference from upstream ae2dc9e. Keep independent of
// both production paths so a change to their shared predicates is tested.
static double step(double x, double p, double l, double u, double t) {
  if (p < -t && l > -kHighsInf) {
    return (l - x) / p;
  } else if (p > t && u < kHighsInf) {
    return (u - x) / p;
  } else {
    return kHighsInf;
  }
}

static RatiotestResult ratiotest_textbook(Runtime& rt, const QpVector& p,
                                          const QpVector& rowmove,
                                          Instance& instance,
                                          const double alphastart) {
  RatiotestResult result;
  result.limitingconstraint = -1;
  result.alpha = alphastart;
  result.nowactiveatlower = false;

  // check ratio towards variable bounds
  for (HighsInt j = 0; j < p.num_nz; j++) {
    HighsInt i = p.index[j];
    double alpha_i = step(rt.primal.value[i], p.value[i], instance.var_lo[i],
                          instance.var_up[i], rt.settings.ratiotest_t);
    if (alpha_i < result.alpha) {
      result.alpha = alpha_i;
      result.limitingconstraint = instance.num_con + i;
      result.nowactiveatlower = p.value[i] < 0;
    }
  }

  // check ratio towards constraint bounds
  for (HighsInt j = 0; j < rowmove.num_nz; j++) {
    HighsInt i = rowmove.index[j];
    double alpha_i =
        step(rt.rowactivity.value[i], rowmove.value[i], instance.con_lo[i],
             instance.con_up[i], rt.settings.ratiotest_t);
    if (alpha_i < result.alpha) {
      result.alpha = alpha_i;
      result.limitingconstraint = i;
      result.nowactiveatlower = rowmove.value[i] < 0;
    }
  }

  return result;
}

static RatiotestResult ratiotest_twopass(Runtime& runtime, const QpVector& p,
                                         const QpVector& rowmove,
                                         Instance& relaxed,
                                         const double alphastart) {
  RatiotestResult res1 =
      ratiotest_textbook(runtime, p, rowmove, relaxed, alphastart);

  if (res1.limitingconstraint == -1) {
    return res1;
  }

  RatiotestResult result = res1;

  double max_pivot = 0;
  if (res1.limitingconstraint != -1) {
    if (result.limitingconstraint < runtime.instance.num_con) {
      max_pivot = rowmove.value[result.limitingconstraint];
    } else {
      max_pivot = p.value[result.limitingconstraint - runtime.instance.num_con];
    }
  }

  for (HighsInt i = 0; i < runtime.instance.num_con; i++) {
    double step_i = step(runtime.rowactivity.value[i], rowmove.value[i],
                         runtime.instance.con_lo[i], runtime.instance.con_up[i],
                         runtime.settings.ratiotest_t);
    if (fabs(rowmove.value[i]) >= fabs(max_pivot) && step_i <= res1.alpha) {
      max_pivot = rowmove.value[i];
      result.limitingconstraint = i;
      result.alpha = step_i;
      result.nowactiveatlower = rowmove.value[i] < 0;
    }
  }

  for (HighsInt i = 0; i < runtime.instance.num_var; i++) {
    double step_i =
        step(runtime.primal.value[i], p.value[i], runtime.instance.var_lo[i],
             runtime.instance.var_up[i], runtime.settings.ratiotest_t);
    if (fabs(p.value[i]) >= fabs(max_pivot) && step_i <= res1.alpha) {
      max_pivot = p.value[i];
      result.limitingconstraint = runtime.instance.num_con + i;
      result.alpha = step_i;
      result.nowactiveatlower = p.value[i] < 0;
    }
  }

  result.alpha = fmax(result.alpha, 0.0);
  return result;
}

void compareRatio(Runtime& rt, const QpVector& p, const QpVector& rows,
                  double alpha) {
  auto r = ratiotest_twopass(rt, p, rows, rt.relaxed_for_ratiotest, alpha);
  auto t = ratiotest(rt, p, rows, alpha);
  REQUIRE(r.limitingconstraint == t.limitingconstraint);
  REQUIRE(r.nowactiveatlower == t.nowactiveatlower);
  REQUIRE(std::memcmp(&r.alpha, &t.alpha, sizeof(double)) == 0);
}
TEST_CASE("120000 two-pass pivot comparisons", "[highsx]") {
  std::mt19937 rng(9847);

  for (int n : {7, 22, 33, 65, 256, 1001}) {
    int m = n / 2 + 1;
    Instance inst(n, m);
    inst.var_lo.assign(n, -1);
    inst.var_up.assign(n, 1);
    inst.con_lo.assign(m, -1);
    inst.con_up.assign(m, 1);
    Statistics stats;
    Runtime rt(inst, stats);
    QpVector p(n), q(m);
    rt.settings.ratiotest = RatiotestStrategy::TwoPass;
    for (int t = 0; t < 20000; t++) {
      auto init = [&](QpVector& d, QpVector& x, std::vector<double>& lo,
                      std::vector<double>& up) {
        d.reset();
        std::iota(d.index.begin(), d.index.end(), 0);
        std::shuffle(d.index.begin(), d.index.end(), rng);
        d.num_nz = t % 3 == 0
                       ? rng() % (d.dim + 1)
                       : std::max(0, int(d.dim / 8) + int(rng() % 7) - 3);
        for (int j = 0; j < d.num_nz; j++) {
          int i = d.index[j];
          double v = (int(rng() % 11) - 5) * 0.25;
          if (t % 7 == 0) v *= 1e-9;
          if (t % 19 == 0) v += 1e-14;
          d.value[i] = v;
          x.value[i] = (int(rng() % 11) - 5) * 0.25;
          lo[i] = rng() % 9 ? -1 : -kHighsInf;
          up[i] = rng() % 9 ? 1 : kHighsInf;
        }
      };
      init(p, rt.primal, rt.instance.var_lo, rt.instance.var_up);
      init(q, rt.rowactivity, rt.instance.con_lo, rt.instance.con_up);
      rt.relaxed_for_ratiotest = ratiotest_relax_instance(rt);
      double a = t % 4 == 0 ? 0.1 : kHighsInf;
      compareRatio(rt, p, q, a);
    }
  }
}
static void setup(Instance& inst) {
  int n = inst.num_var;
  inst.var_lo.assign(n, -1);
  inst.var_up.assign(n, 1);
  inst.con_lo.assign(n, -1);
  inst.con_up.assign(n, 1);
  auto& A = inst.A.mat;
  A.start.clear();
  // Circular two-point differences, with exact cancellations for neighbours.
  for (int j = 0; j < n; j++) {
    A.start.push_back(A.index.size());
    A.index.push_back(j);
    A.value.push_back(1.);
    A.index.push_back((j + 1) % n);
    A.value.push_back(-1.);
  }
  A.start.push_back(A.index.size());
}
static void fillVec(QpVector& v, std::vector<int>& order, int nnz,
                    std::mt19937& rng) {
  v.reset();
  for (int j = 0; j < nnz; j++) {
    int k = rng() % (v.dim - j) + j;
    std::swap(order[k], order[j]);
    int i = order[j];
    v.index[j] = i;
    v.value[i] = (int(rng() % 9) - 4) * .5;
  }
  v.num_nz = nnz;
}
TEST_CASE("4000 sparse products and pivot checks", "[highsx]") {
  std::mt19937 rng(678);
  for (int n : {257, 4096}) {
    std::vector<int> order(n);
    for (int i = 0; i < n; i++) order[i] = i;
    Instance inst(n, n);
    setup(inst);
    Statistics stats;
    Runtime rt(inst, stats);
    QpVector p(n), move(n), out(n);
    for (int trial = 0; trial < 2000; trial++) {
      int k = trial % 10 == 0 ? n / 2 : rng() % (n / 10 + 1);
      if (trial % 3 == 0) k = rng() % (std::max(n / 128, 1) + 1);
      fillVec(p, order, k, rng);
      fillVec(move, order, k, rng);
      if (trial % 4 == 0) {
        for (int j = 0; j < n; j++) {
          rt.instance.con_lo[j] = rng() % 7 ? -1.0 : -kHighsInf;
          rt.instance.var_up[j] = rng() % 7 ? 1.0 : kHighsInf;
          rt.primal.value[j] = int(rng() % 5) * .25;
          rt.rowactivity.value[j] = -int(rng() % 5) * .25;
        }
        rt.relaxed_for_ratiotest = ratiotest_relax_instance(rt);
      }

      compareRatio(rt, p, move, trial % 7 == 0 ? 0.1 : 10.);
      inst.A.mat.mat_vec_seq(p, out);
      std::vector<double> expected(n, 0);
      for (HighsInt j = 0; j < p.num_nz; ++j) {
        const HighsInt i = p.index[j];
        expected[i] += p.value[i];
        expected[(i + 1) % n] -= p.value[i];
      }
      REQUIRE(out.value == expected);
      HighsInt count = 0;
      for (HighsInt i = 0; i < n; i++)
        if (expected[i]) REQUIRE(out.index[count++] == i);
      REQUIRE(out.num_nz == count);
    }
  }
}
}  // namespace
