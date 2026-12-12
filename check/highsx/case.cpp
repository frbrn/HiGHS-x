#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>

#include "Highs.h"
using namespace std;
using Clock = chrono::steady_clock;
static uint64_t hashDoubles(const vector<double>& values,
                            uint64_t h = 1469598103934665603ull) {
  for (double v : values) {
    uint64_t u;
    memcpy(&u, &v, 8);
    h = (h ^ u) * 1099511628211ull;
  }
  return h;
}
static HighsModel allocation(int n, int groups, int seed, bool unit,
                             bool unique) {
  // Continuous allocations. One overall resource constraint plus group caps.
  HighsModel model;
  HighsLp& lp = model.lp_;
  lp.num_col_ = n;
  lp.num_row_ = 1 + groups;
  lp.col_lower_.assign(n, 0);
  lp.col_upper_.assign(n, 1);
  lp.row_lower_.assign(groups + 1, -kHighsInf);
  lp.row_upper_.assign(groups + 1, .62 * n / max(groups, 1) + .2);
  lp.row_upper_[0] = .525 * n + .125;
  auto& a = lp.a_matrix_;
  a.format_ = MatrixFormat::kColwise;
  a.start_.clear();
  mt19937 rng(seed);
  vector<int> rank(n);
  for (int i = 0; i < n; i++) rank[i] = i;
  if (unique) shuffle(rank.begin(), rank.end(), rng);
  for (int i = 0; i < n; i++) {
    lp.col_cost_.push_back(
        -(1. + (unique ? double(rank[i]) / n : (rng() % 1000000) / 1000000.0)));
    a.start_.push_back(a.index_.size());
    a.index_.push_back(0);
    a.value_.push_back(unit ? 1.0 : .9 + (rng() % 2000) / 10000.0);
    if (groups) {
      a.index_.push_back(1 + i % groups);
      a.value_.push_back(1.0);
    }
  }
  a.start_.push_back(a.index_.size());
  return model;
}
static void check(HighsStatus s) {
  if (s != HighsStatus::kOk) exit(12);
}
int main(int argc, char** argv) {
  if (argc != 9) return 2;
  string kind = argv[1];
  int n = atoi(argv[2]), g = atoi(argv[3]), seed = atoi(argv[4]),
      rule = atoi(argv[5]);
  int rebuild = atoi(argv[6]), scale = atoi(argv[7]), warm = atoi(argv[8]);
  Highs h;
  check(h.setOptionValue("output_flag", false));
  check(h.setOptionValue("threads", 1));
  check(h.setOptionValue("solver", "simplex"));
  check(h.setOptionValue("simplex_strategy", 4));
  check(h.setOptionValue("presolve", "off"));
  check(h.setOptionValue("simplex_primal_edge_weight_strategy", rule));
  check(h.setOptionValue("simplex_update_limit", rebuild));
  check(h.setOptionValue("simplex_scale_strategy", scale));
  check(h.setOptionValue("random_seed", seed));
  if (kind.find(".mps") != string::npos) {
    check(h.readModel(kind));
  } else {
    auto m = allocation(n, g, seed, kind != "mixed" && kind != "phase",
                        kind == "rank");
    auto& lp = m.lp_;
    if (kind == "ties")
      for (int i = 0; i < n; i++) lp.col_cost_[i] = -1. - (i % 4);
    if (kind == "near")
      for (int i = 0; i < n; i++)
        lp.col_cost_[i] = -(1e-7 + (i % 3 - 1) * 1e-14);
    if (kind == "free") {
      lp.col_lower_[0] = -kHighsInf;
      lp.col_upper_[0] = kHighsInf;
      lp.col_cost_[0] = -.5;
    }
    if (kind == "none")
      for (double& c : lp.col_cost_) c = 1;
    if (kind == "phase" || kind == "mixed") {
      for (int i = 0; i < n; i++) {
        if (i % 43 == 0) lp.col_upper_[i] = 0;
        if (i % 3 == 0) lp.col_cost_[i] *= -1;
      }
      for (int j = 1; j <= g; j++) {
        lp.row_upper_[j] = .36 * n / g + .11;
        if (kind == "phase") lp.row_lower_[j] = .17 * n / g + .21;
      }
    }
    check(h.passModel(m));
  }
  for (int i = 0; i <= warm; i++) {
    if (i) {
      for (int j = 0; j < h.getNumCol(); j += 79)
        check(h.changeColCost(j, (j % 2 ? 1. : -1.) * (2.5 + i * .11)));
    }
    auto start = Clock::now();
    auto status = h.run();
    auto stop = Clock::now();
    auto& sol = h.getSolution();
    auto& inf = h.getInfo();
    uint64_t hash = hashDoubles(sol.col_value);
    hash = hashDoubles(sol.row_value, hash);
    hash = hashDoubles(sol.col_dual, hash);
    hash = hashDoubles(sol.row_dual, hash);
    cout << setprecision(17)
         << chrono::duration<double, milli>(stop - start).count() << ","
         << int(status) << "," << int(h.getModelStatus()) << ","
         << h.getObjectiveValue() << "," << inf.simplex_iteration_count << ","
         << inf.max_primal_infeasibility << "," << inf.max_dual_infeasibility
         << "," << hash << "\n";
    if (status != HighsStatus::kOk ||
        h.getModelStatus() != HighsModelStatus::kOptimal)
      return 3;
  }
}
