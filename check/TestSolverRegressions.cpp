// Regression cases from ERGO-Code/HiGHS. See instances/regressions/README.md.
#include <algorithm>
#include <cmath>
#include <fstream>

#include "HCheckConfig.h"
#include "Highs.h"
#include "catch.hpp"

namespace {
const std::string instances = std::string(HIGHS_DIR) + "/check/instances/";
const std::string cases = instances + "regressions/";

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

TEST_CASE("QP issue replays", "[regressions][qpsolver]") {
  for (const std::string ps : {"choose", "off"}) {
    for (const std::string name : {"3393a.lp", "3393b.lp", "3331.mps", "3894.lp"}) {
      for (const std::string mode : {"default", "zero"}) {
        CAPTURE(name, ps, mode);
        Highs h;
        setup(h, ps);
        REQUIRE(h.setOptionValue("solver", kQpAsmString) == HighsStatus::kOk);
        if (mode == "zero")
          REQUIRE(h.setOptionValue("qp_regularization_value", 0.0) ==
                  HighsStatus::kOk);
        REQUIRE(h.readModel(cases + name) == HighsStatus::kOk);
        if (name == "3393b.lp") {
          REQUIRE(h.run() == HighsStatus::kOk);
          REQUIRE(h.getModelStatus() == HighsModelStatus::kUnbounded);
        } else if (name == "3393a.lp")
          optimal(h, 0, 1e-12);
        else if (name == "3331.mps") {
          optimal(h, -5e-5, 1e-12);
          REQUIRE(std::abs(h.getSolution().col_value[1] - 100) < 1e-6);
        } else if (name == "3894.lp") {
          optimal(h, 1627267.11318857, 1e-5);
          REQUIRE(h.getInfo().primal_dual_objective_error < 1e-7);
        }
      }
    }
  }
}

TEST_CASE("simplex phase transitions 3394 and 3769", "[regressions]") {
  for (const std::string name :
       {"phase.mps", "infeasible.mps", "unbounded.mps"})
    for (const std::string ps : {"choose", "off"})
      for (HighsInt seed : {0, 1, 23})
        for (bool primal : {false, true}) {
          CAPTURE(name, ps, seed, primal);
          Highs h;
          setup(h, ps, seed);
          if (primal)
            REQUIRE(
                h.setOptionValue("simplex_strategy", kSimplexStrategyPrimal) ==
                HighsStatus::kOk);
          REQUIRE(h.readModel(cases + name) == HighsStatus::kOk);
          if (name == "unbounded.mps")
            REQUIRE(h.readBasis(cases + "start.bas") == HighsStatus::kOk);
          REQUIRE(h.run() == HighsStatus::kOk);
          const auto expected = name == "infeasible.mps"
                                    ? HighsModelStatus::kInfeasible
                                    : HighsModelStatus::kUnbounded;
          REQUIRE(h.getModelStatus() == expected);
        }
}

TEST_CASE("3818 warm basis and dual cleanup", "[regressions]") {
  for (const std::string ps : {"choose", "off"})
    for (HighsInt seed : {0, 1, 23}) {
      Highs h;
      setup(h, ps, seed);
      REQUIRE(h.readModel(cases + "small.mps") == HighsStatus::kOk);
      REQUIRE(h.setOptionValue("simplex_strategy", kSimplexStrategyPrimal) ==
              HighsStatus::kOk);
      for (HighsInt limit : {15000, 50000, 1000000}) {
        if (limit != 15000 && (seed != 0 || ps != "choose")) continue;
        REQUIRE(h.setOptionValue("simplex_iteration_limit", limit) ==
                HighsStatus::kOk);
        for (const std::string mode : {"cold", "warm"}) {
          CAPTURE(ps, seed, mode, limit);
          REQUIRE(h.clearSolver() == HighsStatus::kOk);
          if (mode != "cold")
            REQUIRE(h.readBasis(cases + "small.bas") == HighsStatus::kOk);
          optimal(h, 0, 1e-7);
          REQUIRE(h.getInfo().simplex_iteration_count < 15000);
        }
      }
    }
}

// Given a feasible x and multipliers y, set c = A'y - Qx. For any
// feasible displacement d the objective increases by d'Qd/2 >= 0.
TEST_CASE("Rank-deficient separable QPs with known KKT points", "[regressions]") {
  std::ifstream in(cases + "diagonal.dat");
  for (int trial = 0; trial < 240; ++trial) {
    CAPTURE(trial);
    double q[8], a[3][8], x[8], y[3];
    for (auto& v : q) in >> v;
    for (auto& row : a)
      for (auto& v : row) in >> v;
    for (auto& v : x) in >> v;
    for (auto& v : y) in >> v;
    REQUIRE(bool(in));
    HighsModel model;
    auto& lp = model.lp_;
    lp.num_col_ = 8;
    lp.num_row_ = 3;
    const double bound = trial % 2 ? kHighsInf : 5;
    lp.col_lower_.assign(8, -bound);
    lp.col_upper_.assign(8, bound);
    lp.row_lower_.assign(3, 0);
    auto& mat = lp.a_matrix_;
    mat.format_ = MatrixFormat::kColwise;
    auto& hess = model.hessian_;
    hess.dim_ = 8;
    hess.format_ = HessianFormat::kTriangular;
    hess.start_ = {0};
    mat.start_ = {0};
    double obj = 0;
    for (HighsInt i = 0; i < 8; i++) {
      double c = -q[i] * x[i];
      if (q[i]) {
        hess.index_.push_back(i);
        hess.value_.push_back(q[i]);
      }
      hess.start_.push_back(hess.index_.size());
      for (HighsInt j = 0; j < 3; j++) {
        c += a[j][i] * y[j];
        lp.row_lower_[j] += a[j][i] * x[i];
        if (a[j][i]) {
          mat.index_.push_back(j);
          mat.value_.push_back(a[j][i]);
        }
      }
      mat.start_.push_back(mat.index_.size());
      lp.col_cost_.push_back(c);
      obj += x[i] * (c + 0.5 * q[i] * x[i]);
    }
    lp.row_upper_ = lp.row_lower_;
    Highs h;
    setup(h, "off");
    REQUIRE(h.passModel(model) == HighsStatus::kOk);
    optimal(h, obj, 1e-6);
  }
}

TEST_CASE("Flat reduced direction with and without a blocker", "[regressions]") {
  for (bool blocked : {true, false}) {
    Highs h;
    setup(h, "off");
    // min x^2/2 - z, x = 1. A flat direction is feasible in z.
    REQUIRE(h.addCol(0, -kHighsInf, kHighsInf, 0, nullptr, nullptr) ==
            HighsStatus::kOk);
    REQUIRE(h.addCol(-1, -kHighsInf, kHighsInf, 0, nullptr, nullptr) ==
            HighsStatus::kOk);
    HighsInt ix = 0;
    double v = 1;
    REQUIRE(h.addRow(1, 1, 1, &ix, &v) == HighsStatus::kOk);
    if (blocked) {
      ix = 1;
      REQUIRE(h.addRow(-kHighsInf, 4, 1, &ix, &v) == HighsStatus::kOk);
    }
    HighsHessian q;
    q.dim_ = 2;
    q.start_ = {0, 1, 1};
    q.index_ = {0};
    q.value_ = {1};
    REQUIRE(h.passHessian(q) == HighsStatus::kOk);
    if (blocked)
      optimal(h, -3.5, 1e-9);
    else {
      REQUIRE(h.run() == HighsStatus::kOk);
      REQUIRE(h.getModelStatus() == HighsModelStatus::kUnbounded);
    }
  }
}

}  // namespace
