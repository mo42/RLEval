#ifndef RLEVAL_STATISTICS_H_
#define RLEVAL_STATISTICS_H_

#include <cstddef>
#include <functional>
#include <vector>

#include <rleval/Random.h>

/**
 * Statistics for comparing RL algorithms over few runs, following Agarwal et
 * al. 2021, "Deep Reinforcement Learning at the Edge of the Statistical
 * Precipice": robust aggregates, stratified bootstrap confidence intervals,
 * performance profiles and the probability of improvement.
 */
namespace rleval::stats {

/** Normalised scores, indexed [task][run]. */
using TaskScores = std::vector<std::vector<double>>;

/** All scores of all tasks in one vector. */
std::vector<double> pooled(const TaskScores& scores);

double mean(std::vector<double> values);
double median(std::vector<double> values);

/**
 * Interquartile mean: the mean of the middle 50% of the values, after
 * discarding floor(n / 4) values at each end (as scipy's trim_mean(x, 0.25)).
 * Robust to outlier runs, yet more statistically efficient than the median.
 */
double iqm(std::vector<double> values);

/** Mean shortfall below a target score: mean(max(target - x, 0)). */
double optimalityGap(const std::vector<double>& values, double target = 1.0);

/** A point estimate with a confidence interval. */
struct Interval {
  double estimate = 0.0;
  double lower = 0.0;
  double upper = 0.0;
};

using Aggregate = std::function<double(const std::vector<double>&)>;

/**
 * Stratified bootstrap confidence interval of an aggregate of the pooled
 * scores: every replicate resamples the runs of each task with replacement
 * (percentile method).
 */
Interval bootstrap(const TaskScores& scores, const Aggregate& aggregate,
                   std::size_t replicates, Rng& rng, double confidence = 0.95);

/**
 * Performance profile: for every threshold tau, the fraction of runs with a
 * score above tau (every task weighted equally), with bootstrap intervals.
 */
std::vector<Interval> performanceProfile(const TaskScores& scores,
                                         const std::vector<double>& taus,
                                         std::size_t replicates, Rng& rng,
                                         double confidence = 0.95);

/**
 * Probability of improvement P(X > Y): the probability that a random run of
 * algorithm X scores higher than a random run of algorithm Y on the same task
 * (ties count one half), averaged over tasks; with a stratified bootstrap
 * interval. x and y must have the same tasks.
 */
Interval probabilityOfImprovement(const TaskScores& x, const TaskScores& y,
                                  std::size_t replicates, Rng& rng,
                                  double confidence = 0.95);

} // namespace rleval::stats

#endif // RLEVAL_STATISTICS_H_
