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
static HighsModel band(int n, int width, int seed, bool active) {
  HighsModel m;
  HighsLp& lp = m.lp_;
  lp.num_col_ = n;
  lp.num_row_ = 0;
  lp.col_lower_.assign(n, 0);
  lp.col_upper_.assign(n, 1.0);
  lp.a_matrix_.format_ = MatrixFormat::kColwise;
  lp.a_matrix_.start_.assign(n + 1, 0);
  auto& h = m.hessian_;
  h.dim_ = n;
  h.format_ = HessianFormat::kTriangular;
  h.start_.clear();
  mt19937 rng(seed);
  auto sample = [&]() { return double(rng() % 10000) / 10000.0; };
  for (int col = 0; col < n; ++col) {
    double cost = -1.0 - .5 * sample();
    if (active && col % 5) cost = 1.0;
    lp.col_cost_.push_back(cost);
    h.start_.push_back(h.index_.size());
    h.index_.push_back(col);
    h.value_.push_back(4.0 + sample());
    for (int j = 1; j <= width && col + j < n; ++j) {
      h.index_.push_back(col + j);
      h.value_.push_back((sample() - .5) * .5 / width);
    }
  }
  h.start_.push_back(h.index_.size());
  return m;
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
int main(int argc, char** argv) {
  if (argc < 6) return 2;
  string kind = argv[1];
  int n = atoi(argv[2]), w = atoi(argv[3]), seed = atoi(argv[4]);
  string strategy = argv[5];
  const int repeat = argc > 6 ? atoi(argv[6]) : 1;
  Highs h;
  h.setOptionValue("output_flag", false);
  h.setOptionValue("threads", 1);
  if (strategy == "primal" || strategy == "raw") {
    h.setOptionValue("solver", "simplex");
    h.setOptionValue("simplex_strategy", 4);
  }
  if (strategy == "raw") h.setOptionValue("presolve", "off");
  if (strategy == "devex")
    h.setOptionValue("simplex_primal_edge_weight_strategy", 1);
  HighsStatus load;
  if (kind == "band" || kind == "active")
    load = h.passModel(band(n, w, seed, kind == "active"));
  else if (kind == "alloc" || kind == "unit" || kind == "rank" ||
           kind == "binary") {
    auto model = allocation(n, w, seed, kind != "alloc",
                            kind == "rank" || kind == "binary");
    if (kind == "binary")
      model.lp_.integrality_.assign(n, HighsVarType::kInteger);
    load = h.passModel(model);
  } else
    load = h.readModel(kind);
  if (load == HighsStatus::kError) {
    cerr << "load failure " << kind << "\n";
    return 3;
  }
  cout << setprecision(17);
  for (int k = 0; k < repeat; k++) {
    if (k) h.clearSolver();
    auto st = Clock::now();
    auto ret = h.run();
    auto en = Clock::now();
    auto& info = h.getInfo();
    auto& sol = h.getSolution();
    auto status = h.getModelStatus();
    uint64_t checksum = hashDoubles(sol.col_value);
    checksum = hashDoubles(sol.row_value, checksum);
    checksum = hashDoubles(sol.col_dual, checksum);
    checksum = hashDoubles(sol.row_dual, checksum);
    cout << chrono::duration<double, milli>(en - st).count() << "," << int(ret)
         << "," << int(status) << "," << h.getObjectiveValue() << ","
         << info.simplex_iteration_count << "," << info.qp_iteration_count
         << "," << info.mip_node_count << "," << info.max_primal_infeasibility
         << "," << info.max_dual_infeasibility << "," << checksum << ","
         << h.getNumCol() << "," << h.getNumRow() << "\n";
  }
  return 0;
}
