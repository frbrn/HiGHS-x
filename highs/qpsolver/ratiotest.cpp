/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */
/*                                                                       */
/*    This file is part of the HiGHS linear optimization suite           */
/*                                                                       */
/*    Available as open-source under the MIT License                     */
/*                                                                       */
/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */
#include "qpsolver/ratiotest.hpp"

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

  const HighsInt first = res1.limitingconstraint;
  double max_pivot = first < runtime.instance.num_con
                         ? rowmove.value[first]
                         : p.value[first - runtime.instance.num_con];

  // The original second pass visits rows then variables in ascending
  // index order. Its >= comparison picks the last equal-magnitude pivot.
  // Reproduce that order explicitly even with unsorted sparse indices.
  if (size_t(p.num_nz) + rowmove.num_nz <
      (size_t(runtime.instance.num_con) + runtime.instance.num_var) / 8) {
    HighsInt chosen_rank = -1;
    auto consider = [&](HighsInt rank, double x, double d, double lo,
                        double up) {
      const double mag = fabs(d);
      if (mag < fabs(max_pivot) ||
          (mag == fabs(max_pivot) && rank <= chosen_rank))
        return;
      double a = step(x, d, lo, up, runtime.settings.ratiotest_t);
      if (a <= res1.alpha) {
        max_pivot = d;
        chosen_rank = rank;
        result.limitingconstraint = rank;
        result.alpha = a;
        result.nowactiveatlower = d < 0;
      }
    };
    for (HighsInt k = 0; k < rowmove.num_nz; ++k) {
      HighsInt i = rowmove.index[k];
      consider(i, runtime.rowactivity.value[i], rowmove.value[i],
               runtime.instance.con_lo[i], runtime.instance.con_up[i]);
    }
    for (HighsInt k = 0; k < p.num_nz; ++k) {
      HighsInt i = p.index[k];
      consider(runtime.instance.num_con + i, runtime.primal.value[i],
               p.value[i], runtime.instance.var_lo[i],
               runtime.instance.var_up[i]);
    }
    result.alpha = fmax(result.alpha, 0.0);
    return result;
  }

  // A smaller pivot cannot win. Check magnitude before loading bounds,
  // keeping equality eligible for the original last-wins tie rule.
  for (HighsInt i = 0; i < runtime.instance.num_con; i++) {
    if (!(fabs(rowmove.value[i]) >= fabs(max_pivot))) continue;
    double step_i = step(runtime.rowactivity.value[i], rowmove.value[i],
                         runtime.instance.con_lo[i], runtime.instance.con_up[i],
                         runtime.settings.ratiotest_t);
    if (step_i <= res1.alpha) {
      max_pivot = rowmove.value[i];
      result.limitingconstraint = i;
      result.alpha = step_i;
      result.nowactiveatlower = rowmove.value[i] < 0;
    }
  }

  for (HighsInt i = 0; i < runtime.instance.num_var; i++) {
    if (!(fabs(p.value[i]) >= fabs(max_pivot))) continue;
    double step_i =
        step(runtime.primal.value[i], p.value[i], runtime.instance.var_lo[i],
             runtime.instance.var_up[i], runtime.settings.ratiotest_t);
    if (step_i <= res1.alpha) {
      max_pivot = p.value[i];
      result.limitingconstraint = runtime.instance.num_con + i;
      result.alpha = step_i;
      result.nowactiveatlower = p.value[i] < 0;
    }
  }

  result.alpha = fmax(result.alpha, 0.0);
  return result;
}

Instance ratiotest_relax_instance(Runtime& runtime) {
  Instance relaxed_instance = runtime.instance;
  for (double& bound : relaxed_instance.con_lo) {
    if (bound != -kHighsInf) {
      bound -= runtime.settings.ratiotest_d;
    }
  }

  for (double& bound : relaxed_instance.con_up) {
    if (bound != kHighsInf) {
      bound += runtime.settings.ratiotest_d;
    }
  }

  for (double& bound : relaxed_instance.var_lo) {
    if (bound != -kHighsInf) {
      bound -= runtime.settings.ratiotest_d;
    }
  }

  for (double& bound : relaxed_instance.var_up) {
    if (bound != kHighsInf) {
      bound += runtime.settings.ratiotest_d;
    }
  }
  return relaxed_instance;
}

RatiotestResult ratiotest(Runtime& runtime, const QpVector& p,
                          const QpVector& rowmove, double alphastart) {
  switch (runtime.settings.ratiotest) {
    case RatiotestStrategy::Textbook:
      return ratiotest_textbook(runtime, p, rowmove, runtime.instance,
                                alphastart);
    case RatiotestStrategy::TwoPass:
    default:  // to fix -Wreturn-type warning
      return ratiotest_twopass(runtime, p, rowmove,
                               runtime.relaxed_for_ratiotest, alphastart);
  }
}
