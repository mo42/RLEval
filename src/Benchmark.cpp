#include <algorithm>
#include <atomic>
#include <mutex>
#include <thread>

#include <rleval/Benchmark.h>
#include <rleval/Rollout.h>
#include <rleval/algorithms/CrossEntropy.h>

namespace rleval {

namespace {

constexpr std::uint64_t trainingStream = 1;
constexpr std::uint64_t evaluationStream = 1000;

double evaluateAt(const World& world, const Vector& theta, std::uint64_t seed,
                  std::size_t episodes) {
  Rng rng(seed);
  return evaluate(world, theta, episodes, rng);
}

} // namespace

Run runOne(const AlgorithmSpec& spec, const World& world, std::size_t seed,
           const BenchmarkConfig& config) {
  const std::uint64_t runSeed = config.baseSeed + seed;
  Rng rng(deriveSeed(runSeed, trainingStream));
  auto algorithm = spec.make(world.stateDimension());
  Run run;
  run.seed = seed;
  std::size_t episodes = 0;
  for (std::size_t k = 0; k <= config.updates; ++k) {
    if (k > 0)
      episodes += algorithm->update(world, rng);
    run.episodes.push_back(episodes);
    run.returns.push_back(evaluateAt(world, algorithm->parameters(),
                                     deriveSeed(runSeed, evaluationStream + k),
                                     config.evalEpisodes));
  }
  run.theta = algorithm->parameters();
  return run;
}

std::vector<Run>
runBenchmark(const std::vector<AlgorithmSpec>& algorithms,
             const std::vector<const World*>& worlds,
             const BenchmarkConfig& config,
             const std::function<void(std::size_t, std::size_t)>& progress) {
  const std::size_t total = algorithms.size() * worlds.size() * config.seeds;
  std::vector<Run> runs(total);
  std::atomic<std::size_t> next{0};
  std::size_t done = 0;
  std::mutex progressMutex;
  auto worker = [&] {
    for (std::size_t job = next++; job < total; job = next++) {
      const std::size_t a = job / (worlds.size() * config.seeds);
      const std::size_t w = (job / config.seeds) % worlds.size();
      const std::size_t s = job % config.seeds;
      runs[job] = runOne(algorithms[a], *worlds[w], s, config);
      runs[job].algorithm = a;
      runs[job].world = w;
      std::lock_guard lock(progressMutex);
      ++done;
      if (progress)
        progress(done, total);
    }
  };
  std::size_t threads = config.threads;
  if (threads == 0)
    threads = std::max(1u, std::thread::hardware_concurrency());
  std::vector<std::thread> pool;
  for (std::size_t i = 0; i < std::min(threads, total); ++i)
    pool.emplace_back(worker);
  for (auto& thread : pool)
    thread.join();
  return runs;
}

Reference computeReference(const World& world, std::uint64_t seed,
                           const ReferenceSearch& search) {
  Reference reference;
  const Eigen::Index n = world.stateDimension();
  reference.zero = evaluateAt(world, Vector::Zero(n), deriveSeed(seed, 1),
                              search.finalEpisodes);
  if (auto best = world.knownBestReturn()) {
    reference.best = *best;
    return reference;
  }
  double bestReturn = reference.zero;
  reference.bestTheta = Vector::Zero(n);
  for (std::size_t restart = 0; restart < search.initialStds.size();
       ++restart) {
    CrossEntropyOptions options;
    options.population = search.population;
    options.elites = search.elites;
    options.initialStd = search.initialStds[restart];
    CrossEntropy cem(n, options);
    Rng rng(deriveSeed(seed, 10 + restart));
    for (std::size_t i = 0; i < search.updates; ++i)
      cem.update(world, rng);
    // Every restart is judged on the same episodes.
    const double r = evaluateAt(world, cem.parameters(), deriveSeed(seed, 2),
                                search.selectionEpisodes);
    if (r > bestReturn) {
      bestReturn = r;
      reference.bestTheta = cem.parameters();
    }
  }
  reference.best = evaluateAt(world, reference.bestTheta, deriveSeed(seed, 3),
                              search.finalEpisodes);
  return reference;
}

} // namespace rleval
