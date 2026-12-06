#ifndef RLEVAL_BENCHMARK_H_
#define RLEVAL_BENCHMARK_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <rleval/Algorithm.h>
#include <rleval/World.h>

namespace rleval {

/** How to construct an algorithm for a given parameter dimension. */
struct AlgorithmSpec {
  std::string name;
  std::function<std::unique_ptr<Algorithm>(Eigen::Index dimension)> make;
};

struct BenchmarkConfig {
  /** Independent runs per (algorithm, world). */
  std::size_t seeds = 20;
  /** Policy updates per run. */
  std::size_t updates = 100;
  /** Evaluation episodes of the deterministic policy per checkpoint. */
  std::size_t evalEpisodes = 10;
  /** Worker threads; 0 means one per hardware thread. */
  std::size_t threads = 0;
  std::uint64_t baseSeed = 2016;
};

/** Learning curve of one run. */
struct Run {
  std::size_t algorithm = 0;
  std::size_t world = 0;
  std::size_t seed = 0;
  /** Training episodes used before each checkpoint (starts with 0). */
  std::vector<std::size_t> episodes;
  /** Evaluation return at each checkpoint (before the first update, then
   *  after every update). */
  std::vector<double> returns;
  /** Final policy parameters. */
  Vector theta;
};

/**
 * Run one algorithm on one world. Training and evaluation use separate random
 * streams derived from the seed; the evaluation episodes at a checkpoint are
 * the same for every algorithm (common random numbers).
 */
Run runOne(const AlgorithmSpec& algorithm, const World& world, std::size_t seed,
           const BenchmarkConfig& config);

/** Run every algorithm on every world for config.seeds seeds, in parallel. */
std::vector<Run> runBenchmark(
    const std::vector<AlgorithmSpec>& algorithms,
    const std::vector<const World*>& worlds, const BenchmarkConfig& config,
    const std::function<void(std::size_t done, std::size_t total)>& progress =
        {});

/** Reference returns for score normalisation. */
struct Reference {
  /** Return of the do-nothing policy theta = 0 (score 0). */
  double zero = 0.0;
  /** Best known return (score 1). */
  double best = 0.0;
  /** Parameters reaching `best`, if it was found by search. */
  Vector bestTheta;
};

/** Budget of the search for a reference policy. */
struct ReferenceSearch {
  /** Cross-entropy updates per restart. */
  std::size_t updates = 300;
  std::size_t population = 50;
  std::size_t elites = 10;
  /** One restart per initial standard deviation. */
  std::vector<double> initialStds = {0.5, 2.0, 8.0};
  /** Episodes to pick the best restart. */
  std::size_t selectionEpisodes = 50;
  /** Fresh episodes for the final, unbiased estimate. */
  std::size_t finalEpisodes = 500;
};

/**
 * Compute the reference returns of a world. Unless the world knows its best
 * return, the best policy is searched for with the cross-entropy method at
 * a budget far beyond the benchmark's, restarted at several exploration
 * scales. The winner is re-evaluated on fresh episodes, which avoids the
 * optimistic bias of reporting the maximum of noisy estimates.
 */
Reference computeReference(const World& world, std::uint64_t seed,
                           const ReferenceSearch& search = {});

/** Normalised score: 0 for the do-nothing policy, 1 for the reference. */
inline double normalize(double ret, const Reference& reference) {
  return (ret - reference.zero) / (reference.best - reference.zero);
}

} // namespace rleval

#endif // RLEVAL_BENCHMARK_H_
