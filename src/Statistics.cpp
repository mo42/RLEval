#include <algorithm>
#include <cassert>
#include <cmath>
#include <numeric>

#include <rleval/Statistics.h>

namespace rleval::stats {

namespace {

TaskScores resample(const TaskScores& scores, Rng& rng) {
  TaskScores sample(scores.size());
  for (std::size_t task = 0; task < scores.size(); ++task) {
    const auto& runs = scores[task];
    std::uniform_int_distribution<std::size_t> pick(0, runs.size() - 1);
    sample[task].reserve(runs.size());
    for (std::size_t i = 0; i < runs.size(); ++i)
      sample[task].push_back(runs[pick(rng)]);
  }
  return sample;
}

/** Percentile interval of bootstrap replicates around a point estimate. */
Interval percentileInterval(double estimate, std::vector<double> replicates,
                            double confidence) {
  std::sort(replicates.begin(), replicates.end());
  const auto quantile = [&](double q) {
    // Linear interpolation between order statistics (numpy's default).
    const double position = q * static_cast<double>(replicates.size() - 1);
    const auto below = static_cast<std::size_t>(std::floor(position));
    const auto above = std::min(below + 1, replicates.size() - 1);
    const double fraction = position - static_cast<double>(below);
    return replicates[below] +
           fraction * (replicates[above] - replicates[below]);
  };
  const double alpha = (1.0 - confidence) / 2.0;
  return {estimate, quantile(alpha), quantile(1.0 - alpha)};
}

double profileValue(const TaskScores& scores, double tau) {
  double sum = 0.0;
  for (const auto& runs : scores) {
    const auto above = std::count_if(runs.begin(), runs.end(),
                                     [tau](double s) { return s > tau; });
    sum += static_cast<double>(above) / static_cast<double>(runs.size());
  }
  return sum / static_cast<double>(scores.size());
}

double improvement(const TaskScores& x, const TaskScores& y) {
  double sum = 0.0;
  for (std::size_t task = 0; task < x.size(); ++task) {
    double wins = 0.0;
    for (double a : x[task])
      for (double b : y[task])
        wins += a > b ? 1.0 : (a < b ? 0.0 : 0.5);
    sum += wins / static_cast<double>(x[task].size() * y[task].size());
  }
  return sum / static_cast<double>(x.size());
}

} // namespace

std::vector<double> pooled(const TaskScores& scores) {
  std::vector<double> all;
  for (const auto& runs : scores)
    all.insert(all.end(), runs.begin(), runs.end());
  return all;
}

double mean(std::vector<double> values) {
  assert(!values.empty());
  return std::accumulate(values.begin(), values.end(), 0.0) /
         static_cast<double>(values.size());
}

double median(std::vector<double> values) {
  assert(!values.empty());
  std::sort(values.begin(), values.end());
  const std::size_t n = values.size();
  return n % 2 == 1 ? values[n / 2] : 0.5 * (values[n / 2 - 1] + values[n / 2]);
}

double iqm(std::vector<double> values) {
  assert(!values.empty());
  std::sort(values.begin(), values.end());
  const std::size_t cut = values.size() / 4;
  const auto begin = values.begin() + static_cast<std::ptrdiff_t>(cut);
  const auto end = values.end() - static_cast<std::ptrdiff_t>(cut);
  return std::accumulate(begin, end, 0.0) /
         static_cast<double>(std::distance(begin, end));
}

double optimalityGap(const std::vector<double>& values, double target) {
  double sum = 0.0;
  for (double v : values)
    sum += std::max(target - v, 0.0);
  return sum / static_cast<double>(values.size());
}

Interval bootstrap(const TaskScores& scores, const Aggregate& aggregate,
                   std::size_t replicates, Rng& rng, double confidence) {
  std::vector<double> values;
  values.reserve(replicates);
  for (std::size_t i = 0; i < replicates; ++i)
    values.push_back(aggregate(pooled(resample(scores, rng))));
  return percentileInterval(aggregate(pooled(scores)), std::move(values),
                            confidence);
}

std::vector<Interval> performanceProfile(const TaskScores& scores,
                                         const std::vector<double>& taus,
                                         std::size_t replicates, Rng& rng,
                                         double confidence) {
  std::vector<std::vector<double>> values(taus.size());
  for (std::size_t i = 0; i < replicates; ++i) {
    const TaskScores sample = resample(scores, rng);
    for (std::size_t t = 0; t < taus.size(); ++t)
      values[t].push_back(profileValue(sample, taus[t]));
  }
  std::vector<Interval> profile;
  for (std::size_t t = 0; t < taus.size(); ++t)
    profile.push_back(percentileInterval(profileValue(scores, taus[t]),
                                         std::move(values[t]), confidence));
  return profile;
}

Interval probabilityOfImprovement(const TaskScores& x, const TaskScores& y,
                                  std::size_t replicates, Rng& rng,
                                  double confidence) {
  assert(x.size() == y.size());
  std::vector<double> values;
  values.reserve(replicates);
  for (std::size_t i = 0; i < replicates; ++i)
    values.push_back(improvement(resample(x, rng), resample(y, rng)));
  return percentileInterval(improvement(x, y), std::move(values), confidence);
}

} // namespace rleval::stats
