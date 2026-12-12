// Standalone diagnostics linked to instrumented copies by compare.sh.
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

#include "Highs.h"

static void check(bool ok) {
  if (!ok) std::exit(1);
}

int main(int argc, char** argv) {
  check(argc == 3);
  const std::string root = argv[1], mode = argv[2];
  Highs h;
  check(h.setOptionValue("output_flag", false) == HighsStatus::kOk);
  check(h.setOptionValue("threads", 1) == HighsStatus::kOk);
  if (mode == "broken-trim") {
    check(h.readModel(root + "/3835.mps") == HighsStatus::kOk);
    check(h.run() == HighsStatus::kError);
    check(h.getModelStatus() == HighsModelStatus::kSolveError);
    return 0;
  }
  const std::string fixtures = root + "/highsx/";
  if (mode == "padded") {
    check(h.readModel(fixtures + "small.mps") == HighsStatus::kOk);
    check(h.setOptionValue("simplex_strategy", 4) == HighsStatus::kOk);
    check(h.setOptionValue("simplex_iteration_limit", 15000) ==
          HighsStatus::kOk);
    for (const char* ps : {"choose", "off"})
      for (int seed : {0, 1, 23}) {
        check(h.setOptionValue("random_seed", seed) == HighsStatus::kOk);
        check(h.setOptionValue("presolve", ps) == HighsStatus::kOk);
        check(h.clearSolver() == HighsStatus::kOk);
        check(h.readBasis(fixtures + "small.bas") == HighsStatus::kOk);
        for (int i = 0; i < 1600; ++i)
          check(h.addRow(-1, 1, 0, nullptr, nullptr) == HighsStatus::kOk);
        check(h.run() == HighsStatus::kOk);
        check(h.getModelStatus() == HighsModelStatus::kOptimal);
        check(std::abs(h.getObjectiveValue()) < 1e-7);
        check(h.deleteRows(606, 2205) == HighsStatus::kOk);
      }
    return 0;
  }
  return 2;
}
