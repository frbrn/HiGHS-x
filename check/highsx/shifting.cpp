// Standalone differential benchmark for the MIP shifting heuristic.
// Build and run as described in check/highsx/README.md.
#include <chrono>
#include <cstdio>
#include <vector>

#include "Highs.h"
#include "mip/HighsMipSolver.h"
#include "mip/HighsMipSolverData.h"

int main() {
  // A cyclic sparse block and a block of columns common to every constraint.
  // Reverse row order exercises the merge even on the shortest columns.
  const HighsInt rows = 2048;
  const HighsInt common = 80;
  const HighsInt cols = rows + common;
  HighsLp lp;
  lp.num_row_ = rows;
  lp.num_col_ = cols;
  lp.col_lower_.assign(cols, 0.0);
  lp.col_upper_.assign(cols, 1.0);
  lp.col_cost_.assign(cols, 0.0);
  lp.integrality_.assign(cols, HighsVarType::kInteger);
  lp.row_lower_.assign(rows, -1.0);
  lp.row_upper_.assign(rows, 1.0);
  auto& a = lp.a_matrix_;
  a.format_ = MatrixFormat::kColwise;
  a.num_col_ = cols;
  a.num_row_ = rows;
  a.start_.assign(1, 0);
  for (HighsInt col = 0; col < cols; ++col) {
    const HighsInt count = col < common ? rows : 3;
    for (HighsInt j = 0; j < count; ++j) {
      const HighsInt r = (col + rows - j) % rows;
      a.index_.push_back(r);
      a.value_.push_back((r + col) % 2 ? -0.7 : 0.9);
    }
    a.start_.push_back(static_cast<HighsInt>(a.index_.size()));
  }
  Highs highs;
  highs.setOptionValue("output_flag", false);
  HighsCallback callback(&highs);
  HighsSolution solution;
  HighsMipSolver solver(callback, highs.getOptions(), lp, solution);
  solver.mipdata_.reset(new HighsMipSolverData(solver));
  auto& data = *solver.mipdata_;
  data.feastol = 1e-6;
  data.setupDomainPropagation();
  std::vector<double> x(cols, 0.0);
  for (HighsInt i = 0; i < cols; i += 17) x[i] = 0.5;
  HighsShiftingRows candidate(data, x);
  auto reference = data.getInfeasibleRows(x);
  if (reference != candidate.violations()) return 1;

  using Clock = std::chrono::steady_clock;
  double before[2] = {}, after[2] = {};
  int counts[2] = {};
  for (int i = 0; i < 1200; ++i) {
    // Every fifth move toggles one of four shared variables.
    const int wide = i % 5 == 0;
    const HighsInt col = wide ? (i / 5) % 4 : common + (37 * i) % rows;
    const double value = 1.0 - x[col];
    auto full = [&]() {
      const auto start = Clock::now();
      x[col] = value;
      reference = data.getInfeasibleRows(x);
      before[wide] += std::chrono::duration<double>(Clock::now() - start).count();
    };
    auto refresh = [&]() {
      const auto start = Clock::now();
      candidate.setValue(col, value);
      after[wide] += std::chrono::duration<double>(Clock::now() - start).count();
    };
    if (i % 2) {
      full();
      refresh();
    } else {
      refresh();
      full();
    }
    if (candidate.solution() != x || reference != candidate.violations()) {
      std::fprintf(stderr, "Mismatch at shift %d\n", i);
      return 1;
    }
    ++counts[wide];
  }
  for (int k = 0; k < 2; ++k)
    std::printf("%s  %d shifts  full %.6f s  refresh %.6f s  %.2fx\n",
                k ? "wide" : "local", counts[k], before[k], after[k],
                before[k] / after[k]);
  std::printf("All shifts  %.2fx\n",
              (before[0] + before[1]) / (after[0] + after[1]));
  return 0;
}
