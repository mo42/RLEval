#ifndef RLEVAL_ALGORITHMS_POWER_H_
#define RLEVAL_ALGORITHMS_POWER_H_

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <rleval/Algorithm.h>
#include <rleval/Rollout.h>

namespace rleval {

struct PowerOptions {
  /** Rollouts per update. */
  std::size_t rollouts = 20;
  /** Standard deviation of the parameter exploration. */
  double exploration = 0.5;
  /** Number of best rollouts (from all updates so far) used per update. */
  std::size_t importanceSamples = 10;
  /** Inverse temperature of the exponential return transformation. */
  double beta = 5.0;
};

/**
 * PoWER: Policy learning by Weighting Exploration with the Returns (Kober &
 * Peters 2009), episodic variant with importance sampling.
 *
 * Every rollout explores with constant parameter noise theta_i = theta + eps_i.
 * The update is the return-weighted mean of the explorations,
 *
 *   theta <- theta + sum_i w_i eps_i / sum_i w_i,
 *
 * over the importanceSamples best rollouts seen so far (including earlier
 * updates), as in Kober & Peters' implementation. PoWER treats returns as
 * improper probabilities, so they must be positive; they are mapped to
 * w_i = exp(beta * (R_i - R_max) / (R_max - R_min)).
 */
class Power final : public Algorithm {
public:
  explicit Power(Eigen::Index dimension, PowerOptions settings = {})
      : theta(Vector::Zero(dimension)), options(settings) {}

  std::string name() const override { return "PoWER"; }
  const Vector& parameters() const override { return theta; }

  std::size_t update(const World& world, Rng& rng) override {
    for (std::size_t i = 0; i < options.rollouts; ++i) {
      Vector sample =
          theta + options.exploration * normalVector(theta.size(), rng);
      const double r = rollout(world, linearPolicy(sample), rng);
      memory.push_back({std::move(sample), r});
    }
    std::sort(memory.begin(), memory.end(),
              [](const Sample& a, const Sample& b) { return a.ret > b.ret; });
    if (memory.size() > options.importanceSamples)
      memory.resize(options.importanceSamples);

    const double best = memory.front().ret;
    const double range = best - memory.back().ret;
    Vector weighted = Vector::Zero(theta.size());
    double weightSum = 0.0;
    for (const Sample& s : memory) {
      const double w =
          range > 0.0 ? std::exp(options.beta * (s.ret - best) / range) : 1.0;
      weighted += w * (s.theta - theta);
      weightSum += w;
    }
    theta += weighted / weightSum;
    return options.rollouts;
  }

private:
  struct Sample {
    Vector theta;
    double ret;
  };

  Vector theta;
  PowerOptions options;
  std::vector<Sample> memory;
};

} // namespace rleval

#endif // RLEVAL_ALGORITHMS_POWER_H_
