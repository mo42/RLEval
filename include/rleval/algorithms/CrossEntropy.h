#ifndef RLEVAL_ALGORITHMS_CROSSENTROPY_H_
#define RLEVAL_ALGORITHMS_CROSSENTROPY_H_

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>

#include <rleval/Algorithm.h>
#include <rleval/Rollout.h>

namespace rleval {

struct CrossEntropyOptions {
  /** Candidate policies (one rollout each) per update. */
  std::size_t population = 20;
  /** Number of best candidates the search distribution is refitted to. */
  std::size_t elites = 5;
  /** Initial standard deviation of the search distribution. */
  double initialStd = 0.5;
  /** Noise added to the refitted standard deviation (prevents collapse). */
  double minStd = 0.05;
};

/**
 * Noisy cross-entropy method (Szita & Lorincz 2006): black-box search with a
 * diagonal Gaussian over theta. Each update samples a population, keeps the
 * elites with the highest returns and refits mean and variance to them, plus
 * minStd^2 extra variance so that the search does not collapse prematurely.
 * The policy parameters are the mean of the search distribution.
 */
class CrossEntropy final : public Algorithm {
public:
  explicit CrossEntropy(Eigen::Index dimension,
                        CrossEntropyOptions settings = {})
      : mean(Vector::Zero(dimension)),
        stdDev(Vector::Constant(dimension, settings.initialStd)),
        options(settings) {}

  std::string name() const override { return "Cross-entropy"; }
  const Vector& parameters() const override { return mean; }

  std::size_t update(const World& world, Rng& rng) override {
    std::vector<Vector> candidates;
    std::vector<double> returns;
    for (std::size_t i = 0; i < options.population; ++i) {
      candidates.push_back(mean +
                           stdDev.cwiseProduct(normalVector(mean.size(), rng)));
      returns.push_back(rollout(world, linearPolicy(candidates.back()), rng));
    }
    std::vector<std::size_t> order(options.population);
    std::iota(order.begin(), order.end(), std::size_t{0});
    const auto eliteEnd =
        order.begin() + static_cast<std::ptrdiff_t>(options.elites);
    std::partial_sort(
        order.begin(), eliteEnd, order.end(),
        [&](std::size_t a, std::size_t b) { return returns[a] > returns[b]; });

    Vector eliteMean = Vector::Zero(mean.size());
    for (auto it = order.begin(); it != eliteEnd; ++it)
      eliteMean += candidates[*it];
    eliteMean /= static_cast<double>(options.elites);
    Vector variance = Vector::Zero(mean.size());
    for (auto it = order.begin(); it != eliteEnd; ++it)
      variance += (candidates[*it] - eliteMean).array().square().matrix();
    variance /= static_cast<double>(options.elites);
    mean = eliteMean;
    stdDev = (variance.array() + options.minStd * options.minStd).sqrt();
    return options.population;
  }

private:
  Vector mean;
  Vector stdDev;
  CrossEntropyOptions options;
};

} // namespace rleval

#endif // RLEVAL_ALGORITHMS_CROSSENTROPY_H_
